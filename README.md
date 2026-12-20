<p align="center">
  <img src="Logo/klein.png" alt="BambuTagger" width="220">
</p>

<h1 align="center">BambuTagger-Touch</h1>

<p align="center">
  <strong>Read, clone and write Bambu Lab filament spool RFID tags</strong><br>
  Guition JC8048W550 5″ 800×480 touch UI · RC522 RFID · embedded React/Vite web UI
</p>

<p align="center">
  <a href="https://www.bambutagger.de"><img alt="BambuTagger" src="https://img.shields.io/badge/BambuTagger-Project-00C64D?style=flat-square"></a>
  <img alt="Platform" src="https://img.shields.io/badge/Platform-ESP32--S3-2D2D2D?style=flat-square">
  <img alt="Framework" src="https://img.shields.io/badge/Framework-Arduino-2D2D2D?style=flat-square">
  <img alt="Web UI" src="https://img.shields.io/badge/Web_UI-React_%2B_Vite-61DAFB?style=flat-square">
  <a href="LICENSE"><img alt="License" src="https://img.shields.io/badge/License-AGPL--3.0-blue?style=flat-square"></a>
  <a href="https://ko-fi.com/bambutagger"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-Support-FF5E5B?style=flat-square&logo=ko-fi&logoColor=white"></a>
</p>

<p align="center">
  <a href="docs/screenshots/overview.png"><img src="docs/screenshots/overview.png" alt="BambuTagger-Touch web UI overview with live status rail, storage tiles, last read tag details and quick links" width="760"></a><br>
  <sub><b>Web UI · Übersicht</b> — live status rail, storage tiles, last read tag details and quick links (Demo-Modus).</sub>
</p>

> [!NOTE]
> Independent community project — not affiliated with or endorsed by Bambu Lab. Bambu Lab trademarks and spool tag data formats are the property of their respective owners.

---

## Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <a href="docs/screenshots/local-library.png"><img src="docs/screenshots/local-library.png" alt="Lokale Bibliothek web UI with upload area, FAT folders and stored tag files" width="380"></a><br>
      <sub><b>Lokale Bibliothek</b> — .bin-Dumps hochladen, im FAT-Speicher browsen und direkt auf Tags schreiben</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/screenshots/github-library.png"><img src="docs/screenshots/github-library.png" alt="GitHub-Bibliothek web UI browsing repository folders and tag files with download buttons" width="380"></a><br>
      <sub><b>GitHub-Bibliothek</b> — Bambu-Lab-RFID-Library durchsuchen und Dumps in den FAT-Speicher laden</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/screenshots/bambuman-library.png"><img src="docs/screenshots/bambuman-library.png" alt="BambuMan web UI with catalog search, filter and fetch-by-UID form" width="380"></a><br>
      <sub><b>BambuMan</b> — Community-Katalog synchronisieren, nach Material/Farbe suchen und Dumps per UID laden</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/screenshots/system.png"><img src="docs/screenshots/system.png" alt="System page with device info, memory usage, connection state and last read tag details" width="380"></a><br>
      <sub><b>System &amp; letzter Tag</b> — Geräteinfo, Speicherbelegung, Zustand und zuletzt gelesener RFID-Tag</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/screenshots/ota.png"><img src="docs/screenshots/ota.png" alt="Firmware page with device info, GitHub release check and one-click OTA install" width="380"></a><br>
      <sub><b>Firmware &amp; Update</b> — GitHub-Release prüfen und Firmware direkt auf dem Touch installieren</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/screenshots/config.png"><img src="docs/screenshots/config.png" alt="Konfiguration page with WiFi status, network scan, GitHub token and hotspot fallback" width="380"></a><br>
      <sub><b>Konfiguration</b> — WLAN scannen/verbinden, GitHub-Token und Hotspot-Fallback</sub>
    </td>
  </tr>
</table>

Screenshots are taken from the built-in demo mode (`?demo=1`) of the embedded web UI.

---

## Features

| Category | Details |
|----------|---------|
| **RFID** | Read, clone, and write Bambu Lab MIFARE Classic 1K spool tags; read TigerTag, OpenSpool, OpenTag3D, SpoolEase NTAG formats; **create** TigerTag, OpenSpool, and OpenTag3D tags with interactive material/colour/temperature picker |
| **Magic card support** | Gen1A (0x40/0x43 backdoor), Gen2 (CUID/FUID implicit), Gen3 (APDU), Gen4 (GTU/GDM CF-command) |
| **Key derivation** | HKDF-SHA256 with Bambu Lab salt — no hardcoded keys |
| **Touch UI** | SpoolBuddy-style dark 800×480 interface: 40 px header with wordmark, 28 px title bar, live status strip, 48 px bottom navigation (Menu / Read / Clone / Write / Tool / System), dark cards, green accents and FreeSans fonts |
| **Web UI** | Modern German React/Vite UI (Übersicht, Lokale Bibliothek, GitHub-Bibliothek, BambuMan, System, Firmware, Konfiguration) embedded as gzip assets; live status rail, demo mode (`?demo=1`), responsive |
| **GitHub browser** | Browse & download dump files on-device via touch |
| **OTA updates** | Check & flash latest release from GitHub with live progress bar |
| **BambuMan catalog** | On-device browser + web search; sync downloads full ZIP and extracts data.bin files to FAT |
| **File management** | Upload `.bin` dumps, browse FAT directory tree, delete files or all dumps at once |
| **WiFi** | Auto-STA on boot; AP fallback `BambuTagger-Touch` / `987654321`; signal-strength icon in header |
| **Serial debug** | Timestamped output; disable with `#define DEBUG_SERIAL 0` |

---

## Hardware

<p align="center">
  <img src="Pics/BambuTagger-Touch.jpg" alt="BambuTagger-Touch device with 5-inch touch display" width="420"><br>
  <sub>BambuTagger-Touch on the Guition JC8048W550 (800×480 touch display + RC522 reader)</sub>
</p>

### Bill of Materials

| Component | Notes | Buy |
|-----------|-------|-----|
| **Guition JC8048W550** | ESP32-S3-N16R8, 5" 800×480 ST7262 RGB + GT911 touch | https://de.aliexpress.com/item/1005006715794302.html |
| **RC522** RFID module | SPI interface | https://de.aliexpress.com/item/1005006907801802.html |
| 2x JST 1.25-4p cables | 4pin, 20cm |   |


### Pin Assignments

**Display (parallel RGB565 via ST7262)**

| Signal | GPIO | Signal | GPIO | Signal | GPIO | Signal | GPIO |
|--------|------|--------|------|--------|------|--------|------|
| R0 | 8 | G0 | 5 | B0 | 45 | HSYNC | 39 |
| R1 | 3 | G1 | 6 | B1 | 48 | VSYNC | 41 |
| R2 | 46 | G2 | 7 | B2 | 47 | DE | 40 |
| R3 | 9 | G3 | 15 | B3 | 21 | PCLK | 42 |
| R4 | 1 | G4 | 16 | B4 | 14 | Backlight | 2 |
| | | G5 | 4 | | | | |

**Touch (GT911 via I2C)**

| Signal | GPIO |
|--------|------|
| SDA | 19 |
| SCL | 20 |
| RST | 38 |
| INT | 18 (unused in code; shared with RC522 CS) |

**RC522 (SPI on HSPI bus)**

| Signal | GPIO |
|--------|------|
| CS / SDA | 18 |
| RST | 17 |
| SCK | 12 |
| MOSI | 11 |
| MISO | 13 |
| 3.3V | 3.3V |
| GND | GND |

---

## Software

### Required Libraries (Arduino Library Manager)

| Library | Version |
|---------|---------|
| `LovyanGFX` | ≥ 1.x |
| `makerspaceleiden/rfid` (MFRC522) | latest |
| `ArduinoJson` | ≥ 7.x |
| `miniz` | Built into ESP32 Arduino core |
| `mbedTLS` | Built into ESP32 Arduino core |

### Board Settings

| Setting | Value |
|---------|-------|
| Board | **ESP32S3 Dev Module** |
| Partition Scheme | **Custom** (`partitions.csv`) |
| Flash Size | **16 MB** (OPI) |
| PSRAM | **OPI PSRAM** |
| Upload Speed | 921600 |
| Monitor Speed | **115200** |

> [!NOTE]
> The sketch calls `FFat.begin(true)` — formats the FAT partition on first boot.

#### Custom partition table

| Partition | Offset | Size | Notes |
|-----------|--------|------|-------|
| nvs | `0x9000` | 20 KB | WiFi creds, GitHub token |
| otadata | `0xE000` | 8 KB | OTA slot bookkeeping |
| **app0** | `0x10000` | **2 MB** | OTA slot 0 (firmware + embedded gzip web UI) |
| **app1** | `0x210000` | **2 MB** | OTA slot 1 |
| **ffat** | `0x410000` | **~12 MB** (`0xBF0000`) | Dump file storage |

---

## Touch UI

The 800×480 touchscreen uses the same dark SpoolBuddy-style layout as BambuTagger-Console: a 40 px header with the BambuTagger wordmark, centered "BambuTagger Touch" title and WiFi status icon; a 28 px title bar with the green screen title; a live status strip; and a 48 px bottom navigation for **Menu**, **Read**, **Clone**, **Write**, **Tool** and **System**. Content is drawn on `#1A1A1A` with `#2D2D2D` cards, `#3D3D3D` borders, `#00C64D` green accents and FreeSans fonts.

### Navigation

All interaction is via tap:

- **Tap a card or button** to select an action
- **Tap a list row** in any browser (GitHub, BambuMan, FAT) to navigate into a folder or select a file
- **Tap the header** (top 40 px) on any screen to return instantly to the main menu
- **Tap the bottom navigation** to switch directly between **Menu**, **Read**, **Clone**, **Write** (Write Tag menu), **Tool** (Tag Tool) and **System** at any time
- **Tap `< BACK`** in GitHub, BambuMan, or FAT sub-directories to go up one level
- **Swipe vertically** or **tap the scrollbar** to scroll lists; tap above/below the thumb to jump

### Main Menu

2×4 grid of dark cards with captions: **Read Tag**, **Clone Tag**, **Write Tag** (highlighted as primary action), **GitHub Lib**, **BambuMan Lib**, **Tag Tool**, **System** and **OTA Update**.

### Shared screens

- Tag details use an info card (type, sub type, variant/brand, material ID, UID, diameter, weight, length, nozzle/bed/dry temperatures, dry time) plus a colour card with swatch and hex code
- System shows separate Network and Device cards (WiFi status, SSID, IP, mode, free heap, FAT usage, tag dump count, firmware version), a Delete All Tags button and a confirmation dialog
- The BambuMan Library shows two side-by-side buttons at the top level: **Sync Catalog** (quick, central-directory only) and **Full Download** (extracts all data.bin files to FAT)
- Long operations (OTA, downloads, BambuMan sync, writes, deletes) use card-based progress screens with green progress bars
- List scrollbars are compact 10 px tracks with green thumbs; swipe or tap the scrollbar to navigate long lists

### Display Screenshots

<table>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/menu.png"><img src="docs/images/display/menu.png" alt="BambuTagger-Touch display main menu with six-tab bottom navigation: Menu, Read, Clone, Write, Tool, System" width="380"></a><br>
      <sub><b>Menu</b> — 2×4 card grid with Write Tag highlighted and six-tab bottom navigation</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/tag-info.png"><img src="docs/images/display/tag-info.png" alt="BambuTagger-Touch display Tag Info screen with filament info card, colour swatch and hex code" width="380"></a><br>
      <sub><b>Tag Info</b> — filament details, colour swatch, hex code and source for the last read tag</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/github-library.png"><img src="docs/images/display/github-library.png" alt="BambuTagger-Touch display GitHub Library browser with repository caption, list rows and green scrollbar" width="380"></a><br>
      <sub><b>GitHub Library</b> — on-device GitHub repository browser with list rows and scrollbar</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/bambuman-library.png"><img src="docs/images/display/bambuman-library.png" alt="BambuTagger-Touch display BambuMan catalog with Sync Catalog and Full Download buttons and material list" width="380"></a><br>
      <sub><b>BambuMan Library</b> — catalog sync buttons and Material → Type → Color → UID hierarchy</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/write-menu.png"><img src="docs/images/display/write-menu.png" alt="BambuTagger-Touch display Write Tag menu with Write Bambu Tag, Create TigerTag, Create OpenSpool and Create OpenTag3D buttons" width="380"></a><br>
      <sub><b>Write Tag</b> — dump writer and NTAG tag creators (TigerTag, OpenSpool, OpenTag3D)</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/color-picker.png"><img src="docs/images/display/color-picker.png" alt="BambuTagger-Touch display colour picker with 12 preset colour swatches and green selection ring" width="380"></a><br>
      <sub><b>Select Color</b> — 12 preset colour swatches for NTAG tag creation</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <a href="docs/images/display/write-progress.png"><img src="docs/images/display/write-progress.png" alt="BambuTagger-Touch display write progress card with sector counter, green progress bar and percentage" width="380"></a><br>
      <sub><b>Write Progress</b> — sector counter, green progress bar and percentage while writing a tag</sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/images/display/system.png"><img src="docs/images/display/system.png" alt="BambuTagger-Touch display System screen with Network and Device cards, Delete All Tags button and System status strip" width="380"></a><br>
      <sub><b>System</b> — network and device cards, FAT usage, tag dump count and Delete All Tags</sub>
    </td>
  </tr>
</table>

Display screenshots show the 800×480 on-device UI layout (demo data); the firmware draws the live screens with FreeSans fonts on the Guition JC8048W550.

### Menu sections

#### Read Tag
Place any tag near the RC522. The sketch automatically detects the card type: MIFARE Classic (Bambu Lab), MIFARE Ultralight (TigerTag / OpenSpool / OpenTag3D / SpoolEase). For Bambu tags it derives MIFARE keys via HKDF-SHA256 and reads all 16 sectors. For NTAG tags it parses NDEF records and displays filament type, colour, brand, and weight.

#### Clone Tag
Reads the source tag (Bambu MIFARE Classic or NTAG TigerTag/OpenSpool), then prompts for the destination card. For MIFARE Classic: writes every block with automatic magic-card detection (Gen1A → Gen4 → Gen3 → Gen2 → normal auth). For NTAG: copies pages directly to the target card.

#### Write Tag
Shows a selection menu with four options:
- **Write Bambu Tag** – browse the FAT file browser, select a `.bin` dump, and write to a MIFARE Classic card with automatic magic-card detection
- **Create TigerTag** – interactive picker: select material (113 supported), colour (12 presets), and nozzle temperature (8 ranges); writes the TigerTag binary format to an NTAG card
- **Create OpenSpool** – same interactive picker, writes the OpenSpool NDEF JSON format to an NTAG card
- **Create OpenTag3D** – same interactive picker, writes the [OpenTag3D](https://opentag3d.info) NDEF memory-map format to an NTAG card

#### GitHub Lib
Browse the [Bambu Lab RFID Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) directly on-device. Requires WiFi. Navigate with `< BACK` row; a breadcrumb path is shown below the title bar. Files are saved to FAT mirroring the repository structure.

#### BambuMan Lib
Browse the [bambuman.ee](https://bambuman.ee/tags) community tag database in a 4-level hierarchy (Material → Type → Color → UID). A breadcrumb (e.g. `PLA > PLA Basic > Black`) is shown below the title bar. Two sync options: **Sync Catalog** (quick, catalog only via Range request) or **Full Download** (extracts all `data.bin` files to FAT).

#### Tag Tool
Manage Gen4 (GTU/GDM) and Gen2 (CUID/FUID) magic card backdoors — seal, unlock, repair, or lock block 0. Displays current card mode details below the title bar.

#### System
Shows system status: WiFi mode, SSID, IP, free heap, FAT usage, and tag dump count. Includes a **Delete All Tags** button to remove all dumps and empty directories.

#### OTA Update
Checks GitHub releases for a newer firmware version and flashes it over-the-air.

---

## Web Interface

Open `http://BambuTagger-Touch.local` or the IP address shown on the display. The embedded web UI is a German React/Vite single-page app served as gzip assets from flash, with a live status rail on the right. Add `?demo=1` to the URL to open the browser demo without a device; in hotspot mode (AP fallback) the UI is reachable at `http://192.168.4.1`. The browser demo can also connect to a real Touch on the same network via **Gerät verbinden**.

| Page | Description |
|------|-------------|
| **Übersicht** | Live status rail, device status, storage tiles, last read RFID tag, quick links |
| **Lokale Bibliothek** | Navigate the FAT directory tree, upload/delete `.bin` files, delete all dumps, write tags |
| **GitHub-Bibliothek** | Browse the Bambu-Lab-RFID-Library, download dump files to FAT |
| **BambuMan** | Sync the bambuman.ee catalog, search by material/type/colour/UID, fetch dumps by UID, write or delete downloaded files |
| **System** | Device info, RAM/PSRAM/FAT usage, connection state, reboot, last tag details |
| **Firmware** | Check the latest GitHub release and install firmware over the air |
| **Konfiguration** | WiFi scan/connect, GitHub API token, hotspot fallback info |

The old **Local Library / GitHub Library / BambuMan Library / System / OTA Update / Config** tabs were replaced by these pages in the React/Vite UI; old bookmarks such as `/config`, `/update` or `/settings` redirect to the new routes.

---

## REST API

| Method | Path | Description |
|--------|------|-------------|
| `GET` | `/api/meta` | Device metadata (`name`, `version`, `build`, `chip`, `mac`, `uptimeSec`, heap/PSRAM, flash, `webBuild`) |
| `GET` | `/api/status` | Live status: `meta`, `network` (WiFi mode, SSID, IP, RSSI, hostname, AP info), `storage` (FAT usage, `dumpCount`, `selectedDump`), `appState`, `lastTag`, `githubTokenSet`, `wifiPassSet` |
| `GET` | `/api/config` | Saved WiFi config (`ssid`, `passSet`, `hostname`, `apSsid`, `apIp`) and `github.tokenSet` (never returns secrets) |
| `POST` | `/api/wifi` | `{"ssid":"…","pass":"…"}` — save and reconnect; omit `pass` to keep the stored password for the same SSID |
| `GET` | `/api/scan` | Nearby WiFi networks (`ssid`, `rssi`, `auth`, `channel`) |
| `GET` | `/api/list?path=…` | GitHub directory listing |
| `POST` | `/api/download` | `{"path":"…","name":"…"}` — download a GitHub dump to FAT |
| `GET` | `/api/files?dir=<path>` | FAT directory listing |
| `POST` | `/api/delete` | `{"name":"…"}` — delete a FAT file or empty directory |
| `POST` | `/api/deleteall` | Delete all dump files and empty directories |
| `POST` | `/api/writetag` | `{"path":"…"}` — load dump and start the tag write; poll `/api/status` `appState` until it leaves `DUMP_WRITE` |
| `POST` | `/api/upload` | `multipart/form-data` (field `file`) — upload a `.bin` |
| `GET` | `/api/token` | `{"tokenSet":true\|false}` — token state only (the token is never returned) |
| `POST` | `/api/token` | `{"token":"…"}` — save or clear the GitHub API token in NVS |
| `GET` | `/api/bm/list` | List downloaded BambuMan dumps |
| `POST` | `/api/bm/sync` | Download full bambuman.ee ZIP, extract data.bin files to FAT, build catalog |
| `GET` | `/api/bm/catalog` | Stream `/BM/catalog.json` (404 before the first sync) |
| `GET` | `/api/bm/fetch?uid=…` | Fetch `data.bin` from bambuman.ee (optional `mat`, `type`, `color`) |
| `GET` | `/api/ota/check` | Compare running firmware to latest GitHub release |
| `POST` | `/api/ota/update` | Download and flash latest app binary, then reboot |
| `POST` | `/api/ota/upload` | Local firmware upload (multipart field `firmware`) with on-screen progress, then reboot |
| `POST` | `/api/system/reboot` | Restart the device (blocked while a tag write is running) |

All `/api/*` responses include CORS headers. Unknown `/api/*` paths return a JSON 404.

---

## FAT Directory Structure

```
/
  BM/
    catalog.json             — bambuman.ee catalog index
  PLA/
    PLA Basic/
      Black/
        3AD82DAD.bin         — extracted dump
  PETG/
    PETG Basic/
      Black/
        A1B2C3D4.bin         — extracted dump
  ...
```

WiFi credentials and GitHub API token are stored in ESP32 NVS (not FAT).

---

## Building & Flashing

### Web UI build

The React/Vite web UI lives in `web/`. Its production build is gzip-compressed and embedded into the firmware as `src/web_assets.cpp` / `src/web_assets.h` by `scripts/embed_web.py`:

```
cd web
npm ci
npm run build
cd ..
python scripts/embed_web.py
```

The generated `src/web_assets.*` files are committed, so rebuilding the web UI is only needed after changing anything under `web/`. Without `?demo=1` the UI talks to the device's `/api/*` endpoints; `?demo=1` runs a fully simulated browser demo.

### PlatformIO (primary)

Requires PlatformIO (pinned to `espressif32@6.8.0`, Arduino core 2.x), Node.js 20+ and Python 3.11+ for the web build:

```
pio run -e JC8048W550
pio run -e JC8048W550 -t upload
pio run -e JC8048W550 -t monitor
```

### Arduino IDE

PlatformIO is the supported build path because the embedded web UI is compiled from `src/web_assets.cpp`. For an Arduino IDE build, use the **ESP32 board package 2.0.x** (matching `espressif32@6.8.0`), install `LovyanGFX`, `makerspaceleiden/rfid` and `ArduinoJson` 7.x, copy the contents of `src/` into a sketch folder named `BambuTagger_Touch`, rename `main.cpp` to `BambuTagger_Touch.ino`, select **ESP32S3 Dev Module** with 16 MB flash (OPI) and OPI PSRAM, and copy the partition scheme from `partitions.csv`.

### GitHub Actions

Push a `v*` tag (or run **Build & Release** manually from the Actions tab) to trigger the workflow in `.github/workflows/release.yml`. It builds the React/Vite web UI (`npm ci`, `npm run build`), embeds the gzip assets (`scripts/embed_web.py`), compiles the firmware (`pio run -e JC8048W550`) and creates `firmware.bin`, `bootloader.bin`, `partitions.bin` plus the merged factory image `BambuTagger-Touch_merged.bin` (flash at `0x0`) as workflow artifacts. On version tags the same files are attached to the GitHub Release; `firmware.bin` is the asset used by the on-device OTA updater.

---

## Credits & References

- Dump files: [queengooborg/Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library)
- Community tag database: [bambuman.ee](https://bambuman.ee/tags)
- [RFID-Tag-Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide)
- Display library: [LovyanGFX](https://github.com/lovyan03/LovyanGFX)
- RFID library: [makerspaceleiden/rfid](https://github.com/makerspaceleiden/rfid)
- OpenTag3D spec: [opentag3d.info](https://opentag3d.info)

---

## Project Structure

| File / Directory | Purpose |
|------------------|---------|
| `platformio.ini` | PlatformIO build configuration (pinned `espressif32@6.8.0`, board, flash, PSRAM, libs) |
| `src/main.cpp`   | Main sketch — shared infrastructure, web server/API + `setup()` / `loop()` |
| `src/config.h`   | User-editable compile-time defaults (SSID, PINs, colours, version) |
| `src/ui/`        | Screen function implementations (`screen_readtag.h`, `screen_*.h`) |
| `src/web_assets.cpp` / `.h` | Embedded gzip web UI assets + `WEB_BUILD_ID` (generated by `scripts/embed_web.py`) |
| `web/`           | React + Vite + TypeScript web UI source (German UI, demo mode, live status rail) |
| `scripts/embed_web.py` | Builds `src/web_assets.*` from `web/dist` |
| `partitions.csv` | Custom 16 MB partition table (two 2 MB OTA slots + ~12 MB FFAT) |
| `.github/workflows/release.yml` | CI: builds web UI + firmware and publishes tagged releases |
| `.gitignore`     | Ignores `.pio/`, `build/`, `web/node_modules/`, IDE files |

---

## License & Disclaimer

This project is licensed under the **GNU Affero General Public License v3.0 (AGPL-3.0)** — see [LICENSE](LICENSE).

Independent community project — not affiliated with or endorsed by Bambu Lab. Bambu Lab trademarks and spool tag data formats are the property of their respective owners. Use at your own risk; no warranty is provided.

---

<p align="center">
  <sub>Built with ♥ for the 3D-printing community · <a href="https://www.bambutagger.de">bambutagger.de</a> · <a href="https://ko-fi.com/bambutagger">Support on Ko-fi</a></sub>
</p>
