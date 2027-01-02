/*
 * ==================================================================
 *  BambuTagger-TagBuddy — Guition JC8048W550 + RC522 + Touchscreen
 * ==================================================================
 *  Read, clone and write Bambu Lab filament spool RFID tags.
 *  Dump library:  https://github.com/queengooborg/Bambu-Lab-RFID-Library
                    https://bambuman.ee/
 *  Tag format:    https://github.com/queengooborg/Bambu-Lab-RFID-Tag-Guide
                    https://github.com/Bambu-Research-Group/RFID-Tag-Guide
 *
 *  KEY DERIVATION (KDF):
 *    Keys = HKDF-SHA256(IKM=UID[4], salt=BAMBU_KDF_SALT[16],
 *                       info="RFID-A\0" or "RFID-B\0", L=96)
 *    → 16 × 6-byte sector keys  (one per MIFARE sector)
 *
 *  HARDWARE (Guition JC8048W550 / ESP32-S3-WROOM-1-N16R8):
 *  ┌──────────────────────────────────────────────────────────┐
 *  │  5.0" 800×480 RGB TFT via ST7262 (parallel RGB565)       │
 *  │    R0-R4: 8,3,46,9,1      G0-G5: 5,6,7,15,16,4           │
 *  │    B0-B4: 45,48,47,21,14  DE:40  VS:41  HS:39  PCLK:42   │
 *  │    Backlight → GPIO 2                                    │
 *  │    Touch: GT911 on I2C (SDA=19, SCL=20, RST=38)          │
 *  ├──────────────────────────────────────────────────────────┤
 *  │  RC522 (SPI on HSPI bus)                                 │
 *  │    SDA/CS → GPIO 18    SCK  → GPIO 12                    │
 *  │    MOSI   → GPIO 11    MISO → GPIO 13                    │
 *  │    RST    → GPIO 17    3V3  / GND                        │
 *  │    Touch INT shares GPIO 18 (not used by code)           │
 *  └──────────────────────────────────────────────────────────┘
 *
 *  REQUIRED LIBRARIES (Arduino Library Manager):
 *    • LovyanGFX             (lovyan03)
 *    • makerspaceleiden/rfid (github.com/makerspaceleiden/rfid)
 *    • ArduinoJson           (Benoit Blanchon)
 *    mbedTLS is bundled with the ESP32 Arduino core.
 *
 *  WRITE OPERATIONS NEED A "MAGIC" / UID-CHANGEABLE MIFARE CARD
 *    (CUID / FUID / Gen2) so that block 0 (UID) can be written.
 *    Plain factory MIFARE Classic 1K cards keep their UID fixed
 *    and will only have blocks 1-63 updated.
 *
 *  CLONE vs WRITE-FROM-DUMP:
 *    • Clone     – read a live Bambu tag, write raw data to
 *                  a blank magic card (preserving UID).
 *    • Write Dump– download a pre-scanned .bin from GitHub
 *                  via the built-in web interface, store on FAT,
 *                  then write to a card.
 * ============================================================
 */

// ──────────────────────────────────────────────────────────────
//  Includes
// ──────────────────────────────────────────────────────────────
#include "config.h"
#include "ui/splash_jpg.h"
#include "ui/logo_wordmark.h"
#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LovyanGFX.hpp>
#include <functional>
#include <rom/miniz.h>

// Include platform-specific RGB bus/panel headers (ESP32-S3)
#include <lgfx/v1/platforms/esp32s3/Bus_RGB.hpp>
#include <lgfx/v1/platforms/esp32s3/Panel_RGB.hpp>

// ── LovyanGFX config for ESP32-8048S043C (ST7262 RGB + GT911) ─
class LGFX : public lgfx::LGFX_Device {
  lgfx::Bus_RGB   _bus;
  lgfx::Panel_RGB _panel;
  lgfx::Touch_GT911 _touch;
public:
  LGFX(void) {
    {
      auto cfg = _bus.config();
      cfg.pin_d0  =  8; cfg.pin_d1  =  3; cfg.pin_d2  = 46; cfg.pin_d3  =  9; cfg.pin_d4  =  1;
      cfg.pin_d5  =  5; cfg.pin_d6  =  6; cfg.pin_d7  =  7; cfg.pin_d8  = 15; cfg.pin_d9  = 16;
      cfg.pin_d10 =  4; cfg.pin_d11 = 45; cfg.pin_d12 = 48; cfg.pin_d13 = 47; cfg.pin_d14 = 21; cfg.pin_d15 = 14;
      cfg.pin_henable = 40; cfg.pin_vsync = 41; cfg.pin_hsync = 39; cfg.pin_pclk = 42;
      cfg.freq_write = 15000000;
      cfg.hsync_pulse_width = 4;   cfg.hsync_back_porch  = 20;  cfg.hsync_front_porch = 16;
      cfg.vsync_pulse_width = 4;   cfg.vsync_back_porch  = 4;  cfg.vsync_front_porch = 8;
      cfg.pclk_idle_high = true;
      cfg.panel = &_panel;
      _bus.config(cfg);
    }
    _panel.setBus(&_bus);
    {
      auto pcfg = _panel.config();
      pcfg.memory_width  = 800; pcfg.memory_height = 480;
      pcfg.panel_width   = 800; pcfg.panel_height  = 480;
      pcfg.offset_x = 0; pcfg.offset_y = 0;
      pcfg.rgb_order = 1;
      _panel.config(pcfg);
    }
    {
      auto tcfg = _touch.config();
      tcfg.pin_int = -1; tcfg.pin_rst = 38;
      tcfg.x_min = 0; tcfg.x_max = 479; tcfg.y_min = 0; tcfg.y_max = 799;
      tcfg.i2c_port = 0;
      tcfg.i2c_addr = 0x5D;
      tcfg.pin_sda = 19; tcfg.pin_scl = 20;
      tcfg.freq = 400000;
      _touch.config(tcfg);
    }
    _panel.setTouch(&_touch);
    setPanel(&_panel);
  }
};
LGFX lcd;

// Pause screen updates while NFC tag read/write accesses run on the RC522.
// Nested-safe: DisplayPauseGuard may be used in calling and helper functions.
static portMUX_TYPE g_displayPauseMux = portMUX_INITIALIZER_UNLOCKED;
static volatile int g_displayPauseDepth = 0;
static inline bool displayIsPaused() { return g_displayPauseDepth > 0; }
static inline void displayPause() {
  portENTER_CRITICAL(&g_displayPauseMux);
  g_displayPauseDepth++;
  portEXIT_CRITICAL(&g_displayPauseMux);
}
static inline void displayResume() {
  portENTER_CRITICAL(&g_displayPauseMux);
  if (g_displayPauseDepth > 0) g_displayPauseDepth--;
  portEXIT_CRITICAL(&g_displayPauseMux);
}
struct DisplayPauseGuard {
  DisplayPauseGuard() { displayPause(); }
  ~DisplayPauseGuard() { displayResume(); }
};
static void screensaverNoteActivity();
static inline void lcdUpdate() {
  // Every real screen repaint (tag read, progress, user action) is activity
  // and wakes/restores the backlight.
  screensaverNoteActivity();
  if (!displayIsPaused()) lcd.display();
}
static void ttStorageBusyHook(bool busy) {
  if (busy) displayPause(); else displayResume();
}

// ── Debug output ──────────────────────────────────────────────
#if DEBUG_SERIAL
#define DBG(...) Serial.print(__VA_ARGS__)
#define DBGLN(...) Serial.println(__VA_ARGS__)
#define DBGF(...) Serial.printf(__VA_ARGS__)
#else
#define DBG(...)
#define DBGLN(...)
#define DBGF(...)
#endif
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <FFat.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include "mbedtls/md.h"
#include <vector>
#include <freertos/FreeRTOS.h>
#include "web_assets.h"
#include "tigertag_runtime.h"
#include "label_printer.h"

// ──────────────────────────────────────────────────────────────
//  Pin definitions
// ──────────────────────────────────────────────────────────────
// ESP32-8048S043  (ESP32-S3-WROOM-1-N16R8: 16 MB flash, 8 MB PSRAM)
// RFID SPI bus (CS=18, SCK=12, MOSI=11, MISO=13) on HSPI.
// Pin config in config.h (PIN_RFID_CS, PIN_RFID_RST)

// ──────────────────────────────────────────────────────────────
//  Constants
// ──────────────────────────────────────────────────────────────
// (Most constants live in config.h; only internal code values here.)

// Bambu Lab HKDF salt (from reverse-engineered KDF)
static const uint8_t BAMBU_KDF_SALT[16] = {
  0x9a, 0x75, 0x9c, 0xf2, 0xc4, 0xf7, 0xca, 0xff,
  0x22, 0x2c, 0xb9, 0x76, 0x9b, 0x41, 0xbc, 0x96
};



// ──────────────────────────────────────────────────────────────
//  Tag source identifier
// ──────────────────────────────────────────────────────────────
enum TagSource {
  TAG_SRC_BAMBU,
  TAG_SRC_TIGERTAG,
  TAG_SRC_OPENSPOOL,
  TAG_SRC_OPENTAG3D,
  TAG_SRC_SPOOLEASE,
  TAG_SRC_UNKNOWN_NTAG,
  TAG_SRC_UNKNOWN
};

// ──────────────────────────────────────────────────────────────
//  Tag data
// ──────────────────────────────────────────────────────────────
struct TagInfo {
  uint8_t uid[4];
  char filamentType[17];  // block 2
  char detailedType[17];  // block 4
  char variantId[32];     // block 1 bytes 0-7 (Bambu) / brand name (others)
  char materialId[32];    // block 1 bytes 8-15 (Bambu) / material label (others)
  uint8_t colorR, colorG, colorB;
  uint16_t spoolWeight;     // grams
  float diameter;           // mm
  uint16_t minNozzleTemp;   // °C
  uint16_t maxNozzleTemp;   // °C
  uint16_t bedTemp;         // °C
  uint16_t dryTemp;         // °C
  uint16_t dryTime;         // hours
  uint16_t filamentLength;  // metres
  // -- TigerTag extended fields (TigerTag RFID Guide v2.x) ----------------
  uint8_t  colorA;              // Color 1 alpha (offset +19)
  uint8_t  color2R, color2G, color2B; // secondary colour (+36..+38)
  uint8_t  color3R, color3G, color3B; // tertiary colour (+40..+42)
  uint32_t productId;           // ID Product (+4): 0xFFFFFFFF = TigerTag, else TigerTag+ catalogue id
  uint8_t  ttIdType;            // ID Type (+12): 142 = Filament, 173 = Resin
  uint8_t  ttTagIndex;          // Tag index (+39 high nibble, 0 = unknown)
  uint8_t  ttTagCount;          // Tag count (+39 low nibble, 0 = unknown)
  uint32_t twinTimestamp;       // Twin Tag ID & Timestamp (+32): seconds since 2000-01-01 UTC
  uint16_t transmissionDistanceRaw; // HueForge TD x 10 (+44)
  uint16_t remainingWeight;     // Measure Available (+76), converted to measureUnit
  char     measureUnit[8];      // converted unit: "g" or "ml"
  char     customMessage[29];   // 28-byte UTF-8 custom message (+48), NUL-terminated
  char     tagKind[24];         // TigerTag / TigerTag+ / TigerTag+ Certified
  uint8_t  ttSigStatus;         // TT_SIG_NONE / TT_SIG_VALID / TT_SIG_INVALID / TT_SIG_UNVERIFIED
  uint8_t raw[MIFARE_BLOCKS][BYTES_PER_BLOCK];
  TagSource tagSource;    // which format was decoded
  char tagUrl[128];       // URL for SpoolEase tags (others: empty)
  bool valid;
};

// ── NDEF record parser ─────────────────────────────────────────
struct NdefRecord {
  uint8_t tnf;
  char    type[64];
  uint8_t payload[NDEF_MAX_PAYLOAD + 1];
  int     payloadLen;
};

TagInfo currentTag;  // most recently read
TagInfo sourceTag;   // for clone operation
uint8_t dumpBuf[DUMP_SIZE];
uint8_t ntagWriteBuf[192];  // NTAG page data for TigerTag write (48 pages × 4)
int     ntagWritePages = 0;                 // number of pages in ntagWriteBuf
char selectedDumpPath[64] = "";
bool    g_webWrite       = false;          // true when /api/writetag triggered the write
void  (*g_writeSectorCb)(int, int) = nullptr; // (sectDone, sectTotal) progress callback

// Pages to display for a read tag


// ──────────────────────────────────────────────────────────────
//  Global objects
// ──────────────────────────────────────────────────────────────
SPIClass rfidSPI(HSPI);
MFRC522_SPI rfid_spi(PIN_RFID_CS, PIN_RFID_RST, &rfidSPI, SPISettings(1000000, MSBFIRST, SPI_MODE0));
MFRC522 rfid(&rfid_spi);
WebServer httpServer(80);
Preferences prefs;

// ──────────────────────────────────────────────────────────────
//  Application state machine
// ──────────────────────────────────────────────────────────────
enum AppState {
  S_READ_TAG,      // Read is the start/home page
  S_SHOW_TAG,
  S_CLONE_SOURCE,
  S_CLONE_TARGET,
  S_DUMP_SELECT,
  S_DUMP_WRITE,
  S_WIFI_INFO,
  S_GH_BROWSE,     // GitHub browser
  S_GH_DOWNLOAD,   // downloading dump file to FAT
  S_BM_BROWSE,     // BambuMan browser (waiting for tag)
  S_BM_DOWNLOAD,   // BambuMan fetch in progress
  S_BM_CAT_BROWSE, // BambuMan catalog 4-level browser
  S_OTA_UPDATE,    // OTA firmware update flow
  S_GEN4_MANAGE,   // Gen4 card management (Seal / Unlock)
  S_LIBRARY_MENU   // Library chooser (GitHub / BambuMan)
};
AppState appState = S_READ_TAG;

// ──────────────────────────────────────────────────────────────
//  Menu
// ──────────────────────────────────────────────────────────────
String bmFetchUid = "";  // UID fetched from BambuMan

// ── Shared display state / SpoolBuddy-style shell helpers ─────
enum UiButtonStyle : uint8_t {
  UI_BTN_CARD = 0,     // dark card, grey border
  UI_BTN_PRIMARY,      // green fill, green border
  UI_BTN_SELECTED,     // dark green tint, green border
  UI_BTN_DANGER,       // dark red fill, red border
  UI_BTN_GHOST         // dark card, muted text
};

static char g_statusText[64] = "System Ready";
static uint16_t g_statusTone = COL_ACC;
static int8_t g_navTab = 0;  // 0 = Read, 1 = Clone, 2 = Write, 3 = Library, 4 = Tool, 5 = System

// Forward declarations for display helpers used before definition
static void drawBtn(int x, int y, int w, int h, uint16_t bg, const char* label);
static void uiButton(int x, int y, int w, int h, const char* label, uint8_t style = UI_BTN_CARD);
static void uiRow(int x, int y, int w, int h, const char* label, bool selected = false,
                  bool muted = false, bool danger = false);
static void uiDrawCard(int x, int y, int w, int h, int radius = 10);
static void uiActionCaption(const char* text);
static void uiSetStatus(const char* text, uint16_t tone = COL_ACC);
static void uiDefaultStatus();
static bool uiHandleNavTap(int tx, int ty);
static void drawStatusBar();
static void drawSubHeader(const char* title);
uint16_t* wordmarkBuffer = nullptr;  // pre‑swapped 118×24 BambuTagger wordmark
static void drawFooter();
static void drawLibraryMenu();
void showStatus(const char* msg);
static void countDumpFiles(const String& path, int& count);
// Internal FAT folders (/BM = BambuMan library, /tigertag = TigerTag cache)
// are hidden from the browser and never treated as user tag dumps.
static inline bool isInternalFatDirName(const String& name) {
  return name.equalsIgnoreCase("BM") || name.equalsIgnoreCase("tigertag");
}
static uint32_t fatSizeAllocBytes(uint32_t sz) {
  if (sz == 0) return 0;
  return ((sz + 4095U) / 4096U) * 4096U;
}
static uint32_t fatFileAllocBytes(const char* path) {
  if (!path || !FFat.exists(path)) return 0;
  File f = FFat.open(path, "r");
  if (!f) return 0;
  uint32_t sz = (uint32_t)f.size();
  f.close();
  return fatSizeAllocBytes(sz);
}
static void bmGetStorageDetails(bool& installed, int& tags, uint32_t& fullBytes, uint32_t& catalogBytes);
static bool bmPackExtract(const String& uid, const String& outPath);
void drawProgressBar(int pct, const char* phase, const char* label);
bool bmCatLoadLevel();
void drawBmCatBrowser();
void enterLibraryMenu();
void enterReadTag();
void enterCloneSource();
void enterWriteTag();
void enterWifiInfo();

// ──────────────────────────────────────────────────────────────
//  HKDF-SHA256  (RFC 5869)
// ──────────────────────────────────────────────────────────────
static void hmacSHA256(const uint8_t* key, size_t kLen,
                       const uint8_t* data, size_t dLen,
                       uint8_t* out32) {
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  const mbedtls_md_info_t* md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_md_setup(&ctx, md, 1);
  mbedtls_md_hmac_starts(&ctx, key, kLen);
  mbedtls_md_hmac_update(&ctx, data, dLen);
  mbedtls_md_hmac_finish(&ctx, out32);
  mbedtls_md_free(&ctx);
}

// Generate `okmLen` bytes of keying material
static void hkdf256(const uint8_t* ikm, size_t ikmLen,
                    const uint8_t* salt, size_t saltLen,
                    const uint8_t* info, size_t infoLen,
                    uint8_t* okm, size_t okmLen) {
  // Extract
  uint8_t prk[32];
  hmacSHA256(salt, saltLen, ikm, ikmLen, prk);

  // Expand
  uint8_t T[32] = { 0 };
  size_t tLen = 0;
  uint8_t ctr = 0;
  size_t done = 0;

  while (done < okmLen) {
    ctr++;
    // input = T(i-1) || info || ctr
    size_t inLen = tLen + infoLen + 1;
    uint8_t* input = (uint8_t*)malloc(inLen);
    if (!input) return;
    if (tLen) memcpy(input, T, tLen);
    memcpy(input + tLen, info, infoLen);
    input[tLen + infoLen] = ctr;

    hmacSHA256(prk, 32, input, inLen, T);
    free(input);
    tLen = 32;

    size_t n = min((size_t)32, okmLen - done);
    memcpy(okm + done, T, n);
    done += n;
  }
}

void bambuDeriveKeys(const uint8_t uid[4],
                     uint8_t keysA[16][6],
                     uint8_t keysB[16][6]) {
  static const uint8_t INFO_A[7] = { 'R', 'F', 'I', 'D', '-', 'A', '\0' };
  static const uint8_t INFO_B[7] = { 'R', 'F', 'I', 'D', '-', 'B', '\0' };

  uint8_t okm[96];

  hkdf256(uid, 4, BAMBU_KDF_SALT, 16, INFO_A, 7, okm, 96);
  for (int i = 0; i < 16; i++) memcpy(keysA[i], okm + i * 6, 6);

  hkdf256(uid, 4, BAMBU_KDF_SALT, 16, INFO_B, 7, okm, 96);
  for (int i = 0; i < 16; i++) memcpy(keysB[i], okm + i * 6, 6);
}

// ──────────────────────────────────────────────────────────────
//  Tag parsing helpers
// ──────────────────────────────────────────────────────────────
static void trimStr(char* s, int maxLen) {
  for (int i = maxLen - 1; i >= 0; i--) {
    if (s[i] == '\0' || s[i] == ' ') s[i] = '\0';
    else break;
  }
}

static void parseTagBlocks(TagInfo* t) {
  // Filament type  – block 2
  memcpy(t->filamentType, t->raw[2], 16);
  t->filamentType[16] = '\0';
  trimStr(t->filamentType, 16);

  // Detailed type  – block 4
  memcpy(t->detailedType, t->raw[4], 16);
  t->detailedType[16] = '\0';
  trimStr(t->detailedType, 16);

  // Variant ID     – block 1 bytes 0-7
  memcpy(t->variantId, t->raw[1], 8);
  t->variantId[8] = '\0';
  trimStr(t->variantId, 8);

  // Material ID    – block 1 bytes 8-15
  memcpy(t->materialId, t->raw[1] + 8, 8);
  t->materialId[8] = '\0';
  trimStr(t->materialId, 8);

  // Color (BGRA, block 5 bytes 0-3)
  t->colorR = t->raw[5][0];
  t->colorG = t->raw[5][1];
  t->colorB = t->raw[5][2];
  t->colorA = 0xFF;

  // Spool weight   – block 5 bytes 4-5 (little-endian uint16)
  t->spoolWeight = (uint16_t)t->raw[5][4] | ((uint16_t)t->raw[5][5] << 8);

  // Diameter       – block 5 bytes 8-11 (float LE)
  memcpy(&t->diameter, t->raw[5] + 8, 4);

  // Temperatures   – block 6
  t->dryTemp = (uint16_t)t->raw[6][0] | ((uint16_t)t->raw[6][1] << 8);
  t->dryTime = (uint16_t)t->raw[6][2] | ((uint16_t)t->raw[6][3] << 8);
  t->bedTemp = (uint16_t)t->raw[6][6] | ((uint16_t)t->raw[6][7] << 8);
  t->maxNozzleTemp = (uint16_t)t->raw[6][8] | ((uint16_t)t->raw[6][9] << 8);
  t->minNozzleTemp = (uint16_t)t->raw[6][10] | ((uint16_t)t->raw[6][11] << 8);

  // Filament length – block 14 bytes 4-5
  t->filamentLength = (uint16_t)t->raw[14][4] | ((uint16_t)t->raw[14][5] << 8);
}

// Copy a TagInfo's raw blocks into a flat 1024-byte dump buffer
static void tagToFlat(const TagInfo* t, uint8_t* buf) {
  for (int b = 0; b < MIFARE_BLOCKS; b++)
    memcpy(buf + b * BYTES_PER_BLOCK, t->raw[b], BYTES_PER_BLOCK);
}

// Fill a TagInfo from a flat dump buffer
static void flatToTag(const uint8_t* buf, TagInfo* t) {
  memset(t, 0, sizeof(TagInfo));
  for (int b = 0; b < MIFARE_BLOCKS; b++)
    memcpy(t->raw[b], buf + b * BYTES_PER_BLOCK, BYTES_PER_BLOCK);
  memcpy(t->uid, buf, 4);
  parseTagBlocks(t);
  t->valid = true;
}

// ──────────────────────────────────────────────────────────────
//  Forward declarations (needed since we compile as .cpp, no .ino auto-prototyping)
// ──────────────────────────────────────────────────────────────
static bool rfidReSelect();
static bool touchPoll();
static bool touchGet(int* tx, int* ty);
// ──────────────────────────────────────────────────────────────
//  RFID operations
// ──────────────────────────────────────────────────────────────
static bool tryAuth(int blockAddr, MFRC522::MIFARE_Key* key, bool useKeyA) {
  DisplayPauseGuard _dpg;
  uint8_t cmd = useKeyA ? MFRC522::PICC_CMD_MF_AUTH_KEY_A
                        : MFRC522::PICC_CMD_MF_AUTH_KEY_B;
  bool ok = rfid.PCD_Authenticate(cmd, blockAddr, key, &rfid.uid) == MFRC522::STATUS_OK;
  DBGF("[AUTH]  blk=%02d key%s %02X%02X%02X%02X%02X%02X -> %s\n",
       blockAddr, useKeyA ? "A" : "B",
       key->keyByte[0], key->keyByte[1], key->keyByte[2],
       key->keyByte[3], key->keyByte[4], key->keyByte[5],
       ok ? "OK" : "FAIL");
  if (!ok) {
    // A failed auth can leave the card in HALT/IDLE state.
    // Re-select so the next auth attempt starts with a clean ACTIVE-state card.
    if (!rfidReSelect()) {
      DBGLN("[AUTH]  re-select after auth fail — card removed");
    }
  }
  return ok;
}

/* Read all 64 blocks of a Bambu Lab tag.
   Authenticates each sector using derived keys, falls back to
   the default 0xFF…FF key for blank/overwritten sectors.
   Returns true if at least the first data sector was readable. */
bool rfidReadBambuTag(TagInfo* t) {
  DisplayPauseGuard _dpg;
  memset(t, 0, sizeof(TagInfo));
  t->valid = false;

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return false;

  if (rfid.uid.size < 4) {
    rfid.PICC_HaltA();
    return false;
  }
  memcpy(t->uid, rfid.uid.uidByte, 4);
  DBGF("[RFID] UID: %02X %02X %02X %02X\n",
       t->uid[0], t->uid[1], t->uid[2], t->uid[3]);

  uint8_t keysA[16][6], keysB[16][6];
  bambuDeriveKeys(t->uid, keysA, keysB);
  DBGLN("[RFID] Key derivation complete.");

  MFRC522::MIFARE_Key mk;
  bool anyRead = false;

  for (int sec = 0; sec < NUM_SECTORS; sec++) {
    int trailer = sec * BLOCKS_PER_SECTOR + 3;

    // Build auth key objects
    MFRC522::MIFARE_Key kA, kB, kDef;
    memcpy(kA.keyByte, keysA[sec], 6);
    memcpy(kB.keyByte, keysB[sec], 6);
    memset(kDef.keyByte, 0xFF, 6);

    bool authed = tryAuth(trailer, &kA, true)
                  || tryAuth(trailer, &kB, false)
                  || tryAuth(trailer, &kDef, true)
                  || tryAuth(trailer, &kDef, false);
    DBGF("[READ]  sector %02d auth -> %s\n", sec, authed ? "OK" : "FAIL");
    if (!authed) continue;

    for (int b = 0; b < BLOCKS_PER_SECTOR; b++) {
      int addr = sec * BLOCKS_PER_SECTOR + b;
      uint8_t buf[18];
      uint8_t sz = 18;
      if (rfid.MIFARE_Read(addr, buf, &sz) == MFRC522::STATUS_OK) {
        memcpy(t->raw[addr], buf, BYTES_PER_BLOCK);
        anyRead = true;
        DBGF("[READ]    blk %02d: %02X %02X %02X %02X %02X %02X %02X %02X"
             " %02X %02X %02X %02X %02X %02X %02X %02X\n",
             addr,
             buf[0], buf[1], buf[2], buf[3], buf[4], buf[5], buf[6], buf[7],
             buf[8], buf[9], buf[10], buf[11], buf[12], buf[13], buf[14], buf[15]);
      } else {
        DBGF("[READ]    blk %02d: read FAIL\n", addr);
      }
    }
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  if (!anyRead) {
    DBGLN("[READ] No blocks readable – aborting.");
    return false;
  }
  parseTagBlocks(t);
  t->valid = true;
  DBGF("[READ] Tag OK  type=%s  color=#%06X  wt=%.0fg\n",
       t->filamentType,
       ((uint32_t)t->colorR << 16) | ((uint32_t)t->colorG << 8) | t->colorB,
       t->spoolWeight);
  return true;
}

// ──────────────────────────────────────────────────────────────
//  NTAG (NFC Type 2) tag support — SpoolEase · OpenSpool · TigerTag
// ──────────────────────────────────────────────────────────────

// ── TigerTag API database lookup tables ───────────────────────
#include "tigertag_tables.h"

// ── Lookup helpers ─────────────────────────────────────────────
static const char* ttLookupMaterialLabel(uint16_t id) {
  const char* r = ttDbMaterialLabel(id);
  return r ? r : "?";
}
static const char* ttLookupMaterialType(uint16_t id) {
  const char* r = ttDbMaterialType(id);
  return r ? r : "";
}
static const char* ttLookupFilledType(uint16_t id) {
  const char* r = ttDbMaterialFilled(id);
  return r ? r : "";
}
static const char* ttLookupBrand(uint16_t id) {
  const char* r = ttDbBrand(id);
  return r ? r : "?";
}
static const char* ttLookupAspect(uint8_t id) {
  const char* r = ttDbAspect(id);
  return r ? r : "";
}
static float ttLookupDiameter(uint8_t id) {
  bool found = false;
  float mm = ttDbDiameter(id, &found);
  return found ? mm : 1.75f;
}
static const char* ttLookupTypeLabel(uint8_t id) {
  const char* r = ttDbTypeLabel(id);
  return r ? r : "";
}
// Convert a raw TigerTag measure value with its ID Unit to a base unit:
// weights -> grams, volumes -> millilitres. Unknown/unset units default to g.
static float ttConvertMeasure(uint32_t raw, uint8_t unitId, char* unitOut, size_t unitOutSize) {
  const char* label = ttDbUnitLabel(unitId);
  if (!label) label = "";
  float v = (float)raw;
  const char* out = "g";
  if (strcmp(label, "mg") == 0)      { v /= 1000.0f; out = "g"; }
  else if (strcmp(label, "kg") == 0) { v *= 1000.0f; out = "g"; }
  else if (strcmp(label, "g") == 0)  { out = "g"; }
  else if (strcmp(label, "ml") == 0) { out = "ml"; }
  else if (strcmp(label, "cl") == 0) { v *= 10.0f; out = "ml"; }
  else if (strcmp(label, "L") == 0)  { v *= 1000.0f; out = "ml"; }
  else if (label[0])                 { out = label; }
  if (unitOut && unitOutSize) {
    strncpy(unitOut, out, unitOutSize - 1);
    unitOut[unitOutSize - 1] = '\0';
  }
  return v;
}
static uint16_t ttClampU16(float v) {
  if (v < 0.0f) return 0;
  if (v > 65535.0f) return 65535;
  return (uint16_t)(v + 0.5f);
}
// Copy a fixed-size NUL/space padded UTF-8 field (e.g. the 28-byte custom
// message) without cutting a multi-byte character in half.
static void copyUtf8Field(char* dst, size_t dstSize, const uint8_t* src, size_t srcLen) {
  if (!dstSize) return;
  size_t maxLen = srcLen < dstSize - 1 ? srcLen : dstSize - 1;
  size_t n = 0;
  while (n < maxLen && src[n] != 0) n++;
  while (n > 0 && src[n - 1] == ' ') n--;
  if (n > 0) {
    size_t start = n;
    while (start > 0 && (src[start - 1] & 0xC0) == 0x80) start--;
    if (start > 0) {
      uint8_t lead = src[start - 1];
      size_t seq = (lead >= 0xF0) ? 4 : (lead >= 0xE0) ? 3 : (lead >= 0xC0) ? 2 : 1;
      if (start - 1 + seq > n) n = start - 1;  // incomplete trailing sequence
    } else {
      n = 0;  // stray continuation bytes
    }
  }
  memcpy(dst, src, n);
  dst[n] = '\0';
}

// ── NTAG raw-page reader constants ────────────────────────────
// (NTAG constants in config.h — NTAG_MAX_PAGES, TT_USER_*)


static int ndefParseRecords(const uint8_t* buf, int nPages,
                             NdefRecord* recs, int maxRecs) {
  if (nPages < 8) return 0;
  if (buf[12] != 0xE1) return 0;  // CC magic byte at page 3

  const int bufLen = nPages * 4;
  int pos = 16;  // user data starts at page 4
  int nRecs = 0;

  while (pos < bufLen) {
    uint8_t tlvType = buf[pos++];
    if (tlvType == 0xFE || pos >= bufLen) break;
    if (tlvType == 0x00) continue;

    uint8_t lb = buf[pos++];
    int tlvLen;
    if (lb == 0xFF) {
      if (pos + 2 > bufLen) break;
      tlvLen = ((int)buf[pos] << 8) | buf[pos + 1];
      pos += 2;
    } else {
      tlvLen = lb;
    }
    if (tlvType != 0x03) { pos += tlvLen; continue; }

    int ndefEnd = pos + tlvLen;
    if (ndefEnd > bufLen) ndefEnd = bufLen;

    while (pos < ndefEnd && nRecs < maxRecs) {
      uint8_t hdr = buf[pos++];
      bool sr  = (hdr >> 4) & 1;
      bool il  = (hdr >> 3) & 1;
      uint8_t tnf = hdr & 0x07;

      if (pos >= ndefEnd) break;
      uint8_t typeLen = buf[pos++];

      int payloadLen = 0;
      if (sr) {
        if (pos >= ndefEnd) break;
        payloadLen = buf[pos++];
      } else {
        if (pos + 4 > ndefEnd) break;
        payloadLen = ((int)buf[pos] << 24) | ((int)buf[pos+1] << 16)
                   | ((int)buf[pos+2] << 8)  |  buf[pos+3];
        pos += 4;
      }
      uint8_t idLen = 0;
      if (il) { if (pos >= ndefEnd) break; idLen = buf[pos++]; }

      NdefRecord& rec = recs[nRecs];
      rec.tnf = tnf;
      int tl = min((int)typeLen, (int)sizeof(rec.type) - 1);
      memcpy(rec.type, buf + pos, tl);
      rec.type[tl] = '\0';
      pos += typeLen;
      pos += idLen;

      rec.payloadLen = min(payloadLen, NDEF_MAX_PAYLOAD);
      if (pos + rec.payloadLen <= ndefEnd)
        memcpy(rec.payload, buf + pos, rec.payloadLen);
      rec.payload[rec.payloadLen] = '\0';
      pos += payloadLen;
      nRecs++;
    }
    break;
  }
  return nRecs;
}

// ── TigerTag binary format parser ─────────────────────────────
// Offsets relative to user-data start (page 4, buf[16])
static bool tryParseTigerTag(const uint8_t* buf, int nPages, TagInfo* t) {
  if (nPages < TT_MIN_READ_PAGES) return false;
  const uint8_t* ud = buf + TT_USER_BYTE_START;
  const int udLen = nPages * 4 - TT_USER_BYTE_START;  // >= 100 bytes with TT_MIN_READ_PAGES

  uint32_t tagId = ((uint32_t)ud[0] << 24) | ((uint32_t)ud[1] << 16)
                 | ((uint32_t)ud[2] <<  8) |            ud[3];
  if (tagId != 0x5BF59264UL && tagId != 0xBC0FCB97UL) return false;

  // TigerTag+ is defined by a catalogue ID Product != 0xFFFFFFFF (not by
  // the format id and not by a signature).
  uint32_t productId = ((uint32_t)ud[4] << 24) | ((uint32_t)ud[5] << 16)
                     | ((uint32_t)ud[6] <<  8) |            ud[7];
  uint8_t  idType  = ud[12];                       // 142 = Filament, 173 = Resin
  bool     resin   = (idType == 173);
  uint16_t matId   = ((uint16_t)ud[ 8] << 8) | ud[ 9];
  uint8_t  asp1Id  = ud[10];
  uint8_t  asp2Id  = ud[11];
  uint16_t brandId = ((uint16_t)ud[14] << 8) | ud[15];
  uint8_t  r = ud[16], g = ud[17], b = ud[18], a = ud[19];

  uint32_t wRaw = ((uint32_t)ud[20] << 16) | ((uint32_t)ud[21] << 8) | ud[22];
  uint8_t  unitId  = ud[23];
  uint16_t tMin    = ((uint16_t)ud[24] << 8) | ud[25];
  uint16_t tMax    = ((uint16_t)ud[26] << 8) | ud[27];
  uint8_t  dryTmp  = ud[28];
  uint8_t  dryTm   = ud[29];
  uint8_t  bTMin   = ud[30];
  uint8_t  bTMax   = ud[31];
  uint32_t twinTs  = ((uint32_t)ud[32] << 24) | ((uint32_t)ud[33] << 16)
                   | ((uint32_t)ud[34] <<  8) |            ud[35];

  const char* matType    = ttLookupMaterialType(matId);
  const char* filledType = ttLookupFilledType(matId);
  const char* matLabel   = ttLookupMaterialLabel(matId);
  const char* brandName  = ttLookupBrand(brandId);
  const char* asp1Label  = ttLookupAspect(asp1Id);
  const char* asp2Label  = ttLookupAspect(asp2Id);

  if (filledType[0] && matType[0])
    snprintf(t->filamentType, sizeof(t->filamentType), "%s-%s", matType, filledType);
  else if (matType[0])
    snprintf(t->filamentType, sizeof(t->filamentType), "%s", matType);
  else
    snprintf(t->filamentType, sizeof(t->filamentType), "%s", matLabel);

  t->detailedType[0] = '\0';
  bool a1 = asp1Id != 0 && asp1Id != 255 && asp1Label[0]
         && strcmp(asp1Label, "-") != 0 && strcmp(asp1Label, "None") != 0;
  bool a2 = asp2Id != 0 && asp2Id != 255 && asp2Label[0]
         && strcmp(asp2Label, "-") != 0 && strcmp(asp2Label, "None") != 0;
  if (a1 && a2)  snprintf(t->detailedType, sizeof(t->detailedType), "%s / %s", asp1Label, asp2Label);
  else if (a1)   snprintf(t->detailedType, sizeof(t->detailedType), "%s", asp1Label);
  else if (a2)   snprintf(t->detailedType, sizeof(t->detailedType), "%s", asp2Label);

  if (strcmp(brandName, "?") == 0) snprintf(t->variantId, sizeof(t->variantId), "%u", brandId);
  else                             snprintf(t->variantId, sizeof(t->variantId), "%s", brandName);
  if (strcmp(matLabel, "?") == 0)  snprintf(t->materialId, sizeof(t->materialId), "%u", matId);
  else                             snprintf(t->materialId, sizeof(t->materialId), "%s", matLabel);

  t->colorR = r; t->colorG = g; t->colorB = b; t->colorA = a;
  t->color2R = t->color2G = t->color2B = 0;
  t->color3R = t->color3G = t->color3B = 0;
  t->transmissionDistanceRaw = 0;
  t->ttTagIndex = t->ttTagCount = 0;
  if (!resin) {
    t->diameter = ttLookupDiameter(ud[13]);
    if (udLen >= 40) {
      t->color2R = ud[36]; t->color2G = ud[37]; t->color2B = ud[38];
      t->ttTagIndex = ud[39] >> 4;
      t->ttTagCount = ud[39] & 0x0F;
    }
    if (udLen >= 43) {
      t->color3R = ud[40]; t->color3G = ud[41]; t->color3B = ud[42];
    }
    if (udLen >= 46) {
      t->transmissionDistanceRaw = ((uint16_t)ud[44] << 8) | ud[45];
    }
  } else {
    t->diameter = 0.0f;  // ud[13] is Mix Time on a resin chip, not a diameter
    if (udLen >= 40) {
      t->ttTagIndex = ud[39] >> 4;
      t->ttTagCount = ud[39] & 0x0F;
    }
  }

  // Measure (total at +20) and Measure Available (remaining at +76) share
  // the ID Unit byte at +23.
  char unit[8] = {0};
  t->spoolWeight = ttClampU16(ttConvertMeasure(wRaw, unitId, unit, sizeof(unit)));
  strncpy(t->measureUnit, unit, sizeof(t->measureUnit) - 1);
  t->measureUnit[sizeof(t->measureUnit) - 1] = '\0';
  uint32_t availRaw = 0;
  if (udLen >= 79)
    availRaw = ((uint32_t)ud[76] << 16) | ((uint32_t)ud[77] << 8) | ud[78];
  t->remainingWeight = availRaw ? ttClampU16(ttConvertMeasure(availRaw, unitId, nullptr, 0)) : 0;

  t->productId = productId;
  t->ttIdType  = idType;
  t->twinTimestamp = twinTs;
  // Offline ECDSA-P256 verification: SHA-256(UID7 || ID TigerTag || ID Product)
  // against the 64-byte r||s signature in pages 0x18-0x27 (+80..+143).
  uint8_t sigStatus = TT_SIG_UNVERIFIED;
  if (udLen >= 144) {
    uint8_t uid7[7] = {
      buf[0], buf[1], buf[2],         // page 0x00 bytes 0-2
      buf[4], buf[5], buf[6], buf[7]  // page 0x01 bytes 0-3
    };
    sigStatus = ttVerifySignature(uid7, tagId, productId, ud + 80);
  }
  t->ttSigStatus = sigStatus;
  if (productId == 0xFFFFFFFFUL)
    snprintf(t->tagKind, sizeof(t->tagKind), "%s", "TigerTag");
  else
    snprintf(t->tagKind, sizeof(t->tagKind), "%s",
             sigStatus == TT_SIG_VALID ? "TigerTag+ Certified" : "TigerTag+");
  t->customMessage[0] = '\0';
  if (udLen >= 76) copyUtf8Field(t->customMessage, sizeof(t->customMessage), ud + 48, 28);

  t->minNozzleTemp = tMin;
  t->maxNozzleTemp = tMax;
  t->bedTemp       = ((uint16_t)bTMin + bTMax) / 2;
  t->dryTemp       = dryTmp;
  t->dryTime       = dryTm;
  t->filamentLength = 0;
  t->tagSource = TAG_SRC_TIGERTAG;
  return true;
}

// ── OpenSpool NDEF JSON parser ─────────────────────────────────
static bool tryParseOpenSpool(const NdefRecord* recs, int nRecs, TagInfo* t) {
  for (int i = 0; i < nRecs; i++) {
    const NdefRecord& rec = recs[i];
    if (rec.tnf != 0x02 || strcmp(rec.type, "application/json") != 0) continue;
    if (rec.payloadLen <= 0) continue;

    DynamicJsonDocument jdoc(512);
    if (deserializeJson(jdoc, (const char*)rec.payload, rec.payloadLen) != DeserializationError::Ok)
      continue;
    if (strcmp(jdoc["protocol"] | "", "openspool") != 0) continue;

    const char* brand   = jdoc["brand"]     | "Generic";
    const char* type    = jdoc["type"]      | "PLA";
    const char* sub     = jdoc["subtype"]   | "";
    const char* clrHex  = jdoc["color_hex"] | "FFFFFF";
    float  diam   = jdoc["diameter"]  | 1.75f;
    int    weight = jdoc["weight"]    | 1000;
    int    tMin   = jdoc["min_temp"]  | 0;
    int    tMax   = jdoc["max_temp"]  | 0;

    const char* h = clrHex;  if (*h == '#') h++;
    uint32_t cv = strtoul(h, nullptr, 16);

    snprintf(t->filamentType, sizeof(t->filamentType), "%s", type);
    for (char* p = t->filamentType; *p; p++) *p = toupper((unsigned char)*p);
    snprintf(t->detailedType, sizeof(t->detailedType), "%s", sub);
    snprintf(t->variantId,    sizeof(t->variantId),    "%s", brand);
    t->materialId[0] = '\0';

    t->colorR = (cv >> 16) & 0xFF;
    t->colorG = (cv >>  8) & 0xFF;
    t->colorB =  cv        & 0xFF;
    t->colorA = 0xFF;

    t->diameter      = diam;
    t->spoolWeight   = (uint16_t)weight;
    t->minNozzleTemp = (uint16_t)tMin;
    t->maxNozzleTemp = (uint16_t)tMax;
    t->bedTemp = t->dryTemp = t->dryTime = t->filamentLength = 0;
    t->tagSource = TAG_SRC_OPENSPOOL;
    return true;
  }
  return false;
}

// ── SpoolEase NDEF URI detector ────────────────────────────────
static bool tryParseSpoolEase(const NdefRecord* recs, int nRecs, TagInfo* t) {
  static const char* const uriPfx[] = {
    "", "http://www.", "https://www.", "http://", "https://", "tel:", "mailto:"
  };
  for (int i = 0; i < nRecs; i++) {
    const NdefRecord& rec = recs[i];
    if (rec.tnf != 0x01 || rec.type[0] != 'U' || rec.type[1] != '\0') continue;
    if (rec.payloadLen < 2) continue;

    uint8_t pfxCode = rec.payload[0];
    const char* pfx = (pfxCode < 7) ? uriPfx[pfxCode] : "";
    char url[sizeof(t->tagUrl)];
    snprintf(url, sizeof(url), "%s%.*s",
             pfx, rec.payloadLen - 1, (const char*)(rec.payload + 1));

    if (!strstr(url, "spoolease.io") && !strstr(url, "SpoolEase")) continue;

    snprintf(t->filamentType, sizeof(t->filamentType), "SpoolEase");
    t->detailedType[0] = '\0';
    t->variantId[0]    = '\0';
    t->materialId[0]   = '\0';
    strncpy(t->tagUrl, url, sizeof(t->tagUrl) - 1);
    t->tagUrl[sizeof(t->tagUrl) - 1] = '\0';
    t->tagSource = TAG_SRC_SPOOLEASE;
    return true;
  }
  return false;
}

// ── OpenTag3D NDEF parser ─────────────────────────────────────
static bool tryParseOpenTag3D(const NdefRecord* recs, int nRecs, TagInfo* t) {
  for (int i = 0; i < nRecs; i++) {
    const NdefRecord& rec = recs[i];
    if (rec.tnf != 0x02 || strcmp(rec.type, "application/opentag3d") != 0) continue;
    if (rec.payloadLen < 0x66) continue;

    const uint8_t* p = rec.payload;
    uint16_t ver = ((uint16_t)p[0] << 8) | p[1];
    (void)ver;  // version

    char baseMat[6] = {0}; memcpy(baseMat, p + 0x02, 5);
    char mods[6] = {0};   memcpy(mods,   p + 0x07, 5);
    char brand[17] = {0}; memcpy(brand,  p + 0x1B, 16);
    char clrName[33]={0}; memcpy(clrName,p + 0x2B, 32);
    uint8_t r = p[0x4B], g = p[0x4C], b = p[0x4D];
    uint16_t diam = ((uint16_t)p[0x5C] << 8) | p[0x5D];
    uint16_t wg   = ((uint16_t)p[0x5E] << 8) | p[0x5F];
    uint16_t pt   = (uint16_t)p[0x60] * 5;
    uint16_t bt   = (uint16_t)p[0x61] * 5;

    trimStr(baseMat, 5); trimStr(mods, 5); trimStr(brand, 16); trimStr(clrName, 32);

    if (mods[0])
      snprintf(t->filamentType,  sizeof(t->filamentType),  "%s-%s", baseMat, mods);
    else
      snprintf(t->filamentType,  sizeof(t->filamentType),  "%s", baseMat);
    t->detailedType[0] = '\0';
    snprintf(t->variantId,       sizeof(t->variantId),       "%s", clrName[0] ? clrName : brand);
    snprintf(t->materialId,      sizeof(t->materialId),      "%s", brand);

    t->colorR = r; t->colorG = g; t->colorB = b; t->colorA = 0xFF;
    t->diameter = diam / 1000.0f;
    t->spoolWeight = wg;
    t->minNozzleTemp = pt; t->maxNozzleTemp = pt + 10;
    t->bedTemp = bt;
    t->dryTemp = t->dryTime = t->filamentLength = 0;
    t->tagSource = TAG_SRC_OPENTAG3D;
    return true;
  }
  return false;
}

// ── Unified NTAG reader (card already selected by caller) ──────
static bool rfidReadNTAGTag(TagInfo* t) {
  DisplayPauseGuard _dpg;
  static uint8_t ntagBuf[NTAG_MAX_PAGES * 4];
  memset(ntagBuf, 0, sizeof(ntagBuf));
  int nPages = 0;

  for (int page = 0; page < NTAG_MAX_PAGES; page += 4) {
    uint8_t rbuf[18]; uint8_t sz = 18;
    if (rfid.MIFARE_Read(page, rbuf, &sz) != MFRC522::STATUS_OK) break;
    int n = min(4, NTAG_MAX_PAGES - page);
    memcpy(ntagBuf + page * 4, rbuf, n * 4);
    nPages = page + n;
  }
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();

  if (nPages < TT_MIN_READ_PAGES) return false;

  auto saveNtagRaw = [&]() {
    ntagWritePages = nPages;
    memcpy(ntagWriteBuf, ntagBuf, nPages * 4);
  };

  if (tryParseTigerTag(ntagBuf, nPages, t)) {
    // Save page data for later writing
    saveNtagRaw();
    t->valid = true; return true;
  }

  static NdefRecord ndefRecs[NDEF_MAX_RECORDS];
  int nRecs = ndefParseRecords(ntagBuf, nPages, ndefRecs, NDEF_MAX_RECORDS);
  if (nRecs > 0) {
    if (tryParseOpenSpool(ndefRecs, nRecs, t)) { saveNtagRaw(); t->valid = true; return true; }
    if (tryParseOpenTag3D(ndefRecs, nRecs, t)) { saveNtagRaw(); t->valid = true; return true; }
    if (tryParseSpoolEase(ndefRecs, nRecs, t)) { saveNtagRaw(); t->valid = true; return true; }
  }

  snprintf(t->filamentType, sizeof(t->filamentType), "Unknown NTAG");
  t->tagSource = TAG_SRC_UNKNOWN_NTAG;
  saveNtagRaw();
  t->valid = true;
  return true;
}

// ── Dispatch: detect card type, route to correct reader ───────
static bool rfidDetectAndReadTag(TagInfo* t) {
  DisplayPauseGuard _dpg;
  memset(t, 0, sizeof(TagInfo));
  t->valid = false;

  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial())
    return false;

  MFRC522::PICC_Type pt = rfid.PICC_GetType(rfid.uid.sak);

  if (pt == MFRC522::PICC_TYPE_MIFARE_UL) {
    int ul = min((int)rfid.uid.size, 4);
    memcpy(t->uid, rfid.uid.uidByte, ul);
    t->tagSource = TAG_SRC_UNKNOWN_NTAG;
    return rfidReadNTAGTag(t);
  }

  // Mifare Classic → Bambu Lab path.
  // Halt the current card and power-cycle the antenna so the card returns to
  // IDLE state.  rfidReadBambuTag() then does its own PICC_IsNewCardPresent +
  // PICC_ReadCardSerial — we must NOT call rfidReSelect() here because that
  // would fully re-select the card and leave it ACTIVE, causing the second
  // PICC_IsNewCardPresent() inside rfidReadBambuTag() to fail.
  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  rfid.PCD_AntennaOff();
  delay(30);   // card capacitor drains → IDLE state
  rfid.PCD_AntennaOn();
  delay(20);   // RF field stabilises, card powers up
  bool ok = rfidReadBambuTag(t);
  if (ok) t->tagSource = TAG_SRC_BAMBU;
  return ok;
}

// ── NTAG (Ultralight) page writer for TigerTag / OpenSpool ──────
// Writes pages 3..nPages-1 using MIFARE_Ultralight_Write,
static bool rfidWriteNTAGPages(const uint8_t* pageData, int nPages) {
  DisplayPauseGuard _dpg;
  // Page 3 is the factory Capability Container (CC). It is often OTP/locked
  // and must not be overwritten by TigerTag/Open* payload writes; start at
  // user memory page 4.
  for (int page = 4; page < nPages; page++) {
    byte buf[4];
    memcpy(buf, pageData + page * 4, 4);
    bool pageOk = false;
    for (int attempt = 0; attempt < 3 && !pageOk; attempt++) {
      if (rfid.MIFARE_Ultralight_Write(page, buf, 4) == MFRC522::STATUS_OK) {
        pageOk = true;
        break;
      }
      delay(4);
      // Some NTAG cards report an error although the page was written.
      uint8_t rbuf[18];
      uint8_t sz = sizeof(rbuf);
      if (rfid.MIFARE_Read(page, rbuf, &sz) == MFRC522::STATUS_OK &&
          memcmp(rbuf, buf, 4) == 0) {
        pageOk = true;
        break;
      }
    }
    if (!pageOk) {
      uint8_t rbuf[18];
      uint8_t sz = sizeof(rbuf);
      if (rfid.MIFARE_Read(page, rbuf, &sz) == MFRC522::STATUS_OK &&
          memcmp(rbuf, buf, 4) == 0) {
        pageOk = true;
      }
    }
    if (!pageOk) {
      DBGF("[NTAG] write page %d FAIL\n", page);
      return false;
    }
    delay(1);
  }
  delay(4);
  return true;
}

// ── TigerTag encoder: build binary page buffer ──────────────────
// Fills ntagWriteBuf[0..59] (pages 4-18) and sets ntagWritePages=19.
// All multi-byte values are big-endian as per TigerTag spec.
static void buildTigerTag(uint16_t matId, uint16_t brandId,
                           uint8_t asp1Id, uint8_t asp2Id,
                           uint8_t r, uint8_t g, uint8_t b,
                           uint16_t weightG, float diamMm,
                           uint16_t tMin, uint16_t tMax) {
  memset(ntagWriteBuf, 0, NTAG_MAX_PAGES * 4);
  int base = TT_USER_BYTE_START;  // page 4 → byte 16
  // Tag ID (4 bytes big-endian at user-data offset 0)
  uint32_t tagId = 0x5BF59264UL;
  ntagWriteBuf[base +  0] = (tagId >> 24) & 0xFF;
  ntagWriteBuf[base +  1] = (tagId >> 16) & 0xFF;
  ntagWriteBuf[base +  2] = (tagId >>  8) & 0xFF;
  ntagWriteBuf[base +  3] =  tagId        & 0xFF;
  // ID Product = 0xFFFFFFFF (standard TigerTag, not a catalogue product)
  ntagWriteBuf[base +  4] = 0xFF;
  ntagWriteBuf[base +  5] = 0xFF;
  ntagWriteBuf[base +  6] = 0xFF;
  ntagWriteBuf[base +  7] = 0xFF;
  // Material ID  (offset 8, uint16 big-endian)
  ntagWriteBuf[base +  8] = (matId >> 8) & 0xFF;
  ntagWriteBuf[base +  9] =  matId       & 0xFF;
  // Sub Type: two aspect IDs (offset 10-11); 0 = none
  ntagWriteBuf[base + 10] = asp1Id;
  ntagWriteBuf[base + 11] = asp2Id;
  // ID Type (offset 12): 0x8E = 142 = Filament
  ntagWriteBuf[base + 12] = 142;
  // Diameter (offset 13)
  ntagWriteBuf[base + 13] = (diamMm >= 2.85f) ? 221 : 56;
  // Brand ID (offset 14, uint16 big-endian)
  ntagWriteBuf[base + 14] = (brandId >> 8) & 0xFF;
  ntagWriteBuf[base + 15] =  brandId       & 0xFF;
  // Color 1 RGBA (offset 16-19)
  ntagWriteBuf[base + 16] = r;
  ntagWriteBuf[base + 17] = g;
  ntagWriteBuf[base + 18] = b;
  ntagWriteBuf[base + 19] = 0xFF;
  // Measure (offset 20-22, 3 bytes big-endian) + ID Unit (offset 23)
  ntagWriteBuf[base + 20] = (weightG >> 16) & 0xFF;
  ntagWriteBuf[base + 21] = (weightG >>  8) & 0xFF;
  ntagWriteBuf[base + 22] =  weightG        & 0xFF;
  ntagWriteBuf[base + 23] = 21;  // unit: 21 = g (spec id_measure_unit)
  // Temperatures (offset 24-31)
  ntagWriteBuf[base + 24] = (tMin >> 8) & 0xFF;
  ntagWriteBuf[base + 25] =  tMin       & 0xFF;
  ntagWriteBuf[base + 26] = (tMax >> 8) & 0xFF;
  ntagWriteBuf[base + 27] =  tMax       & 0xFF;
  ntagWriteBuf[base + 28] = 55;
  ntagWriteBuf[base + 29] = 6;
  ntagWriteBuf[base + 30] = 55;
  ntagWriteBuf[base + 31] = 60;
  // Measure Available (remaining quantity, offset 76-78) = full spool at write time
  ntagWriteBuf[base + 76] = (weightG >> 16) & 0xFF;
  ntagWriteBuf[base + 77] = (weightG >>  8) & 0xFF;
  ntagWriteBuf[base + 78] =  weightG        & 0xFF;
  ntagWriteBuf[base + 79] = 0x00;
  ntagWritePages = 24;
}

struct CatalogProduct {
  uint32_t id;
  uint16_t brandId, matId;
  uint8_t idType, asp1, asp2, unit;
  uint8_t colorR, colorG, colorB, colorA;
  uint32_t measure;
  uint16_t data1, data2, data3, data4, data5, data6, data7;
  char title[64];
  char brand[32];
  char material[24];
  // Extra TigerTag+ metadata used by the split catalog search filters.
  char series[40];
  char aspect1[24];
  char aspect2[24];
  char name[40];
  char colorHex[12];
  bool multiColor;
};

// TigerTag+ writer for an official product from the TigerTag catalogue.
// The product id is written from the catalogue (unsigned, so TigerTag+ but
// not "Certified"); all RFID_Data fields come from the catalogue entry.
static void buildTigerTagProduct(const CatalogProduct& p) {
  memset(ntagWriteBuf, 0, NTAG_MAX_PAGES * 4);
  int base = TT_USER_BYTE_START;
  uint32_t tagId = 0x5BF59264UL;
  ntagWriteBuf[base +  0] = (tagId >> 24) & 0xFF;
  ntagWriteBuf[base +  1] = (tagId >> 16) & 0xFF;
  ntagWriteBuf[base +  2] = (tagId >>  8) & 0xFF;
  ntagWriteBuf[base +  3] =  tagId        & 0xFF;
  // ID Product (catalogue product id -> TigerTag+)
  ntagWriteBuf[base +  4] = (p.id >> 24) & 0xFF;
  ntagWriteBuf[base +  5] = (p.id >> 16) & 0xFF;
  ntagWriteBuf[base +  6] = (p.id >>  8) & 0xFF;
  ntagWriteBuf[base +  7] =  p.id        & 0xFF;
  // Material, aspects, product type
  ntagWriteBuf[base +  8] = (p.matId >> 8) & 0xFF;
  ntagWriteBuf[base +  9] =  p.matId       & 0xFF;
  ntagWriteBuf[base + 10] = p.asp1;
  ntagWriteBuf[base + 11] = p.asp2;
  ntagWriteBuf[base + 12] = p.idType ? p.idType : 142;
  // Diameter id (data1), brand id
  ntagWriteBuf[base + 13] = p.data1 & 0xFF;
  ntagWriteBuf[base + 14] = (p.brandId >> 8) & 0xFF;
  ntagWriteBuf[base + 15] =  p.brandId       & 0xFF;
  // RGBA
  ntagWriteBuf[base + 16] = p.colorR;
  ntagWriteBuf[base + 17] = p.colorG;
  ntagWriteBuf[base + 18] = p.colorB;
  ntagWriteBuf[base + 19] = p.colorA ? p.colorA : 0xFF;
  // Measure + unit
  ntagWriteBuf[base + 20] = (p.measure >> 16) & 0xFF;
  ntagWriteBuf[base + 21] = (p.measure >>  8) & 0xFF;
  ntagWriteBuf[base + 22] =  p.measure        & 0xFF;
  ntagWriteBuf[base + 23] = p.unit ? p.unit : 21;
  // Temperatures / drying / bed (data2..data7)
  ntagWriteBuf[base + 24] = (p.data2 >> 8) & 0xFF;
  ntagWriteBuf[base + 25] =  p.data2       & 0xFF;
  ntagWriteBuf[base + 26] = (p.data3 >> 8) & 0xFF;
  ntagWriteBuf[base + 27] =  p.data3       & 0xFF;
  ntagWriteBuf[base + 28] = p.data4 & 0xFF;
  ntagWriteBuf[base + 29] = p.data5 & 0xFF;
  ntagWriteBuf[base + 30] = p.data6 & 0xFF;
  ntagWriteBuf[base + 31] = p.data7 & 0xFF;
  // Measure Available = full spool
  ntagWriteBuf[base + 76] = (p.measure >> 16) & 0xFF;
  ntagWriteBuf[base + 77] = (p.measure >>  8) & 0xFF;
  ntagWriteBuf[base + 78] =  p.measure        & 0xFF;
  ntagWriteBuf[base + 79] = 0x00;
  ntagWritePages = 24;
}

// ── OpenSpool NDEF encoder ─────────────────────────────────────
static void buildOpenSpool(const char* type, const char* brand,
                            uint8_t r, uint8_t g, uint8_t b,
                            uint16_t weightG, float diamMm,
                            uint16_t tMin, uint16_t tMax) {
  char hex[8];
  snprintf(hex, sizeof(hex), "%02X%02X%02X", r, g, b);
  char json[256];
  snprintf(json, sizeof(json),
    "{\"protocol\":\"openspool\",\"brand\":\"%s\",\"type\":\"%s\","
    "\"subtype\":\"\",\"color_hex\":\"%s\",\"diameter\":%.2f,"
    "\"weight\":%d,\"min_temp\":%d,\"max_temp\":%d}",
    brand, type, hex, diamMm, weightG, tMin, tMax);

  memset(ntagWriteBuf, 0, sizeof(ntagWriteBuf));
  int base = TT_USER_BYTE_START;
  // Page 3: Capability Container
  ntagWriteBuf[12] = 0xE1;  // NDEF magic
  ntagWriteBuf[13] = 0x10;  // version 1.0
  ntagWriteBuf[14] = 0x06;  // memory size / 8
  ntagWriteBuf[15] = 0x00;

  // Page 4+: TLV
  int jsonLen = strlen(json);
  if (base + 24 + jsonLen + 1 > (int)sizeof(ntagWriteBuf)) {
    // Never overflow the NTAG page buffer with an overlong JSON payload.
    ntagWritePages = 0;
    return;
  }
  int ndefLen = 1 + 1 + 1 + 19 + jsonLen;
  ntagWriteBuf[base + 0] = 0x03;
  if (ndefLen < 255) {
    ntagWriteBuf[base + 1] = (uint8_t)ndefLen;
    ntagWriteBuf[base + 2] = 0xD2;
    ntagWriteBuf[base + 3] = 19;
    ntagWriteBuf[base + 4] = (uint8_t)jsonLen;
    static const char kJsonMime[19] = "application/json";
    memcpy(ntagWriteBuf + base + 5, kJsonMime, 19);
    memcpy(ntagWriteBuf + base + 24, json, jsonLen);
    // TLV terminator
    int end = base + 2 + ndefLen;
    ntagWriteBuf[end] = 0xFE;
    ntagWritePages = (end + 4) / 4;  // round up to pages
  }
}

// ── OpenTag3D encoder ─────────────────────────────────────────
static void buildOpenTag3D(const char* matType, const char* brand,
                            uint8_t r, uint8_t g, uint8_t b,
                            uint16_t weightG, float diamMm,
                            uint16_t tMin, uint16_t tMax) {
  memset(ntagWriteBuf, 0, sizeof(ntagWriteBuf));
  // Page 3: Capability Container
  ntagWriteBuf[12] = 0xE1; ntagWriteBuf[13] = 0x10;
  ntagWriteBuf[14] = 0x06; ntagWriteBuf[15] = 0x00;

  // Build binary payload in a temp buffer
  uint8_t payload[112];
  memset(payload, 0, sizeof(payload));
  payload[0x00] = 0x03; payload[0x01] = 0xE8;

  // Split material into base + modifier (e.g. "PETG-GF" → base="PETG", mod="GF")
  char base[6] = {0}, mod[6] = {0};
  const char* dash = strrchr(matType, '-');
  if (dash) {
    int blen = min((int)(dash - matType), 5);
    memcpy(base, matType, blen);
    strncpy(mod, dash + 1, 5);
  } else {
    strncpy(base, matType, 5);
  }
  strncpy((char*)(payload + 0x02), base, 5);
  strncpy((char*)(payload + 0x07), mod, 5);
  strncpy((char*)(payload + 0x1B), brand, 16);
  payload[0x4B] = r; payload[0x4C] = g; payload[0x4D] = b; payload[0x4E] = 0xFF;
  uint16_t d = (uint16_t)(diamMm * 1000.0f);
  payload[0x5C] = (d >> 8) & 0xFF; payload[0x5D] = d & 0xFF;
  payload[0x5E] = (weightG >> 8) & 0xFF; payload[0x5F] = weightG & 0xFF;
  payload[0x60] = (uint8_t)(tMin / 5);
  payload[0x61] = (uint8_t)((tMax > 0 ? 55 : 0) / 5);
  payload[0x62] = 0x04; payload[0x63] = 0xD8;
  int payLen = 0x66;

  // Write TLV + NDEF at page 4 (byte 16)
  int ofs = TT_USER_BYTE_START;
  int ndefLen = 1 + 1 + 1 + 21 + payLen;
  ntagWriteBuf[ofs + 0] = 0x03;
  ntagWriteBuf[ofs + 1] = (uint8_t)ndefLen;
  int p = ofs + 2;
  ntagWriteBuf[p++] = 0xD2;       // NDEF SR record
  ntagWriteBuf[p++] = 21;         // type length
  ntagWriteBuf[p++] = (uint8_t)payLen;
  memcpy(ntagWriteBuf + p, "application/opentag3d", 21); p += 21;
  memcpy(ntagWriteBuf + p, payload, payLen); p += payLen;
  ntagWriteBuf[p] = 0xFE;  // terminator
  ntagWritePages = (p + 4) / 4;
}

// ──────────────────────────────────────────────────────────────
//  Gen1A ("Chinese magic card") backdoor support
//  These cards accept a special 0x40/0x43 unlock command that
//  bypasses all sector authentication, allowing direct block writes.
// ──────────────────────────────────────────────────────────────

/* Attempt the Gen1A unlock sequence on the currently-selected card.
   Sends 0x40 at 7-bit frame, then 0x43 at 8-bit frame.
   Returns true if the card acknowledges both (Gen1A detected).
   Safe to call on any card; a normal card will NAK/ignore → returns false. */
static bool gen1aUnlock() {
  DisplayPauseGuard _dpg;
  rfid.PCD_StopCrypto1();

  // Step 1 — 0x40 with 7-bit frame, no CRC
  {
    byte cmd     = 0x40;
    byte resp[4]; byte respLen = sizeof(resp);
    byte vBits   = 7;   // 7 significant bits in the first (only) byte
    auto s = rfid.PCD_TransceiveData(&cmd, 1, resp, &respLen, &vBits, 0, false);
    rfid.PCD_WriteRegister(MFRC522::BitFramingReg, 0x00); // always restore framing
    if (s != MFRC522::STATUS_OK) return false;
    if ((resp[0] & 0x0F) != 0x0A) return false;  // expect 4-bit MIFARE ACK
  }

  // Step 2 — 0x43 with 8-bit frame, no CRC
  {
    byte cmd     = 0x43;
    byte resp[4]; byte respLen = sizeof(resp);
    auto s = rfid.PCD_TransceiveData(&cmd, 1, resp, &respLen, nullptr, 0, false);
    if (s != MFRC522::STATUS_OK) return false;
    if ((resp[0] & 0x0F) != 0x0A) return false;
  }

  return true;  // card is now in Gen1A backdoor mode
}

/* Write one 16-byte block on a Gen1A-unlocked card (no auth required).
   Uses the standard MIFARE Write command — the card accepts it without auth
   because it is in backdoor mode. */
static bool gen1aWriteBlock(uint8_t blockAddr, const uint8_t* data16) {
  MFRC522::StatusCode s = rfid.MIFARE_Write(blockAddr, (byte*)data16, 16);
  return s == MFRC522::STATUS_OK;
}

/* Re-select the card after a failed magic-detection command that may have sent
   it back to IDLE/HALT state.  Halts, waits briefly, then re-polls.
   Returns true if the card is back in ACTIVE state with a valid UID. */
static bool rfidReSelect() {
  DisplayPauseGuard _dpg;
  // After PICC_HaltA() the card enters ISO14443A HALT state and only wakes
  // via WUPA (0x52), but PICC_IsNewCardPresent() sends REQA (0x26) which the
  // halted card ignores.  Cycling the RF field is the most reliable fix: it
  // power-cycles the card to IDLE so it responds to the next REQA normally.
  rfid.PCD_StopCrypto1();
  rfid.PCD_AntennaOff();
  delay(30);                        // card capacitor drains → IDLE state
  rfid.PCD_AntennaOn();
  delay(20);                        // RF field stabilises, card powers up
  for (uint8_t i = 0; i < 8; i++) {
    if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) return true;
    delay(25);                      // 8 × 25 ms = up to 200 ms total window
  }
  return false;
}

/* Send a raw ISO14443A command with CRC-A appended; check CRC of the reply.
   cmd / cmdLen : command bytes WITHOUT CRC.
   resp / respLen: caller buffer; *respLen = capacity on entry, bytes received on exit.
   Returns true on STATUS_OK (transceive + CRC check both passed). */
static bool rfidRawCmd(const uint8_t* cmd, uint8_t cmdLen,
                       uint8_t* resp, uint8_t* respLen) {
  if ((uint16_t)cmdLen + 2u > 32u) return false;
  uint8_t pkt[32];
  memcpy(pkt, cmd, cmdLen);
  byte crc[2];
  if (rfid.PCD_CalculateCRC(pkt, cmdLen, crc) != MFRC522::STATUS_OK) return false;
  pkt[cmdLen]     = crc[0];
  pkt[cmdLen + 1] = crc[1];
  rfid.PCD_StopCrypto1();
  MFRC522::StatusCode s = rfid.PCD_TransceiveData(
      pkt, cmdLen + 2, resp, respLen, nullptr, 0, true);
  return s == MFRC522::STATUS_OK;
}

// ──────────────────────────────────────────────────────────────
//  Gen3 ("APDU") magic card support
//  Gen3 cards accept an ISO7816-style APDU (90 F0 CC CC 10 <block0>)
//  after normal anticollision/select to write block 0, including the
//  UID.  No MIFARE auth required.  All other blocks use standard auth.
//  Detection is implicit — a non-Gen3 card will not return 90 00.
// ──────────────────────────────────────────────────────────────

/* Write block 0 on a Gen3 (APDU) card; also serves as detection.
   Command: CLA=90 INS=F0 P1=CC P2=CC Lc=10 <16-byte block 0>
   Returns true only if the card responds with status bytes 90 00. */
static bool gen3WriteBlock0(const uint8_t* block0) {
  DisplayPauseGuard _dpg;
  uint8_t cmd[21];
  cmd[0] = 0x90; cmd[1] = 0xF0; cmd[2] = 0xCC; cmd[3] = 0xCC; cmd[4] = 0x10;
  memcpy(cmd + 5, block0, 16);
  uint8_t resp[8]; uint8_t respLen = sizeof(resp);
  if (!rfidRawCmd(cmd, 21, resp, &respLen)) return false;
  // Expected: 90 00  (2 status bytes; CRC stripped by checkCRC=true)
  return respLen >= 2 && resp[0] == 0x90 && resp[1] == 0x00;
}

// ──────────────────────────────────────────────────────────────
//  Gen4 (GTU / GDM / USCUID "CF-command") magic card support
//  Protocol:  CF <password[4]> <cmd> [data]
//  Default password: 00 00 00 00
//    CC               – version probe  (response: 00 00 00 02 AA)
//    CD <blk> <16b>   – backdoor write any block, incl. block 0 / UID
// ──────────────────────────────────────────────────────────────

static const uint8_t GEN4_PW[4] = { 0x00, 0x00, 0x00, 0x00 };

/* Probe for a Gen4 card by sending version command CF <pw> CC.
   Genuine Gen4 response: 00 00 00 02 AA.
   Returns true if Gen4 detected. */
static bool gen4Detect() {
  DisplayPauseGuard _dpg;
  uint8_t cmd[6];
  cmd[0] = 0xCF;  memcpy(cmd + 1, GEN4_PW, 4);  cmd[5] = 0xCC;
  uint8_t resp[12]; uint8_t respLen = sizeof(resp);
  bool got = rfidRawCmd(cmd, 6, resp, &respLen);
  if (!got) {
    // Some GTU/GDM/USCUID variants answer with a raw/4-bit ACK or an odd CRC.
    // Retry the same CRC-A framed command and inspect the response ourselves.
    uint8_t pkt[8];
    memcpy(pkt, cmd, 6);
    byte crc[2];
    if (rfid.PCD_CalculateCRC(pkt, 6, crc) == MFRC522::STATUS_OK) {
      pkt[6] = crc[0]; pkt[7] = crc[1];
      uint8_t rl = sizeof(resp); uint8_t vBits = 0;
      MFRC522::StatusCode s = rfid.PCD_TransceiveData(
          pkt, 8, resp, &rl, &vBits, 0, false);
      if (s == MFRC522::STATUS_OK) { respLen = rl; got = true; }
    }
  }
  if (!got || respLen < 4) return false;
  // Genuine version reply starts with 00 00 00 <version> (e.g. 00 00 00 02 AA).
  if (resp[0] != 0x00 || resp[1] != 0x00 || resp[2] != 0x00) return false;
  if (resp[3] == 0x00 || resp[3] > 0x20) return false;
  return true;
}

/* Write one 16-byte block on a Gen4 card via CF <pw> CD <block> <data>.
   Gen4 ACK is a raw 4-bit MIFARE ACK (0x0A); CRC check may fail on it,
   so we first try with CRC-checked response then retry without CRC check. */
static bool gen4WriteBlock(uint8_t blockAddr, const uint8_t* data16) {
  uint8_t cmd[23];
  cmd[0] = 0xCF;  memcpy(cmd + 1, GEN4_PW, 4);
  cmd[5] = 0xCD;  cmd[6] = blockAddr;
  memcpy(cmd + 7, data16, 16);

  uint8_t resp[8]; uint8_t respLen = sizeof(resp);
  if (rfidRawCmd(cmd, 23, resp, &respLen)) return true;  // CRC-checked path OK

  // Retry without response CRC check — card may send raw 4-bit ACK (0x0A)
  uint8_t pkt[25];
  memcpy(pkt, cmd, 23);
  byte crc[2];
  if (rfid.PCD_CalculateCRC(pkt, 23, crc) != MFRC522::STATUS_OK) return false;
  pkt[23] = crc[0]; pkt[24] = crc[1];
  uint8_t respLen2 = sizeof(resp); uint8_t vBits = 0;
  MFRC522::StatusCode s = rfid.PCD_TransceiveData(
      pkt, 25, resp, &respLen2, &vBits, 0, false);
  return s == MFRC522::STATUS_OK && (resp[0] & 0x0F) == 0x0A;
}

/* Read the 20-byte GTU config block from a Gen4 card (CF <pw> C6).
   Returns true and fills cfg[20] on success. */
static bool gen4ReadConfig(uint8_t cfg[20]) {
  DisplayPauseGuard _dpg;
  uint8_t cmd[6];
  cmd[0] = 0xCF;  memcpy(cmd + 1, GEN4_PW, 4);  cmd[5] = 0xC6;
  uint8_t resp[24]; uint8_t respLen = sizeof(resp);
  if (!rfidRawCmd(cmd, 6, resp, &respLen)) return false;
  if (respLen < 20) return false;
  memcpy(cfg, resp, 20);
  return true;
}

/* Write the 20-byte GTU config block to a Gen4 card (CF <pw> F0 <cfg>).
   Returns true on success. */
static bool gen4WriteConfig(const uint8_t cfg[20]) {
  DisplayPauseGuard _dpg;
  uint8_t cmd[26];
  cmd[0] = 0xCF;  memcpy(cmd + 1, GEN4_PW, 4);  cmd[5] = 0xF0;
  memcpy(cmd + 6, cfg, 20);
  uint8_t resp[8]; uint8_t respLen = sizeof(resp);
  // Try CRC-checked response first
  if (rfidRawCmd(cmd, 26, resp, &respLen)) return true;
  // Retry without response CRC (card may ACK with raw 4-bit nibble)
  uint8_t pkt[28];
  memcpy(pkt, cmd, 26);
  byte crc[2];
  if (rfid.PCD_CalculateCRC(pkt, 26, crc) != MFRC522::STATUS_OK) return false;
  pkt[26] = crc[0]; pkt[27] = crc[1];
  uint8_t respLen2 = sizeof(resp); uint8_t vBits = 0;
  MFRC522::StatusCode s = rfid.PCD_TransceiveData(
      pkt, 28, resp, &respLen2, &vBits, 0, false);
  return s == MFRC522::STATUS_OK;
}

/* Seal a Gen4 card by setting GTU mode byte (cfg[0]) to 0x00.
   Mode 0x00 = magic-mode permanently disabled; card behaves as standard MIFARE.
   Reads current config, patches byte 0, writes back.
   Returns true on success. */
static bool gen4Seal() {
  DisplayPauseGuard _dpg;
  uint8_t cfg[20] = {};
  if (!gen4ReadConfig(cfg)) {
    DBGLN("[WRITE] Gen4 seal: config read failed");
    return false;
  }
  DBGF("[WRITE] Gen4 cfg[0] before seal: 0x%02X\n", cfg[0]);
  if (cfg[0] == 0x00) {
    DBGLN("[WRITE] Gen4 already sealed (mode=0x00)");
    return true;  // already sealed
  }
  cfg[0] = 0x00;  // disable magic mode permanently
  bool ok = gen4WriteConfig(cfg);
  DBGF("[WRITE] Gen4 seal write: %s\n", ok ? "OK" : "FAIL");
  return ok;
}

/* Unlock a previously sealed Gen4 card by restoring cfg[0] = 0x03 (magic always on).
   Returns true on success. */
static bool gen4Unlock() {
  DisplayPauseGuard _dpg;
  uint8_t cfg[20] = {};
  if (!gen4ReadConfig(cfg)) {
    DBGLN("[WRITE] Gen4 unlock: config read failed (card may be sealed)");
    return false;
  }
  DBGF("[WRITE] Gen4 cfg[0] before unlock: 0x%02X\n", cfg[0]);
  if (cfg[0] == 0x03) {
    DBGLN("[WRITE] Gen4 already unlocked (mode=0x03)");
    return true;  // already in magic-always-on mode
  }
  cfg[0] = 0x03;  // magic mode always enabled
  bool ok = gen4WriteConfig(cfg);
  DBGF("[WRITE] Gen4 unlock write: %s\n", ok ? "OK" : "FAIL");
  return ok;
}

/* Read the Gen4 GTU mode byte (cfg[0]).
   Returns the mode byte, or 0xFF on failure.
   Mode values:
     0x00 = magic permanently disabled (sealed)
     0x01 = magic disabled until power cycle
     0x02 = shadow mode
     0x03 = magic always on (factory default) */
static uint8_t gen4GetMode() {
  uint8_t cfg[20] = {};
  if (!gen4ReadConfig(cfg)) return 0xFF;
  return cfg[0];
}

/* Touch action menu for Gen4 Seal/Unlock/Skip.
   sel: 0=Skip, 1=Seal (0x00), 2=Unlock (0x03) */
// Gen4 / Gen2 action menu geometry (shared with the touch loops in screen_tagtool.h)
#define GEN4_MENU_X    150
#define GEN4_MENU_W    500
#define GEN4_MENU_Y    106
#define GEN4_MENU_H    68
#define GEN4_MENU_GAP  12
#define GEN2_MENU_X    150
#define GEN2_MENU_W    500
#define GEN2_MENU_Y    102
#define GEN2_MENU_H    58
#define GEN2_MENU_GAP  10

static void uiActionCaption(const char* text) {
  if (!text || !text[0]) return;
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BG);
  lcd.drawString(text, LCD_WIDTH / 2, 88);
}

static void drawGen4ActionMenu(int sel, const char* header, const char* info) {
  (void)sel;
  uiSetStatus("Tag Tool", COL_ACC);
  g_navTab = 4;
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader(header);
  uiActionCaption(info);
  static const char* opts[3] = { "Skip", "Seal", "Unlock" };
  static const uint8_t styles[3] = { UI_BTN_CARD, UI_BTN_PRIMARY, UI_BTN_DANGER };
  for (int i = 0; i < 3; i++) {
    int y = GEN4_MENU_Y + i * (GEN4_MENU_H + GEN4_MENU_GAP);
    uiButton(GEN4_MENU_X, y, GEN4_MENU_W, GEN4_MENU_H, opts[i], styles[i]);
  }
  drawFooter(); lcdUpdate();
}

// Flash a colour n times with 120 ms on / 120 ms off, then restore to `restoreR/G/B`
static void ledFlash(uint8_t r, uint8_t g, uint8_t b,
                      uint8_t flashes) {
  (void)r; (void)g; (void)b; (void)flashes;
}

// ──────────────────────────────────────────────────────────────
//  Gen2 (CUID/FUID) block-0 access-bit lock / unlock
// ──────────────────────────────────────────────────────────────
/* MIFARE Classic access-bit layout in the sector trailer (bytes 6-8):
   Byte 6: ~C2[3] ~C2[2] ~C2[1] ~C2[0] ~C1[3] ~C1[2] ~C1[1] ~C1[0]
   Byte 7:  C1[3]  C1[2]  C1[1]  C1[0] ~C3[3] ~C3[2] ~C3[1] ~C3[0]
   Byte 8:  C3[3]  C3[2]  C3[1]  C3[0]  C2[3]  C2[2]  C2[1]  C2[0]
   ab[0..2] maps to bytes 6-8 of the trailer block.
   blkInSec = 0..3 (0-2 = data blocks, 3 = trailer itself).

   Useful data-block access conditions:
     AC 000 (C1=0,C2=0,C3=0): R/W with Key A or B — default / unlocked
     AC 010 (C1=0,C2=1,C3=0): Read A|B, Write never — locked (read-only)  */

/* Decode the 3-bit access condition for block blkInSec (0-3). */
static uint8_t mfGetAC(const uint8_t ab[3], uint8_t blkInSec) {
  uint8_t c1 = (ab[1] >> (4 + blkInSec)) & 1;  // byte7 bit(4+n)
  uint8_t c2 = (ab[2] >>       blkInSec)  & 1;  // byte8 bit(n)
  uint8_t c3 = (ab[2] >> (4 + blkInSec)) & 1;  // byte8 bit(4+n)
  return (c3 << 2) | (c2 << 1) | c1;
}

/* Encode a 3-bit access condition (b0=C1,b1=C2,b2=C3) into ab[0..2]. */
static void mfSetAC(uint8_t ab[3], uint8_t blkInSec, uint8_t ac) {
  uint8_t c1 = (ac >> 0) & 1, c2 = (ac >> 1) & 1, c3 = (ac >> 2) & 1;
  uint8_t bit  = 1u <<      blkInSec;
  uint8_t bit4 = 1u << (4 + blkInSec);
  // byte 6: ~C2[n] at bit4, ~C1[n] at bit
  if (!c2) ab[0] |= bit4; else ab[0] &= (uint8_t)~bit4;
  if (!c1) ab[0] |= bit;  else ab[0] &= (uint8_t)~bit;
  // byte 7: C1[n] at bit4, ~C3[n] at bit
  if ( c1) ab[1] |= bit4; else ab[1] &= (uint8_t)~bit4;
  if (!c3) ab[1] |= bit;  else ab[1] &= (uint8_t)~bit;
  // byte 8: C3[n] at bit4, C2[n] at bit
  if ( c3) ab[2] |= bit4; else ab[2] &= (uint8_t)~bit4;
  if ( c2) ab[2] |= bit;  else ab[2] &= (uint8_t)~bit;
}

/* Return true if block 0 is writable (confirms Gen2 magic mode).
   Card must already be selected. Authenticates sector 0 and attempts
   writing the same block-0 bytes back; succeeds only on Gen2 cards. */
static bool gen2ProbeWritable(const uint8_t uid[4]) {
  DisplayPauseGuard _dpg;
  uint8_t kA[16][6], kB[16][6];
  bambuDeriveKeys(uid, kA, kB);
  MFRC522::MIFARE_Key mA, mB, mDef;
  memcpy(mA.keyByte, kA[0], 6);
  memcpy(mB.keyByte, kB[0], 6);
  memset(mDef.keyByte, 0xFF, 6);

  bool authed = tryAuth(3, &mB, false) || tryAuth(3, &mA, true)
             || tryAuth(3, &mDef, false) || tryAuth(3, &mDef, true);
  if (!authed) { DBGLN("[GEN2] probe: auth fail"); return false; }

  uint8_t blk[18]; uint8_t sz = 18;
  if (rfid.MIFARE_Read(0, blk, &sz) != MFRC522::STATUS_OK) {
    DBGLN("[GEN2] probe: read block 0 fail"); return false;
  }
  MFRC522::StatusCode ws = rfid.MIFARE_Write(0, blk, 16);
  DBGF("[GEN2] probe block 0 write: %s\n",
       ws == MFRC522::STATUS_OK ? "Gen2 OK" : "standard MIFARE (locked)");
  return ws == MFRC522::STATUS_OK;
}

/* Lock block 0 on a Gen2 card: sets sector-0 block-0 AC to 010 (read-only).
   Single auth session: read trailer, modify AC bits, write trailer, verify.
   Retry path: halt -> re-select -> re-auth -> write if first write fails. */
static bool gen2LockBlock0(const uint8_t uid[4]) {
  DisplayPauseGuard _dpg;
  uint8_t kA[16][6], kB[16][6];
  bambuDeriveKeys(uid, kA, kB);
  MFRC522::MIFARE_Key mA, mB, mDef;
  memcpy(mA.keyByte, kA[0], 6);
  memcpy(mB.keyByte, kB[0], 6);
  memset(mDef.keyByte, 0xFF, 6);

  // ── Auth once (Key B first – needed to write AC bits in most configs) ──
  bool authed = tryAuth(3, &mB, false) || tryAuth(3, &mA, true)
             || tryAuth(3, &mDef, false) || tryAuth(3, &mDef, true);
  if (!authed) { DBGLN("[GEN2] lock: auth fail"); return false; }

  uint8_t trailer[18]; uint8_t sz = 18;
  if (rfid.MIFARE_Read(3, trailer, &sz) != MFRC522::STATUS_OK) {
    DBGLN("[GEN2] lock: read trailer fail"); return false;
  }

  uint8_t ab[3] = { trailer[6], trailer[7], trailer[8] };
  uint8_t curAC = mfGetAC(ab, 0);
  DBGF("[GEN2] lock: block 0 AC before=%d\n", curAC);
  if (curAC == 0b010) { DBGLN("[GEN2] block 0 already locked"); return true; }

  mfSetAC(ab, 0, 0b010);  // read-only
  trailer[6] = ab[0]; trailer[7] = ab[1]; trailer[8] = ab[2];

  // ── Write trailer in the SAME auth session (no StopCrypto / re-auth) ──
  MFRC522::StatusCode ws = rfid.MIFARE_Write(3, trailer, 16);
  DBGF("[GEN2] lock trailer write (1st): %s\n", ws == MFRC522::STATUS_OK ? "OK" : "FAIL");

  // ── Retry: halt -> re-select -> re-auth -> write ───────────────────────
  if (ws != MFRC522::STATUS_OK) {
    rfid.PCD_StopCrypto1();
    rfid.PICC_HaltA();
    if (!rfidReSelect()) { DBGLN("[GEN2] lock: retry re-select fail"); return false; }
    authed = tryAuth(3, &mB, false) || tryAuth(3, &mA, true)
          || tryAuth(3, &mDef, false) || tryAuth(3, &mDef, true);
    if (!authed) { DBGLN("[GEN2] lock: retry auth fail"); return false; }
    ws = rfid.MIFARE_Write(3, trailer, 16);
    DBGF("[GEN2] lock trailer write (retry): %s\n", ws == MFRC522::STATUS_OK ? "OK" : "FAIL");
    if (ws != MFRC522::STATUS_OK) return false;
  }

  // ── Verify: re-read trailer and confirm AC actually changed ────────────
  uint8_t verify[18]; uint8_t vsz = 18;
  if (rfid.MIFARE_Read(3, verify, &vsz) != MFRC522::STATUS_OK) {
    DBGLN("[GEN2] lock: verify read fail"); return false;
  }
  uint8_t vab[3] = { verify[6], verify[7], verify[8] };
  uint8_t newAC = mfGetAC(vab, 0);
  DBGF("[GEN2] lock verify: block 0 AC after=%d\n", newAC);
  if (newAC != 0b010) {
    DBGLN("[GEN2] lock: AC not changed — trailer write was silently rejected");
    return false;
  }
  return true;
}

/* Unlock block 0 on a Gen2 card: restores AC to 000 (read-write).
   Single auth session: read trailer, modify AC bits, write trailer, verify.
   Retry path: halt -> re-select -> re-auth -> write if first write fails. */
static bool gen2UnlockBlock0(const uint8_t uid[4]) {
  DisplayPauseGuard _dpg;
  uint8_t kA[16][6], kB[16][6];
  bambuDeriveKeys(uid, kA, kB);
  MFRC522::MIFARE_Key mA, mB, mDef;
  memcpy(mA.keyByte, kA[0], 6);
  memcpy(mB.keyByte, kB[0], 6);
  memset(mDef.keyByte, 0xFF, 6);

  // ── Auth once (Key B first – needed to write AC bits in most configs) ──
  bool authed = tryAuth(3, &mB, false) || tryAuth(3, &mA, true)
             || tryAuth(3, &mDef, false) || tryAuth(3, &mDef, true);
  if (!authed) { DBGLN("[GEN2] unlock: auth fail"); return false; }

  uint8_t trailer[18]; uint8_t sz = 18;
  if (rfid.MIFARE_Read(3, trailer, &sz) != MFRC522::STATUS_OK) {
    DBGLN("[GEN2] unlock: read trailer fail"); return false;
  }

  uint8_t ab[3] = { trailer[6], trailer[7], trailer[8] };
  uint8_t curAC = mfGetAC(ab, 0);
  DBGF("[GEN2] unlock: block 0 AC before=%d\n", curAC);
  if (curAC == 0b000) { DBGLN("[GEN2] block 0 already unlocked"); return true; }

  mfSetAC(ab, 0, 0b000);  // fully accessible
  trailer[6] = ab[0]; trailer[7] = ab[1]; trailer[8] = ab[2];

  // ── Write trailer in the SAME auth session (no StopCrypto / re-auth) ──
  MFRC522::StatusCode ws = rfid.MIFARE_Write(3, trailer, 16);
  DBGF("[GEN2] unlock trailer write (1st): %s\n", ws == MFRC522::STATUS_OK ? "OK" : "FAIL");

  // ── Retry: halt -> re-select -> re-auth -> write ───────────────────────
  if (ws != MFRC522::STATUS_OK) {
    rfid.PCD_StopCrypto1();
    rfid.PICC_HaltA();
    if (!rfidReSelect()) { DBGLN("[GEN2] unlock: retry re-select fail"); return false; }
    authed = tryAuth(3, &mB, false) || tryAuth(3, &mA, true)
          || tryAuth(3, &mDef, false) || tryAuth(3, &mDef, true);
    if (!authed) { DBGLN("[GEN2] unlock: retry auth fail"); return false; }
    ws = rfid.MIFARE_Write(3, trailer, 16);
    DBGF("[GEN2] unlock trailer write (retry): %s\n", ws == MFRC522::STATUS_OK ? "OK" : "FAIL");
    if (ws != MFRC522::STATUS_OK) return false;
  }

  // ── Verify: re-read trailer and confirm AC actually changed ────────────
  uint8_t verify[18]; uint8_t vsz = 18;
  if (rfid.MIFARE_Read(3, verify, &vsz) != MFRC522::STATUS_OK) {
    DBGLN("[GEN2] unlock: verify read fail"); return false;
  }
  uint8_t vab[3] = { verify[6], verify[7], verify[8] };
  uint8_t newAC = mfGetAC(vab, 0);
  DBGF("[GEN2] unlock verify: block 0 AC after=%d\n", newAC);
  if (newAC != 0b000) {
    DBGLN("[GEN2] unlock: AC not changed — trailer write was silently rejected");
    return false;
  }
  return true;
}

/* Force a full trailer rewrite on a Gen2 card.
   Reads the card UID, derives Bambu keys from it, and writes sector 0 trailer
   with those keys + AC=000 (fully unlocked).  Tries:
     A. Immediate write after fresh auth (no prior I/O)
     B. Key A write after auth with Key A
     C. Key B write with full halt/re-select/retry loop
     D. Raw transceive fallback
   Verifies by re-reading AC bits. */
static bool gen2RepairTag(const uint8_t uid[4]) {
  DisplayPauseGuard _dpg;
  uint8_t kA[16][6], kB[16][6];
  bambuDeriveKeys(uid, kA, kB);
  MFRC522::MIFARE_Key mA, mB, mDef, mDefB;
  memcpy(mA.keyByte, kA[0], 6);
  memcpy(mB.keyByte, kB[0], 6);
  memset(mDef.keyByte,  0xFF, 6);
  memset(mDefB.keyByte, 0xFF, 6);

  // Build trailer: UID-derived keys + AC=000 for all blocks
  uint8_t trl[16];
  memcpy(trl,      kA[0], 6);
  memcpy(trl + 10, kB[0], 6);
  {
    uint8_t ab[3] = { 0xFF, 0x07, 0x80 };
    for (int b = 0; b < 4; b++) mfSetAC(ab, b, 0b000);
    trl[6] = ab[0]; trl[7] = ab[1]; trl[8] = ab[2];
  }

  // ── Helper: write trailer after fresh auth (no read in between) ──
  auto tryWrite = [&](bool useKeyB, const char* label) -> bool {
    MFRC522::StatusCode ws = rfid.MIFARE_Write(3, trl, 16);
    DBGF("[GEN2] repair %s write: %s\n", label,
         ws == MFRC522::STATUS_OK ? "OK" : "FAIL");
    if (ws == MFRC522::STATUS_OK) {
      // Verify: re-auth and re-read
      rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
      if (rfidReSelect() && (tryAuth(3, &mB, false) || tryAuth(3, &mA, true))) {
        uint8_t v[18]; uint8_t vsz = 18;
        if (rfid.MIFARE_Read(3, v, &vsz) == MFRC522::STATUS_OK) {
          uint8_t vab[3] = { v[6], v[7], v[8] };
          if (mfGetAC(vab, 0) == 0 && mfGetAC(vab, 1) == 0 && mfGetAC(vab, 2) == 0)
            return true;
        }
      }
    }
    return false;
  };

  // ── Attempt A: immediate write after fresh auth (no prior I/O) ──
  rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
  if (rfidReSelect()) {
    if (tryAuth(3, &mB, false) || tryAuth(3, &mDefB, false)) {
      if (tryWrite(true, "immediate B")) return true;
    }
    rfid.PCD_StopCrypto1();
    if (rfidReSelect() && (tryAuth(3, &mA, true) || tryAuth(3, &mDef, true))) {
      if (tryWrite(false, "immediate A")) return true;
    }
  }

  // ── Attempt B: Key A write (fast path for cards with permissive AC) ──
  rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
  if (rfidReSelect() && (tryAuth(3, &mA, true) || tryAuth(3, &mDef, true))) {
    if (tryWrite(false, "key A")) return true;
  }

  // ── Attempt C: Key B write with halt/re-select/retry loop ──
  for (int attempt = 0; attempt < 3; attempt++) {
    rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
    if (!rfidReSelect()) break;
    if ((tryAuth(3, &mB, false) || tryAuth(3, &mDefB, false)) && tryWrite(true, "key B"))
      return true;
  }

  // ── Attempt D: raw transceive as last resort ──
  rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
  if (rfidReSelect() && (tryAuth(3, &mB, false) || tryAuth(3, &mA, true))) {
    byte cmd[2] = { 0xA0, 0x03 };
    byte resp[4]; byte rlen = sizeof(resp);
    auto st = rfid.PCD_TransceiveData(cmd, 2, resp, &rlen, nullptr, 0, true);
    if (st == MFRC522::STATUS_OK && rlen >= 1 && resp[0] == 0x0A) {
      rlen = sizeof(resp);
      st = rfid.PCD_TransceiveData((byte*)trl, 16, resp, &rlen, nullptr, 0, true);
      if (st == MFRC522::STATUS_OK && rlen >= 1 && resp[0] == 0x0A) {
        DBGLN("[GEN2] repair: raw transceive OK");
        // Raw write gives no verification — assume it worked
        return true;
      }
    }
  }

  DBGLN("[GEN2] repair: all attempts FAILED");
  return false;
}

/* Touch action menu for Gen2 lock/unlock/repair.
   sel: 0=Skip  1=Repair Tag  2=Lock Block 0  3=Unlock Block 0 */
static void drawGen2ActionMenu(int sel, const char* header, const char* info) {
  (void)sel;
  uiSetStatus("Tag Tool", COL_ACC);
  g_navTab = 4;
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader(header);
  uiActionCaption(info);
  static const char* OPTS[] = { "Skip", "Repair Tag", "Lock Block 0", "Unlock Block 0" };
  static const uint8_t styles[4] = { UI_BTN_CARD, UI_BTN_PRIMARY, UI_BTN_CARD, UI_BTN_PRIMARY };
  for (int i = 0; i < 4; i++) {
    int y = GEN2_MENU_Y + i * (GEN2_MENU_H + GEN2_MENU_GAP);
    uiButton(GEN2_MENU_X, y, GEN2_MENU_W, GEN2_MENU_H, OPTS[i], styles[i]);
  }
  drawFooter(); lcdUpdate();
}

/* Write a 1024-byte dump to a card.
   Card-type detection order:
     1. Gen1A  – responds to 0x40/0x43 backdoor; all 64 blocks written verbatim
                 (block 0 / UID overwritten; trailer keys verbatim from dump).
     2. Gen4   – GTU / GDM / USCUID; responds to CF 00000000 CC version probe;
                 all 64 blocks written verbatim via CF <pw> CD backdoor commands.
     3. Gen3   – APDU-based; block 0 written via 90 F0 CC CC 10 APDU;
                 blocks 1-63 via 3-key auth; trailers use dump-UID-derived keys.
     4. Gen2   – standard MIFARE (CUID/FUID); block 0 writable after normal auth;
                 detected implicitly during sector 0 write; trailers re-keyed.
     5. Normal MIFARE – block 0 is hardware-locked; written with 3-key strategy,
                 trailer keys rewritten using dest-UID-derived keys.

   3-key normal-auth priority per sector:
     1. 0xFF…FF  (factory-blank card)
     2. Key derived from the DESTINATION card's own UID  (previously Bambu-keyed)
     3. Key A embedded in the dump  (source-UID key, last resort)

   Trailer blocks are written with keys derived from the DESTINATION card UID
   so the Bambu printer can authenticate the tag correctly after writing.

   Returns the number of sectors successfully written (0 = total failure). */
int rfidWriteDump(const uint8_t* buf, bool /*isMagicCard — now auto-detected via Gen1A*/) {
  DisplayPauseGuard _dpg;
  // ── Card select ──────────────────────────────────────────────────────────
  if (!rfid.PICC_IsNewCardPresent()) { delay(18); }
  if (!rfid.PICC_ReadCardSerial())   { delay(18); }

  if (!rfid.PICC_IsNewCardPresent()) {
    DBGLN("[WRITE] PICC_IsNewCardPresent FAIL");
    return 0;
  }
  DBGLN("[WRITE] PICC_IsNewCardPresent OK");

  if (!rfid.PICC_ReadCardSerial()) {
    DBGLN("[WRITE] PICC_ReadCardSerial FAIL");
    return 0;
  }
  DBGLN("[WRITE] PICC_ReadCardSerial OK");

  // ── Read destination UID ─────────────────────────────────────────────────
  uint8_t destUID[4];
  memcpy(destUID, rfid.uid.uidByte, 4);
  DBGF("[WRITE] Dest UID: %02X %02X %02X %02X\n",
       destUID[0], destUID[1], destUID[2], destUID[3]);

  // ── Auto-detect card type ────────────────────────────────────────────────────────
  //  Detection order: Gen1A → Gen4 → Gen3 → Gen2 (implicit) → standard MIFARE
  bool isGen1A = gen1aUnlock();
  if (isGen1A) {
    DBGLN("[WRITE] Gen1A magic card detected — bypassing auth (backdoor write)");
  } else {
    // Re-select after Gen1A probe: the 0x40/0x43 commands may have confused the card
    // into HALT or IDLE state, which makes all subsequent auth attempts fail even
    // with correct keys. Antenna power-cycle forces the card back to IDLE.
    DBGLN("[WRITE] Gen1A probe failed — re-selecting card");
    if (!rfidReSelect()) {
      DBGLN("[WRITE] Re-select after Gen1A — card removed");
      rfid.PICC_HaltA();
      rfid.PCD_StopCrypto1();
      return 0;
    }
  }

  bool isGen4    = false;  // GTU / GDM / USCUID CF-command cards
  bool isGen3    = false;  // APDU block-0-writable cards
  bool isGen2    = false;  // detected implicitly during sector 0 normal-auth write
  int  sectorsOk = 0;
  bool reAssemble = false;

  // ── Gen1A path: write all 64 blocks verbatim ─────────────────────────────
  //  Block 0 (UID) written; trailer keys kept verbatim from dump.
  if (isGen1A) {
    for (int sec = 0; sec < NUM_SECTORS; sec++) {
      bool sectorOk = true;
      for (int b = 0; b < BLOCKS_PER_SECTOR; b++) {
        int addr = sec * BLOCKS_PER_SECTOR + b;
        bool ok = gen1aWriteBlock(addr, buf + addr * BYTES_PER_BLOCK);
        DBGF("[WRITE]   blk %02d -> %s\n", addr, ok ? "OK" : "FAIL");
        if (!ok) sectorOk = false;
      }
      DBGF("[WRITE] sector %02d -> %s\n", sec, sectorOk ? "OK" : "FAIL");
      if (sectorOk) sectorsOk++;
      if (g_writeSectorCb) g_writeSectorCb(sec + 1, NUM_SECTORS);
    }

  // ── Gen4 / Gen3 / Gen2 / Normal path ──────────────────────────────────────
  } else {

    // ── Gen4 probe (CF 00000000 CC version command) ─────────────────────
    //  Non-Gen4 MIFARE cards may be confused by the CF command → re-select.
    isGen4 = gen4Detect();
    if (isGen4) {
      DBGLN("[WRITE] Gen4 (GTU/GDM/USCUID) magic card detected — CF backdoor write");
    } else {
      rfidReSelect();  // restore ACTIVE state after failed Gen4 probe
    }

    if (isGen4) {
      // ── Gen4 path: write all 64 blocks via CF CD commands ────────────────
      for (int sec = 0; sec < NUM_SECTORS; sec++) {
        bool sectorOk = true;
        for (int b = 0; b < BLOCKS_PER_SECTOR; b++) {
          int addr = sec * BLOCKS_PER_SECTOR + b;
          bool ok = gen4WriteBlock(addr, buf + addr * BYTES_PER_BLOCK);
          DBGF("[WRITE]   blk %02d -> %s\n", addr, ok ? "OK" : "FAIL");
          if (!ok) sectorOk = false;
        }
        DBGF("[WRITE] sector %02d -> %s\n", sec, sectorOk ? "OK" : "FAIL");
        if (sectorOk) sectorsOk++;
        if (g_writeSectorCb) g_writeSectorCb(sec + 1, NUM_SECTORS);
      }

      // ── Gen4 seal/unlock prompt (only if all sectors written successfully) ─
      if (sectorsOk == NUM_SECTORS) {
        // 3-option mini-menu: 0=Skip, 1=Seal, 2=Unlock
        int g4sel = 0;
        drawGen4ActionMenu(g4sel, "Write Tag", "");
        unsigned long t0 = millis();
        bool confirmed = false;
        while (millis() - t0 < 20000) {
          httpServer.handleClient();
          int tx, ty;
          if (touchGet(&tx, &ty)) {
            int bw = 350, bh = 80, gap = 16, startY = 80;
            int bx = (LCD_WIDTH - bw) / 2;
            for (int i = 0; i < 3; i++) {
              int by = startY + i * (bh + gap);
              if (tx >= bx && tx <= bx + bw && ty >= by && ty <= by + bh)
                { g4sel = i; confirmed = true; break; }
            }
            if (confirmed) break;
          }
          delay(10);
        }
        if (confirmed && g4sel != 0) {
          if (g4sel == 1) {
            showStatus("Write Tag\nGen4\n\nSealing...");
            bool ok = gen4Seal();
            DBGF("[WRITE] Gen4 seal: %s\n", ok ? "OK" : "FAIL");
            if (ok) { showStatus("Write Tag\nGen4 Sealed!\nMagic mode OFF\nStandard MIFARE"); ledFlash(0, 255, 0, 2); }
            else    { showStatus("Write Tag\nGen4 Seal FAIL"); ledFlash(255, 0, 0, 2); }
          } else {  // g4sel == 2
            showStatus("Write Tag\nGen4\n\nUnlocking...");
            bool ok = gen4Unlock();
            DBGF("[WRITE] Gen4 unlock: %s\n", ok ? "OK" : "FAIL");
            if (ok) { showStatus("Write Tag\nGen4 Unlocked!\nMagic mode ON"); ledFlash(0, 255, 0, 2); }
            else    { showStatus("Write Tag\nGen4 Unlock FAIL"); ledFlash(255, 0, 0, 2); }
          }
          t0 = millis();
          while (millis() - t0 < 8000) {
            httpServer.handleClient();
            if (touchPoll()) break;
            delay(10);
          }
        } else {
          DBGLN("[WRITE] Gen4 action skipped");
        }
      }

    } else {
      // ── Gen3 probe: APDU 90 F0 CC CC 10 <block0> ────────────────────────
      //  Detection and block-0 write are the same operation; non-Gen3 cards
      //  will not respond 90 00, and may need re-select afterwards.
      isGen3 = gen3WriteBlock0(buf);  // buf[0..15] = block 0 data
      if (isGen3) {
        DBGLN("[WRITE] Gen3 (APDU) magic card detected — block 0 (UID) written via APDU");
      }
      // Re-select always: Gen3 success changes UID; failure may confuse card
      if (!rfidReSelect()) {
        DBGLN("[WRITE] Re-select failed after Gen3 probe — card removed?");
        return 0;
      }

      // Derive trailer keys from the EFFECTIVE card UID:
      //   Gen3: dump UID is now the card's UID   → use buf[0..3]
      //   Gen2: UID changes on first block-0 write → re-derived inline below
      //   Standard: card UID unchanged             → use original destUID
      uint8_t effectiveUID[4];
      memcpy(effectiveUID, isGen3 ? buf : destUID, 4);

      uint8_t keysDestA[16][6], keysDestB[16][6];
      bambuDeriveKeys(effectiveUID, keysDestA, keysDestB);
      DBGLN("[WRITE] Destination key derivation complete.");

      // keysOrigA/B: Bambu-derived keys from the ORIGINAL card UID (destUID).
      // For Gen2 overwrite: after block-0 write changes the UID, keysDestA/B
      // are re-derived from the dump UID. keysOrigA/B retains the OLD UID keys
      // so that sectors 1-15 on a previously-Bambu-written card can be authed.
      uint8_t keysOrigA[16][6], keysOrigB[16][6];
      bambuDeriveKeys(destUID, keysOrigA, keysOrigB);

      MFRC522::MIFARE_Key kDef;
      memset(kDef.keyByte, 0xFF, 6);

      // ── Pre-loop Gen2 probe (sector 0, factory keys only) ────────────
      // Fresh Gen2 magic cards have factory keys (0xFF×6).  If we can auth
      // with factory Key B and write block 0, the card is Gen2 — do the UID
      // swap now so the trailer write below uses correct keys for the new UID.
      // Re-used Gen2 cards (trailer already written) will fail here (old UID
      // keys differ from factory) and fall through to the sector 0 loop.
      {
        MFRC522::MIFARE_Key probekDefB;
        memset(probekDefB.keyByte, 0xFF, 6);
        if (tryAuth(3, &probekDefB, false)) {
          MFRC522::StatusCode ws = rfid.MIFARE_Write(0, (uint8_t*)(buf), BYTES_PER_BLOCK);
          rfid.PCD_StopCrypto1();
          if (ws == MFRC522::STATUS_OK) {
            DBGLN("[WRITE] Gen2 detected — factory auth + block 0 write OK");
            isGen2 = true;
            bambuDeriveKeys(buf, keysDestA, keysDestB);
            if (!rfidReSelect()) {
              DBGLN("[WRITE] Gen2 re-select: card lost, continuing");
            }
          }
        } else {
          DBGLN("[WRITE] Gen2 probe: factory auth FAIL — not fresh Gen2");
        }
      }

      for (int sec = 0; sec < NUM_SECTORS; sec++) {
        int trailerBlk = sec * BLOCKS_PER_SECTOR + 3;

        // Assemble all candidate keys for this sector
        MFRC522::MIFARE_Key kDA, kDB, kOA, kOB, kDpA, kDpB, kDefB;
        memcpy(kDA.keyByte,   keysDestA[sec], 6);                           // Key A new/dump UID
        memcpy(kDB.keyByte,   keysDestB[sec], 6);                           // Key B new/dump UID
        memcpy(kOA.keyByte,   keysOrigA[sec], 6);                           // Key A original card UID
        memcpy(kOB.keyByte,   keysOrigB[sec], 6);                           // Key B original card UID
        memcpy(kDpA.keyByte,  buf + trailerBlk * BYTES_PER_BLOCK,      6);  // Key A from dump trailer
        memcpy(kDpB.keyByte,  buf + trailerBlk * BYTES_PER_BLOCK + 10, 6);  // Key B from dump trailer
        memset(kDefB.keyByte, 0xFF, 6);

        bool sectorOk = true;

        // ── Pass 1: write trailer ───────────────────────────────────────
        // Try Key A then Key B variants.  If auth succeeds with Key A
        // but the write is rejected, the card's AC bits restrict trailer
        // writes to Key B — retry with Key B (or vice versa).
        bool trlWritten = false;
        bool trlAuthed = tryAuth(trailerBlk, &kDef, true)     // Key A 0xFF×6 (factory)
                      || tryAuth(trailerBlk, &kDefB, false)   // Key B 0xFF×6 (factory)
                      || tryAuth(trailerBlk, &kOA,  true)     // Key A original card UID
                      || tryAuth(trailerBlk, &kOB,  false)    // Key B original card UID
                      || tryAuth(trailerBlk, &kDA,  true)     // Key A new dump UID
                      || tryAuth(trailerBlk, &kDB,  false)    // Key B new dump UID
                      || tryAuth(trailerBlk, &kDpA, true)     // Key A from dump file
                      || tryAuth(trailerBlk, &kDpB, false);   // Key B from dump file

        DBGF("[WRITE] sector %02d trailer auth (A+B) -> %s\n", sec, trlAuthed ? "OK" : "FAIL");

        if (trlAuthed) {
          uint8_t trlBuf[16];
          memcpy(trlBuf,      keysDestA[sec], 6);
          memcpy(trlBuf + 6,  buf + trailerBlk * BYTES_PER_BLOCK + 6, 4);
          memcpy(trlBuf + 10, keysDestB[sec], 6);
          // Dump data blocks typically have AC=010 (read-only, Key B) while
          // the trailer block often requires Key B to write.  Unlock ALL four
          // blocks (0-3) to AC=000 (read/write with Key A|B) so the data
          // pass below works and future overwrites can use the simpler Key-A
          // auth path on Gen2 cards.
          {
            uint8_t ab[3] = { trlBuf[6], trlBuf[7], trlBuf[8] };
            for (int b = 0; b < 4; b++) mfSetAC(ab, b, 0b000);
            trlBuf[6] = ab[0]; trlBuf[7] = ab[1]; trlBuf[8] = ab[2];
          }
          MFRC522::StatusCode ts = rfid.MIFARE_Write(trailerBlk, trlBuf, BYTES_PER_BLOCK);
          DBGF("[WRITE]   trailer blk %02d (Key-A auth) -> %s\n", trailerBlk,
               ts == MFRC522::STATUS_OK ? "OK" : "FAIL");
          if (ts == MFRC522::STATUS_OK) {
            trlWritten = true;
          } else {
            // Key A lacked write permission — retry with Key B
            rfid.PCD_StopCrypto1();
            bool keyBAuth = tryAuth(trailerBlk, &kDefB, false)
                         || tryAuth(trailerBlk, &kOB,   false)
                         || tryAuth(trailerBlk, &kDB,   false)
                         || tryAuth(trailerBlk, &kDpB,  false);
            if (keyBAuth) {
              ts = rfid.MIFARE_Write(trailerBlk, trlBuf, BYTES_PER_BLOCK);
              DBGF("[WRITE]   trailer blk %02d (Key-B auth) -> %s\n", trailerBlk,
                   ts == MFRC522::STATUS_OK ? "OK" : "FAIL");
              if (ts == MFRC522::STATUS_OK) trlWritten = true;
            }
          }
          rfid.PCD_StopCrypto1();
        }
        if (!trlWritten) sectorOk = false;

        // ── Pass 2: write data blocks ────────────────────────────────────────
        // After the trailer write the card should have NEW keys → try new
        // Key B first.  But on re-used Gen2 cards the trailer write silently
        // fails and the OLD keys remain.  We detect this: if kDB fails but
        // kOB works, the card is in "legacy keys" mode and we skip the UID
        // change (block 0 write) for sector 0 to avoid UID/keys mismatch.
        bool usingDestKeys = false;  // true = new dump keys committed
        bool datAuthed = tryAuth(trailerBlk, &kDB,   false)  // Key B new dump UID
                      || tryAuth(trailerBlk, &kOB,   false)  // Key B original card UID
                      || tryAuth(trailerBlk, &kDefB, false)  // Key B 0xFF×6
                      || tryAuth(trailerBlk, &kDpB,  false)  // Key B from dump file
                      || tryAuth(trailerBlk, &kDef,  true)   // Key A 0xFF×6 fallback
                      || tryAuth(trailerBlk, &kOA,   true)   // Key A original card UID
                      || tryAuth(trailerBlk, &kDA,   true);  // Key A new dump UID

        // Detect whether the trailer commit actually changed keys.
        // If kDB works the trailer was committed (fresh Gen2 or normal MIFARE).
        // If only kOB works the Gen2 card rejected the trailer write — we skip
        // the UID change to avoid leaving the card with mismatched UID/keys.
        if (sec == 0 && !isGen2 && datAuthed) {
          rfid.PCD_StopCrypto1();
          usingDestKeys = tryAuth(trailerBlk, &kDB, false);

          if (usingDestKeys) {
            MFRC522::StatusCode ws = rfid.MIFARE_Write(0, (uint8_t*)(buf), BYTES_PER_BLOCK);
            rfid.PCD_StopCrypto1();
            if (ws == MFRC522::STATUS_OK) {
              DBGLN("[WRITE] Gen2 detected — UID changed after successful trailer");
              isGen2 = true;
              bambuDeriveKeys(buf, keysDestA, keysDestB);
              if (!rfidReSelect()) {
                DBGLN("[WRITE] Gen2 re-select: card lost, aborting");
                break;
              }
              reAssemble = true;
            }
          } else {
            DBGLN("[WRITE] Gen2 card rejects trailer write — keeping original UID");
          }

          // Re-auth: after Gen2 re-select the card has new UID; after legacy
          // skip we're still authed with kOB.  Either way, auth state is lost
          // after the stop/re-select above.
          MFRC522::MIFARE_Key *keyOrder[] = { &kDB, &kOB, &kDefB, &kDpB,
                                               &kDef, &kOA, &kDA };
          datAuthed = false;
          for (int ki = 0; ki < 7; ki++) {
            bool isKeyA = (ki >= 4);
            if (tryAuth(trailerBlk, keyOrder[ki], isKeyA)) {
              datAuthed = true; break;
            }
          }
        }

        DBGF("[WRITE] sector %02d data auth -> %s\n", sec, datAuthed ? "OK" : "FAIL");

        if (datAuthed) {
          for (int b = 0; b < 3; b++) {
            int addr = sec * BLOCKS_PER_SECTOR + b;
            if (addr == 0) {
              if (isGen2) {
                DBGLN("[WRITE]   blk 00 -> already written via Gen2, skipping");
              } else {
                DBGLN("[WRITE]   blk 00 -> read-only (standard MIFARE, skipping)");
              }
              continue;
            }
            MFRC522::StatusCode ws = rfid.MIFARE_Write(
              addr, (uint8_t*)(buf + addr * BYTES_PER_BLOCK), BYTES_PER_BLOCK);
            DBGF("[WRITE]   blk %02d -> %s\n", addr,
                 ws == MFRC522::STATUS_OK ? "OK" : "FAIL");
            if (ws != MFRC522::STATUS_OK) sectorOk = false;
          }
          rfid.PCD_StopCrypto1();
        } else {
          sectorOk = false;
        }

        if (sectorOk) sectorsOk++;
        if (g_writeSectorCb) g_writeSectorCb(sec + 1, NUM_SECTORS);

        // ── Gen2 post-sector-0 re-select ─────────────────────────────────────
        if (sec == 0 && isGen2 && reAssemble) {
          if (!rfidReSelect()) {
            DBGLN("[WRITE] Gen2 re-select after block 0 failed — aborting");
            break;
          }
          DBGLN("[WRITE] Gen2 re-select OK — reader now sees new UID");
        }
      }
    }
  }

  rfid.PICC_HaltA();
  rfid.PCD_StopCrypto1();
  const char* cardType = isGen1A ? "Gen1A" : isGen4 ? "Gen4"
                       : isGen3  ? "Gen3"  : isGen2  ? "Gen2" : "standard MIFARE";
  DBGF("[WRITE] %d/%d sectors written OK  [card type: %s]\n",
       sectorsOk, NUM_SECTORS, cardType);
  return sectorsOk;
}

// ──────────────────────────────────────────────────────────────
//  Touchscreen / display helpers
// ──────────────────────────────────────────────────────────────

// ── Backlight / screensaver (SpoolBuddy-style: awake -> dim -> sleep) ──
enum ScreenPower : uint8_t { SCREEN_AWAKE = 0, SCREEN_DIM, SCREEN_SLEEP };
static int g_dimTimeoutMin = DEFAULT_DIM_TIMEOUT_MIN;
static int g_sleepTimeoutMin = DEFAULT_SLEEP_TIMEOUT_MIN;
static ScreenPower g_screenPower = SCREEN_AWAKE;
static uint32_t g_lastActivityMs = 0;
static bool g_backlightPwm = false;
static bool g_wakeSwallow = false;

static void backlightWrite(uint8_t duty) {
  if (g_backlightPwm) ledcWrite(BACKLIGHT_CHANNEL, duty);
  else digitalWrite(PIN_BACKLIGHT, duty > 0 ? HIGH : LOW);
}

static void backlightBegin() {
  // GPIO was held HIGH early in setup so the panel lights immediately during
  // lcd.init(); switch it over to PWM now for dimming/sleep.
  ledcSetup(BACKLIGHT_CHANNEL, BACKLIGHT_PWM_HZ, 8);
  ledcAttachPin(PIN_BACKLIGHT, BACKLIGHT_CHANNEL);
  g_backlightPwm = true;
  backlightWrite(255);
}

static void screensaverLoad() {
  DisplayPauseGuard _dpg;
  prefs.begin("display", true);
  int dim = prefs.getInt("dim_min", DEFAULT_DIM_TIMEOUT_MIN);
  int sleep = prefs.getInt("sleep_min", DEFAULT_SLEEP_TIMEOUT_MIN);
  prefs.end();
  if (dim < 0 || dim > 1440) dim = DEFAULT_DIM_TIMEOUT_MIN;
  if (sleep < 0 || sleep > 1440) sleep = DEFAULT_SLEEP_TIMEOUT_MIN;
  g_dimTimeoutMin = dim;
  g_sleepTimeoutMin = sleep;
  g_screenPower = SCREEN_AWAKE;
  g_lastActivityMs = millis();
}

static void screensaverSave() {
  DisplayPauseGuard _dpg;
  prefs.begin("display", false);
  prefs.putInt("dim_min", g_dimTimeoutMin);
  prefs.putInt("sleep_min", g_sleepTimeoutMin);
  prefs.end();
}

static uint32_t screensaverTimeoutMs(int minutes) {
  if (minutes <= 0) return UINT32_MAX;
  uint64_t ms = (uint64_t)minutes * 60000ULL;
  return ms > 0xFFFFFFFFULL ? UINT32_MAX : (uint32_t)ms;
}

static void screensaverApplyPower(ScreenPower p) {
  if (p == g_screenPower) return;
  g_screenPower = p;
  uint8_t duty = 255;
  if (p == SCREEN_DIM) duty = (uint8_t)((BACKLIGHT_DIM_PCT * 255) / 100);
  else if (p == SCREEN_SLEEP) duty = 0;
  backlightWrite(duty);
}

static void screensaverTick() {
  uint32_t inactive = millis() - g_lastActivityMs;
  uint32_t sleepAfter = screensaverTimeoutMs(g_sleepTimeoutMin);
  uint32_t dimAfter = screensaverTimeoutMs(g_dimTimeoutMin);
  ScreenPower want = SCREEN_AWAKE;
  if (sleepAfter != UINT32_MAX && inactive >= sleepAfter) want = SCREEN_SLEEP;
  else if (dimAfter != UINT32_MAX && inactive >= dimAfter) want = SCREEN_DIM;
  if (want != g_screenPower) screensaverApplyPower(want);
}

static void screensaverNoteActivity() {
  g_lastActivityMs = millis();
  if (g_screenPower != SCREEN_AWAKE) screensaverApplyPower(SCREEN_AWAKE);
}

static void screensaverWakeFromTouch() {
  g_lastActivityMs = millis();
  g_screenPower = SCREEN_AWAKE;
  backlightWrite(255);
  // Absorb this whole touch until the finger lifts so the tap that wakes
  // the screen cannot trigger a button underneath.
  g_wakeSwallow = true;
}

static int screensaverDimTimeoutMin() { return g_dimTimeoutMin; }
static int screensaverSleepTimeoutMin() { return g_sleepTimeoutMin; }

static void screensaverSetTimeouts(int dim, int sleep) {
  g_dimTimeoutMin = dim;
  g_sleepTimeoutMin = sleep;
  screensaverSave();
  screensaverNoteActivity();
  screensaverTick();
}

static bool touchPoll() { int tx, ty; return touchGet(&tx, &ty); }
static bool touchCalLoad(uint16_t* params) {
  DisplayPauseGuard _dpg;
  prefs.begin("touch", true);
  bool ok = prefs.getBytes("cal", params, 16) == 16;
  prefs.end();
  return ok;
}
static void touchCalSave(uint16_t* params) {
  DisplayPauseGuard _dpg;
  prefs.begin("touch", false);
  prefs.putBytes("cal", params, 16);
  prefs.end();
}
static bool touchGet(int* tx, int* ty) {
  screensaverTick();
  lgfx::touch_point_t tp;
  if (!lcd.getTouch(&tp, 1)) {
    g_wakeSwallow = false;   // finger lifted: next tap acts normally
    return false;
  }
  // Touching a dimmed/sleeping screen only wakes it and is swallowed until
  // the finger lifts (SpoolBuddy's wake guard behaviour).
  if (g_wakeSwallow) {
    g_lastActivityMs = millis();
    return false;
  }
  if (g_screenPower != SCREEN_AWAKE) {
    screensaverWakeFromTouch();
    return false;
  }
  g_lastActivityMs = millis();
  if (tx) *tx = tp.x;
  if (ty) *ty = tp.y;
  return true;
}
// ── SpoolBuddy-style drawing primitives (dark cards, green accents) ──
static void uiSetStatus(const char* text, uint16_t tone) {
  if (!text) text = "";
  strncpy(g_statusText, text, sizeof(g_statusText) - 1);
  g_statusText[sizeof(g_statusText) - 1] = '\0';
  g_statusTone = tone;
}

static void uiDefaultStatus() {
  if (WiFi.status() == WL_CONNECTED) uiSetStatus("System Ready", COL_ACC);
  else if (WiFi.getMode() == WIFI_AP) uiSetStatus("Hotspot Mode (AP)", COL_AMBER);
  else uiSetStatus("Connecting WiFi...", COL_AMBER);
}

static void uiDrawCard(int x, int y, int w, int h, int radius) {
  lcd.fillRoundRect(x, y, w, h, radius, COL_BAR);
  lcd.drawRoundRect(x, y, w, h, radius, COL_BORDER);
}

// Centered button: dark card by default, green primary/selected, red danger.
static void uiButton(int x, int y, int w, int h, const char* label, uint8_t style) {
  uint16_t bg, border, fg;
  switch (style) {
    case UI_BTN_PRIMARY:  bg = COL_ACC_DARK; border = COL_ACC;      fg = COL_TEXT;     break;
    case UI_BTN_SELECTED: bg = COL_ACC_BG;   border = COL_ACC;      fg = COL_TEXT;     break;
    case UI_BTN_DANGER:   bg = COL_RED_BG;   border = COL_RED;      fg = COL_RED_SOFT; break;
    case UI_BTN_GHOST:    bg = COL_BAR;      border = COL_BORDER;   fg = COL_MUTED;    break;
    default:              bg = COL_BAR;      border = COL_BORDER;   fg = COL_TEXT;     break;
  }
  lcd.fillRoundRect(x, y, w, h, 8, bg);
  lcd.drawRoundRect(x, y, w, h, 8, border);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(fg, bg);
  lcd.drawString(label, x + w / 2, y + h / 2);
}

// Left-aligned list row with optional selection / danger styling.
static void uiRow(int x, int y, int w, int h, const char* label, bool selected,
                  bool muted, bool danger) {
  uint16_t bg = selected ? COL_ACC_BG : COL_BAR;
  uint16_t border = selected ? COL_ACC : COL_BORDER;
  uint16_t fg = muted ? COL_MUTED : COL_TEXT;
  if (danger) {
    bg = COL_RED_BG;
    border = COL_RED;
    fg = COL_RED_SOFT;
  }
  lcd.fillRoundRect(x, y, w, h, 8, bg);
  lcd.drawRoundRect(x, y, w, h, 8, border);
  lcd.setFont(selected ? &fonts::FreeSansBold12pt7b : &fonts::FreeSans12pt7b);
  lcd.setTextDatum(ML_DATUM);
  lcd.setTextColor(fg, bg);
  lcd.drawString(label, x + 16, y + h / 2);
  if (!danger) {
    lcd.setFont(&fonts::FreeSansBold12pt7b);
    lcd.setTextDatum(MR_DATUM);
    lcd.setTextColor(selected ? COL_ACC : COL_DIM, bg);
    lcd.drawString(">", x + w - 14, y + h / 2);
  }
}

// Legacy helper kept for simple call sites: maps old COL_* backgrounds to styles.
static void drawBtn(int x, int y, int w, int h, uint16_t bg, const char* label) {
  uint8_t style = UI_BTN_CARD;
  if (bg == COL_ACC || bg == COL_BLUE || bg == COL_ACC_DARK) style = UI_BTN_PRIMARY;
  else if (bg == COL_RED) style = UI_BTN_DANGER;
  uiButton(x, y, w, h, label, style);
}

// ── Header: 40 px bar, BambuTagger wordmark | title | WiFi status ──
static void drawWiFiIcon(int cx, int cy) {
  if (WiFi.status() != WL_CONNECTED) {
    lcd.setFont(&fonts::FreeSansBold9pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(COL_AMBER, COL_BAR);
    lcd.drawString("AP", cx, cy);
    return;
  }
  long rssi = WiFi.RSSI();
  int bars = (rssi > -55) ? 3 : (rssi > -70) ? 2 : 1;
  uint16_t green = COL_ACC;
  uint16_t dark  = COL_DIM;

  lcd.fillCircle(cx, cy + 9, 2, green);
  lcd.fillArc(cx, cy + 5, 3, 6, 225, 315, bars >= 1 ? green : dark);
  lcd.fillArc(cx, cy + 1, 7, 10, 225, 315, bars >= 2 ? green : dark);
  lcd.fillArc(cx, cy - 3, 11, 14, 225, 315, bars >= 3 ? green : dark);
}

static void drawStatusBar() {
  lcd.fillRect(0, 0, LCD_WIDTH, UI_HEADER_H, COL_BAR);
  lcd.fillRect(0, UI_HEADER_H - 1, LCD_WIDTH, 1, COL_BORDER);
  if (wordmarkBuffer) lcd.pushImage(10, 8, WORDMARK_W, WORDMARK_H, wordmarkBuffer);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_TEXT, COL_BAR);
  lcd.drawString("BambuTagger TagBuddy", LCD_WIDTH / 2, 20);
  drawWiFiIcon(LCD_WIDTH - 36, 21);
}

// ── Page title bar (28 px, centered green title, like Console subpages) ──
#define SUBHEADER_Y UI_TITLE_Y
#define SUBHEADER_H UI_TITLE_H

static void drawSubHeader(const char* title) {
  lcd.fillRect(0, SUBHEADER_Y, LCD_WIDTH, SUBHEADER_H, COL_BAR);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_ACC, COL_BAR);
  lcd.drawString(title, LCD_WIDTH / 2, SUBHEADER_Y + SUBHEADER_H / 2);
}

#define BACK_X ((LCD_WIDTH - 200) / 2)
#define BACK_Y (UI_CONTENT_BOTTOM - 56)
#define BACK_W 200
#define BACK_H 56
static void drawBackBtn() {
  uiButton(BACK_X, BACK_Y, BACK_W, BACK_H, "Back", UI_BTN_CARD);
}

// ── List layout (5 rows inside content, compact green scrollbar) ──
#define LIST_ROW_Y0  102
#define LIST_ROW_H   54
#define LIST_BTN_H   48
#define LIST_BTN_W   748
#define LIST_X       14
#define LIST_MAX_VIS 5

#define FOOTER_Y UI_STATUS_Y
#define FOOTER_H UI_STATUS_H

#define SB_X    776
#define SB_W    10
#define SB_Y    LIST_ROW_Y0
#define SB_H    (LIST_MAX_VIS * LIST_ROW_H)   // 270 -> sbTapScroll sees 5 visible rows

static void drawScrollbar(int scrollPos, int totalRows, int startY = -1, int height = -1) {
  int sy = (startY >= 0) ? startY : SB_Y;
  int sh = (height >= 0) ? height : SB_H;
  int visRows = sh / LIST_ROW_H;
  if (totalRows <= visRows) return;
  int thumbH = max(20, sh * visRows / totalRows);
  int thumbY = sy + (sh - thumbH) * scrollPos / (totalRows - visRows);
  lcd.fillRoundRect(SB_X, sy, SB_W, sh, 5, COL_BAR);
  lcd.fillRoundRect(SB_X, thumbY, SB_W, thumbH, 5, COL_ACC);
}

// Handle scrollbar tap: above thumb = scroll up, below thumb = scroll down
// Returns true if the tap was within the scrollbar area and handled
static bool sbTapScroll(int ttx, int tty, int totalRows, int& scrollPos, int startY, int height) {
  if (ttx < SB_X - 6 || ttx > SB_X + SB_W + 6) return false;
  int visRows = height / LIST_ROW_H;
  if (totalRows <= visRows || tty < startY || tty > startY + height) return false;
  int thumbH = max(20, height * visRows / totalRows);
  int thumbY = startY + (height - thumbH) * scrollPos / (totalRows - visRows);
  if (tty < thumbY) {
    scrollPos = max(0, scrollPos - (visRows - 1));
  } else if (tty > thumbY + thumbH) {
    scrollPos = min(totalRows - visRows, scrollPos + (visRows - 1));
  } else return true;  // tapped on thumb, no change
  return true;
}

// ── Status strip (26 px) + bottom navigation (48 px, 6 tabs) ──
#define UI_NAV_TABS 6

static void drawNavIcon(int idx, int cx, int cy, uint16_t color, uint16_t bg) {
  if (idx == 0) {
    // Magnifier / Read
    lcd.fillCircle(cx - 2, cy - 2, 6, color);
    lcd.fillCircle(cx - 2, cy - 2, 4, bg);
    lcd.drawLine(cx + 2, cy + 1, cx + 7, cy + 6, color);
    lcd.drawLine(cx + 1, cy + 1, cx + 8, cy + 8, color);
    lcd.drawLine(cx + 1, cy + 2, cx + 6, cy + 7, color);
  } else if (idx == 1) {
    // Two overlapping cards / Clone
    lcd.fillRoundRect(cx - 10, cy - 8, 12, 12, 3, color);
    lcd.fillRoundRect(cx - 2, cy - 4, 12, 12, 3, bg);
    lcd.drawRoundRect(cx - 2, cy - 4, 12, 12, 3, color);
    lcd.drawRoundRect(cx - 1, cy - 3, 10, 10, 2, color);
  } else if (idx == 2) {
    // Tag / Write
    lcd.fillRoundRect(cx - 10, cy - 6, 20, 12, 4, color);
    lcd.fillCircle(cx - 5, cy, 2, bg);
    lcd.fillRect(cx + 1, cy - 2, 6, 2, bg);
    lcd.fillRect(cx + 1, cy + 2, 4, 2, bg);
  } else if (idx == 3) {
    // Books / Library
    lcd.fillRoundRect(cx - 10, cy - 8, 6, 16, 2, color);
    lcd.fillRoundRect(cx - 2, cy - 8, 6, 16, 2, color);
    lcd.fillRoundRect(cx + 6, cy - 6, 6, 14, 2, color);
    lcd.fillRect(cx - 12, cy + 8, 24, 2, color);
  } else if (idx == 4) {
    // Sliders / Tool
    lcd.fillRect(cx - 9, cy - 6, 18, 2, color);
    lcd.fillRect(cx - 9, cy - 1, 18, 2, color);
    lcd.fillRect(cx - 9, cy + 4, 18, 2, color);
    lcd.fillCircle(cx - 4, cy - 5, 3, bg);
    lcd.fillCircle(cx - 4, cy - 5, 2, color);
    lcd.fillCircle(cx + 4, cy, 3, bg);
    lcd.fillCircle(cx + 4, cy, 2, color);
    lcd.fillCircle(cx - 2, cy + 5, 3, bg);
    lcd.fillCircle(cx - 2, cy + 5, 2, color);
  } else {
    // Info circle / System
    lcd.fillCircle(cx, cy, 9, color);
    lcd.setFont(&fonts::FreeSansBold9pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(bg, color);
    lcd.drawString("i", cx, cy);
  }
}

static void drawBottomNav() {
  lcd.fillRect(0, UI_NAV_Y, LCD_WIDTH, UI_NAV_H, COL_BAR);
  static const char* labels[UI_NAV_TABS] = { "Read", "Clone", "Write", "Library", "Tool", "System" };
  int tabW = LCD_WIDTH / UI_NAV_TABS;
  for (int i = 0; i < UI_NAV_TABS; i++) {
    int x = i * tabW;
    int w = (i == UI_NAV_TABS - 1) ? (LCD_WIDTH - x) : tabW;
    bool active = (g_navTab == i);
    uint16_t bg = active ? COL_BG : COL_BAR;
    if (active) lcd.fillRect(x, UI_NAV_Y, w, UI_NAV_H, COL_BG);
    uint16_t c = active ? COL_ACC : COL_DIM;
    drawNavIcon(i, x + w / 2, UI_NAV_Y + 16, c, bg);
    lcd.setFont(&fonts::FreeSansBold9pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(c, bg);
    lcd.drawString(labels[i], x + w / 2, UI_NAV_Y + 37);
  }
}

static void drawFooter() {
  lcd.fillRect(0, UI_STATUS_Y, LCD_WIDTH, UI_STATUS_H, COL_BAR);
  lcd.fillRect(0, UI_STATUS_Y, LCD_WIDTH, 1, COL_BORDER);
  lcd.fillRect(0, UI_STATUS_Y + UI_STATUS_H - 1, LCD_WIDTH, 1, COL_BORDER);
  lcd.fillCircle(14, UI_STATUS_Y + 13, 4, g_statusTone);
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(g_statusTone, COL_BAR);
  lcd.drawString(g_statusText, LCD_WIDTH / 2, UI_STATUS_Y + 13);
  drawBottomNav();
}

static bool uiHandleNavTap(int tx, int ty) {
  if (ty < UI_NAV_Y) return false;
  int tab = tx / (LCD_WIDTH / UI_NAV_TABS);
  if (tab < 0) tab = 0;
  if (tab > UI_NAV_TABS - 1) tab = UI_NAV_TABS - 1;
  switch (tab) {
    case 0: enterReadTag(); break;
    case 1: enterCloneSource(); break;
    case 2: enterWriteTag(); break;
    case 3: enterLibraryMenu(); break;
    case 4: g_navTab = 4; appState = S_GEN4_MANAGE; break;
    case 5: enterWifiInfo(); break;
  }
  return true;
}

// ── Message / progress screens ────────────────────────────────
static void uiDrawMessageCard(const char* body) {
  if (!body) return;
  int total = 0;
  for (const char* p = body; ; ) {
    const char* nl = strchr(p, '\n');
    int len = nl ? (int)(nl - p) : (int)strlen(p);
    bool nonEmpty = false;
    for (int i = 0; i < len; i++) if (p[i] != ' ' && p[i] != '\r') { nonEmpty = true; break; }
    if (nonEmpty) total++;
    if (!nl) break;
    p = nl + 1;
  }
  if (total == 0) return;
  uiDrawCard(80, 110, 640, 220, 12);
  bool big = (total <= 3);
  const lgfx::IFont* font = big ? (const lgfx::IFont*)&fonts::FreeSansBold12pt7b
                                : (const lgfx::IFont*)&fonts::FreeSans9pt7b;
  int lh = big ? 34 : 24;
  int y = 220 - (total * lh) / 2 + lh / 2;
  lcd.setFont(font);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_TEXT, COL_BAR);
  char buf[96];
  const char* p = body;
  while (*p) {
    const char* nl = strchr(p, '\n');
    int len = nl ? min((int)(nl - p), 95) : min((int)strlen(p), 95);
    while (len > 0 && p[len - 1] == '\r') len--;
    bool nonEmpty = false;
    for (int i = 0; i < len; i++) if (p[i] != ' ') { nonEmpty = true; break; }
    if (nonEmpty) {
      memcpy(buf, p, len);
      buf[len] = '\0';
      lcd.drawString(buf, LCD_WIDTH / 2, y);
      y += lh;
    }
    if (!nl) break;
    p = nl + 1;
  }
}

void showStatus(const char* msg) {
  lcd.fillScreen(COL_BG);
  drawStatusBar();
  const char* nl = strchr(msg, '\n');
  char title[40];
  int titleLen = nl ? min((int)(nl - msg), 39) : min((int)strlen(msg), 39);
  if (titleLen < 0) titleLen = 0;
  memcpy(title, msg, titleLen);
  title[titleLen] = '\0';
  if (!title[0]) strcpy(title, "Status");
  drawSubHeader(title);
  if (nl) uiDrawMessageCard(nl + 1);
  uiSetStatus(title, WiFi.status() == WL_CONNECTED ? COL_ACC : COL_AMBER);
  drawFooter(); lcdUpdate();
}

void showStatus2(const char* l1, const char* l2) {
  lcd.fillScreen(COL_BG);
  drawStatusBar();
  drawSubHeader(l1);
  uiDrawMessageCard(l2);
  uiSetStatus(l1, WiFi.status() == WL_CONNECTED ? COL_ACC : COL_AMBER);
  drawFooter(); lcdUpdate();
}


static void ledSet(uint8_t r, uint8_t g, uint8_t b) {
  (void)r; (void)g; (void)b;
}

static void ledOff() {
}

static void ledSetTagColor(const TagInfo* t) {
  (void)t;
}

static bool ledScanPulse() {
  static uint8_t val = 0;
  static int8_t dir = 4;
  static unsigned long last = 0;
  if (millis() - last < 18) return false;
  last = millis();
  val = (uint8_t)constrain((int)val + dir, 0, 80);
  if (val == 80 || val == 0) dir = -dir;
  return (val == 0 && dir > 0);
}

// ──────────────────────────────────────────────────────────────
//  Draw main menu
// ──────────────────────────────────────────────────────────────
#define LIB_CARD_XL 20
#define LIB_CARD_XR 408
#define LIB_CARD_Y  132
#define LIB_CARD_W  372
#define LIB_CARD_H  176

static void drawLibCard(int x, const char* title, const char* sub1, const char* sub2, bool accent) {
  uint16_t bg = accent ? COL_ACC_BG : COL_BAR;
  uint16_t border = accent ? COL_ACC : COL_BORDER;
  lcd.fillRoundRect(x, LIB_CARD_Y, LIB_CARD_W, LIB_CARD_H, 12, bg);
  lcd.drawRoundRect(x, LIB_CARD_Y, LIB_CARD_W, LIB_CARD_H, 12, border);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(ML_DATUM);
  lcd.setTextColor(COL_TEXT, bg);
  lcd.drawString(title, x + 20, LIB_CARD_Y + 38);
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextColor(COL_MUTED, bg);
  lcd.drawString(sub1, x + 20, LIB_CARD_Y + 74);
  lcd.drawString(sub2, x + 20, LIB_CARD_Y + 98);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(MR_DATUM);
  lcd.setTextColor(accent ? COL_ACC : COL_DIM, bg);
  lcd.drawString(">", x + LIB_CARD_W - 20, LIB_CARD_Y + LIB_CARD_H / 2);
}

static void drawLibraryMenu() {
  uiDefaultStatus();
  g_navTab = 3;
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("Library");
  drawLibCard(LIB_CARD_XL, "GitHub Library", "Bambu-Lab-RFID-Library", "Browse and download dumps", false);
  drawLibCard(LIB_CARD_XR, "BambuMan Library", "bambuman.ee community catalog", "Search tags / full download", true);
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_DIM, COL_BG);
  lcd.drawString("Choose a tag library", LCD_WIDTH / 2, 344);
  drawFooter(); lcdUpdate();
}

// ──────────────────────────────────────────────────────────────
//  Draw tag info
// ──────────────────────────────────────────────────────────────

// ──────────────────────────────────────────────────────────────
//  Draw dump-file selection list
// ──────────────────────────────────────────────────────────────

// ──────────────────────────────────────────────────────────────
//  GitHub OLED browser state
// ──────────────────────────────────────────────────────────────
#define GH_MAX_ENTRIES 48

// ──────────────────────────────────────────────────────────────
//  BambuMan catalog OLED browser state
// ──────────────────────────────────────────────────────────────
#define BM_MAX_ENTRIES 64

// ── BambuMan 3-level navigation cache (Mat / Type / Color) ────
// Levels 0–2 are served from RAM; level 3 (UIDs) always streams the file.
#define BM_CACHE_L0  24    // max distinct materials
#define BM_CACHE_L1  96    // max distinct mat+type combos
#define BM_CACHE_L2  128   // max distinct mat+type+color combos


// ──────────────────────────────────────────────────────────────
//  WiFi helpers
// ──────────────────────────────────────────────────────────────
String wifiSSID, wifiPass, ghToken;
bool apMode = false;

// Save WiFi credentials to FFat as JSON (mirrors NVS storage)
static void wifiSaveJson(const String& ssid, const String& pass) {
  DisplayPauseGuard _dpg;
  if (!FFat.exists("/") || !FFat.begin(false)) {
    DBGLN("[WiFi]  FFat not available — skipping JSON save");
    return;
  }
  DynamicJsonDocument doc(128);
  doc["ssid"] = ssid;
  doc["pass"] = pass;
  File f = FFat.open("/wifi.json", FILE_WRITE);
  if (f) {
    serializeJson(doc, f);
    f.close();
    DBGLN("[WiFi]  Saved /wifi.json");
  }
}

// Load WiFi credentials from FFat JSON (fallback when NVS is empty)
static bool wifiLoadJson(String& ssid, String& pass) {
  DisplayPauseGuard _dpg;
  if (!FFat.exists("/wifi.json")) return false;
  File f = FFat.open("/wifi.json", FILE_READ);
  if (!f) return false;
  DynamicJsonDocument doc(128);
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) return false;
  ssid = doc["ssid"] | "";
  pass = doc["pass"] | "";
  return !ssid.isEmpty();
}

void wifiLoadCreds() {
  DisplayPauseGuard _dpg;
  DBGLN("[WiFi]  Loading credentials from NVS...");
  prefs.begin("wifi", true);
  wifiSSID = prefs.getString("ssid", "");
  wifiPass = prefs.getString("pass", "");
  ghToken = prefs.getString("ghtoken", "");
  prefs.end();

  // Fall back to FFat JSON if NVS is empty
  if (wifiSSID.isEmpty()) {
    String jsonSSID, jsonPass;
    if (wifiLoadJson(jsonSSID, jsonPass)) {
      DBGF("[WiFi]  Loaded from /wifi.json: %s\n", jsonSSID.c_str());
      wifiSSID = jsonSSID;
      wifiPass = jsonPass;
    }
  }
}

void wifiSaveCreds(const String& ssid, const String& pass) {
  DisplayPauseGuard _dpg;
  DBGF("[WiFi]  Saving credentials for SSID: %s\n", ssid.c_str());
  prefs.begin("wifi", false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.end();
  wifiSSID = ssid;
  wifiPass = pass;
  wifiSaveJson(ssid, pass);  // also persist to FFat
}

// ── GitHub token helpers ───────────────────────────────────────────────
void ghTokenSave(const String& token) {
  DisplayPauseGuard _dpg;
  DBGF("[WiFi]  Saving GitHub token (%d chars)\n", token.length());
  prefs.begin("wifi", false);
  prefs.putString("ghtoken", token);
  prefs.end();
  ghToken = token;
}

// Adds User-Agent, Accept, and (if configured) Bearer Authorization to every GitHub request.
void ghAddHeaders(HTTPClient& http) {
  http.addHeader("User-Agent", "BambuTagger/1.0");
  http.addHeader("Accept", "application/vnd.github.v3+json");
  if (ghToken.length() > 0)
    http.addHeader("Authorization", "Bearer " + ghToken);
}

void startMDNS() {
  MDNS.end();
  if (MDNS.begin(HOSTNAME)) {
    MDNS.addService("http", "tcp", 80);
    Serial.printf("[mDNS] http://%s.local/\n", HOSTNAME);
  } else {
    DBGLN("[mDNS] start failed");
  }
}

bool wifiConnect() {
  DBGF("[WiFi]  Connecting to SSID: %s ...\n", wifiSSID.c_str());
  if (wifiSSID.isEmpty()) return false;
  showStatus2("Connecting WiFi", wifiSSID.c_str());
  // Order matters: WiFi.mode(WIFI_STA) copies NetworkManager::getHostname()
  // into the STA netif (used for the DHCP hostname), so setHostname() must
  // be called *before* enabling STA mode. Otherwise DHCP announces "esp32-XXXX".
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_STA);
  WiFi.begin(wifiSSID.c_str(), wifiPass.c_str());
  for (int i = 0; i < 24 && WiFi.status() != WL_CONNECTED; i++)
    delay(500);
  if (WiFi.status() == WL_CONNECTED) startMDNS();
  return WiFi.status() == WL_CONNECTED;
}

void wifiStartAP() {
  DBGLN("[WiFi]  Starting AP mode...");
  WiFi.mode(WIFI_AP);
  WiFi.softAPsetHostname(HOSTNAME);
  WiFi.softAP(AP_SSID, AP_PASS);
  startMDNS();
  apMode = true;
  showStatus2("AP: " AP_SSID, "http://192.168.4.1");
  delay(1500);
}

// ---------------------------------------------------------------------------
//  Embedded web interface (React/Vite build, gzip assets in src/web_assets.cpp)
// ---------------------------------------------------------------------------

// ──────────────────────────────────────────────────────────────
//  Web server – API handlers
// ──────────────────────────────────────────────────────────────

// Helper: serialise a TagInfo to a JSON object in doc
static void tagInfoToJson(JsonObject obj, const TagInfo* t) {
  char uid[9];
  snprintf(uid, sizeof(uid), "%02X%02X%02X%02X",
           t->uid[0], t->uid[1], t->uid[2], t->uid[3]);
  obj["valid"] = t->valid;
  obj["uid"] = uid;
  obj["filamentType"] = t->filamentType;
  obj["detailedType"] = t->detailedType;
  obj["variantId"] = t->variantId;
  obj["materialId"] = t->materialId;
  obj["colorR"] = t->colorR;
  obj["colorG"] = t->colorG;
  obj["colorB"] = t->colorB;
  obj["spoolWeight"] = t->spoolWeight;
  obj["diameter"] = t->diameter;
  obj["minNozzleTemp"] = t->minNozzleTemp;
  obj["maxNozzleTemp"] = t->maxNozzleTemp;
  obj["bedTemp"] = t->bedTemp;
  obj["dryTemp"] = t->dryTemp;
  obj["dryTime"] = t->dryTime;
  obj["filamentLength"] = t->filamentLength;
  {
    static const char* const srcNames[] = {
      "bambu","tigertag","openspool","opentag3d","spoolease","unknown_ntag","unknown"
    };
    obj["tagSource"] = srcNames[(int)t->tagSource];
    if (t->tagUrl[0]) obj["tagUrl"] = t->tagUrl;
  }
  if (t->tagSource == TAG_SRC_TIGERTAG) {
    obj["tagKind"] = t->tagKind[0] ? t->tagKind : "TigerTag";
    obj["signatureStatus"] = ttSigStatusName(t->ttSigStatus);
    obj["productId"] = t->productId;
    obj["idType"] = t->ttIdType;
    const char* typeLabel = ttLookupTypeLabel(t->ttIdType);
    if (typeLabel[0]) obj["typeLabel"] = typeLabel;
    obj["colorA"] = t->colorA;
    obj["color2R"] = t->color2R;
    obj["color2G"] = t->color2G;
    obj["color2B"] = t->color2B;
    obj["color3R"] = t->color3R;
    obj["color3G"] = t->color3G;
    obj["color3B"] = t->color3B;
    obj["tagIndex"] = t->ttTagIndex;
    obj["tagCount"] = t->ttTagCount;
    obj["twinTimestamp"] = t->twinTimestamp;
    obj["transmissionDistanceRaw"] = t->transmissionDistanceRaw;
    obj["remainingWeight"] = t->remainingWeight;
    obj["measureUnit"] = t->measureUnit[0] ? t->measureUnit : "g";
    if (t->customMessage[0]) obj["customMessage"] = t->customMessage;
  }
}

// ---- Device / network snapshot helpers (shared by /api/meta, /api/status) ----
static void addMetaFields(JsonObject o) {
  o["name"] = APP_NAME;
  o["version"] = FIRMWARE_VERSION;
  o["build"] = __DATE__ " " __TIME__;
  o["chip"] = String(ESP.getChipModel()) + " rev " + String(ESP.getChipRevision());
  o["mac"] = WiFi.macAddress();
  o["uptimeSec"] = static_cast<uint32_t>(esp_timer_get_time() / 1000000ULL);
  o["heapFree"] = ESP.getFreeHeap();
  o["heapTotal"] = ESP.getHeapSize();
  o["psramFree"] = ESP.getFreePsram();
  o["psramTotal"] = ESP.getPsramSize();
  const esp_partition_t *part = esp_ota_get_running_partition();
  o["flashUsed"] = ESP.getSketchSize();
  o["flashTotal"] = part ? part->size : ESP.getFreeSketchSpace();
  o["webBuild"] = WEB_BUILD_ID;
}

static void addNetworkFields(JsonObject o) {
  bool sta = (WiFi.status() == WL_CONNECTED);
  bool ap = apMode || (WiFi.getMode() == WIFI_AP);
  o["mode"] = sta ? "sta" : (ap ? "ap" : "offline");
  o["staConnected"] = sta;
  o["ssid"] = sta ? WiFi.SSID() : String("");
  o["ip"] = sta ? WiFi.localIP().toString() : String("");
  o["rssi"] = sta ? WiFi.RSSI() : 0;
  o["hostname"] = HOSTNAME;
  o["apActive"] = ap;
  o["apSsid"] = ap ? String(AP_SSID) : String("");
  o["apIp"] = ap ? WiFi.softAPIP().toString() : String("");
  o["stationConfigured"] = (wifiSSID.length() > 0);
}

static void addTigerTagRuntimeJson(JsonObject o) {
  TtRuntimeStatus st;
  ttRuntimeGetStatus(&st);
  o["syncing"] = st.syncing;
  o["state"] = (int)st.state;
  o["message"] = st.message;
  o["loadedMask"] = st.loadedMask;
  static const char* const names[TT_RT_DATASET_COUNT] = {
    "versions", "types", "brands", "diameters", "materials", "aspects", "units"
  };
  JsonObject loaded = o["loaded"].to<JsonObject>();
  JsonObject counts = o["counts"].to<JsonObject>();
  JsonObject total  = o["total"].to<JsonObject>();
  for (int i = 0; i < TT_RT_DATASET_COUNT; i++) {
    loaded[names[i]] = (st.loadedMask & (1u << i)) != 0;
    counts[names[i]] = st.counts[i];
    total[names[i]]  = st.totalCounts[i];
  }
}

static void apiTigerTagGet() {
  DBGLN("[HTTP]  GET /api/tigertag");
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  addTigerTagRuntimeJson(root);
  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

static void apiTigerTagSync() {
  DBGLN("[HTTP]  POST /api/tigertag/sync");
  bool started = ttRuntimeSyncStart();
  TtRuntimeStatus st;
  ttRuntimeGetStatus(&st);
  bool ok = started || st.syncing;
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  root["ok"] = ok;
  root["syncing"] = st.syncing;
  root["message"] = st.message;
  if (!ok) root["error"] = "Synchronisierung konnte nicht gestartet werden.";
  String out;
  serializeJson(doc, out);
  httpServer.send(ok ? 200 : 409, "application/json", out);
}

void apiMeta() {
  DBGLN("[HTTP]  GET /api/meta");
  JsonDocument doc;
  addMetaFields(doc.to<JsonObject>());
  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

void apiStatus() {
  DBGLN("[HTTP]  GET /api/status");
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  addMetaFields(root["meta"].to<JsonObject>());
  addNetworkFields(root["network"].to<JsonObject>());

  JsonObject storage = root["storage"].to<JsonObject>();
  uint32_t fatUsed = 0;
  {
    DisplayPauseGuard _dpg;
    storage["fatTotal"] = (int)FFat.totalBytes();
    fatUsed = (uint32_t)FFat.usedBytes();
    storage["fatUsed"] = (int)fatUsed;
  }
  int dumps = 0; countDumpFiles("/", dumps);
  storage["dumpCount"] = dumps;
  storage["selectedDump"] = String(selectedDumpPath);
  {
    bool bmInstalled = false;
    int bmTags = 0;
    uint32_t bmBytes = 0, catBytes = 0;
    bmGetStorageDetails(bmInstalled, bmTags, bmBytes, catBytes);
    uint32_t ttBytes = fatFileAllocBytes("/tigertag/tables.bin");
    uint32_t accounted = bmBytes + catBytes + ttBytes;
    uint32_t dumpBytes = fatUsed > accounted ? fatUsed - accounted : 0;
    storage["fullDownloadInstalled"] = bmInstalled;
    storage["fullDownloadTags"] = bmTags;
    JsonObject bd = storage.createNestedObject("breakdown");
    bd["fullDownload"] = (int)bmBytes;
    bd["catalog"] = (int)catBytes;
    bd["tigerTag"] = (int)ttBytes;
    bd["dumps"] = (int)dumpBytes;
  }

  static const char* stateNames[] = {
    "READ_TAG", "SHOW_TAG", "CLONE_SRC", "CLONE_TGT",
    "DUMP_SELECT", "DUMP_WRITE", "WIFI_INFO", "GH_BROWSE", "GH_DOWNLOAD",
    "BM_BROWSE", "BM_DOWNLOAD", "BM_CAT_BROWSE", "OTA_UPDATE", "GEN4_MANAGE",
    "LIBRARY_MENU"
  };
  int stateIdx = (int)appState;
  root["appState"] = (stateIdx >= 0 && stateIdx < (int)(sizeof(stateNames) / sizeof(stateNames[0])))
                       ? stateNames[stateIdx] : "READ_TAG";

  JsonObject ltObj = root["lastTag"].to<JsonObject>();
  tagInfoToJson(ltObj, &currentTag);

  root["githubTokenSet"] = (ghToken.length() > 0);
  root["wifiPassSet"] = (wifiPass.length() > 0);
  addTigerTagRuntimeJson(root["tigertag"].to<JsonObject>());

  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

void apiConfig() {
  DBGLN("[HTTP]  GET /api/config");
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  JsonObject wifi = root["wifi"].to<JsonObject>();
  wifi["ssid"] = wifiSSID;
  wifi["passSet"] = (wifiPass.length() > 0);
  wifi["hostname"] = HOSTNAME;
  wifi["apSsid"] = AP_SSID;
  wifi["apIp"] = "192.168.4.1";
  JsonObject github = root["github"].to<JsonObject>();
  github["tokenSet"] = (ghToken.length() > 0);
  JsonObject display = root["display"].to<JsonObject>();
  display["dimTimeoutMin"] = screensaverDimTimeoutMin();
  display["sleepTimeoutMin"] = screensaverSleepTimeoutMin();
  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

// POST /api/display - update the screensaver timeouts (0 = Never).
void apiDisplaySet() {
  DBGLN("[HTTP]  POST /api/display");
  JsonDocument req;
  DeserializationError err = deserializeJson(req, httpServer.arg("plain"));
  JsonDocument resp;
  bool ok = false;
  String message;
  if (err || !req["dimTimeoutMin"].is<int>() || !req["sleepTimeoutMin"].is<int>()) {
    message = "Ungültige Anfrage.";
  } else {
    int dim = req["dimTimeoutMin"].as<int>();
    int sleep = req["sleepTimeoutMin"].as<int>();
    if (dim < 0 || dim > 1440 || sleep < 0 || sleep > 1440) {
      message = "Zeitwerte müssen zwischen 0 und 1440 Minuten liegen.";
    } else {
      screensaverSetTimeouts(dim, sleep);
      ok = true;
      message = "Anzeige-Einstellungen gespeichert.";
    }
  }
  resp["success"] = ok;
  resp["message"] = message;
  String out;
  serializeJson(resp, out);
  httpServer.send(200, "application/json", out);
}

void apiWifi() {
  DBGF("[HTTP]  POST /api/wifi  method=%d\n", httpServer.method());
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, httpServer.arg("plain"));
  String ssid = doc["ssid"] | "";
  ssid.trim();
  // "pass" absent: keep the stored password for the current SSID (matches UI
  // hint "Leer lassen, um das gespeicherte Passwort zu behalten").
  bool hasPass = !doc["pass"].isNull();
  String pass = hasPass ? doc["pass"].as<String>() : String("");
  if (!hasPass && ssid == wifiSSID) pass = wifiPass;

  JsonDocument resp;
  bool ok = false;
  if (err) {
    resp["success"] = false;
    resp["message"] = "Ungültige Anfrage.";
  } else if (ssid.isEmpty()) {
    resp["success"] = false;
    resp["message"] = "Bitte einen WLAN-Namen angeben.";
  } else if (ssid.length() > 32) {
    resp["success"] = false;
    resp["message"] = "Der WLAN-Name darf maximal 32 Zeichen lang sein.";
  } else if (pass.length() > 64) {
    resp["success"] = false;
    resp["message"] = "Das WLAN-Passwort ist zu lang.";
  } else {
    wifiSaveCreds(ssid, pass);
    resp["success"] = true;
    resp["message"] = "WLAN gespeichert – Verbindung wird neu aufgebaut.";
    ok = true;
  }
  String out;
  serializeJson(resp, out);
  httpServer.send(200, "application/json", out);

  if (ok) {
    delay(300);
    WiFi.disconnect(true);
    delay(300);
    if (wifiConnect()) {
      apMode = false;
      Serial.println("Reconnected: " + WiFi.localIP().toString());
    } else {
      // Wrong credentials / AP unreachable: fall back to the setup hotspot so
      // the web UI stays reachable for another attempt.
      Serial.println("[WiFi]  Connection failed - starting hotspot fallback");
      apMode = false;
      wifiStartAP();
    }
  }
}

void apiScan() {
  DBGLN("[HTTP]  GET /api/scan");
  WiFi.scanDelete();
  int n = WiFi.scanNetworks(false, false, false, 200);
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < n && i < 30; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = WiFi.SSID(i);
    o["rssi"] = WiFi.RSSI(i);
    o["auth"] = (int)WiFi.encryptionType(i);
    o["channel"] = (int)WiFi.channel(i);
  }
  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

// ── GitHub token API ──────────────────────────────────────────────────────
void apiTokenGet() {
  DBGLN("[HTTP]  GET /api/token");
  // Never return the token itself - only whether one is stored.
  JsonDocument doc;
  doc["tokenSet"] = (ghToken.length() > 0);
  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

void apiTokenSet() {
  DBGLN("[HTTP]  POST /api/token");
  JsonDocument doc;
  deserializeJson(doc, httpServer.arg("plain"));
  String token = doc["token"] | "";
  token.trim();
  ghTokenSave(token);
  JsonDocument resp;
  resp["success"] = true;
  if (token.length() > 0)
    resp["message"] = "GitHub-Token gespeichert (" + String(token.length()) + " Zeichen).";
  else
    resp["message"] = "GitHub-Token entfernt.";
  String out;
  serializeJson(resp, out);
  httpServer.send(200, "application/json", out);
}

/* Fetch GitHub API directory listing and return filtered JSON */

// Build a descriptive FAT filename from a full GitHub repo path.
// e.g. "PLA/PLA Basic/Black/3AD82DAD/dump.bin" -> "PLA-PLA_BASIC-BLACK-3AD82DAD.bin"
// Build a FAT path that mirrors the GitHub repository directory structure.
// Example: "PLA/PLA Basic/Black/3AD82DAD/dump.bin"
//       →  "/PLA/PLA_BASIC/BLACK/3AD82DAD.bin"
// The leaf GitHub folder (UID) becomes the .bin filename; the ancestor
// directories are kept as FAT directory segments (uppercase, spaces→_).
String buildDumpFilePath(String repoPath) {
  // Remove URL encoding
  repoPath.replace("%20", " ");
  // Strip leading slash if present
  if (repoPath.startsWith("/")) repoPath = repoPath.substring(1);
  // Split into segments
  std::vector<String> segs;
  int start = 0;
  for (int i = 0; i <= (int)repoPath.length(); i++) {
    if (i == (int)repoPath.length() || repoPath[i] == '/') {
      segs.push_back(repoPath.substring(start, i));
      start = i + 1;
    }
  }
  // Drop the last segment (the actual file: "dump.bin" / "dump.json")
  if (segs.size() > 0) segs.pop_back();
  if (segs.empty()) return "/dump.bin";
  // Normalise each segment: uppercase, spaces→underscores
  for (auto& seg : segs) {
    seg.toUpperCase();
    seg.replace(" ", "_");
  }
  // Join with "/" – result is "/TYPE/SUBTYPE/COLOR/UID.bin"
  String result = "";
  for (const auto& seg : segs) {
    result += "/" + seg;
  }
  result += ".bin";
  return result;
}


// ── BambuMan structured path: /{MAT}/{TYPE}/{COLOR}/{UID}.bin ─────────────

// Stream-search /BM/catalog.json for a given UID; fill outMat/outType/outCol.

// Append a BM file path to /BM/index.txt (deduplicated).

// GET /api/bm/list – return index of downloaded BM files; prune stale entries.

// Return the two innermost path segments for short OLED display.
// "/PLA/PLA_BASIC/BLACK/3AD82DAD.bin" → "BLACK/3AD82DAD"
String shortDumpName(const String& fullPath) {
  String p = fullPath;
  if (p.startsWith("/")) p = p.substring(1);
  if (p.endsWith(".bin")) p = p.substring(0, p.length() - 4);
  int last = p.lastIndexOf('/');
  if (last > 0) {
    int prev = p.lastIndexOf('/', last - 1);
    p = (prev >= 0) ? p.substring(prev + 1) : p.substring(last + 1);
  }
  return p;  // e.g. "BLACK/3AD82DAD"
}

// Ensure all parent directories in a FAT path exist.
// Required for LittleFS; harmless for legacy FFat.
void ensureParentDirs(const String& path) {
  DisplayPauseGuard _dpg;
  for (int i = 1; i < (int)path.length(); i++) {
    if (path[i] == '/') {
      String dir = path.substring(0, i);
      if (!FFat.exists(dir)) FFat.mkdir(dir);
    }
  }
}


void apiFiles() {
  DisplayPauseGuard _dpg;
  DBGLN("[HTTP]  GET /api/files");
  String dir = httpServer.hasArg("dir") ? httpServer.arg("dir") : "/";
  if (!dir.startsWith("/")) dir = "/" + dir;
  if (dir.length() > 1 && dir.endsWith("/"))
    dir = dir.substring(0, dir.length() - 1);
  DynamicJsonDocument doc(4096);
  JsonObject root = doc.to<JsonObject>();
  root["path"] = dir;
  JsonArray arr = root.createNestedArray("entries");
  File d = FFat.open(dir);
  if (d && d.isDirectory()) {
    File f = d.openNextFile();
    while (f) {
      String fn = f.name();
      int sl = fn.lastIndexOf('/');
      String bn = (sl >= 0) ? fn.substring(sl + 1) : fn;
      bool isDir = f.isDirectory();
      if ((isDir || bn.endsWith(".bin")) && !bn.endsWith("BM") &&
          !(isDir && bn.equalsIgnoreCase("tigertag"))) {
        JsonObject o = arr.createNestedObject();
        o["name"] = bn;
        o["isDir"] = isDir;
        if (!isDir) o["size"] = (int)f.size();
      }
      f = d.openNextFile();
    }
  }
  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

void apiDelete() {
  DisplayPauseGuard _dpg;
  DBGF("[HTTP]  POST /api/delete  file=%s\n",
       httpServer.arg("file").c_str());
  DynamicJsonDocument doc(128);
  deserializeJson(doc, httpServer.arg("plain"));
  String name = doc["name"] | "";
  if (!name.startsWith("/")) name = "/" + name;
  bool ok = false;
  if (!name.isEmpty()) {
    File f = FFat.open(name);
    if (f && f.isDirectory()) {
      // Check if empty
      File child = f.openNextFile();
      ok = !child;  // true if no children
      if (ok) ok = FFat.rmdir(name);
    } else {
      ok = FFat.remove(name);
    }
  }
  httpServer.send(200, "application/json",
                  ok ? "{\"success\":true}" : "{\"success\":false}");
}

static void deleteAllDumpsRecursive(const String& path, int& count) {
  // First pass: count all .bin files for progress
  static int total = 0;
  total = 0;
  auto countBin = [](const String& p, auto& self) -> void {
    DisplayPauseGuard _dpg;
    File dir = FFat.open(p);
    if (!dir || !dir.isDirectory()) return;
    File f = dir.openNextFile();
    while (f) {
      String fn = f.name();
      int sl = fn.lastIndexOf('/');
      String seg = sl >= 0 ? fn.substring(sl + 1) : fn;
      String sub = p == "/" ? "/" + fn : p + "/" + fn;
      if (f.isDirectory()) {
        if (!isInternalFatDirName(seg)) self(sub, self);
      } else if (seg.endsWith(".bin")) {
        total++;
      }
      f = dir.openNextFile();
    }
    dir.close();
  };
  countBin(path, countBin);

  // Second pass: delete and show progress
  int done = 0;
  unsigned long lastDraw = 0;
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("System");
  drawProgressBar(0, "Deleting tags...", "");

  auto delRec = [&](const String& p, auto& self) -> void {
    DisplayPauseGuard _dpg;
    File dir = FFat.open(p);
    if (!dir || !dir.isDirectory()) return;
    File f = dir.openNextFile();
    while (f) {
      String fn = f.name();
      int sl = fn.lastIndexOf('/');
      String seg = sl >= 0 ? fn.substring(sl + 1) : fn;
      String sub = p == "/" ? "/" + fn : p + "/" + fn;
      if (f.isDirectory()) {
        if (!isInternalFatDirName(seg)) {
          self(sub, self);
          File check = FFat.open(sub);
          if (check && check.isDirectory()) {
            File child = check.openNextFile();
            if (!child) FFat.rmdir(sub);
            if (child) child.close();
          }
          if (check) check.close();
        }
      } else {
        if (seg.endsWith(".bin")) {
          if (FFat.remove(sub)) count++;
          done++;
          if (millis() - lastDraw > 200 && total > 0) {
            lastDraw = millis();
            int pct = (int)(done * 100L / total);
            drawProgressBar(pct, "Deleting tags...", (String(done) + "/" + total).c_str());
            yield();
          }
        }
      }
      f = dir.openNextFile();
    }
    dir.close();
  };
  delRec(path, delRec);
}

void apiDeleteAll() {
  int count = 0;
  deleteAllDumpsRecursive("/", count);
  String resp = "{\"ok\":true,\"count\":" + String(count) + "}";
  httpServer.send(200, "application/json", resp);
}

// ── File upload (/api/upload, multipart/form-data, field "file") ──
static File uploadFile;
static bool uploadOk = false;

void apiUploadHandler() {
  DisplayPauseGuard _dpg;
  HTTPUpload& upload = httpServer.upload();

  if (upload.status == UPLOAD_FILE_START) {
    uploadOk = false;
    String fname = upload.filename;
    // Keep only the basename, force .bin extension
    if (fname.lastIndexOf('/') >= 0)
      fname = fname.substring(fname.lastIndexOf('/') + 1);
    if (!fname.endsWith(".bin")) fname += ".bin";
    // Sanitise to plain ASCII
    String safe = "/";
    for (char c : fname)
      safe += (isAlphaNumeric(c) || c == '_' || c == '-' || c == '.') ? c : '_';
    Serial.printf("Upload start: %s\n", safe.c_str());
    DBGF("[UPLOAD] Start: %s\n", safe.c_str());
    uploadFile = FFat.open(safe, FILE_WRITE);
    uploadOk = (bool)uploadFile;

  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (uploadFile)
      uploadFile.write(upload.buf, upload.currentSize);

  } else if (upload.status == UPLOAD_FILE_END) {
    if (uploadFile) {
      uploadFile.close();
      Serial.printf("Upload done: %u bytes\n", upload.totalSize);
      DBGF("[UPLOAD] Done: %u bytes  result=%s\n",
           upload.totalSize, uploadOk ? "OK" : "FAIL");
    }
  }
}

void apiUploadDone() {
  JsonDocument doc;
  doc["success"] = uploadOk;
  doc["message"] = uploadOk ? "Datei hochgeladen." : "Upload fehlgeschlagen – Dateiname und FAT-Speicher prüfen.";
  String out;
  serializeJson(doc, out);
  httpServer.send(200, "application/json", out);
}

// ── BambuMan catalog sync helpers ────────────────────────────

// Decompress raw deflate data from stream, returns true on success

// Returns URL of today's (or recent) bambuman.ee daily ZIP


// POST /api/bm/sync – download full ZIP, extract data.bin files, build catalog

// GET /api/bm/catalog – serve /BM/catalog.json

// ── BambuMan per-tag download (/api/bm/fetch?uid=XXXXXXXX) ───

// ── Write tag from FAT dump via REST (/api/writetag) ───────────────────────

// ──────────────────────────────────────────────────────────────
//  OTA firmware update  (OLED-driven + web API)
// ──────────────────────────────────────────────────────────────

struct OtaRelease {
  String tag;    // e.g. "v1.0.1"
  String dlUrl;  // HTTPS download URL for the app .bin asset
  int    size;   // bytes, 0 = unknown
  bool   ok;     // false = API error / no valid asset
};

// Fetch latest release metadata from GitHub

// Draw a progress bar on the touchscreen (pct 0-100)
void drawProgressBar(int pct, const char* phase, const char* label) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader(phase);
  uiDrawCard(80, 120, 640, 190, 12);
  char lab[72];
  strncpy(lab, label ? label : "", sizeof(lab) - 1);
  lab[sizeof(lab) - 1] = '\0';
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_TEXT, COL_BAR);
  lcd.drawString(lab, LCD_WIDTH / 2, 158);
  int barX = 110, barY = 196, barW = 580, barH = 18;
  lcd.fillRoundRect(barX, barY, barW, barH, 9, COL_BORDER);
  int fill = (int)((long)pct * barW / 100);
  if (fill > 0) {
    if (fill < barH) fill = barH;
    lcd.fillRoundRect(barX, barY, fill, barH, 9, COL_ACC);
  }
  char pctStr[16];
  snprintf(pctStr, sizeof(pctStr), "%d%%", pct);
  lcd.setFont(&fonts::FreeSansBold18pt7b);
  lcd.setTextColor(COL_ACC, COL_BAR);
  lcd.drawString(pctStr, LCD_WIDTH / 2, 262);
  char st[48];
  snprintf(st, sizeof(st), "%s · %d%%", phase ? phase : "", pct);
  uiSetStatus(st, COL_ACC);
  drawFooter(); lcdUpdate();
}



// Give the user a short, visible confirmation after the tag is detected and
// before any write starts (all write flows share this 2-second pause).
static void writeWaitAfterDetect() {
  for (int remain = 2; remain > 0; --remain) {
    char lab[32];
    snprintf(lab, sizeof(lab), "Tag detected - wait %d s", remain);
    drawProgressBar(0, "Write Tag", lab);
    unsigned long t0 = millis();
    while (millis() - t0 < 1000) {
      httpServer.handleClient();
      delay(10);
    }
  }
}

// Internal OTA flash — used by both OLED flow and web API
// Returns empty string on success, error message on failure

void enterLibraryMenu() {
  DBGLN("[STATE] -> LIBRARY_MENU");
  appState = S_LIBRARY_MENU;
  ledOff();
  drawLibraryMenu();
}

// ──────────────────────────────────────────────────────────────
//  Screen / menu implementations
// ──────────────────────────────────────────────────────────────
#include "ui/screen_labelprint.h"
#include "ui/screen_readtag.h"
#include "ui/screen_clonetag.h"
#include "ui/screen_tagtool.h"
#include "ui/screen_writetag.h"
#include "ui/screen_ghlib.h"
#include "ui/screen_bmcat.h"
#include "ui/screen_system.h"
#include "ui/screen_ota.h"

// forward declaration (defined below with apiOtaCheck)
static bool semverGt(const String& a, const String& b);

// OLED-driven blocking OTA flow

// Compare two bare semver strings (no leading 'v').  Returns true if b > a.

// GET /api/ota/check  — returns current + latest version info

// POST /api/ota/update  — download and flash, then reboot

// POST /api/system/reboot - restart the device from the web UI.
void apiSystemReboot() {
  DBGLN("[HTTP]  POST /api/system/reboot");
  if (appState == S_DUMP_WRITE) {
    httpServer.send(409, "application/json",
                    "{\"ok\":false,\"error\":\"Während eines Schreibvorgangs kann das Gerät nicht neu gestartet werden.\"}");
    return;
  }
  httpServer.send(200, "application/json", "{\"ok\":true}");
  delay(600);
  ESP.restart();
}

// ---- Static web UI assets + SPA / captive-portal fallback -------------------
static void serveWebAsset(const WebAsset *asset) {
  if (!asset || !asset->data || asset->length == 0) {
    httpServer.send(404, "text/plain", "");
    return;
  }
  httpServer.sendHeader("Content-Encoding", "gzip");
  httpServer.sendHeader("Cache-Control", "no-cache");
  httpServer.send_P(200, asset->content_type,
                    reinterpret_cast<const char *>(asset->data), asset->length);
}

static void redirectWeb(const char *location) {
  httpServer.sendHeader("Location", location, true);
  httpServer.send(302, "text/html; charset=utf-8",
                  String("<html><body><a href=\"") + location + "\">Weiter</a></body></html>");
}

static void handleWebNotFound() {
  HTTPMethod method = httpServer.method();
  if (method == HTTP_OPTIONS) {
    httpServer.send(204, "text/plain", "");
    return;
  }

  String path = httpServer.uri();
  // Legacy bookmarks / old tab URLs -> new hash routes
  if (path == "/config" || path == "/config/wifi" || path == "/settings" || path == "/wifi") {
    redirectWeb("/#/config");
    return;
  }
  if (path == "/local" || path == "/library" || path == "/files") {
    redirectWeb("/#/local");
    return;
  }
  if (path == "/github" || path == "/gh") {
    redirectWeb("/#/github");
    return;
  }
  if (path == "/bambuman" || path == "/bm") {
    redirectWeb("/#/bambuman");
    return;
  }
  if (path == "/system" || path == "/status") {
    redirectWeb("/#/system");
    return;
  }
  if (path == "/ota" || path == "/update" || path == "/firmware") {
    redirectWeb("/#/firmware");
    return;
  }

  if (method == HTTP_GET || method == HTTP_HEAD) {
    const WebAsset *asset = webAssetFind(path.c_str());
    if (!asset && path == "/favicon.ico") asset = webAssetFind("/favicon.png");
    if (asset) {
      serveWebAsset(asset);
      return;
    }
    if (path.startsWith("/api/")) {
      httpServer.send(404, "application/json", "{\"error\":\"Unbekannter API-Endpunkt.\"}");
      return;
    }
    if (apMode && WiFi.getMode() == WIFI_AP) {
      // Captive-portal probes in hotspot mode -> device root.
      redirectWeb("http://192.168.4.1/");
      return;
    }
    const WebAsset *index = webAssetFind("/");
    if (index) {
      serveWebAsset(index);
      return;
    }
  }

  httpServer.send(404, "text/plain", "Nicht gefunden.");
}

void setupHTTPServer() {
  httpServer.on("/api/meta", HTTP_GET, apiMeta);
  httpServer.on("/api/status", HTTP_GET, apiStatus);
  httpServer.on("/api/config", HTTP_GET, apiConfig);
  httpServer.on("/api/wifi", HTTP_POST, apiWifi);
  httpServer.on("/api/display", HTTP_POST, apiDisplaySet);
  httpServer.on("/api/token", HTTP_GET, apiTokenGet);
  httpServer.on("/api/token", HTTP_POST, apiTokenSet);
  httpServer.on("/api/scan", HTTP_GET, apiScan);
  httpServer.on("/api/list", HTTP_GET, apiList);
  httpServer.on("/api/download", HTTP_POST, apiDownload);
  httpServer.on("/api/files", HTTP_GET, apiFiles);
  httpServer.on("/api/delete", HTTP_POST, apiDelete);
  httpServer.on("/api/deleteall", HTTP_POST, apiDeleteAll);
  httpServer.on("/api/upload", HTTP_POST, apiUploadDone, apiUploadHandler);
  httpServer.on("/api/writetag", HTTP_POST, apiWriteTag);
  httpServer.on("/api/bm/fetch", HTTP_GET, apiBmFetch);
  httpServer.on("/api/bm/list", HTTP_GET, apiBmList);
  httpServer.on("/api/bm/sync", HTTP_POST, apiBmSync);
  httpServer.on("/api/bm/sync/quick", HTTP_POST, apiBmSyncQuick);
  httpServer.on("/api/bm/full/remove", HTTP_POST, apiBmRemoveFull);
  httpServer.on("/api/bm/catalog", HTTP_GET,  apiBmCatalog);
  httpServer.on("/api/ota/check",  HTTP_GET,  apiOtaCheck);
  httpServer.on("/api/ota/update", HTTP_POST, apiOtaUpdate);
  httpServer.on("/api/ota/upload", HTTP_POST, apiOtaUploadDone, apiOtaUploadHandler);
  httpServer.on("/api/tigertag", HTTP_GET, apiTigerTagGet);
  httpServer.on("/api/tigertag/sync", HTTP_POST, apiTigerTagSync);
  httpServer.on("/api/system/reboot", HTTP_POST, apiSystemReboot);
  httpServer.onNotFound(handleWebNotFound);
  httpServer.enableCORS(true);
  httpServer.begin();
  Serial.println("HTTP server started.");
}

// ──────────────────────────────────────────────────────────────
//  FAT dump file list helpers
// ──────────────────────────────────────────────────────────────
// ── FAT directory browser helpers ─────────────────────────────
// Extract last path segment: "/PLA/BLACK/3AD.bin" -> "3AD.bin"

// Load one directory level into fatEntries[]: dirs first, then .bin files.

// Navigate browser state to the parent dir of filePath and pre-select it.
// Does NOT redraw – caller does that.

// ──────────────────────────────────────────────────────────────
//  State-machine entry points
// ──────────────────────────────────────────────────────────────

// ══════════════════════════════════════════════════════════════
//  GitHub OLED browser
// ══════════════════════════════════════════════════════════════

// Fetch one directory level from the GitHub Contents API.
// Fills ghEntries[] / ghCount.  Returns true on success.

// Parse a GitHub dump.json into raw MIFARE binary (DUMP_SIZE bytes).
// Supports:
//   - Array of 64 hex strings (16 chars each)
//   - Object {"0":"hex...","1":"hex...",...}
//   - Object {"blocks": <above>}
//   - Object {"Cards":[{"Blocks":{...}}]}
// Returns number of bytes written (DUMP_SIZE on success, 0 on failure).

// Download a raw URL and save to FFat.  If it's a JSON file, parse it to
// binary first and save as .bin.  Returns true on success.

// Draw the GitHub browser screen

// Enter the GitHub browser at a given repo path.
// push=true saves current depth to stack (for BACK navigation).







// ──────────────────────────────────────────────────────────────
//  Main-menu encoder handler  (non-blocking)
// ──────────────────────────────────────────────────────────────
// ──────────────────────────────────────────────────────────────
//  BambuMan catalog OLED browser  (4-level: Mat→Type→Color→UID)
// ──────────────────────────────────────────────────────────────

// ── BambuMan cache helpers ─────────────────────────────────────────────────

// Single-pass stream build of all 3 navigation levels from /BM/catalog.json.
// Called automatically on first OLED browse; returns false if file missing.

// Populate bmCatEntries[] for the current browse level.
// Levels 0–2: served from RAM cache (fast, no SD read).
// Level 3 (UIDs): stream-parsed from catalog.json (list is unbounded).
// Returns false only if /BM/catalog.json is missing entirely.


// (Re-)enter the catalog browser at the given level; loads entries from FAT.
// ── OLED-driven BambuMan catalog sync ─────────────────────────────────────
// Quick sync: fetch central directory only via Range request, build catalog.json

// Full download: fetches entire ZIP and extracts data.bin files
// Downloads the full daily ZIP and extracts data.bin files into the FAT
// directory structure. Builds /BM/catalog.json for the 4-level browser.

// Fetch a dump from bambuman.ee by UID. Returns saved path or "" on error.
// Caller must show confirmation / error feedback.

// ── Keep legacy scan-by-tag flow for programmatic use ─────────────────────────




// ──────────────────────────────────────────────────────────────
//  Tag Tool  — standalone Seal / Unlock flow
// ──────────────────────────────────────────────────────────────
// ── OpenSpool creation ────────────────────────────────────────

// ── OpenTag3D creation ───────────────────────────────────────

// ── TigerTag creation ──────────────────────────────────────────


void setup() {
  Serial.begin(115200);
  delay(100);

  DBGLN("\n\n========================================");
  DBGLN("  BambuTagger  – debug build");
  DBGLN("  Compiled: " __DATE__ "  " __TIME__);
  DBGLN("========================================");
  DBGF("PSRAM: total=%u free=%u\n", ESP.getPsramSize(), ESP.getFreePsram());
  Serial.flush();
  DBGLN("setup: after PSRAM"); Serial.flush();

  // ── Touchscreen display (ST7262 RGB + GT911) ──────────
  DBGLN("backlight..."); Serial.flush();
  pinMode(PIN_BACKLIGHT, OUTPUT); digitalWrite(PIN_BACKLIGHT, HIGH);
  DBGLN("backlight done"); Serial.flush();
  DBGLN("LCD init..."); Serial.flush();
  bool ok = lcd.init();
  DBGF("LCD init=%d\n", ok); Serial.flush();
  backlightBegin();
  screensaverLoad();
  DBGLN("LCD setBrightness..."); Serial.flush();
  lcd.setBrightness(255);
  DBGLN("LCD setRotation..."); Serial.flush();
  lcd.setRotation(0);
  DBGLN("draw splash..."); Serial.flush();
  bool jpg = lcd.drawJpg(splash_jpg, splash_jpg_len, 0, 0);
  DBGF("jpg=%d\n", jpg); Serial.flush();
  DBGLN("splash delay..."); Serial.flush();
  delay(1500);
  DBGLN("splash done");

  // ── Touch calibration (first boot) ─────────────────────
  {
    uint16_t calParams[8];
    if (touchCalLoad(calParams)) {
      lcd.setTouchCalibrate(calParams);
      DBGLN("touch cal restored");
    } else {
      DBGLN("touch cal: run calibration...");
      lcd.fillScreen(COL_BG);
      lcd.setFont(&fonts::FreeSansBold12pt7b);
      lcd.setTextColor(COL_TEXT, COL_BG);
      lcd.setTextDatum(MC_DATUM);
      lcd.drawString("Tap each target to calibrate touch", LCD_WIDTH / 2, LCD_HEIGHT / 2);
      delay(1500);
      lcd.calibrateTouch(calParams, COL_ACC, COL_BG, 10);
      touchCalSave(calParams);
      DBGLN("touch cal saved");
    }
  }

  // ── Pre‑compose the header wordmark ─────────────────────
  // The RGB panel requires swap565_t byte order; the generated header
  // stores rgb565_t pixels already blended onto the #2D2D2D header bar.
  wordmarkBuffer = (uint16_t*)heap_caps_malloc(WORDMARK_W * WORDMARK_H * 2, MALLOC_CAP_DMA);
  if (wordmarkBuffer) {
    for (int i = 0; i < WORDMARK_W * WORDMARK_H; i++) {
      wordmarkBuffer[i] = __builtin_bswap16(logoWordmarkBitmap[i]);
    }
    DBGF("wordmarkBuffer: %u bytes\n", WORDMARK_W * WORDMARK_H * 2);
  } else {
    DBGLN("wordmarkBuffer: FAIL");
  }

  // ── SPI / RC522 (JC8048W550 HSPI bus) ──────────────────
  pinMode(PIN_RFID_CS, OUTPUT); digitalWrite(PIN_RFID_CS, HIGH);
  rfidSPI.begin(12, 13, 11, 18);   // SCK=12, MISO=13, MOSI=11, SS/RFID_CS=18
  pinMode(PIN_RFID_RST, OUTPUT); digitalWrite(PIN_RFID_RST, LOW); delay(50);
  digitalWrite(PIN_RFID_RST, HIGH); delay(50);
  rfid.PCD_Init();
  rfid.PCD_SetAntennaGain(rfid.RxGain_max);
  Serial.print(F("RC522 firmware: "));
  rfid.PCD_DumpVersionToSerial();

  // ── FFat ─────────────────────────────────────────────
  if (!FFat.begin(true))
    Serial.println(F("FFat mount failed!"));
  else {
    Serial.printf("FFat: %u/%u bytes used",
                  FFat.usedBytes(), FFat.totalBytes());
    ttRuntimeSetStorageBusyHook(ttStorageBusyHook);
    ttRuntimeBegin(&FFat, "/tigertag");
    bmPackCleanupOrphan();
  }

  // ── WiFi ────────────────────────────────────────────────
  wifiLoadCreds();
  bool connected = wifiConnect();
  if (connected) {
    apMode = false;
    Serial.println("WiFi connected: " + WiFi.localIP().toString());
  } else {
    wifiStartAP();
  }

  // ── HTTP server ──────────────────────────────────────────
  setupHTTPServer();

  // ── Show main menu ───────────────────────────────────────
  delay(200);
  DBGLN("enterReadTag...");
  enterReadTag();
  DBGLN("setup done");
}

// ──────────────────────────────────────────────────────────────
//  Tap-action processors for browsers (called directly from handleTouch)
// ──────────────────────────────────────────────────────────────


// ──────────────────────────────────────────────────────────────
//  Touch-drag scroll helpers for browsers
// ──────────────────────────────────────────────────────────────

// ──────────────────────────────────────────────────────────────
//  Touch input handler – drag-scroll in browsers, tap everywhere
// ──────────────────────────────────────────────────────────────
static void handleTouch() {
  static int touchStartX = -1, touchStartY = -1;
  static int lastTouchY = -1;
  static int dragAccum = 0;
  static bool dragOccurred = false;
  static uint32_t touchStartMs = 0;
  static bool consumed = false;
  static uint32_t fingerUpMs = 0;

  int tx, ty;
  if (!touchGet(&tx, &ty)) {
    // Finger lifted — process tap if no drag happened
    if (touchStartX >= 0 && !dragOccurred && !consumed) {
      fingerUpMs = millis();
      consumed = true;
      int ttx = touchStartX, tty = touchStartY;
      if (uiHandleNavTap(ttx, tty)) { touchStartX = -1; return; }
      if (tty < UI_HEADER_H && appState != S_READ_TAG) { enterReadTag(); touchStartX = -1; return; }
      switch (appState) {
        case S_LIBRARY_MENU: {
          if (tty >= LIB_CARD_Y && tty <= LIB_CARD_Y + LIB_CARD_H) {
            if (ttx >= LIB_CARD_XL && ttx <= LIB_CARD_XL + LIB_CARD_W) {
              ghDepth = 0;
              enterGhBrowse("", false);
            } else if (ttx >= LIB_CARD_XR && ttx <= LIB_CARD_XR + LIB_CARD_W) {
              enterBmBrowse();
            }
          }
          break;
        }
        case S_SHOW_TAG:
          break;
        case S_DUMP_SELECT: {
          if (sbTapScroll(ttx, tty, fatTotalRows(), fatScroll, SB_Y, SB_H)) { drawFatBrowser(); break; }
          if (fatCount == 0 && fatDepth > 0) {
            int delY = LIST_ROW_Y0 + LIST_ROW_H;
            if (ttx >= LIST_X && ttx <= LIST_X + LIST_BTN_W && tty >= delY && tty <= delY + LIST_BTN_H)
              { fatDeleteCurrent(); break; }
          }
          int total = fatTotalRows();
          int scroll = fatScroll;
          for (int i = 0; i < LIST_MAX_VIS && (scroll + i) < total; i++) {
            int by = LIST_ROW_Y0 + i * LIST_ROW_H;
            if (ttx >= LIST_X && ttx <= LIST_X + LIST_BTN_W && tty >= by && tty <= by + LIST_BTN_H) {
              int rowIdx = scroll + i;
              if (rowIdx < total) { fatSel = rowIdx; processFatBrowserTap(); }
              break;
            }
          }
          break;
        }
        case S_WIFI_INFO:
          if (ttx >= SYS_OTA_BTN_X && ttx <= SYS_OTA_BTN_X + SYS_OTA_BTN_W &&
              tty >= SYS_OTA_BTN_Y && tty <= SYS_OTA_BTN_Y + SYS_OTA_BTN_H) {
            appState = S_OTA_UPDATE;
            break;
          }
          if (ttx >= SYS_DEL_BTN_X && ttx <= SYS_DEL_BTN_X + SYS_DEL_BTN_W &&
              tty >= SYS_DEL_BTN_Y && tty <= SYS_DEL_BTN_Y + SYS_DEL_BTN_H) {
            lcd.fillScreen(COL_BG);
            drawStatusBar(); drawSubHeader("System");
            uiDrawCard(120, 96, 560, 282, 12);
            lcd.setFont(&fonts::FreeSansBold18pt7b);
            lcd.setTextDatum(MC_DATUM);
            lcd.setTextColor(COL_RED_SOFT, COL_BAR);
            lcd.drawString("Delete all tags?", LCD_WIDTH / 2, 142);
            lcd.setFont(&fonts::FreeSans9pt7b);
            lcd.setTextColor(COL_MUTED, COL_BAR);
            lcd.drawString("This cannot be undone!", LCD_WIDTH / 2, 178);
            uiButton(SYS_CFM_DEL_X, SYS_CFM_DEL_Y, SYS_CFM_DEL_W, SYS_CFM_DEL_H, "Yes, delete all", UI_BTN_DANGER);
            uiButton(SYS_CFM_CAN_X, SYS_CFM_CAN_Y, SYS_CFM_CAN_W, SYS_CFM_CAN_H, "Cancel", UI_BTN_CARD);
            uiSetStatus("Delete confirmation", COL_AMBER);
            drawFooter(); lcdUpdate();
            // Wait for confirmation
            unsigned long dd = millis() + 10000;
            bool confirmed = false;
            while (millis() < dd) {
              int tx2, ty2;
              if (touchGet(&tx2, &ty2)) {
                while (touchGet(&tx2, &ty2)) { delay(10); }
                if (tx2 >= SYS_CFM_DEL_X && tx2 <= SYS_CFM_DEL_X + SYS_CFM_DEL_W &&
                    ty2 >= SYS_CFM_DEL_Y && ty2 <= SYS_CFM_DEL_Y + SYS_CFM_DEL_H) {
                  confirmed = true; break;
                }
                if (tx2 >= SYS_CFM_CAN_X && tx2 <= SYS_CFM_CAN_X + SYS_CFM_CAN_W &&
                    ty2 >= SYS_CFM_CAN_Y && ty2 <= SYS_CFM_CAN_Y + SYS_CFM_CAN_H) break;
                if (ty2 < UI_HEADER_H) break;  // header tap cancels
              }
              delay(20);
            }
            if (confirmed) {
              int cnt = 0;
              deleteAllDumpsRecursive("/", cnt);
              char buf[32];
              snprintf(buf, sizeof(buf), "Deleted %d tags", cnt);
              showStatus(buf);
              delay(2000);
            }
            enterWifiInfo();
          }
          break;
        case S_GH_BROWSE: {
          int headerRows = (ghDepth == 0) ? 1 : 2;
          int totalRows = ghCount + headerRows;
          if (sbTapScroll(ttx, tty, totalRows, ghScroll, SB_Y, SB_H)) break;
          for (int i = 0; i < LIST_MAX_VIS; i++) {
            int idx = ghScroll + i;
            if (idx >= totalRows) break;
            int by = LIST_ROW_Y0 + i * LIST_ROW_H;
            if (ttx >= LIST_X && ttx <= LIST_X + LIST_BTN_W && tty >= by && tty <= by + LIST_BTN_H)
              { ghSel = idx; processGhBrowseTap(); break; }
          }
          break;
        }
        case S_BM_CAT_BROWSE: {
          // Sync buttons at level 0
          if (bmCatLevel == 0) {
            if (tty >= BM0_SYNC_Y && tty <= BM0_SYNC_Y + BM0_SYNC_H) {
              if (ttx >= BM0_SYNC_XL && ttx <= BM0_SYNC_XL + BM0_SYNC_W) { bmOledSyncCatalogQuick(); break; }
              if (ttx >= BM0_SYNC_XR && ttx <= BM0_SYNC_XR + BM0_SYNC_W) { bmOledSyncCatalog(); break; }
            }
          }
          int backExtra = (bmCatLevel > 0) ? 1 : 0;
          int totalRows = bmCatCount + backExtra;
          int listY0 = bmCatListY0(bmCatLevel);
          int visRows = bmCatVisRows(bmCatLevel);
          if (sbTapScroll(ttx, tty, totalRows, bmCatScroll, listY0, visRows * LIST_ROW_H)) break;
          for (int i = 0; i < visRows; i++) {
            int idx = bmCatScroll + i;
            if (idx >= totalRows) break;
            int by = listY0 + i * LIST_ROW_H;
            if (ttx >= LIST_X && ttx <= LIST_X + LIST_BTN_W && tty >= by && tty <= by + LIST_BTN_H)
              { bmCatSel = idx; processBmCatBrowseTap(); break; }
          }
          break;
        }
      }
    }
    touchStartX = -1;
    return;
  }

  // Stale-touch guard: if too long since last touch cycle, reset
  if (touchStartX >= 0 && millis() - touchStartMs > 500) {
    touchStartX = -1;
  }

  if (touchStartX < 0) {
    if (fingerUpMs && millis() - fingerUpMs < 50) return;
    consumed = false;
    touchStartX = tx; touchStartY = ty;
    lastTouchY = ty;
    dragAccum = 0; dragOccurred = false;
    touchStartMs = millis();
    return;
  }

  // Continuous touch — detect drag-scroll in browser states
  if (appState != S_DUMP_SELECT && appState != S_GH_BROWSE && appState != S_BM_CAT_BROWSE)
    return;

  // Scrollbar tap-to-jump (also catches initial touch on scrollbar)
  if (!dragOccurred) {
    if (appState == S_DUMP_SELECT) {
      if (sbTapScroll(tx, ty, fatTotalRows(), fatScroll, SB_Y, SB_H)) { drawFatBrowser(); dragOccurred = true; return; }
    } else if (appState == S_GH_BROWSE) {
      int hr = (ghDepth == 0) ? 1 : 2;
      if (sbTapScroll(tx, ty, ghCount + hr, ghScroll, SB_Y, SB_H)) { drawGhBrowser(); dragOccurred = true; return; }
    } else if (appState == S_BM_CAT_BROWSE) {
      int backExtra = (bmCatLevel > 0) ? 1 : 0;
      int totalRows = bmCatCount + backExtra;
      int listY0 = bmCatListY0(bmCatLevel);
      int vr = bmCatVisRows(bmCatLevel);
      if (sbTapScroll(tx, ty, totalRows, bmCatScroll, listY0, vr * LIST_ROW_H)) { drawBmCatBrowser(); dragOccurred = true; return; }
    }
  }

  int delta = ty - lastTouchY;
  lastTouchY = ty;
  dragAccum += delta;
  if (abs(dragAccum) >= 30) {
    int dir = (dragAccum > 0) ? 1 : -1;
    dragAccum = 0;
    dragOccurred = true;
    if (appState == S_DUMP_SELECT) scrollFatBrowser(dir);
    else if (appState == S_GH_BROWSE) scrollGhBrowse(dir);
    else if (appState == S_BM_CAT_BROWSE) scrollBmCatBrowse(dir);
  }
}

// ──────────────────────────────────────────────────────────────
//  Arduino loop()
// ──────────────────────────────────────────────────────────────
static uint32_t loopCount = 0;
void loop() {
  httpServer.handleClient();
  ttRuntimeAutoTick(WiFi.status() == WL_CONNECTED && !apMode);
  screensaverTick();
  handleTouch();

  switch (appState) {

    // ── Main menu – handled by touch ──────────────────────
    case S_SHOW_TAG:
    case S_WIFI_INFO:
    case S_LIBRARY_MENU:
      // handled by handleTouch() above
      break;

    // ── Select dump file from FAT ─────────────────────
    case S_DUMP_SELECT:
      // handled by handleTouch() via processFatBrowserTap()
      break;

    // ── Active RFID operations (enter blocking loop once) ─
    case S_READ_TAG:
      processReadTag();
      break;

    case S_CLONE_SOURCE:
      processCloneSource();
      break;

    case S_CLONE_TARGET:
      processCloneTarget();
      break;

    case S_DUMP_WRITE:
      processDumpWrite();
      break;

    case S_GH_BROWSE:
    case S_GH_DOWNLOAD:
      // handled by handleTouch() via processGhBrowseTap()
      break;

    // ── BambuMan fetch ────────────────────────────────────────
    case S_BM_CAT_BROWSE:
      // handled by handleTouch() via processBmCatBrowseTap()
      break;

    case S_BM_BROWSE:
    case S_BM_DOWNLOAD:
      processBmBrowse();
      break;

    case S_OTA_UPDATE:
      processOtaUpdate();
      break;

    case S_GEN4_MANAGE:
      processGen4Manage();
      break;

    default:
      enterReadTag();
      break;
  }
}
