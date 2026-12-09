#pragma once

static const char INDEX_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32 LAN Share</title>
<style>
  :root {
    --bg: #0b1120;
    --surface: #131c31;
    --surface-2: #0f172a;
    --border: #26334d;
    --text: #f1f5f9;
    --muted: #94a3b8;
    --accent: #38bdf8;
    --accent-hover: #0ea5e9;
    --green: #22c55e;
    --amber: #f59e0b;
    --red: #ef4444;
  }
  * { box-sizing: border-box; }
  body {
    margin: 0;
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif;
    background: radial-gradient(circle at top right, #16223d 0%, var(--bg) 55%);
    color: var(--text);
    line-height: 1.5;
    min-height: 100vh;
    padding: 18px 16px 28px;
  }
  .container { max-width: 1020px; margin: 0 auto; }
  header {
    display: flex;
    flex-wrap: wrap;
    justify-content: space-between;
    align-items: center;
    gap: 12px;
    margin-bottom: 18px;
    padding-bottom: 14px;
    border-bottom: 1px solid var(--border);
  }
  .brand { display: flex; flex-direction: column; gap: 3px; }
  .title-row { display: flex; align-items: center; gap: 9px; }
  .dot {
    width: 9px;
    height: 9px;
    border-radius: 50%;
    background: var(--amber);
    box-shadow: 0 0 0 3px rgba(245, 158, 11, 0.18);
    flex-shrink: 0;
  }
  .dot.ok {
    background: var(--green);
    box-shadow: 0 0 0 3px rgba(34, 197, 94, 0.2);
  }
  h1 { margin: 0; font-size: 1.3rem; letter-spacing: -0.01em; }
  .header-pills {
    display: flex;
    flex-wrap: wrap;
    gap: 8px;
    align-items: center;
  }
  .pill {
    display: inline-flex;
    align-items: center;
    gap: 7px;
    background: var(--surface);
    border: 1px solid var(--border);
    padding: 6px 12px;
    border-radius: 999px;
    font-size: 0.84rem;
    color: var(--muted);
  }
  .pill strong { color: var(--text); font-weight: 600; }
  .icon-btn {
    background: transparent;
    color: var(--muted);
    border: 1px solid transparent;
    padding: 4px;
    border-radius: 999px;
    display: inline-flex;
    align-items: center;
    justify-content: center;
    cursor: pointer;
    transition: color 0.15s, background 0.15s;
  }
  .icon-btn:hover {
    color: var(--text);
    background: rgba(148, 163, 184, 0.14);
  }
  .grid {
    display: grid;
    grid-template-columns: 1fr;
    gap: 16px;
  }
  @media (min-width: 820px) {
    .grid { grid-template-columns: 1.05fr 0.95fr; }
  }
  .card {
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: 14px;
    padding: 18px;
    box-shadow: 0 8px 24px rgba(2, 6, 23, 0.28);
  }
  .card-header {
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 10px;
    margin-bottom: 12px;
  }
  h2 { margin: 0; font-size: 1.04rem; font-weight: 600; }
  button, .btn {
    background: var(--accent);
    color: #082f49;
    border: none;
    border-radius: 8px;
    padding: 8px 14px;
    font-weight: 600;
    font-size: 0.86rem;
    cursor: pointer;
    text-decoration: none;
    display: inline-flex;
    align-items: center;
    justify-content: center;
    gap: 6px;
    transition: background 0.15s, opacity 0.15s;
  }
  button:hover, .btn:hover { background: var(--accent-hover); }
  button:disabled { opacity: 0.5; cursor: not-allowed; }
  button.secondary {
    background: #273449;
    color: var(--text);
  }
  button.secondary:hover { background: #33445f; }
  button.btn-sm {
    padding: 3px 9px;
    font-size: 0.75rem;
    border-radius: 6px;
  }
  button.danger {
    background: rgba(239, 68, 68, 0.16);
    color: #fca5a5;
    border: 1px solid rgba(239, 68, 68, 0.35);
  }
  button.danger:hover { background: rgba(239, 68, 68, 0.28); }
  button.success {
    background: var(--green);
    color: #052e16;
  }
  button.success:hover { background: #16a34a; }
  .progress-wrap {
    width: 100%;
    height: 8px;
    background: var(--surface-2);
    border-radius: 999px;
    overflow: hidden;
    margin: 8px 0 12px;
    display: none;
  }
  .progress-bar {
    height: 100%;
    width: 0%;
    background: linear-gradient(90deg, var(--accent), #60a5fa);
    transition: width 0.2s ease;
  }
  .device-list, .file-list {
    display: flex;
    flex-direction: column;
    gap: 8px;
    max-height: 370px;
    overflow-y: auto;
  }
  .device-item, .file-item {
    display: flex;
    justify-content: space-between;
    align-items: center;
    gap: 10px;
    padding: 10px 12px;
    background: var(--surface-2);
    border: 1px solid var(--border);
    border-radius: 10px;
    transition: border-color 0.15s, background 0.15s;
  }
  .device-item { cursor: pointer; }
  .device-item:hover { border-color: var(--accent); }
  .device-item.selected {
    border-color: var(--accent);
    background: rgba(56, 189, 248, 0.09);
  }
  .file-item { cursor: default; }
  .meta { font-size: 0.8rem; color: var(--muted); }
  .mono { font-family: ui-monospace, SFMono-Regular, Menlo, Consolas, monospace; }
  .badge {
    font-size: 0.72rem;
    padding: 2px 8px;
    border-radius: 999px;
    font-weight: 600;
    white-space: nowrap;
  }
  .badge.online { background: rgba(34, 197, 94, 0.18); color: #86efac; }
  .badge.self { background: rgba(56, 189, 248, 0.18); color: #7dd3fc; }
  .badge.target { background: rgba(245, 158, 11, 0.2); color: #fcd34d; }
  .field { margin-bottom: 12px; }
  label { display: block; font-size: 0.84rem; color: var(--muted); margin-bottom: 5px; }
  select, input[type="text"] {
    width: 100%;
    background: var(--surface-2);
    color: var(--text);
    border: 1px solid var(--border);
    border-radius: 8px;
    padding: 9px 10px;
    font-size: 0.9rem;
  }
  .drop-zone {
    position: relative;
    background: var(--surface-2);
    border: 1px dashed #3b4f73;
    border-radius: 10px;
    padding: 14px 12px;
    text-align: center;
    cursor: pointer;
    transition: border-color 0.15s, background 0.15s;
  }
  .drop-zone.dragover {
    border-color: var(--accent);
    background: rgba(56, 189, 248, 0.08);
  }
  .drop-zone input[type="file"] {
    position: absolute;
    inset: 0;
    opacity: 0;
    cursor: pointer;
    width: 100%;
    height: 100%;
  }
  .drop-title { font-size: 0.88rem; font-weight: 600; color: var(--text); }
  .drop-sub { font-size: 0.78rem; color: var(--muted); margin-top: 2px; }
  .modal-backdrop {
    position: fixed;
    inset: 0;
    background: rgba(2, 6, 23, 0.76);
    display: none;
    align-items: center;
    justify-content: center;
    padding: 16px;
    z-index: 50;
  }
  .modal {
    width: 100%;
    max-width: 400px;
    background: var(--surface);
    border: 1px solid var(--border);
    border-radius: 14px;
    padding: 18px;
  }
  .actions { display: flex; flex-wrap: wrap; gap: 8px; margin-top: 10px; }
  .banner {
    background: rgba(34, 197, 94, 0.12);
    border: 1px solid rgba(34, 197, 94, 0.4);
    border-radius: 12px;
    padding: 12px 14px;
    margin-bottom: 16px;
    display: none;
    justify-content: space-between;
    align-items: center;
    flex-wrap: wrap;
    gap: 10px;
  }
  .status-line {
    font-size: 0.84rem;
    color: var(--muted);
    margin-top: 8px;
    min-height: 20px;
  }
  .note {
    font-size: 0.78rem;
    color: var(--muted);
    margin-top: 10px;
  }
  .divider {
    border: 0;
    border-top: 1px solid var(--border);
    margin: 16px 0;
  }
</style>
</head>
<body>
<div class="container">
  <header>
    <div class="brand">
      <div class="title-row">
        <span class="dot" id="connDot" title="ESP32 connection status"></span>
        <h1>ESP32 LAN Share</h1>
      </div>
      <div class="meta" id="netMeta">Connecting to ESP32...</div>
    </div>
    <div class="header-pills">
      <div class="pill">
        Your Device: <strong id="myName">Unnamed</strong>
        <button class="secondary btn-sm" style="border-radius:999px" onclick="openMyNameModal()">Set Name</button>
      </div>
      <div class="pill">
        Your IP: <strong class="mono" id="myIp">Hidden</strong>
        <button class="icon-btn" id="toggleIpBtn" onclick="toggleIpVisibility()" aria-label="Show or hide IP addresses" title="Show or hide IP addresses"></button>
      </div>
    </div>
  </header>

  <div class="banner" id="incomingBanner">
    <div>
      <strong id="incomingTitle">Incoming file</strong>
      <div class="meta" id="incomingMeta"></div>
    </div>
    <div class="actions" style="margin-top:0">
      <button class="success" id="acceptRelayBtn" onclick="acceptRelay()">Accept &amp; Save</button>
      <button class="danger" onclick="cancelRelay()">Decline</button>
    </div>
  </div>

  <div class="grid">
    <div class="card">
      <div class="card-header">
        <h2>Connected WiFi Devices</h2>
        <button id="scanBtn" onclick="startScan()">Scan Network</button>
      </div>
      <div class="progress-wrap" id="scanProgressWrap">
        <div class="progress-bar" id="scanProgressBar"></div>
      </div>
      <div class="device-list" id="deviceList">
        <div class="meta">Click "Scan Network" to discover devices on your subnet.</div>
      </div>
      <div class="note">
        Devices with this page open show a green <strong>Page Open</strong> badge for Live Direct Send.
        Tap any device to pick it as your target. Use the eye button above to reveal or mask IP addresses.
      </div>
    </div>

    <div class="card">
      <div class="card-header">
        <h2>Send File</h2>
        <span class="meta" id="fsUsage">Flash free: ...</span>
      </div>

      <div class="field">
        <label for="targetSelect">Target Device</label>
        <select id="targetSelect">
          <option value="ALL">Anyone on this page (ALL)</option>
        </select>
      </div>

      <div class="field">
        <label for="fileInput">Select File</label>
        <div class="drop-zone" id="dropZone">
          <input type="file" id="fileInput">
          <div class="drop-title" id="fileSummary">Choose a file or drop it here</div>
          <div class="drop-sub" id="fileHint">Works for any file size via Live Direct Send</div>
        </div>
      </div>

      <div class="actions">
        <button id="liveSendBtn" onclick="sendLiveRelay()">Live Direct Send (Any Size)</button>
        <button class="danger" id="cancelSendBtn" style="display:none" onclick="cancelOutgoingRelay()">Cancel Send</button>
        <button class="secondary" id="dropSendBtn" onclick="uploadToDropbox()">Save to Dropbox</button>
      </div>

      <div class="progress-wrap" id="xferProgressWrap">
        <div class="progress-bar" id="xferProgressBar"></div>
      </div>
      <div class="status-line" id="xferStatus"></div>

      <hr class="divider">

      <div class="card-header" style="margin-bottom:8px">
        <h2>ESP32 Dropbox Files</h2>
        <button class="secondary btn-sm" onclick="refreshState()">Refresh</button>
      </div>
      <div class="file-list" id="fileList">
        <div class="meta">No files stored in dropbox.</div>
      </div>
      <div class="note">
        <strong>Live Direct Send:</strong> Both devices stay on this page while chunks stream through ESP32 RAM.<br>
        <strong>Dropbox:</strong> Saves smaller files on ESP32 flash for later download.
      </div>
    </div>
  </div>

  <div class="modal-backdrop" id="nameModal" onclick="if(event.target===this)closeNameModal()">
    <div class="modal">
      <h2 id="nameModalTitle">Set Device Name</h2>
      <div class="meta mono" id="nameModalSub" style="margin:4px 0 12px"></div>
      <div class="field">
        <label for="deviceNameInput">Device Name</label>
        <input type="text" id="deviceNameInput" maxlength="40" placeholder="e.g. My Laptop"
          onkeydown="if(event.key==='Enter')saveDeviceName();else if(event.key==='Escape')closeNameModal();">
      </div>
      <div class="note" style="margin-top:0;margin-bottom:12px">
        Stored permanently in ESP32 NVS memory. Leave blank to clear.
      </div>
      <div class="actions" style="justify-content:flex-end">
        <button class="secondary" onclick="closeNameModal()">Cancel</button>
        <button id="saveNameBtn" onclick="saveDeviceName()">Save Name</button>
      </div>
    </div>
  </div>
</div>

<script>
const MASKED_IP = '\u2022\u2022\u2022.\u2022\u2022\u2022.\u2022\u2022\u2022.\u2022\u2022\u2022';
const MASKED_MAC = '\u2022\u2022:\u2022\u2022:\u2022\u2022:\u2022\u2022:\u2022\u2022:\u2022\u2022';

const EYE_OPEN_SVG = '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z"/><circle cx="12" cy="12" r="3"/></svg>';
const EYE_CLOSED_SVG = '<svg width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M17.94 17.94A10.07 10.07 0 0 1 12 20c-7 0-11-8-11-8a18.45 18.45 0 0 1 5.06-5.94M9.9 4.24A9.12 9.12 0 0 1 12 4c7 0 11 8 11 8a18.5 18.5 0 0 1-2.16 3.19m-6.72-1.07a3 3 0 1 1-4.24-4.24"/><line x1="1" y1="1" x2="23" y2="23"/></svg>';

let stateData = null;
let selectedTarget = 'ALL';
let activeDownloadRelayId = 0;
let activeUploadRelayId = 0;
let relaySending = false;
let relayReceiving = false;
let renameTargetIp = '';
let hideIps = true;

try {
  const saved = localStorage.getItem('esp32share_hide_ips');
  hideIps = saved === null ? true : (saved === 'true');
} catch (e) {
  hideIps = true;
}

function fmtBytes(b) {
  if (b < 1024) return b + ' B';
  if (b < 1048576) return (b / 1024).toFixed(1) + ' KB';
  return (b / 1048576).toFixed(2) + ' MB';
}

function maskIp(ip) {
  if (!ip) return MASKED_IP;
  return hideIps ? MASKED_IP : ip;
}

function maskMac(mac) {
  if (!mac) return 'Unknown';
  return hideIps ? MASKED_MAC : mac;
}

function updateEyeButton() {
  const btn = document.getElementById('toggleIpBtn');
  btn.innerHTML = hideIps ? EYE_CLOSED_SVG : EYE_OPEN_SVG;
  btn.title = hideIps ? 'Show IP addresses' : 'Hide IP addresses';
  btn.setAttribute('aria-pressed', String(!hideIps));
}

function toggleIpVisibility() {
  hideIps = !hideIps;
  try {
    localStorage.setItem('esp32share_hide_ips', String(hideIps));
  } catch (e) {}
  updateEyeButton();
  if (stateData) renderState(stateData);
}

function setXferProgress(pct, msg) {
  const wrap = document.getElementById('xferProgressWrap');
  const bar = document.getElementById('xferProgressBar');
  const st = document.getElementById('xferStatus');
  if (pct === null) {
    wrap.style.display = 'none';
  } else {
    wrap.style.display = 'block';
    bar.style.width = Math.min(100, Math.max(0, pct)) + '%';
  }
  if (msg !== undefined) st.textContent = msg;
}

function updateSelectedFileUi() {
  const input = document.getElementById('fileInput');
  const summary = document.getElementById('fileSummary');
  const hint = document.getElementById('fileHint');
  if (!input.files || !input.files.length) {
    summary.textContent = 'Choose a file or drop it here';
    hint.textContent = 'Works for any file size via Live Direct Send';
    return;
  }
  const f = input.files[0];
  summary.textContent = `${f.name} (${fmtBytes(f.size)})`;
  if (stateData && f.size > Math.max(0, stateData.fsTotal - stateData.fsUsed - 16384)) {
    hint.textContent = 'Too large for flash dropbox, use Live Direct Send';
  } else {
    hint.textContent = 'Ready for Live Direct Send or Dropbox';
  }
}

async function refreshState() {
  const dot = document.getElementById('connDot');
  try {
    const res = await fetch('/api/state', { cache: 'no-store' });
    if (!res.ok) {
      dot.classList.remove('ok');
      return;
    }
    stateData = await res.json();
    dot.classList.add('ok');
    renderState(stateData);
  } catch (e) {
    // Skip transient network blips while transfers are saturating the socket
    dot.classList.remove('ok');
  }
}

function renderState(s) {
  document.getElementById('myIp').textContent = maskIp(s.myIp);
  const selfDev = (s.devices || []).find(d => d.ip === s.myIp);
  document.getElementById('myName').textContent = (selfDev && selfDev.host) ? selfDev.host : 'Unnamed';

  const hostLabel = hideIps
    ? `${s.mdns}.local (${MASKED_IP})`
    : `${s.espIp} (${s.mdns}.local)`;
  document.getElementById('netMeta').textContent =
    `WiFi: ${s.ssid} | Host: ${hostLabel} | Signal: ${s.rssi} dBm`;
  document.getElementById('fsUsage').textContent =
    `Dropbox Free: ${fmtBytes(Math.max(0, s.fsTotal - s.fsUsed))} / ${fmtBytes(s.fsTotal)}`;

  // Scan button and progress bar
  const scanBtn = document.getElementById('scanBtn');
  const scanWrap = document.getElementById('scanProgressWrap');
  const scanBar = document.getElementById('scanProgressBar');
  if (s.scanning) {
    scanBtn.disabled = true;
    scanBtn.textContent = `Scanning ${s.scanProgress}%`;
    scanWrap.style.display = 'block';
    scanBar.style.width = s.scanProgress + '%';
  } else {
    scanBtn.disabled = false;
    scanBtn.textContent = 'Scan Network';
    scanWrap.style.display = 'none';
  }

  // Device cards and target selector
  const devList = document.getElementById('deviceList');
  const sel = document.getElementById('targetSelect');
  const prevVal = selectedTarget;

  sel.innerHTML = '<option value="ALL">Anyone on this page (ALL)</option>';
  devList.innerHTML = '';

  if (!s.devices || s.devices.length === 0) {
    const empty = document.createElement('div');
    empty.className = 'meta';
    empty.textContent = 'No devices cached yet. Click "Scan Network".';
    devList.appendChild(empty);
  } else {
    s.devices.forEach((d, idx) => {
      const displayName = d.host || `Device ${idx + 1}`;
      const shownIp = maskIp(d.ip);

      const opt = document.createElement('option');
      opt.value = d.ip;
      opt.textContent = hideIps
        ? `${displayName} (${shownIp})${d.webOpen ? ' [Page Open]' : ''}${d.ip === s.myIp ? ' [You]' : ''}`
        : `${d.ip}${d.host ? ' (' + d.host + ')' : ''}${d.webOpen ? ' [Page Open]' : ''}${d.ip === s.myIp ? ' [You]' : ''}`;
      sel.appendChild(opt);

      const item = document.createElement('div');
      item.className = 'device-item' + (selectedTarget === d.ip ? ' selected' : '');
      item.onclick = () => {
        selectedTarget = d.ip;
        sel.value = d.ip;
        renderState(stateData);
      };

      const left = document.createElement('div');
      const title = document.createElement('div');
      const primary = document.createElement('strong');
      if (hideIps) {
        primary.textContent = displayName;
        title.appendChild(primary);
        const ipSpan = document.createElement('span');
        ipSpan.className = 'meta mono';
        ipSpan.textContent = ` (${shownIp})`;
        title.appendChild(ipSpan);
      } else {
        primary.className = 'mono';
        primary.textContent = d.ip;
        title.appendChild(primary);
        if (d.host) {
          const hostSpan = document.createElement('span');
          hostSpan.className = 'meta';
          hostSpan.textContent = ` (${d.host})`;
          title.appendChild(hostSpan);
        }
      }

      const sub = document.createElement('div');
      sub.className = 'meta mono';
      sub.textContent = `MAC: ${maskMac(d.mac)}`;
      left.appendChild(title);
      left.appendChild(sub);

      const right = document.createElement('div');
      right.style.display = 'flex';
      right.style.alignItems = 'center';
      right.style.gap = '6px';
      right.style.flexShrink = '0';

      if (d.ip === s.myIp) {
        const selfBadge = document.createElement('span');
        selfBadge.className = 'badge self';
        selfBadge.textContent = 'You';
        right.appendChild(selfBadge);
      }
      if (d.webOpen) {
        const openBadge = document.createElement('span');
        openBadge.className = 'badge online';
        openBadge.textContent = 'Page Open';
        right.appendChild(openBadge);
      }

      const renameBtn = document.createElement('button');
      renameBtn.className = 'secondary btn-sm';
      renameBtn.textContent = 'Rename';
      renameBtn.onclick = (e) => {
        e.stopPropagation();
        openNameModal(d.ip, d.host, d.ip === s.myIp);
      };
      right.appendChild(renameBtn);

      item.appendChild(left);
      item.appendChild(right);
      devList.appendChild(item);
    });
  }

  sel.value = prevVal;
  if (sel.value !== prevVal) selectedTarget = 'ALL';
  sel.onchange = () => {
    selectedTarget = sel.value;
    renderState(stateData);
  };

  // Dropbox file list constructed via DOM nodes to avoid inline handler escaping issues
  const fList = document.getElementById('fileList');
  fList.innerHTML = '';
  if (!s.files || s.files.length === 0) {
    const empty = document.createElement('div');
    empty.className = 'meta';
    empty.textContent = 'No files stored in dropbox.';
    fList.appendChild(empty);
  } else {
    s.files.forEach(f => {
      const row = document.createElement('div');
      row.className = 'file-item';

      const info = document.createElement('div');
      info.style.minWidth = '0';
      info.style.flex = '1';

      const nameWrap = document.createElement('div');
      nameWrap.style.overflow = 'hidden';
      nameWrap.style.textOverflow = 'ellipsis';
      nameWrap.style.whiteSpace = 'nowrap';
      const nameStrong = document.createElement('strong');
      nameStrong.textContent = f.name;
      nameWrap.appendChild(nameStrong);

      const meta = document.createElement('div');
      meta.className = 'meta';
      meta.textContent = `${fmtBytes(f.size)} \u2022 From ${formatPeer(f.sender)} \u2192 ${formatPeer(f.target)}`;

      info.appendChild(nameWrap);
      info.appendChild(meta);

      const actions = document.createElement('div');
      actions.style.display = 'flex';
      actions.style.gap = '6px';
      actions.style.alignItems = 'center';

      if (f.target === s.myIp) {
        const badge = document.createElement('span');
        badge.className = 'badge target';
        badge.textContent = 'For You';
        actions.appendChild(badge);
      }

      const dl = document.createElement('a');
      dl.className = 'btn';
      dl.href = `/api/files/download?name=${encodeURIComponent(f.name)}`;
      dl.setAttribute('download', f.name);
      dl.textContent = 'Download';
      actions.appendChild(dl);

      const delBtn = document.createElement('button');
      delBtn.className = 'danger';
      delBtn.textContent = 'Del';
      delBtn.addEventListener('click', () => deleteDropboxFile(f.name));
      actions.appendChild(delBtn);

      row.appendChild(info);
      row.appendChild(actions);
      fList.appendChild(row);
    });
  }

  // Incoming live relay prompt
  const banner = document.getElementById('incomingBanner');
  const r = s.relay;
  if (
    r && r.active && !r.accepted && !r.cancelled &&
    r.sender !== s.myIp &&
    (r.target === 'ALL' || r.target === s.myIp)
  ) {
    activeDownloadRelayId = r.id;
    document.getElementById('incomingTitle').textContent = `Incoming File: ${r.name}`;
    document.getElementById('incomingMeta').textContent =
      `Size: ${fmtBytes(r.size)} | From: ${formatPeer(r.sender)} | Target: ${formatPeer(r.target)}`;
    banner.style.display = 'flex';
  } else {
    banner.style.display = 'none';
  }

  updateSelectedFileUi();
}

function formatPeer(ip) {
  if (!ip || ip === 'ALL') return ip || 'ALL';
  const dev = stateData && stateData.devices ? stateData.devices.find(d => d.ip === ip) : null;
  if (hideIps) {
    return (dev && dev.host) ? dev.host : MASKED_IP;
  }
  return (dev && dev.host) ? `${dev.host} (${ip})` : ip;
}

function openMyNameModal() {
  if (!stateData || !stateData.myIp) return;
  const selfDev = (stateData.devices || []).find(d => d.ip === stateData.myIp);
  openNameModal(stateData.myIp, selfDev ? selfDev.host : '', true);
}

function openNameModal(ip, currentHost, isSelf) {
  renameTargetIp = ip;
  document.getElementById('nameModalTitle').textContent = isSelf ? 'Set Your Device Name' : 'Rename Device';
  document.getElementById('nameModalSub').textContent = `Target IP: ${maskIp(ip)}`;
  const input = document.getElementById('deviceNameInput');
  input.value = currentHost || '';
  document.getElementById('nameModal').style.display = 'flex';
  setTimeout(() => { input.focus(); input.select(); }, 20);
}

function closeNameModal() {
  document.getElementById('nameModal').style.display = 'none';
  renameTargetIp = '';
}

async function saveDeviceName() {
  if (!renameTargetIp) return;
  const btn = document.getElementById('saveNameBtn');
  const name = document.getElementById('deviceNameInput').value.trim();
  btn.disabled = true;
  try {
    const body = new URLSearchParams({ ip: renameTargetIp, name });
    const res = await fetch('/api/device/name', {
      method: 'POST',
      headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
      body
    });
    if (!res.ok) {
      alert(await res.text() || 'Failed to save device name');
      return;
    }
    closeNameModal();
    await refreshState();
  } catch (e) {
    alert('Failed to reach ESP32 to save device name.');
  } finally {
    btn.disabled = false;
  }
}

async function startScan() {
  await fetch('/api/scan', { method: 'POST' });
  refreshState();
}

async function uploadToDropbox() {
  const input = document.getElementById('fileInput');
  if (!input.files.length) {
    alert('Please select a file first.');
    return;
  }
  const file = input.files[0];
  if (stateData && file.size > Math.max(0, stateData.fsTotal - stateData.fsUsed - 16384)) {
    alert('File is larger than ESP32 dropbox free flash space. Use "Live Direct Send" instead!');
    return;
  }

  const form = new FormData();
  form.append('file', file, file.name);

  const xhr = new XMLHttpRequest();
  xhr.open('POST', `/api/files/upload?target=${encodeURIComponent(selectedTarget)}`, true);
  xhr.upload.onprogress = (e) => {
    if (e.lengthComputable) {
      const pct = Math.round((e.loaded / e.total) * 100);
      setXferProgress(pct, `Uploading to Dropbox: ${pct}%`);
    }
  };
  xhr.onload = () => {
    if (xhr.status === 200) {
      setXferProgress(100, `Saved "${file.name}" to ESP32 Dropbox!`);
      refreshState();
    } else {
      setXferProgress(null, `Upload failed: ${xhr.responseText || xhr.status}`);
    }
  };
  xhr.onerror = () => setXferProgress(null, 'Upload connection error.');
  setXferProgress(0, 'Starting Dropbox upload...');
  xhr.send(form);
}

async function deleteDropboxFile(name) {
  await fetch(`/api/files/delete?name=${encodeURIComponent(name)}`, { method: 'POST' });
  refreshState();
}

async function cancelOutgoingRelay() {
  if (!activeUploadRelayId) return;
  await fetch(`/api/relay/cancel?id=${activeUploadRelayId}`, { method: 'POST' });
}

async function sendLiveRelay() {
  if (relaySending) return;
  const input = document.getElementById('fileInput');
  if (!input.files.length) {
    alert('Please select a file first.');
    return;
  }
  const file = input.files[0];
  relaySending = true;
  activeUploadRelayId = 0;
  document.getElementById('liveSendBtn').disabled = true;
  document.getElementById('cancelSendBtn').style.display = 'inline-flex';

  try {
    setXferProgress(0, `Offering "${file.name}" to ${formatPeer(selectedTarget)}... Waiting for receiver to click Accept.`);
    const startRes = await fetch(
      `/api/relay/start?name=${encodeURIComponent(file.name)}&size=${file.size}&target=${encodeURIComponent(selectedTarget)}`,
      { method: 'POST' }
    );
    if (!startRes.ok) {
      throw new Error(await startRes.text() || 'Failed to start relay');
    }
    const startJson = await startRes.json();
    const relayId = startJson.id;
    activeUploadRelayId = relayId;

    // Poll until the receiver accepts or cancels the offer
    while (true) {
      const stRes = await fetch(`/api/relay/status?id=${relayId}`, { cache: 'no-store' });
      if (!stRes.ok) throw new Error('Relay session lost');
      const st = await stRes.json();
      if (!st.active || st.cancelled) throw new Error('Transfer declined or cancelled.');
      if (st.accepted) break;
      await new Promise(r => setTimeout(r, 450));
    }

    const CHUNK_SIZE = 16384;
    const totalChunks = Math.max(1, Math.ceil(file.size / CHUNK_SIZE));
    for (let seq = 1; seq <= totalChunks; seq++) {
      const start = (seq - 1) * CHUNK_SIZE;
      const end = Math.min(file.size, start + CHUNK_SIZE);
      const slice = file.slice(start, end);

      while (true) {
        const fd = new FormData();
        fd.append('chunk', slice, 'chunk.bin');
        const pushRes = await fetch(`/api/relay/push?id=${relayId}&seq=${seq}`, {
          method: 'POST',
          body: fd
        });
        if (pushRes.status === 200) break;
        if (pushRes.status === 429) {
          await new Promise(r => setTimeout(r, 35));
          continue;
        }
        throw new Error(`Relay interrupted (HTTP ${pushRes.status})`);
      }

      const pct = Math.round((end / Math.max(1, file.size)) * 100);
      setXferProgress(pct, `Streaming live: ${pct}% (${fmtBytes(end)} / ${fmtBytes(file.size)})`);
    }

    setXferProgress(100, `Live transfer of "${file.name}" completed!`);
  } catch (err) {
    setXferProgress(null, `Live Send stopped: ${err.message}`);
  } finally {
    relaySending = false;
    activeUploadRelayId = 0;
    document.getElementById('liveSendBtn').disabled = false;
    document.getElementById('cancelSendBtn').style.display = 'none';
    refreshState();
  }
}

async function acceptRelay() {
  if (relayReceiving || !activeDownloadRelayId) return;
  const r = stateData && stateData.relay;
  if (!r || !r.active) return;

  const relayId = r.id;
  const fileName = r.name;
  const totalSize = r.size;

  relayReceiving = true;
  document.getElementById('incomingBanner').style.display = 'none';

  try {
    const accRes = await fetch(`/api/relay/accept?id=${relayId}`, { method: 'POST' });
    if (!accRes.ok) throw new Error(await accRes.text() || 'Could not accept transfer');

    const CHUNK_SIZE = 16384;
    const totalChunks = Math.max(1, Math.ceil(totalSize / CHUNK_SIZE));
    const parts = [];
    let received = 0;

    setXferProgress(0, `Receiving "${fileName}"...`);
    for (let seq = 1; seq <= totalChunks; seq++) {
      while (true) {
        const pullRes = await fetch(`/api/relay/pull?id=${relayId}&seq=${seq}`, { cache: 'no-store' });
        if (pullRes.status === 200) {
          const buf = await pullRes.arrayBuffer();
          parts.push(buf);
          received += buf.byteLength;
          break;
        }
        if (pullRes.status === 204) {
          await new Promise(r => setTimeout(r, 35));
          continue;
        }
        throw new Error(`Transfer interrupted (HTTP ${pullRes.status})`);
      }

      const pct = Math.round((received / Math.max(1, totalSize)) * 100);
      setXferProgress(pct, `Receiving live: ${pct}% (${fmtBytes(received)} / ${fmtBytes(totalSize)})`);
    }

    const blob = new Blob(parts, { type: 'application/octet-stream' });
    const url = URL.createObjectURL(blob);
    const a = document.createElement('a');
    a.href = url;
    a.download = fileName;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 10000);
    setXferProgress(100, `Saved "${fileName}" (${fmtBytes(received)})!`);
  } catch (err) {
    setXferProgress(null, `Receive failed: ${err.message}`);
  } finally {
    relayReceiving = false;
    refreshState();
  }
}

async function cancelRelay() {
  if (!activeDownloadRelayId) return;
  await fetch(`/api/relay/cancel?id=${activeDownloadRelayId}`, { method: 'POST' });
  document.getElementById('incomingBanner').style.display = 'none';
  refreshState();
}

const fileInputEl = document.getElementById('fileInput');
const dropZoneEl = document.getElementById('dropZone');
fileInputEl.addEventListener('change', updateSelectedFileUi);
['dragenter', 'dragover'].forEach(evt => {
  dropZoneEl.addEventListener(evt, e => {
    e.preventDefault();
    dropZoneEl.classList.add('dragover');
  });
});
['dragleave', 'drop'].forEach(evt => {
  dropZoneEl.addEventListener(evt, () => dropZoneEl.classList.remove('dragover'));
});

updateEyeButton();
refreshState();
setInterval(refreshState, 1500);
</script>
</body>
</html>
)rawliteral";
