#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <vector>
#include <algorithm>
#include <cctype>
#include <cstring>

extern "C" {
  #include <lwip/etharp.h>
  #include <lwip/tcpip.h>
  #include <lwip/netif.h>
  #include <lwip/ip4_addr.h>
}

#if __has_include("secrets.h")
  #include "secrets.h"
#endif

#ifndef SECRET_WIFI_SSID
  #define SECRET_WIFI_SSID "YOUR_WIFI_SSID"
#endif
#ifndef SECRET_WIFI_PASSWORD
  #define SECRET_WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#endif
#ifndef SECRET_MDNS_HOST
  #define SECRET_MDNS_HOST "esp32share"
#endif

#include "web_ui.h"

// Serial debug log toggle, 1 = enable Serial prints, 0 = disable Serial prints
#ifndef ENABLE_SERIAL_PRINTS
  #define ENABLE_SERIAL_PRINTS 0
#endif

#if ENABLE_SERIAL_PRINTS
  #define LOG_PRINT(...)   Serial.print(__VA_ARGS__)
  #define LOG_PRINTLN(...) Serial.println(__VA_ARGS__)
  #define LOG_PRINTF(...)  Serial.printf(__VA_ARGS__)
#else
  #define LOG_PRINT(...)   do {} while (0)
  #define LOG_PRINTLN(...) do {} while (0)
  #define LOG_PRINTF(...)  do {} while (0)
#endif

// Network and transfer tuning constants
static const char* WIFI_SSID     = SECRET_WIFI_SSID;
static const char* WIFI_PASSWORD = SECRET_WIFI_PASSWORD;
static const char* MDNS_HOST     = SECRET_MDNS_HOST;

static const uint16_t HTTP_PORT = 80;
static const size_t RELAY_CHUNK_MAX = 16384;
static const size_t DROPBOX_RESERVE_BYTES = 16384;
static const size_t DROPBOX_MAX_FILES = 32;
static const uint32_t WEB_CLIENT_TTL_MS = 8000;
static const uint32_t RELAY_WAIT_TIMEOUT_MS = 90000;
static const uint32_t RELAY_ACTIVE_TIMEOUT_MS = 30000;

WebServer server(HTTP_PORT);

struct DiscoveredDevice {
  IPAddress ip;
  String mac;
  String host;
  uint32_t lastSeenMs;
};

struct WebClientInfo {
  IPAddress ip;
  uint32_t lastSeenMs;
};

struct DropFileMeta {
  uint32_t id;
  String name;       // Original filename shown in the browser
  String storePath;  // Short LittleFS path such as /drop/f_1.bin
  size_t size;
  String sender;
  String target;     // Either "ALL" or a specific IPv4 address string
};

struct RelaySession {
  bool active = false;
  uint32_t id = 0;
  String name;
  String sender;
  String target;
  uint64_t totalSize = 0;
  uint64_t bytesSent = 0;
  uint64_t bytesReceived = 0;
  bool accepted = false;
  bool cancelled = false;

  uint8_t buf[RELAY_CHUNK_MAX];
  size_t chunkLen = 0;
  uint32_t chunkSeq = 0;
  uint32_t ackSeq = 0;

  // Staging state while a single chunk upload is arriving
  size_t stagingLen = 0;
  uint32_t stagingSeq = 0;
  int stagingRejectCode = 0;

  uint32_t lastActivityMs = 0;
};

static std::vector<DiscoveredDevice> g_devices;
static std::vector<WebClientInfo> g_webClients;
static std::vector<DropFileMeta> g_dropFiles;
static RelaySession g_relay;

static uint32_t g_nextFileId = 1;
static uint32_t g_nextRelayId = 1;
static Preferences g_prefs;
static bool g_prefsReady = false;

// Active state for dropbox uploads
static File g_uploadFile;
static uint32_t g_uploadFileId = 0;
static String g_uploadOrigName;
static String g_uploadStorePath;
static String g_uploadTarget;
static size_t g_uploadSize = 0;
static bool g_uploadError = false;
static int g_uploadErrorCode = 500;
static String g_uploadErrorMsg;

// Background ARP scan state
static bool g_scanning = false;
static uint32_t g_scanStartHost = 0;
static uint32_t g_scanEndHost = 0;
static uint32_t g_scanCursor = 0;
static uint32_t g_scanBatchSentMs = 0;
static bool g_scanWaitingReply = false;
static const uint8_t SCAN_BATCH_SIZE = 6; // Must stay below lwIP ARP_TABLE_SIZE (10)
static const uint32_t SCAN_WAIT_MS = 110;

static void sendSecurityHeaders(bool noStore = true) {
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "SAMEORIGIN");
  server.sendHeader("Referrer-Policy", "no-referrer");
  if (noStore) {
    server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  }
}

static String u64ToString(uint64_t val) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%llu", (unsigned long long)val);
  return String(buf);
}

static bool parseStrictU64(const String& raw, uint64_t& out) {
  if (raw.isEmpty() || raw.length() > 20) return false;
  uint64_t acc = 0;
  for (size_t i = 0; i < raw.length(); i++) {
    unsigned char c = (unsigned char)raw[i];
    if (!isdigit(c)) return false;
    uint64_t digit = (uint64_t)(c - '0');
    if (acc > (UINT64_MAX - digit) / 10ULL) return false;
    acc = acc * 10ULL + digit;
  }
  out = acc;
  return true;
}

static bool normalizeTargetIp(const String& raw, String& outTarget) {
  String trimmed = raw;
  trimmed.trim();
  if (trimmed.isEmpty() || trimmed == "ALL") {
    outTarget = "ALL";
    return true;
  }
  IPAddress ip;
  if (!ip.fromString(trimmed) || ip == IPAddress(0, 0, 0, 0)) {
    return false;
  }
  outTarget = ip.toString();
  return true;
}

static String jsonEscape(const String& in) {
  String out;
  out.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    switch (c) {
      case '"':  out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\b': out += "\\b"; break;
      case '\f': out += "\\f"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if ((uint8_t)c < 0x20) {
          char hex[7];
          snprintf(hex, sizeof(hex), "\\u%04x", (uint8_t)c);
          out += hex;
        } else {
          out += c;
        }
    }
  }
  return out;
}

static String sanitizeDisplayName(const String& raw) {
  int slash1 = raw.lastIndexOf('/');
  int slash2 = raw.lastIndexOf('\\');
  int cut = max(slash1, slash2);
  String base = (cut >= 0) ? raw.substring(cut + 1) : raw;
  String name;
  name.reserve(base.length());
  for (size_t i = 0; i < base.length(); i++) {
    uint8_t c = (uint8_t)base[i];
    if (c >= 0x20 && c != 0x7F) {
      name += (char)c;
    }
  }
  name.replace("..", "_");
  name.trim();
  if (name.isEmpty()) name = "file.bin";
  if (name.length() > 120) name = name.substring(0, 120);
  return name;
}

static String sanitizeContentDispositionName(const String& raw) {
  String out;
  out.reserve(raw.length());
  for (size_t i = 0; i < raw.length(); i++) {
    uint8_t c = (uint8_t)raw[i];
    if (c < 0x20 || c == 0x7F) continue;
    if (c == '"' || c == ';' || c == '\\') {
      out += '_';
    } else {
      out += (char)c;
    }
  }
  if (out.isEmpty()) out = "file.bin";
  return out;
}

static String formatMac(const uint8_t* mac) {
  char buf[18];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return String(buf);
}

static uint32_t ipToHostU32(const IPAddress& ip) {
  return ((uint32_t)ip[0] << 24) | ((uint32_t)ip[1] << 16) |
         ((uint32_t)ip[2] << 8)  | (uint32_t)ip[3];
}

static IPAddress hostU32ToIp(uint32_t v) {
  return IPAddress((v >> 24) & 0xFF, (v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
}

static void collectArpEntries();

static String sanitizeDeviceName(const String& raw) {
  String out;
  out.reserve(raw.length());
  for (size_t i = 0; i < raw.length(); i++) {
    uint8_t c = (uint8_t)raw[i];
    if (c >= 0x20 && c != 0x7F) {
      out += (char)c;
    }
  }
  out.trim();
  if (out.length() > 40) out = out.substring(0, 40);
  out.trim();
  return out;
}

static String macToNvsKey(const String& mac) {
  String hex;
  hex.reserve(12);
  for (size_t i = 0; i < mac.length(); i++) {
    char c = mac[i];
    if (isxdigit((unsigned char)c)) {
      hex += (char)toupper((unsigned char)c);
    }
  }
  if (hex.length() != 12) return "";
  return "m" + hex; // 13 chars fits well inside the 15 char NVS key limit
}

static String ipToNvsKey(const IPAddress& ip) {
  char buf[10];
  snprintf(buf, sizeof(buf), "i%02X%02X%02X%02X", ip[0], ip[1], ip[2], ip[3]);
  return String(buf); // 9 chars fits inside the 15 char NVS key limit
}

static String defaultDeviceHost(const IPAddress& ip) {
  if (ip == WiFi.gatewayIP()) return "Router / Gateway";
  if (ip == WiFi.localIP())   return "ESP32 Share (This Device)";
  return "";
}

static String lookupSavedDeviceName(const IPAddress& ip, const String& mac) {
  if (!g_prefsReady) return "";
  String mKey = macToNvsKey(mac);
  if (!mKey.isEmpty() && g_prefs.isKey(mKey.c_str())) {
    return g_prefs.getString(mKey.c_str(), "");
  }
  String iKey = ipToNvsKey(ip);
  if (g_prefs.isKey(iKey.c_str())) {
    String name = g_prefs.getString(iKey.c_str(), "");
    if (!mKey.isEmpty() && !name.isEmpty()) {
      g_prefs.putString(mKey.c_str(), name);
      g_prefs.remove(iKey.c_str());
    }
    return name;
  }
  return "";
}

static void saveDeviceNameToNvs(const IPAddress& ip, const String& mac, const String& name) {
  if (!g_prefsReady) return;
  String mKey = macToNvsKey(mac);
  String iKey = ipToNvsKey(ip);
  if (name.isEmpty()) {
    if (!mKey.isEmpty() && g_prefs.isKey(mKey.c_str())) g_prefs.remove(mKey.c_str());
    if (g_prefs.isKey(iKey.c_str())) g_prefs.remove(iKey.c_str());
    return;
  }
  if (!mKey.isEmpty()) {
    g_prefs.putString(mKey.c_str(), name);
    if (g_prefs.isKey(iKey.c_str())) g_prefs.remove(iKey.c_str());
  } else {
    g_prefs.putString(iKey.c_str(), name);
  }
}

static void recordWebClient(const IPAddress& ip) {
  if (ip == IPAddress(0, 0, 0, 0)) return;
  uint32_t now = millis();
  for (auto& c : g_webClients) {
    if (c.ip == ip) {
      c.lastSeenMs = now;
      return;
    }
  }
  if (g_webClients.size() < 24) {
    g_webClients.push_back({ip, now});
    collectArpEntries();
  }
}

static bool isWebClientOpen(const IPAddress& ip) {
  uint32_t now = millis();
  for (const auto& c : g_webClients) {
    if (c.ip == ip && (now - c.lastSeenMs) <= WEB_CLIENT_TTL_MS) {
      return true;
    }
  }
  return false;
}

static void upsertDevice(const IPAddress& ip, const String& mac, const String& hostHint = "") {
  if (ip == IPAddress(0, 0, 0, 0)) return;
  uint32_t now = millis();
  for (auto& d : g_devices) {
    if (d.ip == ip) {
      if (!mac.isEmpty()) d.mac = mac;
      String saved = lookupSavedDeviceName(ip, d.mac);
      if (!saved.isEmpty()) {
        d.host = saved;
      } else if (!hostHint.isEmpty()) {
        d.host = hostHint;
      } else if (d.host.isEmpty()) {
        d.host = defaultDeviceHost(ip);
      }
      d.lastSeenMs = now;
      return;
    }
  }
  if (g_devices.size() < 64) {
    String host = lookupSavedDeviceName(ip, mac);
    if (host.isEmpty()) host = hostHint;
    if (host.isEmpty()) host = defaultDeviceHost(ip);
    g_devices.push_back({ip, mac, host, now});
  }
}

// Thread safe lwIP ARP probing and table reading via tcpip_callback
struct ArpProbeCtx {
  SemaphoreHandle_t done;
  uint32_t localIpNetOrder;
  uint32_t ipsNetOrder[SCAN_BATCH_SIZE];
  uint8_t count;
};

struct ArpEntrySnap {
  uint8_t ip[4];
  uint8_t mac[6];
};

struct ArpReadCtx {
  SemaphoreHandle_t done;
  ArpEntrySnap entries[ARP_TABLE_SIZE];
  size_t count;
};

static struct netif* findStaNetif(uint32_t localIpNetOrder) {
  for (struct netif* n = netif_list; n != nullptr; n = n->next) {
    if (netif_is_up(n) && ip_2_ip4(&n->ip_addr)->addr == localIpNetOrder) {
      return n;
    }
  }
  return netif_default;
}

static void tcpipSendArpBatch(void* arg) {
  ArpProbeCtx* ctx = static_cast<ArpProbeCtx*>(arg);
  struct netif* n = findStaNetif(ctx->localIpNetOrder);
  if (n != nullptr) {
    for (uint8_t i = 0; i < ctx->count; i++) {
      ip4_addr_t target;
      target.addr = ctx->ipsNetOrder[i];
      etharp_request(n, &target);
    }
  }
  xSemaphoreGive(ctx->done);
}

static void tcpipReadArpTable(void* arg) {
  ArpReadCtx* ctx = static_cast<ArpReadCtx*>(arg);
  ctx->count = 0;
  for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
    ip4_addr_t* ipaddr = nullptr;
    struct netif* netif = nullptr;
    struct eth_addr* ethaddr = nullptr;
    if (etharp_get_entry(i, &ipaddr, &netif, &ethaddr) == 1 && ipaddr && ethaddr) {
      ArpEntrySnap& e = ctx->entries[ctx->count++];
      e.ip[0] = ip4_addr1(ipaddr);
      e.ip[1] = ip4_addr2(ipaddr);
      e.ip[2] = ip4_addr3(ipaddr);
      e.ip[3] = ip4_addr4(ipaddr);
      memcpy(e.mac, ethaddr->addr, 6);
    }
  }
  xSemaphoreGive(ctx->done);
}

static void collectArpEntries() {
  if (WiFi.status() != WL_CONNECTED) return;
  ArpReadCtx ctx;
  ctx.done = xSemaphoreCreateBinary();
  ctx.count = 0;
  if (ctx.done == nullptr) return;

  if (tcpip_callback(tcpipReadArpTable, &ctx) == ERR_OK) {
    if (xSemaphoreTake(ctx.done, pdMS_TO_TICKS(500)) == pdTRUE) {
      for (size_t i = 0; i < ctx.count; i++) {
        IPAddress ip(ctx.entries[i].ip[0], ctx.entries[i].ip[1],
                     ctx.entries[i].ip[2], ctx.entries[i].ip[3]);
        upsertDevice(ip, formatMac(ctx.entries[i].mac));
      }
    }
  }
  vSemaphoreDelete(ctx.done);
}

static void startNetworkScan() {
  if (WiFi.status() != WL_CONNECTED) return;

  g_devices.clear();
  upsertDevice(WiFi.localIP(), WiFi.macAddress(), "ESP32 Share (This Device)");

  uint32_t ipU32 = ipToHostU32(WiFi.localIP());
  uint32_t maskU32 = ipToHostU32(WiFi.subnetMask());
  if (maskU32 == 0) maskU32 = 0xFFFFFF00UL;
  uint32_t netU32 = ipU32 & maskU32;
  uint32_t bcastU32 = netU32 | (~maskU32);

  // Clamp oversized subnets like /16 to the local /24 so scanning wraps up in a few seconds
  if ((bcastU32 - netU32) > 256) {
    netU32 = ipU32 & 0xFFFFFF00UL;
    bcastU32 = netU32 | 0x000000FFUL;
  }

  g_scanStartHost = netU32 + 1;
  g_scanEndHost   = (bcastU32 > netU32 + 1) ? (bcastU32 - 1) : g_scanStartHost;
  g_scanCursor    = g_scanStartHost;
  g_scanWaitingReply = false;
  g_scanning = true;

  // Grab anything already sitting in the ARP cache before starting probes
  collectArpEntries();
}

static void stepNetworkScan() {
  if (!g_scanning) return;

  uint32_t now = millis();
  if (g_scanWaitingReply) {
    if (now - g_scanBatchSentMs < SCAN_WAIT_MS) return;
    collectArpEntries();
    g_scanWaitingReply = false;
    if (g_scanCursor > g_scanEndHost) {
      g_scanning = false;
      std::sort(g_devices.begin(), g_devices.end(), [](const DiscoveredDevice& a, const DiscoveredDevice& b) {
        return ipToHostU32(a.ip) < ipToHostU32(b.ip);
      });
      return;
    }
  }

  ArpProbeCtx ctx;
  ctx.done = xSemaphoreCreateBinary();
  ctx.count = 0;
  IPAddress local = WiFi.localIP();
  ip4_addr_t local4;
  IP4_ADDR(&local4, local[0], local[1], local[2], local[3]);
  ctx.localIpNetOrder = local4.addr;

  while (ctx.count < SCAN_BATCH_SIZE && g_scanCursor <= g_scanEndHost) {
    IPAddress target = hostU32ToIp(g_scanCursor++);
    if (target == local) continue;
    ip4_addr_t t4;
    IP4_ADDR(&t4, target[0], target[1], target[2], target[3]);
    ctx.ipsNetOrder[ctx.count++] = t4.addr;
  }

  if (ctx.count > 0 && ctx.done != nullptr) {
    if (tcpip_callback(tcpipSendArpBatch, &ctx) == ERR_OK) {
      xSemaphoreTake(ctx.done, pdMS_TO_TICKS(500));
    }
    g_scanBatchSentMs = millis();
    g_scanWaitingReply = true;
  } else if (g_scanCursor > g_scanEndHost) {
    g_scanning = false;
  }

  if (ctx.done != nullptr) vSemaphoreDelete(ctx.done);
}

static void clearRelayBuffer() {
  g_relay.chunkLen = 0;
  g_relay.stagingLen = 0;
  memset(g_relay.buf, 0, sizeof(g_relay.buf));
}

static void initDropStorage() {
  if (!LittleFS.begin(true)) {
    LOG_PRINTLN("[FS] LittleFS mount failed!");
    return;
  }
  if (!LittleFS.exists("/drop")) {
    LittleFS.mkdir("/drop");
  }
  // Wipe leftover temporary dropbox files on boot so flash stays clean
  File dir = LittleFS.open("/drop");
  if (dir && dir.isDirectory()) {
    File f = dir.openNextFile();
    while (f) {
      String p = String(f.path());
      f.close();
      LittleFS.remove(p);
      f = dir.openNextFile();
    }
    dir.close();
  }
  LOG_PRINTF("[FS] LittleFS ready. Total: %u bytes, Used: %u bytes\n",
             (unsigned)LittleFS.totalBytes(), (unsigned)LittleFS.usedBytes());
}

static void handleRoot() {
  recordWebClient(server.client().remoteIP());
  sendSecurityHeaders(true);
  server.send_P(200, "text/html; charset=utf-8", INDEX_HTML);
}

static void handleState() {
  IPAddress clientIp = server.client().remoteIP();
  recordWebClient(clientIp);

  // Include active browser tabs in the device list even if ARP did not catch them
  uint32_t now = millis();
  for (const auto& c : g_webClients) {
    if ((now - c.lastSeenMs) <= WEB_CLIENT_TTL_MS) {
      upsertDevice(c.ip, "");
    }
  }

  int scanPct = 0;
  if (g_scanning && g_scanEndHost >= g_scanStartHost) {
    uint32_t total = g_scanEndHost - g_scanStartHost + 1;
    uint32_t done  = (g_scanCursor > g_scanStartHost) ? (g_scanCursor - g_scanStartHost) : 0;
    scanPct = (int)min((uint32_t)100, (done * 100UL) / total);
  }

  String json = "{";
  json += "\"ssid\":\"" + jsonEscape(WiFi.SSID()) + "\",";
  json += "\"espIp\":\"" + WiFi.localIP().toString() + "\",";
  json += "\"mdns\":\"" + jsonEscape(String(MDNS_HOST)) + "\",";
  json += "\"myIp\":\"" + clientIp.toString() + "\",";
  json += "\"rssi\":" + String(WiFi.RSSI()) + ",";
  json += "\"fsTotal\":" + String((unsigned)LittleFS.totalBytes()) + ",";
  json += "\"fsUsed\":" + String((unsigned)LittleFS.usedBytes()) + ",";
  json += "\"scanning\":" + String(g_scanning ? "true" : "false") + ",";
  json += "\"scanProgress\":" + String(scanPct) + ",";

  json += "\"devices\":[";
  for (size_t i = 0; i < g_devices.size(); i++) {
    if (i > 0) json += ",";
    const auto& d = g_devices[i];
    json += "{";
    json += "\"ip\":\"" + d.ip.toString() + "\",";
    json += "\"mac\":\"" + jsonEscape(d.mac) + "\",";
    json += "\"host\":\"" + jsonEscape(d.host) + "\",";
    json += "\"webOpen\":" + String(isWebClientOpen(d.ip) ? "true" : "false");
    json += "}";
  }
  json += "],";

  json += "\"files\":[";
  for (size_t i = 0; i < g_dropFiles.size(); i++) {
    if (i > 0) json += ",";
    const auto& f = g_dropFiles[i];
    json += "{";
    json += "\"name\":\"" + jsonEscape(f.name) + "\",";
    json += "\"size\":" + String((unsigned)f.size) + ",";
    json += "\"sender\":\"" + jsonEscape(f.sender) + "\",";
    json += "\"target\":\"" + jsonEscape(f.target) + "\"";
    json += "}";
  }
  json += "],";

  json += "\"relay\":{";
  json += "\"active\":" + String(g_relay.active ? "true" : "false") + ",";
  json += "\"id\":" + String(g_relay.id) + ",";
  json += "\"name\":\"" + jsonEscape(g_relay.name) + "\",";
  json += "\"sender\":\"" + jsonEscape(g_relay.sender) + "\",";
  json += "\"target\":\"" + jsonEscape(g_relay.target) + "\",";
  json += "\"size\":" + u64ToString(g_relay.totalSize) + ",";
  json += "\"accepted\":" + String(g_relay.accepted ? "true" : "false") + ",";
  json += "\"cancelled\":" + String(g_relay.cancelled ? "true" : "false");
  json += "}";

  json += "}";
  sendSecurityHeaders(true);
  server.send(200, "application/json", json);
}

static void handleScanStart() {
  recordWebClient(server.client().remoteIP());
  if (!g_scanning) {
    startNetworkScan();
  }
  sendSecurityHeaders(true);
  server.send(202, "application/json", "{\"scanning\":true}");
}

static void handleSetDeviceName() {
  IPAddress clientIp = server.client().remoteIP();
  recordWebClient(clientIp);
  sendSecurityHeaders(true);

  IPAddress targetIp = clientIp;
  if (server.hasArg("ip") && !server.arg("ip").isEmpty()) {
    if (!targetIp.fromString(server.arg("ip")) || targetIp == IPAddress(0, 0, 0, 0)) {
      server.send(400, "text/plain", "Invalid IP address");
      return;
    }
  }

  String mac;
  if (targetIp == WiFi.localIP()) {
    mac = WiFi.macAddress();
  } else {
    for (const auto& d : g_devices) {
      if (d.ip == targetIp && !d.mac.isEmpty()) {
        mac = d.mac;
        break;
      }
    }
    if (mac.isEmpty()) {
      collectArpEntries();
      for (const auto& d : g_devices) {
        if (d.ip == targetIp && !d.mac.isEmpty()) {
          mac = d.mac;
          break;
        }
      }
    }
  }

  String cleanName = sanitizeDeviceName(server.hasArg("name") ? server.arg("name") : "");
  saveDeviceNameToNvs(targetIp, mac, cleanName);

  bool updated = false;
  for (auto& d : g_devices) {
    if (d.ip == targetIp) {
      if (!mac.isEmpty()) d.mac = mac;
      d.host = cleanName.isEmpty() ? defaultDeviceHost(targetIp) : cleanName;
      updated = true;
      break;
    }
  }
  if (!updated) {
    upsertDevice(targetIp, mac, cleanName);
  }

  String json = "{\"ip\":\"" + targetIp.toString() + "\",";
  json += "\"mac\":\"" + jsonEscape(mac) + "\",";
  json += "\"name\":\"" + jsonEscape(cleanName) + "\"}";
  server.send(200, "application/json", json);
}

static void handleDropboxUploadComplete() {
  sendSecurityHeaders(true);
  if (g_uploadError) {
    server.send(g_uploadErrorCode, "text/plain",
                g_uploadErrorMsg.isEmpty()
                  ? "Failed to store file in LittleFS (check free space)."
                  : g_uploadErrorMsg);
    return;
  }
  if (g_uploadOrigName.isEmpty() || g_uploadStorePath.isEmpty()) {
    server.send(400, "text/plain", "No file received.");
    return;
  }
  DropFileMeta meta;
  meta.id        = g_uploadFileId;
  meta.name      = g_uploadOrigName;
  meta.storePath = g_uploadStorePath;
  meta.size      = g_uploadSize;
  meta.sender    = server.client().remoteIP().toString();
  meta.target    = g_uploadTarget.isEmpty() ? "ALL" : g_uploadTarget;
  g_dropFiles.push_back(meta);
  server.send(200, "text/plain", "OK");
}

static void handleDropboxUploadData() {
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    if (g_uploadFile) {
      g_uploadFile.close();
    }
    g_uploadError = false;
    g_uploadErrorCode = 500;
    g_uploadErrorMsg = "";
    g_uploadSize  = 0;
    g_uploadOrigName = sanitizeDisplayName(upload.filename);

    String normalizedTarget;
    String rawTarget = server.hasArg("target") ? server.arg("target") : "ALL";
    if (!normalizeTargetIp(rawTarget, normalizedTarget)) {
      g_uploadError = true;
      g_uploadErrorCode = 400;
      g_uploadErrorMsg = "Invalid target address.";
      return;
    }
    g_uploadTarget = normalizedTarget;

    if (g_dropFiles.size() >= DROPBOX_MAX_FILES) {
      g_uploadError = true;
      g_uploadErrorCode = 507;
      g_uploadErrorMsg = "Dropbox file limit reached. Delete an older file first.";
      return;
    }

    g_uploadFileId    = g_nextFileId++;
    g_uploadStorePath = "/drop/f_" + String(g_uploadFileId) + ".bin";

    // Replace an existing dropbox entry with the same name so updates stay tidy
    for (auto it = g_dropFiles.begin(); it != g_dropFiles.end(); ) {
      if (it->name == g_uploadOrigName) {
        LittleFS.remove(it->storePath);
        it = g_dropFiles.erase(it);
      } else {
        ++it;
      }
    }

    size_t totalFs = LittleFS.totalBytes();
    size_t usedFs  = LittleFS.usedBytes();
    if (totalFs <= usedFs + DROPBOX_RESERVE_BYTES) {
      g_uploadError = true;
      g_uploadErrorCode = 507;
      g_uploadErrorMsg = "Not enough free flash space in dropbox.";
      return;
    }

    g_uploadFile = LittleFS.open(g_uploadStorePath, "w");
    if (!g_uploadFile) {
      g_uploadError = true;
      g_uploadErrorCode = 500;
      g_uploadErrorMsg = "Could not open flash storage for writing.";
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!g_uploadError && g_uploadFile) {
      size_t totalFs = LittleFS.totalBytes();
      size_t usedFs  = LittleFS.usedBytes();
      if (usedFs + upload.currentSize + DROPBOX_RESERVE_BYTES > totalFs) {
        g_uploadError = true;
        g_uploadErrorCode = 507;
        g_uploadErrorMsg = "File exceeds available flash space.";
        g_uploadFile.close();
        LittleFS.remove(g_uploadStorePath);
        return;
      }
      size_t written = g_uploadFile.write(upload.buf, upload.currentSize);
      if (written != upload.currentSize) {
        g_uploadError = true;
        g_uploadErrorCode = 507;
        g_uploadErrorMsg = "Flash write incomplete.";
        g_uploadFile.close();
        LittleFS.remove(g_uploadStorePath);
      } else {
        g_uploadSize += written;
      }
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (g_uploadFile) {
      g_uploadFile.close();
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    g_uploadError = true;
    g_uploadErrorCode = 499;
    g_uploadErrorMsg = "Upload aborted.";
    if (g_uploadFile) {
      g_uploadFile.close();
    }
    if (!g_uploadStorePath.isEmpty()) {
      LittleFS.remove(g_uploadStorePath);
    }
  }
}

static void handleDropboxDownload() {
  sendSecurityHeaders(true);
  if (!server.hasArg("name")) {
    server.send(400, "text/plain", "Missing name");
    return;
  }
  String name = server.arg("name");
  for (const auto& meta : g_dropFiles) {
    if (meta.name == name) {
      File f = LittleFS.open(meta.storePath, "r");
      if (!f) {
        server.send(404, "text/plain", "File missing on flash");
        return;
      }
      String dispName = sanitizeContentDispositionName(meta.name);
      server.sendHeader("Content-Disposition", "attachment; filename=\"" + dispName + "\"");
      server.streamFile(f, "application/octet-stream");
      f.close();
      return;
    }
  }
  server.send(404, "text/plain", "File not found");
}

static void handleDropboxDelete() {
  sendSecurityHeaders(true);
  if (!server.hasArg("name")) {
    server.send(400, "text/plain", "Missing name");
    return;
  }
  String name = server.arg("name");
  for (auto it = g_dropFiles.begin(); it != g_dropFiles.end(); ++it) {
    if (it->name == name) {
      LittleFS.remove(it->storePath);
      g_dropFiles.erase(it);
      server.send(200, "text/plain", "Deleted");
      return;
    }
  }
  server.send(404, "text/plain", "Not found");
}

static void handleRelayStart() {
  sendSecurityHeaders(true);
  if (g_relay.active) {
    server.send(409, "text/plain", "Another live transfer is currently active.");
    return;
  }
  if (!server.hasArg("name") || !server.hasArg("size")) {
    server.send(400, "text/plain", "Missing name or size");
    return;
  }
  uint64_t parsedSize = 0;
  if (!parseStrictU64(server.arg("size"), parsedSize)) {
    server.send(400, "text/plain", "Invalid file size");
    return;
  }
  String normalizedTarget;
  String rawTarget = server.hasArg("target") ? server.arg("target") : "ALL";
  if (!normalizeTargetIp(rawTarget, normalizedTarget)) {
    server.send(400, "text/plain", "Invalid target IP");
    return;
  }

  clearRelayBuffer();
  g_relay.active         = true;
  g_relay.id             = g_nextRelayId++;
  g_relay.name           = sanitizeDisplayName(server.arg("name"));
  g_relay.totalSize      = parsedSize;
  g_relay.sender         = server.client().remoteIP().toString();
  g_relay.target         = normalizedTarget;
  g_relay.bytesSent      = 0;
  g_relay.bytesReceived  = 0;
  g_relay.accepted       = false;
  g_relay.cancelled      = false;
  g_relay.chunkSeq       = 0;
  g_relay.ackSeq         = 0;
  g_relay.lastActivityMs = millis();

  String json = "{\"id\":" + String(g_relay.id) + "}";
  server.send(200, "application/json", json);
}

static void handleRelayStatus() {
  sendSecurityHeaders(true);
  uint32_t id = (uint32_t)server.arg("id").toInt();
  if (id == 0 || id != g_relay.id) {
    server.send(404, "application/json", "{\"active\":false}");
    return;
  }
  String json = "{";
  json += "\"active\":" + String(g_relay.active ? "true" : "false") + ",";
  json += "\"accepted\":" + String(g_relay.accepted ? "true" : "false") + ",";
  json += "\"cancelled\":" + String(g_relay.cancelled ? "true" : "false") + ",";
  json += "\"bytesReceived\":" + u64ToString(g_relay.bytesReceived);
  json += "}";
  server.send(200, "application/json", json);
}

static void handleRelayAccept() {
  sendSecurityHeaders(true);
  uint32_t id = (uint32_t)server.arg("id").toInt();
  if (id == 0 || !g_relay.active || id != g_relay.id || g_relay.cancelled) {
    server.send(410, "text/plain", "Transfer no longer active");
    return;
  }
  String clientIp = server.client().remoteIP().toString();
  if (g_relay.target != "ALL" && clientIp != g_relay.target) {
    server.send(403, "text/plain", "This transfer is addressed to another device");
    return;
  }
  if (g_relay.accepted) {
    server.send(409, "text/plain", "Transfer already accepted");
    return;
  }
  g_relay.accepted = true;
  g_relay.lastActivityMs = millis();
  server.send(200, "text/plain", "Accepted");
}

static void handleRelayCancel() {
  sendSecurityHeaders(true);
  uint32_t id = (uint32_t)server.arg("id").toInt();
  if (id == g_relay.id && g_relay.active) {
    String clientIp = server.client().remoteIP().toString();
    bool isSender = (clientIp == g_relay.sender);
    bool isAllowedReceiver = (g_relay.target == "ALL" || clientIp == g_relay.target);
    if (!isSender && !isAllowedReceiver) {
      server.send(403, "text/plain", "Not authorized to cancel this transfer");
      return;
    }
    g_relay.cancelled = true;
    g_relay.active    = false;
    clearRelayBuffer();
  }
  server.send(200, "text/plain", "Cancelled");
}

static void handleRelayPushComplete() {
  sendSecurityHeaders(true);
  if (g_relay.stagingRejectCode != 0) {
    const char* msg = "Invalid chunk";
    if (g_relay.stagingRejectCode == 429) msg = "Busy waiting for receiver";
    else if (g_relay.stagingRejectCode == 403) msg = "Unauthorized sender";
    server.send(g_relay.stagingRejectCode, "text/plain", msg);
    return;
  }
  server.send(200, "text/plain", "OK");
}

static void handleRelayPushData() {
  HTTPUpload& upload = server.upload();
  if (upload.status == UPLOAD_FILE_START) {
    g_relay.stagingLen = 0;
    g_relay.stagingRejectCode = 0;
    uint32_t id  = (uint32_t)server.arg("id").toInt();
    uint32_t seq = (uint32_t)server.arg("seq").toInt();
    g_relay.stagingSeq = seq;

    if (id == 0 || !g_relay.active || id != g_relay.id || g_relay.cancelled || !g_relay.accepted) {
      g_relay.stagingRejectCode = 410;
      return;
    }
    if (server.client().remoteIP().toString() != g_relay.sender) {
      g_relay.stagingRejectCode = 403;
      return;
    }
    if (g_relay.chunkSeq != g_relay.ackSeq) {
      // Wait until the receiver pulls the current chunk from RAM
      g_relay.stagingRejectCode = 429;
      return;
    }
    if (seq == 0 || seq != g_relay.ackSeq + 1) {
      g_relay.stagingRejectCode = 400;
      return;
    }
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (g_relay.stagingRejectCode != 0) return;
    if (g_relay.stagingLen + upload.currentSize > RELAY_CHUNK_MAX) {
      g_relay.stagingRejectCode = 413;
      return;
    }
    memcpy(g_relay.buf + g_relay.stagingLen, upload.buf, upload.currentSize);
    g_relay.stagingLen += upload.currentSize;
  } else if (upload.status == UPLOAD_FILE_END) {
    if (g_relay.stagingRejectCode != 0) return;
    g_relay.chunkLen = g_relay.stagingLen;
    g_relay.chunkSeq = g_relay.stagingSeq;
    g_relay.bytesSent += g_relay.chunkLen;
    g_relay.lastActivityMs = millis();
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    g_relay.stagingRejectCode = 400;
  }
}

static void handleRelayPull() {
  sendSecurityHeaders(true);
  uint32_t id  = (uint32_t)server.arg("id").toInt();
  uint32_t seq = (uint32_t)server.arg("seq").toInt();

  if (id == 0 || !g_relay.active || id != g_relay.id || g_relay.cancelled) {
    server.send(410, "text/plain", "Transfer closed");
    return;
  }
  if (seq == 0) {
    server.send(400, "text/plain", "Invalid sequence");
    return;
  }
  String clientIp = server.client().remoteIP().toString();
  if (g_relay.target != "ALL" && clientIp != g_relay.target) {
    server.send(403, "text/plain", "Unauthorized receiver");
    return;
  }
  if (g_relay.chunkSeq < seq) {
    // Sender has not pushed this chunk yet
    server.send(204, "text/plain", "");
    return;
  }
  if (g_relay.chunkSeq != seq) {
    server.send(400, "text/plain", "Sequence mismatch");
    return;
  }

  server.setContentLength(g_relay.chunkLen);
  server.send(200, "application/octet-stream", "");
  if (g_relay.chunkLen > 0) {
    WiFiClient client = server.client();
    size_t sent = 0;
    while (sent < g_relay.chunkLen && client.connected()) {
      size_t n = client.write(g_relay.buf + sent, g_relay.chunkLen - sent);
      if (n == 0) {
        delay(1);
      } else {
        sent += n;
      }
    }
  }

  g_relay.ackSeq = seq;
  g_relay.bytesReceived += g_relay.chunkLen;
  g_relay.lastActivityMs = millis();

  if (g_relay.bytesReceived >= g_relay.totalSize) {
    g_relay.active = false;
    clearRelayBuffer();
  }
}

static void connectWiFi() {
  if (strcmp(WIFI_SSID, "YOUR_WIFI_SSID") == 0) {
    LOG_PRINTLN("[WiFi] Placeholder credentials detected.");
    LOG_PRINTLN("[WiFi] Copy include/secrets.h.example to include/secrets.h and set your SSID and password.");
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false); // Keep WiFi awake for snappy web responses and ARP replies
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  LOG_PRINTF("\n[WiFi] Connecting to \"%s\"", WIFI_SSID);
  uint32_t startMs = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(400);
    LOG_PRINT(".");
    if (millis() - startMs > 20000) {
      LOG_PRINTLN("\n[WiFi] Still waiting for connection. Check your 2.4 GHz SSID and password.");
      startMs = millis();
    }
  }

  LOG_PRINTLN("\n[WiFi] Connected!");
  LOG_PRINT("[WiFi] IP Address : http://");
  LOG_PRINTLN(WiFi.localIP());
  LOG_PRINT("[WiFi] Subnet Mask: ");
  LOG_PRINTLN(WiFi.subnetMask());
  LOG_PRINT("[WiFi] Gateway    : ");
  LOG_PRINTLN(WiFi.gatewayIP());

  if (MDNS.begin(MDNS_HOST)) {
    MDNS.addService("http", "tcp", HTTP_PORT);
    LOG_PRINTF("[mDNS] Also reachable at http://%s.local\n", MDNS_HOST);
  }
}

void setup() {
#if ENABLE_SERIAL_PRINTS
  Serial.begin(115200);
#if defined(ARDUINO_USB_CDC_ON_BOOT) && (ARDUINO_USB_CDC_ON_BOOT == 1)
  // Give native USB serial a brief moment to enumerate on S3 boards without blocking headless boot
  for (uint8_t i = 0; i < 15 && !Serial; i++) {
    delay(100);
  }
#else
  delay(300);
#endif
#endif

  LOG_PRINTF("\n[Boot] Chip: %s | Free Heap: %u bytes\n",
             ESP.getChipModel(), (unsigned)ESP.getFreeHeap());

  initDropStorage();
  g_prefsReady = g_prefs.begin("devnames", false);
  LOG_PRINTF("[NVS] Device name storage %s.\n", g_prefsReady ? "ready" : "failed");
  connectWiFi();

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/scan", HTTP_POST, handleScanStart);
  server.on("/api/device/name", HTTP_POST, handleSetDeviceName);

  server.on("/api/files/upload", HTTP_POST, handleDropboxUploadComplete, handleDropboxUploadData);
  server.on("/api/files/download", HTTP_GET, handleDropboxDownload);
  server.on("/api/files/delete", HTTP_POST, handleDropboxDelete);

  server.on("/api/relay/start", HTTP_POST, handleRelayStart);
  server.on("/api/relay/status", HTTP_GET, handleRelayStatus);
  server.on("/api/relay/accept", HTTP_POST, handleRelayAccept);
  server.on("/api/relay/cancel", HTTP_POST, handleRelayCancel);
  server.on("/api/relay/push", HTTP_POST, handleRelayPushComplete, handleRelayPushData);
  server.on("/api/relay/pull", HTTP_GET, handleRelayPull);

  server.begin();
  LOG_PRINTLN("[HTTP] Web server started.");

  // Kick off an initial background ARP scan on boot
  startNetworkScan();
}

void loop() {
  server.handleClient();
  stepNetworkScan();

  // Expire stalled live relay sessions automatically
  if (g_relay.active) {
    uint32_t timeout = g_relay.accepted ? RELAY_ACTIVE_TIMEOUT_MS : RELAY_WAIT_TIMEOUT_MS;
    if (millis() - g_relay.lastActivityMs > timeout) {
      g_relay.cancelled = true;
      g_relay.active = false;
      clearRelayBuffer();
      LOG_PRINTLN("[Relay] Session timed out and reset.");
    }
  }

  // Reconnect if WiFi drops
  if (WiFi.status() != WL_CONNECTED) {
    LOG_PRINTLN("[WiFi] Connection lost, reconnecting...");
    WiFi.disconnect();
    connectWiFi();
  }
}
