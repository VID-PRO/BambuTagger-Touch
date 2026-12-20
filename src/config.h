#pragma once
/*
 * config.h — User-editable defaults (compile-time fallbacks)
 *
 * Modeled after BambuTagger-Console/src/config.h.
 *
 * Changing these values requires a recompile.  Runtime overrides
 * (WiFi credentials, preferences, etc.) are stored in NVS.
 */

// ── Version info ──────────────────────────────────────────────
#define APP_NAME    "BambuTagger-Touch"

// ── Debug ─────────────────────────────────────────────────────
//  Set DEBUG_SERIAL to 0 to strip all Serial debug output from
//  the build (saves flash / improves speed).
#ifndef DEBUG_SERIAL
#define DEBUG_SERIAL 1
#endif

// ── WiFi Access Point (fallback when no WiFi configured) ──────
#define AP_SSID "BambuTagger-Touch"
#define HOSTNAME "BambuTagger-Touch"
#define AP_PASS "987654321"

// ── OTA / Firmware updates ────────────────────────────────────
#define FIRMWARE_VERSION "2.0.1"
#define OTA_REPO         "VID-PRO/BambuTagger-Touch"

// ── GitHub dump source (queengooborg/Bambu-Lab-RFID-Library) ──
#define GITHUB_API_HOST "api.github.com"
#define GITHUB_RAW_HOST "raw.githubusercontent.com"
#define GITHUB_REPO_PATH "/queengooborg/Bambu-Lab-RFID-Library"
#define GITHUB_RAW_PREFIX "https://raw.githubusercontent.com/queengooborg/Bambu-Lab-RFID-Library/main/"

// ── RFID (RC522 on HSPI) ──────────────────────────────────────
#define PIN_RFID_CS  18
#define PIN_RFID_RST 17

// ── MIFARE Classic 1K layout ──────────────────────────────────
#define MIFARE_BLOCKS      64
#define BYTES_PER_BLOCK    16
#define DUMP_SIZE          (MIFARE_BLOCKS * BYTES_PER_BLOCK)  // 1024
#define NUM_SECTORS        16
#define BLOCKS_PER_SECTOR  4

// ── NDEF parser limits ────────────────────────────────────────
#define NDEF_MAX_RECORDS  4
#define NDEF_MAX_PAYLOAD  320

// ── NTAG tag layout ───────────────────────────────────────────
#define NTAG_MAX_PAGES     48
#define TT_USER_PAGE_START  4
#define TT_USER_BYTE_START (TT_USER_PAGE_START * 4)     // = 16
#define TT_MIN_READ_PAGES  (TT_USER_PAGE_START + 25)    // 29

// ── Display (ESP32-8048S043 / Guition JC8048W550, 800×480) ───
#define LCD_WIDTH   800
#define LCD_HEIGHT  480

// ── SpoolBuddy-style colour palette (RGB565) ──────────────────
// Mirrors BambuTagger-Console / BambuTagger-SpoolBuddy:
// dark #1A1A1A background, #2D2D2D bars/cards, #3D3D3D borders,
// Bambu green #00C64D accent, amber warnings, soft red danger.
#define COL_BG        0x18C3  // #1A1A1A  screen background
#define COL_BAR       0x2965  // #2D2D2D  header / title / status / nav / cards
#define COL_CARD      COL_BAR
#define COL_SIDEBAR   COL_BAR
#define COL_BORDER    0x39E7  // #3D3D3D  card + button borders
#define COL_SLATE     COL_BORDER
#define COL_PROGRESS  COL_BORDER
#define COL_TEXT      0xF7BE  // #F5F5F5  primary text
#define COL_MUTED     0xA514  // #A0A0A0  secondary text / captions
#define COL_SUBTEXT   COL_MUTED
#define COL_DIM       0x8410  // #808080  inactive nav / icons
#define COL_GREY      COL_DIM
#define COL_ACC       0x0629  // #00C64D  Bambu green accent
#define COL_BLUE      COL_ACC
#define COL_ACC_DARK  0x0568  // #00AE42  primary button fill
#define COL_ACC_BG    0x11A3  // #14361F  selected / accent soft fill
#define COL_AMBER     0xE506  // #E0A030  warning / connecting
#define COL_ORANGE    COL_AMBER
#define COL_RED       0xF206  // #F44336  danger / failed
#define COL_RED_SOFT  0xFC51  // #FF8888  danger text
#define COL_RED_BG    0x38C3  // #3A1A1A  danger button fill

// ── SpoolBuddy-style layout (800 x 480, matches Console) ──────
//   header 40 px | content 348 px | status strip 26 px | nav 48 px
//   with 6 px gaps between the bands.
#define UI_HEADER_H   40
#define UI_GAP        6
#define UI_CONTENT_Y  46
#define UI_CONTENT_H  348
#define UI_CONTENT_BOTTOM (UI_CONTENT_Y + UI_CONTENT_H)  // 394
#define UI_TITLE_Y    46
#define UI_TITLE_H    28
#define UI_BODY_Y     82
#define UI_STATUS_Y   400
#define UI_STATUS_H   26
#define UI_NAV_Y      432
#define UI_NAV_H      48
