# ESP32 LAN Share

A lightweight local network device scanner and browser-based file sharing server running directly on an ESP32. Plug the board into USB power on your WiFi network, open the web interface from any phone or computer on the same LAN, and share files without external apps, cloud storage, or internet access.

## Features

- **Non-blocking Subnet ARP Scanner**: Discovers active devices on your WiFi subnet using lwIP ARP probes (`etharp_request`) and reads back MAC/IP mappings without stalling the web server.
- **Live Direct Send (Any File Size)**: Streams files in 16 KB chunks through ESP32 RAM (`RelaySession`) from sender browser to receiver browser once accepted, bypassing flash size limits.
- **ESP32 Flash Dropbox**: Stores smaller files in LittleFS (`no_ota.csv` gives ~1.87 MB of LittleFS space on 4 MB boards) so receivers can download them asynchronously.
- **Persistent Device Nicknames**: Rename any discovered device or your own device in the web UI; names are saved in ESP32 NVS (`Preferences`) keyed by MAC address.
- **IP Privacy Eye Toggle**: IP and MAC addresses are masked by default in the web UI (`•••.•••.•••.•••`) to keep screenshots or demos private, with an eye button in the header to reveal or hide them at any time.
- **mDNS Discovery**: Reach the interface at `http://esp32share.local` (or via the board's LAN IP printed on Serial when `ENABLE_SERIAL_PRINTS` is set to `1`).

## Web Interface Demo

![ESP32 LAN Share Web UI Demo](assets/esp32share-demo.png)

## Supported Boards

This repository includes PlatformIO environments for both common 4 MB boards:

| Environment | Board | Chip | Serial Interface | Photo |
| :--- | :--- | :--- | :--- | :---: |
| `esp32doit-devkit-v1` | DOIT ESP32 DEVKIT V1 (ESP32 WROOM) | ESP32 | UART0 via onboard USB-UART bridge | <img src="assets/esp32-wroom.webp" alt="DOIT ESP32 DEVKIT V1" width="120"> |
| `lolin_s3_mini` | WEMOS LOLIN S3 Mini / ESP32-S3 SuperMini | ESP32-S3 | Native USB CDC (`ARDUINO_USB_CDC_ON_BOOT=1`) | <img src="assets/esp32-s3-supermini.jpg" alt="ESP32-S3 SuperMini" width="120"> |

## Project Structure

```text
esp32-lan-share/
├── assets/
│   ├── esp32share-demo.png     # Web UI demo screenshot
│   ├── esp32-s3-supermini.jpg  # ESP32-S3 SuperMini / LOLIN S3 Mini board photo
│   └── esp32-wroom.webp        # DOIT ESP32 DEVKIT V1 (WROOM) board photo
├── include/
│   └── secrets.h.example       # Template for WiFi credentials and mDNS hostname
├── src/
│   ├── main.cpp                # WiFi setup, ARP scanner, LittleFS dropbox, RAM relay, HTTP server
│   └── web_ui.h                # Single-page web UI stored in PROGMEM
├── .vscode/
│   └── extensions.json         # Recommended pioarduino VS Code extensions
├── .gitignore
├── platformio.ini              # Dual-board config using pioarduino platform-espressif32
└── README.md
```

## Prerequisites (PlatformIO + pioarduino)

This project uses the [pioarduino](https://github.com/pioarduino/platform-espressif32) Arduino-ESP32 platform (`platform-espressif32`) inside PlatformIO so both classic ESP32 WROOM and ESP32-S3 boards build cleanly on modern Arduino-ESP32 cores.

### Option A: VS Code + pioarduino IDE Extension (Recommended)

1. Install [Visual Studio Code](https://code.visualstudio.com/).
2. Install the **pioarduino IDE** extension (`pioarduino.pioarduino-ide`) and optionally **ESP Exception Decoder** (`Jason2866.esp-decoder`).
   - Do not install the legacy `platformio.platformio-ide` extension alongside `pioarduino.pioarduino-ide`, as they conflict.
3. Open the `esp32-lan-share` folder in VS Code. PlatformIO/pioarduino will automatically fetch the `platform-espressif32` toolchain on first build.

### Option B: PlatformIO Core CLI

If you prefer the command line, ensure PlatformIO Core (`>= 6.2.0`) is installed (`pio --version`), then run commands directly from the project root.

## Setup & Configuration

1. **Configure WiFi Credentials**

   Copy `include/secrets.h.example` to `include/secrets.h`:

   ```bash
   # PowerShell
   Copy-Item include/secrets.h.example include/secrets.h

   # bash / zsh
   cp include/secrets.h.example include/secrets.h
   ```

   Edit `include/secrets.h` with your **2.4 GHz** WiFi network credentials (ESP32 WROOM and ESP32-S3 only support 2.4 GHz WiFi):

   ```cpp
   #pragma once

   #define SECRET_WIFI_SSID     "Your_2.4GHz_SSID"
   #define SECRET_WIFI_PASSWORD "Your_WiFi_Password"
   #define SECRET_MDNS_HOST     "esp32share"
   ```

2. **Serial Debug Prints Toggle (`ENABLE_SERIAL_PRINTS`)**

   Serial debug output in `src/main.cpp` is controlled by `ENABLE_SERIAL_PRINTS` (`0` = disabled, `1` = enabled) and defaults to `0` for quiet, fast headless boot. To enable Serial Monitor logs (IP address, LittleFS stats, WiFi status), set `#define ENABLE_SERIAL_PRINTS 1` in `src/main.cpp` (or add `-DENABLE_SERIAL_PRINTS=1` to `build_flags` in `platformio.ini`) before flashing.

## Building, Flashing & Monitoring

### Using VS Code (pioarduino IDE)

1. Click the **Project Environment** switcher in the bottom VS Code status bar and select either:
   - `env:esp32doit-devkit-v1` for **ESP32 WROOM**
   - `env:lolin_s3_mini` for **ESP32-S3 SuperMini / WEMOS LOLIN S3 Mini**
2. Use the PlatformIO toolbar actions: **Build**, **Upload**, and **Serial Monitor** (`115200` baud).

### Using PlatformIO CLI

#### For ESP32 WROOM (`esp32doit-devkit-v1`)

```bash
pio run -e esp32doit-devkit-v1
pio run -e esp32doit-devkit-v1 -t upload
pio device monitor -e esp32doit-devkit-v1
```

#### For ESP32-S3 SuperMini / WEMOS LOLIN S3 Mini (`lolin_s3_mini`)

```bash
pio run -e lolin_s3_mini
pio run -e lolin_s3_mini -t upload
pio device monitor -e lolin_s3_mini
```

> **ESP32-S3 SuperMini / LOLIN S3 Mini Bootloader Tip:**
> If the board does not enter upload mode automatically over native USB CDC, hold the **BOOT** (`GPIO0`) button, press and release **RST**, then release **BOOT** and run the upload command. After flashing, press **RST** once if the USB COM port does not re-enumerate automatically.

## Using the Web Interface

1. Open the Serial Monitor at `115200` baud after flashing. Once connected to WiFi, the ESP32 prints its assigned IP address and mDNS URL (`http://esp32share.local`).
2. Open `http://esp32share.local` (or `http://<assigned-ip>`) in a browser on any phone, tablet, or computer on the same WiFi network.
3. **Privacy Eye Toggle**: By default, IP and MAC addresses are masked (`•••.•••.•••.•••`). Click the eye icon next to **Your IP** in the top bar to reveal or mask addresses across the entire interface.
4. **Discover & Name Devices**: Click **Scan Network** to probe your local `/24` subnet. Devices that currently have the web page open show a green **Page Open** badge. Click **Rename** on any entry (or **Set Name** in the header) to save a persistent label.
5. **Send Files**:
   - **Live Direct Send (Any Size)**: Both sender and receiver keep the page open. Select a target device (or `ALL`), choose or drop a file, and click **Live Direct Send**. The receiver clicks **Accept & Save** on the incoming banner, and chunks stream through ESP32 RAM directly to a browser download.
   - **Save to Dropbox**: Stores smaller files in ESP32 LittleFS flash so any device on the LAN can download or delete them later, even if the sender closes their browser.

## Partition Layout & Security Notes

- **Partition Table (`no_ota.csv`)**: Uses a single 2 MB application slot and ~1.87 MB LittleFS partition on 4 MB flash boards (`esp32doit-devkit-v1` and `lolin_s3_mini`). Drop-box files stored under `/drop` are automatically cleared on reboot so leftover temporary files do not fill flash.
- **Trusted LAN Only**: Traffic uses plain HTTP on port 80 with no user authentication. Run this only on trusted private WiFi networks, and keep `include/secrets.h` out of version control.
- **Peer Checks on Live Relay**: When targeting a specific device IP in Live Direct Send, only the originating sender can push chunks and only the addressed target can accept or pull them.

## HTTP API Reference

| Method | Endpoint | Purpose |
| :--- | :--- | :--- |
| `GET` | `/` | Serves the embedded web UI |
| `GET` | `/api/state` | Returns WiFi info, scan progress, devices, dropbox files, and relay state |
| `POST` | `/api/scan` | Starts a non-blocking subnet ARP scan |
| `POST` | `/api/device/name` | Saves a persistent nickname (`ip`, `name`) to NVS |
| `POST` | `/api/files/upload` | Uploads a file into LittleFS dropbox (`target`) |
| `GET` | `/api/files/download` | Downloads a dropbox file (`name`) |
| `POST` | `/api/files/delete` | Deletes a dropbox file (`name`) |
| `POST` | `/api/relay/start` | Starts a live RAM relay offer (`name`, `size`, `target`) |
| `GET` | `/api/relay/status` | Polls relay session acceptance and byte progress (`id`) |
| `POST` | `/api/relay/accept` | Accepts an incoming relay transfer (`id`) |
| `POST` | `/api/relay/cancel` | Cancels an active relay transfer (`id`) |
| `POST` | `/api/relay/push` | Pushes one 16 KB chunk into RAM (`id`, `seq`) |
| `GET` | `/api/relay/pull` | Pulls one 16 KB chunk from RAM (`id`, `seq`) |
