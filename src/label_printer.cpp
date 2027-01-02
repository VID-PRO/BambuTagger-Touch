#include "label_printer.h"

#include <Arduino.h>
#include <Preferences.h>
#include <NimBLEDevice.h>
#include <LovyanGFX.hpp>
#include <esp_heap_caps.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <string>

#if defined(DEBUG_SERIAL) && DEBUG_SERIAL
#define LBL_LOG(fmt, ...) Serial.printf("[LBL] " fmt "\n", ##__VA_ARGS__)
#else
#define LBL_LOG(fmt, ...) do {} while (0)
#endif

// ---------------------------------------------------------------------------
// Label data captured when the TigerTag payload is created
// ---------------------------------------------------------------------------
static ClabelInfo g_labelInfo = {};

void labelClearInfo() {
  memset(&g_labelInfo, 0, sizeof(g_labelInfo));
}

void labelSetTigerLabel(const char* brand, const char* title, const char* subtitle,
                        uint8_t r, uint8_t g, uint8_t b,
                        uint32_t measure, const char* unitLabel,
                        float diamMm, uint16_t tMin, uint16_t tMax,
                        const char* footer) {
  labelClearInfo();
  snprintf(g_labelInfo.brand, sizeof(g_labelInfo.brand), "%s", brand ? brand : "");
  snprintf(g_labelInfo.title, sizeof(g_labelInfo.title), "%s", title ? title : "");
  snprintf(g_labelInfo.subtitle, sizeof(g_labelInfo.subtitle), "%s", subtitle ? subtitle : "");
  const char* unit = (unitLabel && unitLabel[0]) ? unitLabel : "g";
  if (strcmp(unit, "g") == 0) {
    snprintf(g_labelInfo.weight, sizeof(g_labelInfo.weight), "%lu g", (unsigned long)measure);
  } else {
    snprintf(g_labelInfo.weight, sizeof(g_labelInfo.weight), "%lu %s",
             (unsigned long)measure, unit);
  }
  snprintf(g_labelInfo.diameter, sizeof(g_labelInfo.diameter), "%.2f mm", diamMm);
  if (tMin == 0 && tMax == 0) {
    snprintf(g_labelInfo.temps, sizeof(g_labelInfo.temps), "n/a");
  } else if (tMax == 0) {
    snprintf(g_labelInfo.temps, sizeof(g_labelInfo.temps), "%u C", (unsigned)tMin);
  } else {
    snprintf(g_labelInfo.temps, sizeof(g_labelInfo.temps), "%u-%u C",
             (unsigned)tMin, (unsigned)tMax);
  }
  snprintf(g_labelInfo.colorHex, sizeof(g_labelInfo.colorHex), "#%02X%02X%02X", r, g, b);
  snprintf(g_labelInfo.footer, sizeof(g_labelInfo.footer), "%s", footer ? footer : "TigerTag");
  g_labelInfo.valid = true;
}

const ClabelInfo& labelGetInfo() { return g_labelInfo; }

// ---------------------------------------------------------------------------
// Local label renderer: 320 x 240 dots (40 x 30 mm at 203 dpi), 1 bit
// ---------------------------------------------------------------------------
static const int LABEL_W = 320;
static const int LABEL_H = 240;
static const int LABEL_ROW_BYTES = LABEL_W / 8;  // 40

static void drawFit(lgfx::LGFX_Sprite& cv, const char* text, int x, int y,
                    const lgfx::IFont* font, int align, uint16_t fg, int maxW) {
  if (!text) text = "";
  char buf[96];
  strlcpy(buf, text, sizeof(buf));
  size_t origLen = strlen(buf);
  size_t len = origLen;
  while (len > 1 && cv.textWidth(buf, font) > maxW) {
    buf[--len] = '\0';
  }
  if (len < origLen && len >= 3) {
    char tmp[96];
    strlcpy(tmp, buf, sizeof(tmp));
    tmp[len - 2] = '.';
    tmp[len - 1] = '.';
    for (size_t l = len; l > 2 && cv.textWidth(tmp, font) > maxW; l--) {
      tmp[l - 3] = '\0';
    }
    if (cv.textWidth(tmp, font) <= maxW) strlcpy(buf, tmp, sizeof(buf));
  }
  cv.setFont(font);
  cv.setTextDatum(align == 0 ? ML_DATUM : (align == 1 ? MC_DATUM : MR_DATUM));
  cv.setTextColor(fg, (uint16_t)0xFFFF);
  cv.drawString(buf, x, y);
}

// Builds the packed 1-bit bitmap (TSPL polarity: 1 = white, 0 = black).
static bool renderLabelBitmap(const ClabelInfo& info, uint8_t* out) {
  lgfx::LGFX_Sprite cv;
  cv.setColorDepth(16);
  cv.setPsram(true);
  if (!cv.createSprite(LABEL_W, LABEL_H)) {
    cv.setPsram(false);
    if (!cv.createSprite(LABEL_W, LABEL_H)) return false;
  }
  cv.fillSprite((uint16_t)0xFFFF);
  cv.setTextWrap(false);

  const uint16_t black = 0x0000;
  const uint16_t grey  = 0x4208;

  // Brand + product/material title
  drawFit(cv, info.brand, 14, 18, &fonts::FreeSansBold9pt7b, 0, black, 292);
  drawFit(cv, info.title, 14, 44, &fonts::FreeSansBold12pt7b, 0, black, 292);
  if (info.subtitle[0]) {
    drawFit(cv, info.subtitle, 14, 68, &fonts::FreeSans9pt7b, 0, grey, 292);
  }

  // Colour swatch with a double outline so light colours stay visible.
  unsigned rr = 128, gg = 128, bb = 128;
  if (strlen(info.colorHex) == 7) {
    unsigned v = 0;
    sscanf(info.colorHex + 1, "%06X", &v);
    rr = (v >> 16) & 0xFF; gg = (v >> 8) & 0xFF; bb = v & 0xFF;
  }
  uint16_t sw = (uint16_t)(((rr & 0xF8) << 8) | ((gg & 0xFC) << 3) | (bb >> 3));
  cv.fillRoundRect(14, 84, 72, 72, 8, sw);
  cv.drawRoundRect(14, 84, 72, 72, 8, black);
  cv.drawRoundRect(15, 85, 70, 70, 7, black);

  // Right-hand data rows
  char line[80];
  snprintf(line, sizeof(line), "Temp %s", info.temps);
  drawFit(cv, line, 98, 94, &fonts::FreeSans9pt7b, 0, black, 208);
  snprintf(line, sizeof(line), "Weight %s", info.weight);
  drawFit(cv, line, 98, 116, &fonts::FreeSans9pt7b, 0, black, 208);
  snprintf(line, sizeof(line), "Dia %s", info.diameter);
  drawFit(cv, line, 98, 138, &fonts::FreeSans9pt7b, 0, black, 208);
  snprintf(line, sizeof(line), "Color %s", info.colorHex);
  drawFit(cv, line, 98, 160, &fonts::FreeSans9pt7b, 0, black, 208);

  // Divider + footer
  cv.fillRect(14, 180, 292, 2, black);
  drawFit(cv, info.footer, 14, 208, &fonts::FreeSans9pt7b, 0, black, 190);
  drawFit(cv, "BambuTagger", 306, 208, &fonts::FreeSans9pt7b, 2, black, 130);

  // Rasterise to TSPL 1bpp (MSB = leftmost dot, 1 = white).
  for (int y = 0; y < LABEL_H; y++) {
    for (int xb = 0; xb < LABEL_ROW_BYTES; xb++) {
      uint8_t byte = 0;
      for (int bit = 0; bit < 8; bit++) {
        int x = xb * 8 + bit;
        uint16_t p = cv.readPixel(x, y);
        uint8_t r8 = (uint8_t)((((p >> 11) & 0x1F) * 255) / 31);
        uint8_t g8 = (uint8_t)((((p >> 5) & 0x3F) * 255) / 63);
        uint8_t b8 = (uint8_t)(((p & 0x1F) * 255) / 31);
        uint32_t luma = (r8 * 299u + g8 * 587u + b8 * 114u) / 1000u;
        if (luma >= 140u) byte |= (uint8_t)(0x80u >> bit);
      }
      out[y * LABEL_ROW_BYTES + xb] = byte;
    }
  }
  cv.deleteSprite();
  return true;
}

static const char TSPL_SETUP[] =
    "SIZE 40 mm,30 mm\r\n\n"
    "GAP 2 mm,0 mm\r\n"
    "DIRECTION 0,0\r\n"
    "REFERENCE 0,0\r\n"
    "DENSITY 8\r\n"
    "OFFSET 0 mm\r\n"
    "SPEED 3\r\n"
    "CLS\r\n";
static const char TSPL_BITMAP_HDR[] = "BITMAP 0,0,40,240,1,";
static const char TSPL_PRINT[] = "\r\nPRINT 1,1\r\n";

// ---------------------------------------------------------------------------
// Clabel CT221B over BLE (vendor transparent-UART GATT service)
// ---------------------------------------------------------------------------
static const std::string CLABEL_SERVICE = "49535343-FE7D-4AE5-8FA9-9FAFD205E455";
static const std::string CLABEL_WRITE   = "49535343-8841-43F4-A8D4-ECBE34729BB3";
static const std::string CLABEL_NOTIFY  = "49535343-1E4D-4BD9-BA61-23C647249616";
static const std::string CLABEL_ALT     = "49535343-ACA3-481C-91EC-D85E28A60318";

enum ClabelResult : int {
  LB_NONE = 0,
  LB_PRINTED,
  LB_NO_PAPER,
  LB_COVER_OPEN,
  LB_ERROR,
};

static volatile bool g_labelSentAll = false;
static volatile int  g_labelResult = LB_NONE;
static uint8_t g_statusBuf[9];
static uint8_t g_statusLen = 0;

static void handleStatus(uint8_t code) {
  switch (code) {
    case 0x20:
      if (g_labelSentAll) g_labelResult = LB_PRINTED;
      break;
    case 0x04: g_labelResult = LB_NO_PAPER; break;
    case 0x05: g_labelResult = LB_COVER_OPEN; break;
    case 0x01: g_labelResult = LB_ERROR; break;
    case 0x86: break;  // battery-only notification
    default: break;
  }
}

static void labelNotifyCb(NimBLERemoteCharacteristic*, uint8_t* data, size_t len, bool) {
  for (size_t i = 0; i < len; i++) {
    uint8_t b = data[i];
    if (g_statusLen == 0) {
      if (b == 0xDD) g_statusBuf[g_statusLen++] = b;
      continue;
    }
    if (g_statusLen == 1 && b != 0x00) {
      g_statusLen = (b == 0xDD) ? 1 : 0;
      if (g_statusLen == 1) g_statusBuf[0] = 0xDD;
      continue;
    }
    if (g_statusLen == 2 && b != 0x01 && b != 0x05) {
      g_statusLen = (b == 0xDD) ? 1 : 0;
      if (g_statusLen == 1) g_statusBuf[0] = 0xDD;
      continue;
    }
    if (g_statusLen == 3 && b != 0x81 && b != 0x83 && b != 0x86) {
      g_statusLen = (b == 0xDD) ? 1 : 0;
      if (g_statusLen == 1) g_statusBuf[0] = 0xDD;
      continue;
    }
    if (g_statusLen == 4 && b != 0x00) {
      g_statusLen = (b == 0xDD) ? 1 : 0;
      if (g_statusLen == 1) g_statusBuf[0] = 0xDD;
      continue;
    }
    if (g_statusLen == 5 && b != 0x01) {
      g_statusLen = (b == 0xDD) ? 1 : 0;
      if (g_statusLen == 1) g_statusBuf[0] = 0xDD;
      continue;
    }
    g_statusBuf[g_statusLen++] = b;
    if (g_statusLen < sizeof(g_statusBuf)) continue;
    g_statusLen = 0;
    if (g_statusBuf[8] != 0xDD) continue;
    uint8_t code = (g_statusBuf[3] == 0x86) ? 0x86 : g_statusBuf[6];
    handleStatus(code);
  }
}

static void loadSavedAddr(uint64_t& addr) {
  addr = 0;
  Preferences p;
  if (!p.begin("clabel", true)) return;
  if (p.isKey("addr")) p.getBytes("addr", &addr, sizeof(addr));
  p.end();
}

static void saveAddr(uint64_t addr, uint8_t type) {
  Preferences p;
  if (!p.begin("clabel", false)) return;
  p.putBytes("addr", &addr, sizeof(addr));
  p.putUChar("type", type);
  p.end();
}

static void clearSavedAddr() {
  Preferences p;
  if (!p.begin("clabel", false)) return;
  p.remove("addr");
  p.remove("type");
  p.end();
}

static uint8_t loadSavedType() {
  Preferences p;
  uint8_t type = 0;
  if (!p.begin("clabel", true)) return 0;
  if (p.isKey("type")) type = p.getUChar("type", 0);
  p.end();
  return type;
}

static std::string lowerStr(const std::string& s) {
  std::string out = s;
  for (char& c : out) c = (char)std::tolower((unsigned char)c);
  return out;
}

static bool isClabelName(const std::string& name) {
  std::string n = lowerStr(name);
  return n.find("ct221b") != std::string::npos ||
         n.find("clabel") != std::string::npos ||
         n.find("label") != std::string::npos;
}

class ClabelScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
 public:
  volatile bool found = false;
  uint64_t addr = 0;
  uint8_t type = 0;
  void onResult(NimBLEAdvertisedDevice* dev) override {
    if (found) return;
    bool match = isClabelName(dev->getName());
    if (!match) {
      NimBLEUUID svcUuid(CLABEL_SERVICE);
      for (uint8_t j = 0; j < dev->getServiceUUIDCount(); j++) {
        if (dev->getServiceUUID(j) == svcUuid) { match = true; break; }
      }
    }
    if (!match) return;
    NimBLEAddress a = dev->getAddress();
    uint64_t v = (uint64_t)a;
    if (v == 0) return;
    addr = v;
    type = a.getType();
    LBL_LOG("scan match name='%s' addr=%s type=%u rssi=%d",
            dev->getName().c_str(), a.toString().c_str(), (unsigned)type,
            (int)dev->getRSSI());
    found = true;
  }
};

// Non-blocking scan (the blocking NimBLEScan::start path can stall). Returns 0
// when no printer was found.
static uint64_t scanForClabel(uint8_t& typeOut) {
  NimBLEScan* scan = NimBLEDevice::getScan();
  // Static callback object: NimBLE may still deliver a queued advertisement
  // right after stop(); a stack-local callback could be dangling.
  static ClabelScanCallbacks cb;
  cb.found = false;
  cb.addr = 0;
  cb.type = 0;
  scan->setAdvertisedDeviceCallbacks(&cb, false);
  scan->setActiveScan(true);
  scan->setInterval(100);
  scan->setWindow(80);
  // NimBLE-Arduino 1.4.x start() takes the duration in SECONDS.
  bool started = scan->start(3, nullptr, false);
  unsigned long t0 = millis();
  while (started && !cb.found && millis() - t0 < 4000) {
    delay(20);
  }
  scan->stop();
  unsigned long ts = millis();
  while (scan->isScanning() && millis() - ts < 500) delay(10);
  delay(30);
  scan->setAdvertisedDeviceCallbacks(nullptr, false);
  scan->clearResults();
  typeOut = cb.type;
  return cb.found ? cb.addr : 0;
}

static bool connectClabelWithRetry(NimBLEClient* client, const NimBLEAddress &addr) {
  if (!client) return false;
  for (int attempt = 0; attempt < 4; attempt++) {
    if (client->connect(addr)) return true;
    LBL_LOG("connect attempt %d failed err=%d", attempt + 1, (int)client->getLastError());
    delay(250 + attempt * 250);
  }
  return false;
}

// Renders and sends the label. Returns true on success.
bool labelPrintClabel(char* err, size_t errCap, unsigned long* elapsedMs) {
  auto setErr = [&](const char* msg) {
    if (err && errCap) snprintf(err, errCap, "%s", msg);
  };
  if (err && errCap) err[0] = '\0';
  unsigned long tStart = millis();
  const ClabelInfo& info = g_labelInfo;
  if (!info.valid) {
    setErr("No label data");
    return false;
  }

  // Build the TSPL job in PSRAM (falls back to internal RAM).
  const size_t setupLen = sizeof(TSPL_SETUP) - 1;
  const size_t hdrLen = sizeof(TSPL_BITMAP_HDR) - 1;
  const size_t bmpLen = (size_t)LABEL_ROW_BYTES * LABEL_H;
  const size_t printLen = sizeof(TSPL_PRINT) - 1;
  const size_t total = setupLen + hdrLen + bmpLen + printLen;
  uint8_t* job = (uint8_t*)heap_caps_malloc(total, MALLOC_CAP_SPIRAM);
  if (!job) job = (uint8_t*)malloc(total);
  if (!job) {
    setErr("Out of memory");
    return false;
  }
  uint8_t* bmp = job + setupLen + hdrLen;
  if (!renderLabelBitmap(info, bmp)) {
    free(job);
    setErr("Rendering failed");
    return false;
  }
  memcpy(job, TSPL_SETUP, setupLen);
  memcpy(job + setupLen, TSPL_BITMAP_HDR, hdrLen);
  memcpy(job + setupLen + hdrLen + bmpLen, TSPL_PRINT, printLen);

  bool ok = false;
  std::string failReason;
  NimBLEClient* client = nullptr;
  // Static scan callback state lives in scanForClabel; nothing else here.

  LBL_LOG("print start: heap=%u info=%s/%s", (unsigned)ESP.getFreeHeap(), info.brand, info.title);
  NimBLEDevice::init("BambuTagger-TagBuddy");
  LBL_LOG("BLE init ok: heap=%u", (unsigned)ESP.getFreeHeap());
  NimBLEDevice::setPower(ESP_PWR_LVL_P3);

  uint64_t savedAddr = 0;
  loadSavedAddr(savedAddr);
  uint8_t savedType = loadSavedType();

  NimBLERemoteCharacteristic* wr = nullptr;
  NimBLERemoteCharacteristic* notifyChr = nullptr;

  auto tryConnect = [&](uint64_t addr, uint8_t type) -> bool {
    if (addr == 0) return false;
    if (!client) client = NimBLEDevice::createClient();
    client->setConnectTimeout(6);
    if (!connectClabelWithRetry(client, NimBLEAddress(addr, type))) return false;
    NimBLERemoteService* svc = client->getService(NimBLEUUID(CLABEL_SERVICE));
    if (!svc) { client->disconnect(); return false; }
    NimBLERemoteCharacteristic* w = svc->getCharacteristic(NimBLEUUID(CLABEL_WRITE));
    if (!w) w = svc->getCharacteristic(NimBLEUUID(CLABEL_ALT));
    if (!w) { client->disconnect(); return false; }
    NimBLERemoteCharacteristic* n = svc->getCharacteristic(NimBLEUUID(CLABEL_NOTIFY));
    if (!n) n = svc->getCharacteristic(NimBLEUUID(CLABEL_ALT));
    wr = w;
    notifyChr = (n != nullptr) ? n : nullptr;
    return true;
  };

  bool connected = false;
  if (savedAddr != 0) {
    connected = tryConnect(savedAddr, savedType);
    if (!connected) clearSavedAddr();
  }
  if (!connected) {
    uint8_t foundType = 0;
    uint64_t found = scanForClabel(foundType);
    LBL_LOG("BLE scan found=%d", found ? 1 : 0);
    if (found != 0) {
      connected = tryConnect(found, foundType);
      if (connected) saveAddr(found, foundType);
    }
  }
  LBL_LOG("connected=%d heap=%u", connected ? 1 : 0, (unsigned)ESP.getFreeHeap());

  if (!connected) {
    failReason = "Printer not found";
  } else {
    g_labelSentAll = false;
    g_labelResult = LB_NONE;
    g_statusLen = 0;
    bool hasNotify = false;
    if (notifyChr != nullptr) {
      hasNotify = notifyChr->subscribe(true, labelNotifyCb);
    }
    LBL_LOG("sending %u bytes notify=%d heap=%u", (unsigned)total,
            hasNotify ? 1 : 0, (unsigned)ESP.getFreeHeap());

    // Pace 20-byte writes like the vendor app.
    bool useRsp = wr->canWrite() && !wr->canWriteNoResponse();
    size_t sent = 0;
    int retries = 0;
    bool sendOk = true;
    unsigned long sendStart = millis();
    while (sent < total) {
      if (millis() - sendStart > 45000) {
        sendOk = false;
        failReason = "Send timeout";
        break;
      }
      size_t n = total - sent;
      if (n > 20) n = 20;
      bool wrote = wr->writeValue(job + sent, n, useRsp);
      if (!wrote) {
        if (++retries > 400) { sendOk = false; failReason = "Send failed"; break; }
        delay(15);
        if (!client->isConnected()) { sendOk = false; failReason = "Connection lost"; break; }
        continue;
      }
      retries = 0;
      sent += n;
      if (sent >= total) g_labelSentAll = true;
      delay(15);
      if (!client->isConnected() && sent < total) {
        sendOk = false;
        failReason = "Connection lost";
        break;
      }
    }

    LBL_LOG("send done ok=%d sent=%u/%u took=%lums heap=%u",
            sendOk ? 1 : 0, (unsigned)sent, (unsigned)total,
            millis() - sendStart, (unsigned)ESP.getFreeHeap());
    if (sendOk) {
      g_labelSentAll = true;
      unsigned long waitStart = millis();
      unsigned long waitLimit = hasNotify ? 4000 : 1500;
      int res = LB_NONE;
      while (millis() - waitStart < waitLimit) {
        res = g_labelResult;
        if (res != LB_NONE) break;
        if (!client->isConnected()) break;  // printer may drop the link when done
        delay(20);
      }
      LBL_LOG("wait done res=%d took=%lums connected=%d heap=%u", res,
              millis() - waitStart, client->isConnected() ? 1 : 0,
              (unsigned)ESP.getFreeHeap());
      if (res == LB_PRINTED) {
        ok = true;
      } else if (res == LB_NO_PAPER) {
        failReason = "No paper";
      } else if (res == LB_COVER_OPEN) {
        failReason = "Cover open";
      } else if (res == LB_ERROR) {
        failReason = "Printer error";
      } else {
        // All bytes were accepted; a quiet printer still finishes the job.
        ok = true;
      }
    }
  }

  // Remove our client from NimBLE's list before deinit(true). NimBLE-Arduino
  // 1.4.3's deinit(true) corrupts its iterator when deleteClient() erases an
  // entry from m_cList, which crashed/rebooted the Touch right after printing.
  if (client) {
    if (client->isConnected()) client->disconnect();
    unsigned long dt0 = millis();
    while (client->isConnected() && millis() - dt0 < 2500) {
      delay(20);
    }
    bool stillConnected = client->isConnected();
    delay(50);
    if (!stillConnected) {
      NimBLEDevice::deleteClient(client);
      client = nullptr;
    } else {
      LBL_LOG("BLE still connected - keeping client for a later cleanup");
    }
  }
  // Only deinit with an empty client list (see note above).
  LBL_LOG("cleanup: list=%u heap=%u",
          (unsigned)NimBLEDevice::getClientListSize(), (unsigned)ESP.getFreeHeap());
  if (NimBLEDevice::getClientListSize() == 0) {
    NimBLEDevice::deinit(true);
    LBL_LOG("BLE deinit ok: heap=%u", (unsigned)ESP.getFreeHeap());
  } else {
    LBL_LOG("BLE deinit skipped (%u client(s) still registered)",
            (unsigned)NimBLEDevice::getClientListSize());
  }
  free(job);

  if (!ok) setErr(failReason.empty() ? "Print failed" : failReason.c_str());
  if (elapsedMs) *elapsedMs = millis() - tStart;
  return ok;
}
