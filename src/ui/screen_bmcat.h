// screen_bmcat.h — extracted from main.cpp

struct BmCatEntry {
  char label[32];
};
static BmCatEntry bmCatEntries[BM_MAX_ENTRIES];
static int bmCatCount = 0;
static int bmCatSel = 0;
static int bmCatScroll = 0;
static int bmCatLevel = 0;  // 0=material, 1=type, 2=color, 3=uid
static char bmCatMat[32] = "";
static char bmCatType[32] = "";
static char bmCatColor[32] = "";

// BambuMan catalog browser layout (shared with handleTouch() in main.cpp)
#define BM0_SYNC_XL 14
#define BM0_SYNC_XR 414
#define BM0_SYNC_W  372
#define BM0_SYNC_Y  104
#define BM0_SYNC_H  42
#define BM0_LIST_Y0 156
static inline int bmCatListY0(int level) { return (level == 0) ? BM0_LIST_Y0 : LIST_ROW_Y0; }
static inline int bmCatVisRows(int level) {
  if (level != 0) return LIST_MAX_VIS;
  int n = (UI_CONTENT_BOTTOM - BM0_LIST_Y0 - LIST_BTN_H) / LIST_ROW_H + 1;
  if (n > LIST_MAX_VIS) n = LIST_MAX_VIS;
  if (n < 1) n = 1;
  return n;
}

static void bmProgressScreen(const char* line1, const char* line2 = nullptr, int pct = -1) {
  g_navTab = 3;
  uiSetStatus(pct >= 0 ? "BambuMan sync" : "BambuMan library", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("BambuMan Sync");
  uiDrawCard(80, 104, 640, 216, 12);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_TEXT, COL_BAR);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  if (pct >= 0) {
    lcd.drawString(line1 ? line1 : "", LCD_WIDTH / 2, 142);
    if (line2 && line2[0]) {
      lcd.setFont(&fonts::FreeSans9pt7b);
      lcd.setTextColor(COL_MUTED, COL_BAR);
      lcd.drawString(line2, LCD_WIDTH / 2, 176);
    }
    int barX = 110, barY = 204, barW = 580, barH = 16;
    lcd.fillRoundRect(barX, barY, barW, barH, 8, COL_BORDER);
    int v = constrain(pct, 0, 100);
    int fill = (int)((long)v * barW / 100);
    if (fill > 0) {
      if (fill < barH) fill = barH;
      lcd.fillRoundRect(barX, barY, fill, barH, 8, COL_ACC);
    }
    char ps[16];
    snprintf(ps, sizeof(ps), "%d%%", v);
    lcd.setFont(&fonts::FreeSansBold18pt7b);
    lcd.setTextColor(COL_ACC, COL_BAR);
    lcd.drawString(ps, LCD_WIDTH / 2, 262);
  } else if (line2 && line2[0]) {
    lcd.drawString(line1 ? line1 : "", LCD_WIDTH / 2, 184);
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextColor(COL_MUTED, COL_BAR);
    lcd.drawString(line2, LCD_WIDTH / 2, 220);
  } else {
    lcd.drawString(line1 ? line1 : "", LCD_WIDTH / 2, 206);
  }
  drawFooter(); lcdUpdate();
}
struct BmCacheL0E { char mat[32]; };
struct BmCacheL1E { char mat[32]; char type[32]; };
struct BmCacheL2E { char mat[32]; char type[32]; char color[32]; };

static BmCacheL0E bmCL0[BM_CACHE_L0];
static int        bmCL0n = 0;
static BmCacheL1E bmCL1[BM_CACHE_L1];
static int        bmCL1n = 0;
static BmCacheL2E bmCL2[BM_CACHE_L2];
static int        bmCL2n = 0;
static bool       bmCacheValid = false;
String buildBmFilePath(const String& m, const String& t, const String& c, const String& uid) {
  return "/" + m + "/" + t + "/" + c + "/" + uid + ".bin";
}
bool bmLookupCatalog(const String& uid, String& outMat, String& outType, String& outCol) {
  DisplayPauseGuard _dpg;
  if (!FFat.exists("/BM/catalog.json")) return false;
  File f = FFat.open("/BM/catalog.json", "r");
  if (!f) return false;
  String needle = "\"u\":\"" + uid + "\"";
  String carry = "";
  carry.reserve(512);
  bool found = false;
  while (f.available() && !found) {
    char buf[128];
    int n = f.read((uint8_t*)buf, sizeof(buf) - 1);
    buf[n] = 0;
    carry += buf;
    int pos = carry.indexOf(needle);
    if (pos >= 0) {
      int start = carry.lastIndexOf('{', pos);
      int end = carry.indexOf('}', pos);
      if (start >= 0 && end > pos) {
        String obj = carry.substring(start, end + 1);
        StaticJsonDocument<256> doc;
        if (deserializeJson(doc, obj) == DeserializationError::Ok) {
          outMat = doc["m"] | "";
          outType = doc["t"] | "";
          outCol = doc["c"] | "";
          found = true;
        }
      }
    }
    // Keep overlap to avoid splitting across the needle
    if ((int)carry.length() > 512) carry = carry.substring(carry.length() - (int)needle.length() - 20);
  }
  f.close();
  return found;
}
void bmIndexAdd(const String& path) {
  DisplayPauseGuard _dpg;
  if (!FFat.exists("/BM")) FFat.mkdir("/BM");
  // Check for duplicate
  File fr = FFat.open("/BM/index.txt", "r");
  if (fr) {
    while (fr.available()) {
      String line = fr.readStringUntil('\n');
      line.trim();
      if (line == path) {
        fr.close();
        return;
      }
    }
    fr.close();
  }
  File fa = FFat.open("/BM/index.txt", "a");
  if (fa) {
    fa.println(path);
    fa.close();
  }
}
void apiBmList() {
  DisplayPauseGuard _dpg;
  if (!FFat.exists("/BM/index.txt")) {
    httpServer.send(200, "application/json", "[]");
    return;
  }
  File f = FFat.open("/BM/index.txt", "r");
  if (!f) {
    httpServer.send(200, "application/json", "[]");
    return;
  }
  String out = "[", newIdx = "";
  bool first = true;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (line.length() == 0) continue;
    if (!FFat.exists(line)) continue;  // prune stale
    File fc = FFat.open(line, "r");
    int sz = fc ? (int)fc.size() : 0;
    if (fc) fc.close();
    if (!first) out += ",";
    first = false;
    String p = line;
    p.replace("\"", "\\\"");
    out += "{\"path\":\"" + p + "\",\"size\":" + sz + "}";
    newIdx += line + "\n";
  }
  f.close();
  out += "]";
  File fw = FFat.open("/BM/index.txt", "w");  // rewrite without stale entries
  if (fw) {
    fw.print(newIdx);
    fw.close();
  }
  httpServer.send(200, "application/json", out);
}
static bool bmReadExact(WiFiClient* s, uint8_t* buf, int n) {
  int got = 0;
  unsigned long t0 = millis();
  while (got < n) {
    int avail = s->available();
    if (avail > 0) {
      int want = n - got;
      if (avail < want) want = avail;
      int r = s->read(buf + got, want);
      if (r > 0) {
        got += r;
        t0 = millis();
        continue;
      }
    }
    if (!s->connected() && s->available() <= 0) return false;
    if (millis() - t0 > 20000) return false;  // network stall -> abort cleanly
    delay(2);
    yield();
  }
  return true;
}
static bool bmSkipBytes(WiFiClient* s, int n) {
  uint8_t tmp[64];
  while (n > 0) {
    int c = min(n, (int)sizeof(tmp));
    if (!bmReadExact(s, tmp, c)) return false;
    n -= c;
  }
  return true;
}
static bool bmInflateToFile(WiFiClient* s, long compSize, long uncompSize, File& outF) {
  static tinfl_decompressor inflator;
  tinfl_init(&inflator);
  static uint8_t inBuf[512];
  static uint8_t outBuf[512];
  long remain = compSize;
  bool done = false;

  while (remain > 0) {
    size_t inLen = min((long)sizeof(inBuf), remain);
    if (!bmReadExact(s, inBuf, inLen)) return false;
    remain -= inLen;

    size_t inOfs = 0;
    while (inOfs < inLen && !done) {
      size_t outLen = sizeof(outBuf);
      size_t inUsed = inLen - inOfs;
      tinfl_status st = tinfl_decompress(&inflator, inBuf + inOfs, &inUsed,
                                          outBuf, outBuf, &outLen, 0);
      if (st < 0) return false;
      inOfs += inUsed;
      if (outLen > 0) outF.write(outBuf, outLen);
      if (st == TINFL_STATUS_DONE) { done = true; break; }
    }
  }
  return done;
}
String bmFindZipUrl() {
  struct tm t;
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  if (!getLocalTime(&t, 8000)) {
    DBGLN("[BM] NTP failed");
    return "";
  }
  for (int i = 0; i < 7; i++) {
    struct tm tt = t;
    tt.tm_mday -= i;
    mktime(&tt);
    char url[80];
    snprintf(url, sizeof(url),
             "https://bambuman.ee/files/data_%04d-%02d-%02d.zip",
             tt.tm_year + 1900, tt.tm_mon + 1, tt.tm_mday);
    HTTPClient hc;
    hc.begin(url);
    hc.addHeader("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64) BambuTagger/1.0");
    int code = hc.sendRequest("HEAD");
    hc.end();
    DBGF("[BM] probe %s -> %d\n", url, code);
    if (code == 200) return String(url);
  }
  return "";
}
void bmCacheInvalidate() {
  bmCL0n = 0; bmCL1n = 0; bmCL2n = 0;
  bmCacheValid = false;
  DBGLN("[BM] Cache invalidated");
}

// ---------------------------------------------------------------------------
//  BambuMan full download: compact compressed pack (/BM/pack.bin + pack.idx)
//  Storing 11k x 1 KB dumps as individual files does not fit the 12 MB FFat
//  partition (4 KB clusters); the packed store keeps the compressed ZIP
//  streams (about 7.3 MB) and inflates a dump on demand.
// ---------------------------------------------------------------------------
struct BmSyncResult { bool ok; int count; String error; };
struct BmPackFileHeader { char magic[8]; uint32_t version; };
struct BmPackIdxRec {
  char uid[16];
  uint32_t offset;
  uint32_t csize;
  uint16_t usize;
  uint8_t method;
  uint8_t reserved;
};
static const char* const BM_PACK_PATH = "/BM/pack.bin";
static const char* const BM_PACK_IDX  = "/BM/pack.idx";
static const char* const BM_CAT_PATH  = "/BM/catalog.json";
static const char* const BM_CACHE_DIR = "/BM/cache";

static String bmErrText(int code) {
  return String("HTTP ") + String(code);
}

static String bmCachePathForUid(const String& uid) {
  return String(BM_CACHE_DIR) + "/" + uid + ".bin";
}

// Remove extracted offline dumps from /BM/cache (flat directory). Returns count.
static int bmClearPackCache() {
  DisplayPauseGuard _dpg;
  int removed = 0;
  for (int guard = 0; guard < 20000; guard++) {
    File dir = FFat.open(BM_CACHE_DIR);
    if (!dir || !dir.isDirectory()) { if (dir) dir.close(); break; }
    String target = "";
    File f = dir.openNextFile();
    while (f) {
      String fn = f.name();
      int sl = fn.lastIndexOf('/');
      String bn = sl >= 0 ? fn.substring(sl + 1) : fn;
      bool isDir = f.isDirectory();
      f.close();
      if (!isDir && bn.length() > 0) target = String(BM_CACHE_DIR) + "/" + bn;
      break;
    }
    dir.close();
    if (target.isEmpty()) break;
    if (!FFat.remove(target)) break;
    removed++;
  }
  FFat.rmdir(BM_CACHE_DIR);
  return removed;
}

// Delete an orphaned pack.bin/pack.idx pair member (e.g. after a failed/old cleanup).
void bmPackCleanupOrphan() {
  DisplayPauseGuard _dpg;
  bool hasPack = FFat.exists(BM_PACK_PATH);
  bool hasIdx = FFat.exists(BM_PACK_IDX);
  if (hasPack == hasIdx) return;
  if (hasIdx) FFat.remove(BM_PACK_IDX);
  if (hasPack) FFat.remove(BM_PACK_PATH);
  DBGLN("[BM]  Removed orphan full-download file");
}

// Storage accounting for /api/status: bytes are cluster-rounded (4 KB FFat clusters).
static void bmGetStorageDetails(bool& installed, int& tags, uint32_t& fullBytes, uint32_t& catalogBytes) {
  DisplayPauseGuard _dpg;
  installed = false;
  tags = 0;
  fullBytes = 0;
  catalogBytes = fatFileAllocBytes(BM_CAT_PATH);
  bool hasPack = FFat.exists(BM_PACK_PATH);
  bool hasIdx = FFat.exists(BM_PACK_IDX);
  if (hasPack) fullBytes += fatFileAllocBytes(BM_PACK_PATH);
  if (hasIdx) fullBytes += fatFileAllocBytes(BM_PACK_IDX);
  File dir = FFat.open(BM_CACHE_DIR);
  if (dir && dir.isDirectory()) {
    File f = dir.openNextFile();
    while (f) {
      if (!f.isDirectory()) fullBytes += fatSizeAllocBytes((uint32_t)f.size());
      f = dir.openNextFile();
    }
  }
  if (dir) dir.close();
  if (hasPack && hasIdx) {
    File idx = FFat.open(BM_PACK_IDX, "r");
    if (idx) {
      BmPackFileHeader hdr;
      if (idx.read((uint8_t*)&hdr, sizeof(hdr)) == sizeof(hdr) &&
          memcmp(hdr.magic, "BMPACK01", 8) == 0 && hdr.version == 1) {
        uint32_t sz = (uint32_t)idx.size();
        uint32_t body = sz > sizeof(hdr) ? sz - sizeof(hdr) : 0;
        tags = (int)(body / sizeof(BmPackIdxRec));
        installed = tags > 0;
      }
      idx.close();
    }
  }
}

struct BmRemoveResult { bool ok; int removed; uint32_t freed; };
static void bmRemoveFullDownloadData(BmRemoveResult& res) {
  DisplayPauseGuard _dpg;
  res.ok = false; res.removed = 0; res.freed = 0;
  uint32_t before = (uint32_t)FFat.usedBytes();
  if (FFat.exists(BM_PACK_PATH) && FFat.remove(BM_PACK_PATH)) res.removed++;
  if (FFat.exists(BM_PACK_IDX) && FFat.remove(BM_PACK_IDX)) res.removed++;
  res.removed += bmClearPackCache();
  uint32_t after = (uint32_t)FFat.usedBytes();
  res.freed = before > after ? before - after : 0;
  res.ok = true;
}

static bool bmCopyStreamToPack(WiFiClient* stream, File& packF, uint32_t bytes,
                               uint32_t& packSize, long& downloaded,
                               bool& readErr, bool& fatErr) {
  static uint8_t buf[512];
  while (bytes > 0) {
    int chunk = min((int)sizeof(buf), (int)bytes);
    if (!bmReadExact(stream, buf, chunk)) { readErr = true; return false; }
    if (packF.write(buf, chunk) != (size_t)chunk) { fatErr = true; return false; }
    bytes -= chunk;
    packSize += chunk;
    downloaded += chunk;
  }
  return true;
}

static bool bmInflateFromPack(File& pf, uint32_t csize, uint8_t* out, size_t outCap) {
  static tinfl_decompressor inflator;
  static uint8_t inBuf[512];
  tinfl_init(&inflator);
  long remain = (long)csize;
  size_t outPos = 0;
  bool done = false;
  while (!done) {
    if (remain <= 0) return false;  // stream ended before deflate end marker
    size_t inLen = min((long)sizeof(inBuf), remain);
    if (pf.read(inBuf, inLen) != inLen) return false;
    remain -= inLen;
    size_t inOfs = 0;
    bool needMoreInput = false;
    while (inOfs < inLen && !done) {
      size_t inUsed = inLen - inOfs;
      size_t outLen = outCap - outPos;
      if (outLen == 0) return false;
      uint32_t flags = TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF;
      if (remain > 0) flags |= TINFL_FLAG_HAS_MORE_INPUT;
      tinfl_status st = tinfl_decompress(&inflator, inBuf + inOfs, &inUsed,
                                         out, out + outPos, &outLen, flags);
      if (st < 0) return false;
      inOfs += inUsed;
      outPos += outLen;
      if (st == TINFL_STATUS_DONE) { done = true; break; }
      if (st == TINFL_STATUS_NEEDS_MORE_INPUT) { needMoreInput = true; break; }
      if (st == TINFL_STATUS_HAS_MORE_OUTPUT) return false;
    }
    if (!done && !needMoreInput && inOfs < inLen) return false;
  }
  return done && outPos == outCap;
}

static bool bmPackExtract(const String& uid, const String& outPath) {
  DisplayPauseGuard _dpg;
  if (!FFat.exists(BM_PACK_IDX) || !FFat.exists(BM_PACK_PATH)) return false;
  File idx = FFat.open(BM_PACK_IDX, "r");
  if (!idx) return false;
  BmPackFileHeader hdr;
  if (idx.read((uint8_t*)&hdr, sizeof(hdr)) != sizeof(hdr) ||
      memcmp(hdr.magic, "BMPACK01", 8) != 0 || hdr.version != 1) {
    idx.close();
    return false;
  }
  BmPackIdxRec rec;
  bool found = false;
  while (idx.read((uint8_t*)&rec, sizeof(rec)) == sizeof(rec)) {
    if (strncmp(rec.uid, uid.c_str(), sizeof(rec.uid) - 1) == 0) { found = true; break; }
  }
  idx.close();
  if (!found) return false;
  if (rec.csize == 0 || rec.csize > 4096 || rec.usize != DUMP_SIZE) return false;
  if (rec.method != 0 && rec.method != 8) return false;

  uint8_t* dumpTmp = (uint8_t*)malloc(DUMP_SIZE);
  if (!dumpTmp) return false;
  File pf = FFat.open(BM_PACK_PATH, "r");
  bool ok = false;
  if (pf) {
    if (pf.seek(rec.offset)) {
      if (rec.method == 0) ok = (rec.csize == DUMP_SIZE && pf.read(dumpTmp, DUMP_SIZE) == DUMP_SIZE);
      else ok = bmInflateFromPack(pf, rec.csize, dumpTmp, DUMP_SIZE);
    }
    pf.close();
  }
  if (!ok) { free(dumpTmp); return false; }

  ensureParentDirs(outPath);
  File out = FFat.open(outPath, "w");
  if (!out) { free(dumpTmp); return false; }
  ok = (out.write(dumpTmp, DUMP_SIZE) == DUMP_SIZE);
  out.close();
  free(dumpTmp);
  if (!ok) FFat.remove(outPath);
  return ok;
}

// Read the ZIP EOCD from the last 512 bytes and return the central-directory offset.
// Local file entries end exactly there; using that as progress denominator makes the
// stream progress reach 100% instead of stopping at ~85% (the CD is not streamed).
static long bmFindCentralDirOffset(const String& zipUrl, long fileSize) {
  if (fileSize <= 22) return -1;
  uint8_t tail[512] = {};
  long ts = fileSize - 512;
  if (ts < 0) ts = 0;
  HTTPClient hc;
  hc.begin(zipUrl);
  hc.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
  hc.addHeader("Range", "bytes=" + String(ts) + "-");
  int code = hc.GET();
  if (code != 200 && code != 206) { hc.end(); return -1; }
  WiFiClient* s = hc.getStreamPtr();
  int want = (int)min((long)512, fileSize - ts);
  bool ok = bmReadExact(s, tail, want);
  hc.end();
  if (!ok || want < 22) return -1;
  for (int i = want - 22; i >= 0; i--) {
    if (tail[i] == 0x50 && tail[i+1] == 0x4B && tail[i+2] == 0x05 && tail[i+3] == 0x06) {
      long cd_size = (long)tail[i+12] | ((long)tail[i+13] << 8)
                   | ((long)tail[i+14] << 16) | ((long)tail[i+15] << 24);
      long cd_offset = (long)tail[i+16] | ((long)tail[i+17] << 8)
                     | ((long)tail[i+18] << 16) | ((long)tail[i+19] << 24);
      if (cd_offset > 22 && cd_offset + cd_size <= fileSize) return cd_offset;
      break;
    }
  }
  return -1;
}

static bool bmQuickSyncCatalog(bool showProgress, BmSyncResult& res) {
  res.ok = false; res.count = 0; res.error = "";
  if (WiFi.status() != WL_CONNECTED) { res.error = "Kein WLAN"; return false; }
  if (showProgress) { bmProgressScreen("1/3 Find ZIP..."); ledSet(0, 0, 80); }
  String zipUrl = bmFindZipUrl();
  if (zipUrl.isEmpty()) { res.error = "ZIP nicht gefunden"; return false; }

  if (showProgress) bmProgressScreen("2/3 Read catalog...");
  long fileSize = 0;
  {
    HTTPClient hc;
    hc.begin(zipUrl);
    hc.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
    hc.sendRequest("HEAD");
    fileSize = hc.getSize();
    hc.end();
  }
  if (fileSize <= 0) { res.error = "HEAD fehlgeschlagen"; return false; }

  uint8_t tail[512] = {};
  {
    long ts = fileSize - 512;
    if (ts < 0) ts = 0;
    HTTPClient hc;
    hc.begin(zipUrl);
    hc.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
    hc.addHeader("Range", "bytes=" + String(ts) + "-");
    hc.GET();
    WiFiClient* s = hc.getStreamPtr();
    int got = 0;
    unsigned long t0 = millis();
    while (got < 512 && millis() - t0 < 12000) {
      int r = s->readBytes(tail + got, 512 - got);
      if (r > 0) { got += r; t0 = millis(); }
      else delay(10);
    }
    hc.end();
    if (got < 22) { res.error = "Katalog unvollstaendig"; return false; }
  }

  long cd_offset = -1, cd_size = -1;
  for (int i = 510; i >= 0; i--) {
    if (tail[i] == 0x50 && tail[i+1] == 0x4B && tail[i+2] == 0x05 && tail[i+3] == 0x06) {
      cd_size = (long)tail[i+12] | ((long)tail[i+13]<<8) | ((long)tail[i+14]<<16) | ((long)tail[i+15]<<24);
      cd_offset = (long)tail[i+16] | ((long)tail[i+17]<<8) | ((long)tail[i+18]<<16) | ((long)tail[i+19]<<24);
      break;
    }
  }
  if (cd_offset < 0 || cd_size <= 0) { res.error = "ZIP-Verzeichnis nicht gefunden"; return false; }

  if (showProgress) { bmProgressScreen("3/3 Writing..."); ledSet(255,200,0); }
  File outF;
  {
    DisplayPauseGuard _dpg;
    if (!FFat.exists("/BM")) FFat.mkdir("/BM");
    FFat.remove(BM_CAT_PATH);
    outF = FFat.open(BM_CAT_PATH, "w");
  }
  if (!outF) { res.error = "FAT-Speicher voll"; return false; }

  int count = 0;
  String err = "";
  {
    WiFiClientSecure wcs; wcs.setInsecure(); wcs.setTimeout(30000);
    HTTPClient hc;
    hc.begin(wcs, zipUrl);
    hc.setTimeout(30000);
    hc.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
    hc.addHeader("Range", "bytes=" + String(cd_offset) + "-" + String(cd_offset + cd_size - 1));
    int code = hc.GET();
    if (code != 200 && code != 206) {
      { DisplayPauseGuard _dpg; outF.close(); }
      hc.end();
      FFat.remove(BM_CAT_PATH);
      res.error = bmErrText(code);
      return false;
    }
    WiFiClient* stream = hc.getStreamPtr();
    uint8_t hdr[46], fname[280];
    bool first = true;
    long remaining = cd_size;
    { DisplayPauseGuard _dpg; outF.print("["); }
    while (remaining >= 46) {
      if (!bmReadExact(stream, hdr, 46)) { err = "Katalog unvollstaendig"; break; }
      remaining -= 46;
      if (hdr[0] != 0x50 || hdr[1] != 0x4B || hdr[2] != 0x01 || hdr[3] != 0x02) { err = "ZIP-Verzeichnis beschaedigt"; break; }
      uint16_t fnLen = (uint16_t)hdr[28] | ((uint16_t)hdr[29] << 8);
      uint16_t exLen = (uint16_t)hdr[30] | ((uint16_t)hdr[31] << 8);
      uint16_t cmLen = (uint16_t)hdr[32] | ((uint16_t)hdr[33] << 8);
      int fnRead = min((int)fnLen, 279);
      if (!bmReadExact(stream, fname, fnRead)) { err = "Katalog unvollstaendig"; break; }
      fname[fnRead] = 0;
      remaining -= fnLen;
      if (fnLen > fnRead) { if (!bmSkipBytes(stream, fnLen - fnRead)) { err = "Netzwerkfehler"; break; } remaining -= (fnLen - fnRead); }
      if (exLen > 0) { if (!bmSkipBytes(stream, exLen)) { err = "Netzwerkfehler"; break; } remaining -= exLen; }
      if (cmLen > 0) { if (!bmSkipBytes(stream, cmLen)) { err = "Netzwerkfehler"; break; } remaining -= cmLen; }
      String path = String((char*)fname);
      if (!path.endsWith("/data.bin")) continue;
      int s0 = path.indexOf('/');
      int s1 = s0 >= 0 ? path.indexOf('/', s0+1) : -1;
      int s2 = s1 >= 0 ? path.indexOf('/', s1+1) : -1;
      int s3 = s2 >= 0 ? path.indexOf('/', s2+1) : -1;
      if (s0 < 0 || s1 < 0 || s2 < 0 || s3 < 0) continue;
      String mat = path.substring(0, s0);
      String typ = path.substring(s0+1, s1);
      String col = path.substring(s1+1, s2);
      String uid = path.substring(s2+1, s3);
      if (uid.length() < 4 || uid.length() > 12) continue;
      mat.replace("\"", "\\"); typ.replace("\"", "\\");
      col.replace("\"", "\\"); uid.replace("\"", "\\");
      {
        DisplayPauseGuard _dpg;
        if (!first) outF.print(","); first = false;
        outF.print("{\"u\":\""); outF.print(uid);
        outF.print("\",\"m\":\""); outF.print(mat);
        outF.print("\",\"t\":\""); outF.print(typ);
        outF.print("\",\"c\":\""); outF.print(col);
        outF.print("\"}");
        count++;
      }
      yield();
    }
    { DisplayPauseGuard _dpg; outF.print("]"); outF.flush(); outF.close(); }
    hc.end();
  }
  if (err.length()) { FFat.remove(BM_CAT_PATH); res.error = err; return false; }
  res.ok = true; res.count = count;
  return true;
}

static bool bmFullSyncCatalog(bool showProgress, BmSyncResult& res) {
  res.ok = false; res.count = 0; res.error = "";
  if (WiFi.status() != WL_CONNECTED) { res.error = "Kein WLAN"; return false; }
  if (showProgress) { bmProgressScreen("1/4 Find ZIP..."); ledSet(0, 0, 80); }
  String zipUrl = bmFindZipUrl();
  if (zipUrl.isEmpty()) { res.error = "ZIP nicht gefunden"; return false; }

  if (showProgress) bmProgressScreen("2/4 Getting size...");
  long fileSize = 0;
  {
    HTTPClient hc;
    hc.begin(zipUrl);
    hc.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
    hc.sendRequest("HEAD");
    fileSize = hc.getSize();
    hc.end();
  }
  if (fileSize <= 0) { res.error = "HEAD fehlgeschlagen"; return false; }

  long streamEnd = fileSize;
  long cdOff = bmFindCentralDirOffset(zipUrl, fileSize);
  if (cdOff > 1024 && cdOff < fileSize) streamEnd = cdOff;
  if (showProgress) { bmProgressScreen("3/4 Download & extract..."); ledSet(255,200,0); }
  File catF, packF, idxF;
  {
    DisplayPauseGuard _dpg;
    if (!FFat.exists("/BM")) FFat.mkdir("/BM");
    FFat.remove(BM_CAT_PATH);
    FFat.remove(BM_PACK_PATH);
    FFat.remove(BM_PACK_IDX);
    bmClearPackCache();
    catF  = FFat.open(BM_CAT_PATH, "w");
    packF = FFat.open(BM_PACK_PATH, "w");
    idxF  = FFat.open(BM_PACK_IDX, "w");
    if (catF && packF && idxF) {
      BmPackFileHeader ph;
      memset(&ph, 0, sizeof(ph));
      memcpy(ph.magic, "BMPACK01", 8);
      ph.version = 1;
      if (idxF.write((uint8_t*)&ph, sizeof(ph)) != sizeof(ph)) {
        /* mark as FAT error after closing */
      }
    }
  }
  if (!catF || !packF || !idxF) {
    { DisplayPauseGuard _dpg; if (catF) catF.close(); if (packF) packF.close(); if (idxF) idxF.close(); FFat.remove(BM_CAT_PATH); }
    res.error = "FAT-Speicher voll"; return false;
  }

  int count = 0;
  long downloaded = 0;
  uint32_t packSize = 0;
  bool readError = false, fatError = false;
  String err = "";
  {
    WiFiClientSecure wcs; wcs.setInsecure(); wcs.setTimeout(30000);
    HTTPClient hc;
    hc.begin(wcs, zipUrl);
    hc.setTimeout(30000);
    hc.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
    int code = hc.GET();
    if (code != 200) {
      { DisplayPauseGuard _dpg; catF.close(); packF.close(); idxF.close(); FFat.remove(BM_CAT_PATH); FFat.remove(BM_PACK_PATH); FFat.remove(BM_PACK_IDX); }
      hc.end();
      res.error = bmErrText(code);
      return false;
    }
    WiFiClient* stream = hc.getStreamPtr();
    uint8_t lhdr[30];
    uint8_t fname[280];
    { DisplayPauseGuard _dpg; catF.print("["); }
    bool firstCat = true;
    int lastPct = -1;

    while (true) {
      uint32_t sig = 0;
      if (!bmReadExact(stream, (uint8_t*)&sig, 4)) { readError = true; break; }
      if (sig != 0x04034b50) break;  // central directory / end
      downloaded += 4;
      if (!bmReadExact(stream, lhdr, 26)) { readError = true; break; }
      downloaded += 26;
      uint16_t compMethod = lhdr[4] | ((uint16_t)lhdr[5] << 8);
      uint32_t compSize   = (uint32_t)lhdr[14] | ((uint32_t)lhdr[15] << 8)
                          | ((uint32_t)lhdr[16] << 16) | ((uint32_t)lhdr[17] << 24);
      uint32_t uncompSize = (uint32_t)lhdr[18] | ((uint32_t)lhdr[19] << 8)
                          | ((uint32_t)lhdr[20] << 16) | ((uint32_t)lhdr[21] << 24);
      uint16_t fnLen = lhdr[22] | ((uint16_t)lhdr[23] << 8);
      uint16_t exLen = lhdr[24] | ((uint16_t)lhdr[25] << 8);
      int fnRead = min((int)fnLen, 279);
      if (!bmReadExact(stream, fname, fnRead)) { readError = true; break; }
      fname[fnRead] = 0;
      downloaded += fnLen;
      if (fnLen > fnRead) {
        if (!bmSkipBytes(stream, fnLen - fnRead)) { readError = true; break; }
        downloaded += (fnLen - fnRead);
      }
      if (exLen > 0) {
        if (!bmSkipBytes(stream, exLen)) { readError = true; break; }
        downloaded += exLen;
      }
      String path = String((char*)fname);

      if (showProgress) {
        int pct = streamEnd > 0 ? (int)(downloaded * 100LL / streamEnd) : 0;
        if (pct > 100) pct = 100;
        if (pct != lastPct) {
          lastPct = pct;
          bmProgressScreen("3/4 Extracting...", (String(count) + " files").c_str(), pct);
          yield();
        }
      }

      if (!path.endsWith("/data.bin")) {
        if (!bmSkipBytes(stream, compSize)) { readError = true; break; }
        downloaded += compSize;
        continue;
      }
      if ((compMethod != 0 && compMethod != 8) || uncompSize != DUMP_SIZE) {
        if (!bmSkipBytes(stream, compSize)) { readError = true; break; }
        downloaded += compSize;
        continue;
      }
      int s0 = path.indexOf('/');
      int s1 = s0 >= 0 ? path.indexOf('/', s0 + 1) : -1;
      int s2 = s1 >= 0 ? path.indexOf('/', s1 + 1) : -1;
      int s3 = s2 >= 0 ? path.indexOf('/', s2 + 1) : -1;
      if (s0 < 0 || s1 < 0 || s2 < 0 || s3 < 0) {
        if (!bmSkipBytes(stream, compSize)) { readError = true; break; }
        downloaded += compSize;
        continue;
      }
      String mat = path.substring(0, s0);
      String typ = path.substring(s0 + 1, s1);
      String col = path.substring(s1 + 1, s2);
      String uid = path.substring(s2 + 1, s3);
      mat.replace("\"", "\\"); typ.replace("\"", "\\");
      col.replace("\"", "\\"); uid.replace("\"", "\\");

      {
        DisplayPauseGuard _dpg;
        if (!firstCat) catF.print(",");
        firstCat = false;
        catF.print("{\"u\":\""); catF.print(uid);
        catF.print("\",\"m\":\""); catF.print(mat);
        catF.print("\",\"t\":\""); catF.print(typ);
        catF.print("\",\"c\":\""); catF.print(col);
        catF.print("\"}");
        uint32_t offset = packSize;
        if (!bmCopyStreamToPack(stream, packF, compSize, packSize, downloaded, readError, fatError)) {
          /* handled below */
        } else {
          BmPackIdxRec rec;
          memset(&rec, 0, sizeof(rec));
          strncpy(rec.uid, uid.c_str(), sizeof(rec.uid) - 1);
          rec.offset = offset;
          rec.csize = compSize;
          rec.usize = (uint16_t)uncompSize;
          rec.method = (uint8_t)compMethod;
          if (idxF.write((uint8_t*)&rec, sizeof(rec)) != sizeof(rec)) fatError = true;
          else count++;
        }
      }
      if (readError || fatError) break;
      if (count % 50 == 0) yield();
    }
    if (showProgress && lastPct < 100) {
      bmProgressScreen("4/4 Finishing...", (String(count) + " files").c_str(), 100);
    }
    { DisplayPauseGuard _dpg; catF.print("]"); catF.flush(); catF.close(); packF.flush(); packF.close(); idxF.flush(); idxF.close(); }
    hc.end();
  }

  if (readError || fatError) {
    { DisplayPauseGuard _dpg; FFat.remove(BM_CAT_PATH); FFat.remove(BM_PACK_PATH); FFat.remove(BM_PACK_IDX); }
    res.error = fatError ? "FAT-Speicher voll" : "Download abgebrochen";
    return false;
  }
  bmCacheInvalidate();
  res.ok = true; res.count = count;
  return true;
}

void apiBmSync() {
  BmSyncResult res;
  bool ok = bmFullSyncCatalog(true, res);
  if (ok) {
    bmProgressScreen("Done!", (String(res.count) + " files").c_str());
    ledFlash(0, 255, 0, 3);
  } else {
    showStatus2("BambuMan Sync", res.error.c_str());
  }
  DynamicJsonDocument doc(256);
  doc["ok"] = ok;
  doc["count"] = res.count;
  if (!ok) doc["error"] = res.error;
  String out;
  serializeJson(doc, out);
  httpServer.send(ok ? 200 : 500, "application/json", out);
}

void apiBmSyncQuick() {
  BmSyncResult res;
  bool ok = bmQuickSyncCatalog(true, res);
  if (ok) {
    bmCacheInvalidate();
    bmProgressScreen("Done!", (String(res.count) + " entries").c_str());
    ledFlash(0, 255, 0, 3);
  } else {
    showStatus2("BambuMan Sync", res.error.c_str());
  }
  DynamicJsonDocument doc(256);
  doc["ok"] = ok;
  doc["count"] = res.count;
  if (!ok) doc["error"] = res.error;
  String out;
  serializeJson(doc, out);
  httpServer.send(ok ? 200 : 500, "application/json", out);
}

void apiBmRemoveFull() {
  BmRemoveResult res;
  bmRemoveFullDownloadData(res);
  DynamicJsonDocument doc(256);
  doc["ok"] = res.ok;
  doc["removed"] = res.removed;
  doc["freed"] = (int)res.freed;
  String out;
  serializeJson(doc, out);
  httpServer.send(res.ok ? 200 : 500, "application/json", out);
}

void apiBmCatalog() {
  DisplayPauseGuard _dpg;
  if (!FFat.exists("/BM/catalog.json")) {
    httpServer.send(404, "application/json", "{\"error\":\"Not synced yet\"}");
    return;
  }
  File f = FFat.open("/BM/catalog.json", "r");
  if (!f) {
    httpServer.send(500, "application/json", "{\"error\":\"Open failed\"}");
    return;
  }
  httpServer.streamFile(f, "application/json");
  f.close();
}
void apiBmFetch() {
  DisplayPauseGuard _dpg;
  String uid = httpServer.arg("uid");
  uid.trim();
  uid.toUpperCase();
  DBGF("[HTTP]  GET /api/bm/fetch  uid=%s\n", uid.c_str());

  DynamicJsonDocument resp(256);
  auto fail = [&](int hcode, const char* msg) {
    resp["ok"] = false;
    resp["error"] = msg;
    String out;
    serializeJson(resp, out);
    httpServer.send(hcode, "application/json", out);
  };

  if (uid.length() < 4) {
    fail(400, "uid param required (min 4 hex chars)");
    return;
  }

  // Offline first: extracted cache file or the compressed Full-Download pack.
  String cachePath = bmCachePathForUid(uid);
  bool haveCache = false;
  {
    File cf = FFat.open(cachePath, FILE_READ);
    if (cf && cf.size() == DUMP_SIZE) haveCache = true;
    if (cf) cf.close();
  }
  if (!haveCache && bmPackExtract(uid, cachePath)) {
    bmIndexAdd(cachePath);
    haveCache = true;
  }
  if (haveCache) {
    resp["ok"] = true;
    resp["path"] = cachePath;
    resp["size"] = DUMP_SIZE;
    String out;
    serializeJson(resp, out);
    httpServer.send(200, "application/json", out);
    return;
  }

  if (WiFi.status() != WL_CONNECTED) {
    fail(503, "WiFi not connected");
    return;
  }

  String url = "https://bambuman.ee/dl/tags/" + uid + "/data.bin";
  DBGF("[BM]  Fetching %s\n", url.c_str());

  WiFiClientSecure wcs;
  wcs.setInsecure();
  HTTPClient http;
  http.begin(wcs, url);
  http.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
  http.addHeader("Accept", "application/octet-stream");
  int code = http.GET();

  if (code != 200) {
    DBGF("[BM]  HTTP %d\n", code);
    const char* msg = code == 404   ? "UID not found on bambuman.ee"
                      : code == 403 ? "Blocked by Cloudflare (try with your browser)"
                                    : ("bambuman.ee HTTP " + String(code)).c_str();
    fail(code == 404 ? 404 : 502, msg);
    http.end();
    return;
  }

  int totalSize = http.getSize();
  if (totalSize > 0 && totalSize != DUMP_SIZE) {
    fail(422, ("Unexpected file size: " + String(totalSize)).c_str());
    http.end();
    return;
  }

  // ── Resolve save path (structured) ──────────────────────────────────────
  String mat = httpServer.arg("mat");
  String typ = httpServer.arg("type");
  String col = httpServer.arg("color");
  mat.trim();
  typ.trim();
  col.trim();
  // If m/t/c not supplied, try catalog lookup
  if (mat.isEmpty() || typ.isEmpty() || col.isEmpty()) {
    String lm, lt, lc;
    if (bmLookupCatalog(uid, lm, lt, lc)) {
      if (mat.isEmpty()) mat = lm;
      if (typ.isEmpty()) typ = lt;
      if (col.isEmpty()) col = lc;
    }
  }
  String savePath;
  if (!mat.isEmpty() && !typ.isEmpty() && !col.isEmpty()) {
    savePath = buildBmFilePath(mat, typ, col, uid);
  } else {
    if (!FFat.exists("/BM")) FFat.mkdir("/BM");
    savePath = "/BM/" + uid + ".bin";
    DBGLN("[BM]  No m/t/c — using fallback path");
  }
  ensureParentDirs(savePath);
  File f = FFat.open(savePath, "w");
  if (!f) {
    fail(500, "FFat open failed");
    http.end();
    return;
  }

  int written;
  { DisplayPauseGuard _dpg; written = http.writeToStream(&f); f.close(); }
  http.end();

  if (written != DUMP_SIZE) {
    FFat.remove(savePath);
    fail(500, ("Incomplete write: " + String(written) + "/" + String(DUMP_SIZE)).c_str());
    return;
  }

  bmIndexAdd(savePath);
  DBGF("[BM]  Saved %s (%d bytes)\n", savePath.c_str(), written);
  resp["ok"] = true;
  resp["path"] = savePath;
  resp["size"] = written;
  String out;
  serializeJson(resp, out);
  httpServer.send(200, "application/json", out);
}
void enterBmCatBrowse(int level);
void enterBmBrowse() { enterBmCatBrowse(0); }
void enterBmCatBrowse(int level) {
  bmCatLevel = level;
  bmCatSel = 0;
  bmCatScroll = 0;
  appState = S_BM_CAT_BROWSE;

  if (level > 0 && WiFi.status() != WL_CONNECTED) {
    showStatus2("BambuMan", "No WiFi!");
    delay(1500);
    appState = S_WIFI_INFO;
    return;
  }

  bmCatCount = 0;
  bool haveCatalog = false;
  { DisplayPauseGuard _dpg; haveCatalog = FFat.exists("/BM/catalog.json"); }
  if (haveCatalog) {
    showStatus2("BambuMan Library", "Loading");
    ledScanPulse();
    if (!bmCatLoadLevel() && level > 0) {
      showStatus("BambuMan Library\nCatalog read\nfailed.");
      appState = S_WIFI_INFO;
      return;
    }
  }

  ledSet(0, 0, 40);
  drawBmCatBrowser();
}
bool bmCacheBuild() {
  DisplayPauseGuard _dpg;
  if (bmCacheValid) return true;
  bmCL0n = 0; bmCL1n = 0; bmCL2n = 0;

  File f = FFat.open("/BM/catalog.json", "r");
  if (!f) return false;

  while (f.available()) if (f.read() == '[') break;

  StaticJsonDocument<384> doc;
  char obj[256];

  while (f.available()) {
    char c;
    do {
      if (!f.available()) goto bmBuildDone;
      c = f.read();
    } while (c != '{');

    obj[0] = '{';
    int i = 1, depth = 1;
    while (f.available() && i < 190) {
      c = f.read();
      obj[i++] = c;
      if (c == '{') depth++;
      else if (c == '}') { if (--depth == 0) break; }
    }
    obj[i] = '\0';

    doc.clear();
    if (deserializeJson(doc, obj)) continue;

    const char* m  = doc["m"] | "";
    const char* t  = doc["t"] | "";
    const char* co = doc["c"] | "";
    if (!m[0]) continue;

    // L0 – unique materials
    {
      bool found = false;
      for (int j = 0; j < bmCL0n; j++)
        if (strcmp(bmCL0[j].mat, m) == 0) { found = true; break; }
      if (!found && bmCL0n < BM_CACHE_L0) {
        strncpy(bmCL0[bmCL0n].mat, m, 31); bmCL0[bmCL0n].mat[31] = '\0';
        bmCL0n++;
      }
    }
    // L1 – unique mat+type combos
    {
      bool found = false;
      for (int j = 0; j < bmCL1n; j++)
        if (strcmp(bmCL1[j].mat, m) == 0 && strcmp(bmCL1[j].type, t) == 0) { found = true; break; }
      if (!found && bmCL1n < BM_CACHE_L1) {
        strncpy(bmCL1[bmCL1n].mat,  m, 31); bmCL1[bmCL1n].mat[31]  = '\0';
        strncpy(bmCL1[bmCL1n].type, t, 31); bmCL1[bmCL1n].type[31] = '\0';
        bmCL1n++;
      }
    }
    // L2 – unique mat+type+color combos
    {
      bool found = false;
      for (int j = 0; j < bmCL2n; j++)
        if (strcmp(bmCL2[j].mat, m) == 0 && strcmp(bmCL2[j].type, t) == 0
            && strcmp(bmCL2[j].color, co) == 0) { found = true; break; }
      if (!found && bmCL2n < BM_CACHE_L2) {
        strncpy(bmCL2[bmCL2n].mat,   m,  31); bmCL2[bmCL2n].mat[31]   = '\0';
        strncpy(bmCL2[bmCL2n].type,  t,  31); bmCL2[bmCL2n].type[31]  = '\0';
        strncpy(bmCL2[bmCL2n].color, co, 31); bmCL2[bmCL2n].color[31] = '\0';
        bmCL2n++;
      }
    }
    yield();
  }

bmBuildDone:
  f.close();
  bmCacheValid = true;
  DBGF("[BM] Cache built: L0=%d  L1=%d  L2=%d\n", bmCL0n, bmCL1n, bmCL2n);
  return true;
}
bool bmCatLoadLevel() {
  DisplayPauseGuard _dpg;
  bmCatCount = 0;

  // ── Levels 0–2: cache path ────────────────────────────────
  if (bmCatLevel < 3) {
    if (!bmCacheBuild()) return false;   // catalog missing

    if (bmCatLevel == 0) {
      for (int i = 0; i < bmCL0n && bmCatCount < BM_MAX_ENTRIES; i++) {
        strncpy(bmCatEntries[bmCatCount].label, bmCL0[i].mat, 31);
        bmCatEntries[bmCatCount++].label[31] = '\0';
      }
    } else if (bmCatLevel == 1) {
      for (int i = 0; i < bmCL1n && bmCatCount < BM_MAX_ENTRIES; i++) {
        if (strcmp(bmCL1[i].mat, bmCatMat) != 0) continue;
        strncpy(bmCatEntries[bmCatCount].label, bmCL1[i].type, 31);
        bmCatEntries[bmCatCount++].label[31] = '\0';
      }
    } else {   // level 2
      for (int i = 0; i < bmCL2n && bmCatCount < BM_MAX_ENTRIES; i++) {
        if (strcmp(bmCL2[i].mat,  bmCatMat)  != 0) continue;
        if (strcmp(bmCL2[i].type, bmCatType) != 0) continue;
        strncpy(bmCatEntries[bmCatCount].label, bmCL2[i].color, 31);
        bmCatEntries[bmCatCount++].label[31] = '\0';
      }
    }
    return true;
  }

  // ── Level 3 (UIDs): stream-parse catalog.json ─────────────
  File f = FFat.open("/BM/catalog.json", "r");
  if (!f) return false;

  while (f.available()) if (f.read() == '[') break;

  StaticJsonDocument<384> doc;
  char obj[256];

  while (f.available() && bmCatCount < BM_MAX_ENTRIES) {
    char c;
    do {
      if (!f.available()) goto bmLoadDone;
      c = f.read();
    } while (c != '{');

    obj[0] = '{';
    int i = 1, depth = 1;
    while (f.available() && i < 190) {
      c = f.read();
      obj[i++] = c;
      if (c == '{') depth++;
      else if (c == '}') { if (--depth == 0) break; }
    }
    obj[i] = '\0';

    doc.clear();
    if (deserializeJson(doc, obj)) continue;

    const char* m  = doc["m"] | "";
    const char* t  = doc["t"] | "";
    const char* co = doc["c"] | "";
    const char* u  = doc["u"] | "";

    if (strcmp(m,  bmCatMat)   != 0) continue;
    if (strcmp(t,  bmCatType)  != 0) continue;
    if (strcmp(co, bmCatColor) != 0) continue;
    if (!u[0]) continue;

    strncpy(bmCatEntries[bmCatCount].label, u, 31);
    bmCatEntries[bmCatCount++].label[31] = '\0';
  }
bmLoadDone:
  f.close();
  return true;
}
void drawBmCatBrowser() {
  g_navTab = 3;
  uiSetStatus("BambuMan catalog", COL_ACC);
  lcd.fillScreen(COL_BG);

  drawStatusBar(); drawSubHeader("BambuMan Library");

  // Breadcrumb / caption line
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(ML_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BG);
  if (bmCatLevel > 0) {
    String crumb = bmCatMat;
    if (bmCatLevel >= 2) { crumb += " > "; crumb += bmCatType; }
    if (bmCatLevel >= 3) { crumb += " > "; crumb += bmCatColor; }
    if (crumb.length() > 54) crumb = "..." + crumb.substring(crumb.length() - 51);
    lcd.drawString(crumb.c_str(), LIST_X, 88);
  } else {
    lcd.drawString("bambuman.ee community catalog", LIST_X, 88);
  }

  // Side-by-side sync buttons at level 0
  if (bmCatLevel == 0) {
    uiButton(BM0_SYNC_XL, BM0_SYNC_Y, BM0_SYNC_W, BM0_SYNC_H, "Sync Catalog", UI_BTN_PRIMARY);
    uiButton(BM0_SYNC_XR, BM0_SYNC_Y, BM0_SYNC_W, BM0_SYNC_H, "Full Download", UI_BTN_CARD);
  }

  int backExtra = (bmCatLevel > 0) ? 1 : 0;
  int totalRows = bmCatCount + backExtra;
  int listY0 = bmCatListY0(bmCatLevel);
  int visRows = bmCatVisRows(bmCatLevel);

  if (bmCatLevel == 0 && bmCatCount == 0) {
    lcd.setFont(&fonts::FreeSansBold12pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(COL_MUTED, COL_BG);
    lcd.drawString("No catalog yet", LCD_WIDTH / 2, 216);
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.drawString("Tap Sync Catalog or Full Download to fetch it", LCD_WIDTH / 2, 244);
  }

  for (int row = 0; row < visRows; row++) {
    int idx = bmCatScroll + row;
    if (idx >= totalRows) break;

    int y = listY0 + row * LIST_ROW_H;
    bool sel = (idx == bmCatSel);
    String label;
    bool mutedRow = false;
    if (idx == 0 && bmCatLevel > 0) {
      label = "< BACK";
      mutedRow = true;
    } else {
      int eIdx = idx - backExtra;
      if (eIdx < 0 || eIdx >= bmCatCount) break;
      label = String(bmCatEntries[eIdx].label);
      if (bmCatLevel < 3) label += "/";
      if (label.length() > 32) label = label.substring(0, 31) + "~";
    }

    uiRow(LIST_X, y, LIST_BTN_W, LIST_BTN_H, label.c_str(), sel, mutedRow, false);
  }
  int scrollH = visRows * LIST_ROW_H;
  drawScrollbar(bmCatScroll, totalRows, listY0, scrollH);
  drawFooter(); lcdUpdate();
}
void bmOledSyncCatalogQuick() {
  BmSyncResult res;
  if (!bmQuickSyncCatalog(true, res)) {
    showStatus2("BambuMan Sync", res.error.c_str());
    delay(3000);
    enterBmCatBrowse(0);
    return;
  }
  bmCacheInvalidate();
  ledFlash(0, 255, 0, 3);
  bmProgressScreen("Done!", (String(res.count) + " entries").c_str());
  ledSet(0, 0, 40);
  unsigned long t0 = millis();
  while (millis() - t0 < 10000) {
    httpServer.handleClient();
    if (touchPoll()) break;
    delay(20);
  }
  enterBmCatBrowse(0);
}
void bmOledSyncCatalog() {
  BmSyncResult res;
  if (!bmFullSyncCatalog(true, res)) {
    showStatus2("BambuMan Sync", res.error.c_str());
    delay(3000);
    enterBmCatBrowse(0);
    return;
  }
  DBGF("[BM] sync done: %d files\n", res.count);
  ledFlash(0, 255, 0, 3);
  bmProgressScreen("Done!", (String(res.count) + " files").c_str());
  ledSet(0, 0, 40);
  unsigned long t0 = millis();
  while (millis() - t0 < 10000) {
    httpServer.handleClient();
    if (touchPoll()) break;
    delay(20);
  }
  enterBmCatBrowse(0);
}
String bmCatFetchUid(const String& uid) {
  DBGF("[BM]  Catalog fetch uid=%s\n", uid.c_str());
  // Offline first: already extracted cache or compressed full-download pack.
  String cachePath = bmCachePathForUid(uid);
  bool haveCache = false;
  {
    DisplayPauseGuard _dpg;
    File cf = FFat.open(cachePath, FILE_READ);
    if (cf && cf.size() == DUMP_SIZE) haveCache = true;
    if (cf) cf.close();
  }
  if (haveCache) {
    DBGF("[BM]  local cache hit %s\n", cachePath.c_str());
    return cachePath;
  }
  if (bmPackExtract(uid, cachePath)) {
    bmIndexAdd(cachePath);
    DBGF("[BM]  offline pack hit %s\n", cachePath.c_str());
    return cachePath;
  }
  showStatus2("BambuMan", ("Fetching " + uid).c_str());

  String url = "https://bambuman.ee/dl/tags/" + uid + "/data.bin";
  WiFiClientSecure wcs;
  wcs.setInsecure();
  HTTPClient http;
  http.begin(wcs, url);
  http.addHeader("User-Agent", "Mozilla/5.0 (compatible; BambuTagger/1.0; ESP32)");
  http.addHeader("Accept", "application/octet-stream");
  int code = http.GET();

  if (code != 200) {
    http.end();
    DBGF("[BM]  HTTP %d\n", code);
    String msg = "BambuMan\nHTTP " + String(code);
    if (code == 404) msg = "BambuMan\nUID not found";
    if (code == 403) msg = "BambuMan\nBlocked (CF)\nTry Web UI";
    showStatus(("BambuMan Library\n" + msg).c_str());
    ledFlash(255, 0, 0, 2);
    return "";
  }

  int totalSize = http.getSize();
  if (totalSize > 0 && totalSize != DUMP_SIZE) {
    http.end();
    showStatus(("BambuMan Library\nBad size:\n" + String(totalSize)).c_str());
    ledFlash(255, 0, 0, 2);
    return "";
  }

  // ── Resolve save path: catalog context → catalog lookup → fallback ────────
  String mat(bmCatMat), typ(bmCatType), col(bmCatColor);
  // If m/t/c globals not set (e.g. scan-tag flow), try catalog.json lookup
  if (mat.isEmpty() || typ.isEmpty() || col.isEmpty()) {
    String lm, lt, lc;
    if (bmLookupCatalog(uid, lm, lt, lc)) {
      if (mat.isEmpty()) mat = lm;
      if (typ.isEmpty()) typ = lt;
      if (col.isEmpty()) col = lc;
      DBGF("[BM]  Catalog lookup hit: %s/%s/%s\n", mat.c_str(), typ.c_str(), col.c_str());
    }
  }
  String savePath;
  if (!mat.isEmpty() && !typ.isEmpty() && !col.isEmpty()) {
    savePath = buildBmFilePath(mat, typ, col, uid);
  } else {
    if (!FFat.exists("/BM")) FFat.mkdir("/BM");
    savePath = "/BM/" + uid + ".bin";
    DBGLN("[BM]  No m/t/c — using fallback path");
  }
  ensureParentDirs(savePath);
  File f;
  { DisplayPauseGuard _dpg; f = FFat.open(savePath, "w"); }
  if (!f) {
    http.end();
    showStatus("BambuMan Library\nFFat write\nfailed!");
    ledFlash(255, 0, 0, 2);
    return "";
  }

  int written;
  { DisplayPauseGuard _dpg; written = http.writeToStream(&f); f.close(); }
  http.end();

  if (written != DUMP_SIZE) {
    { DisplayPauseGuard _dpg; FFat.remove(savePath); }
    DBGF("[BM]  incomplete %d/%d\n", written, DUMP_SIZE);
    showStatus(("BambuMan Library\nIncomplete:\n" + String(written) + "/" + String(DUMP_SIZE) + "").c_str());
    ledFlash(255, 0, 0, 2);
    return "";
  }

  bmIndexAdd(savePath);
  DBGF("[BM]  Saved %s\n", savePath.c_str());
  return savePath;
}
void processBmBrowse() {
  unsigned long deadline = millis() + 20000;
  while (millis() < deadline) {
    httpServer.handleClient();
    ledScanPulse();
    if (touchPoll()) { enterLibraryMenu(); return; }
    if (!rfid.PICC_IsNewCardPresent()) { delay(18); continue; }
    if (!rfid.PICC_ReadCardSerial()) { delay(18); continue; }
    String uid = "";
    for (byte i = 0; i < rfid.uid.size; i++) {
      if (rfid.uid.uidByte[i] < 0x10) uid += "0";
      uid += String(rfid.uid.uidByte[i], HEX);
    }
    uid.toUpperCase();
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    String saved = bmCatFetchUid(uid);
    if (saved.isEmpty()) { appState = S_WIFI_INFO; return; }
    ledFlash(0, 255, 0, 2);
    showStatus(("BambuMan Library\nOK!\n\n" + saved).c_str());
    appState = S_WIFI_INFO;
    return;
  }
  showStatus("BambuMan Library\nNo tag detected.");
  ledFlash(255, 0, 0, 2);
  appState = S_WIFI_INFO;
}
static void processBmCatBrowseTap() {
  if (bmCatSel == 0 && bmCatLevel > 0) {
    int prev = bmCatLevel - 1;
    if (prev <= 0) { bmCatMat[0] = '\0'; bmCatType[0] = '\0'; bmCatColor[0] = '\0'; }
    if (prev <= 1) { bmCatType[0] = '\0'; bmCatColor[0] = '\0'; }
    if (prev <= 2) { bmCatColor[0] = '\0'; }
    enterBmCatBrowse(prev); return;
  }
  int eIdx = bmCatSel - ((bmCatLevel > 0) ? 1 : 0);
  if (eIdx < 0 || eIdx >= bmCatCount) return;
  const char* sel = bmCatEntries[eIdx].label;
  if (bmCatLevel == 0) { strncpy(bmCatMat, sel, 31); bmCatMat[31] = '\0'; enterBmCatBrowse(1); }
  else if (bmCatLevel == 1) { strncpy(bmCatType, sel, 31); bmCatType[31] = '\0'; enterBmCatBrowse(2); }
  else if (bmCatLevel == 2) { strncpy(bmCatColor, sel, 31); bmCatColor[31] = '\0'; enterBmCatBrowse(3); }
  else {
    String uid = String(sel);
    String saved = bmCatFetchUid(uid);
    if (saved.isEmpty()) {
      unsigned long t0 = millis();
      while (millis() - t0 < 10000) {
        httpServer.handleClient();
        if (touchPoll()) break;
        delay(20);
      }
      enterBmCatBrowse(3); return;
    }
    bool dumpOk = false;
    {
      DisplayPauseGuard _dpg;
      File df = FFat.open(saved, FILE_READ);
      if (df && df.size() == DUMP_SIZE) { df.read(dumpBuf, DUMP_SIZE); df.close(); dumpOk = true; }
      else if (df) df.close();
    }
    if (dumpOk) {
      strncpy(selectedDumpPath, saved.c_str(), sizeof(selectedDumpPath) - 1);
      TagInfo preview; flatToTag(dumpBuf, &preview);
      char msg[128];
      snprintf(msg, sizeof(msg), "BambuMan OK!\n%.16s\n%.16s",
               preview.filamentType, preview.detailedType);
      showStatus((String("BambuMan Library\n") + msg).c_str()); 
      ledFlash(0, 255, 0, 2);
      unsigned long deadline = millis() + 15000;
      while (millis() < deadline) {
        httpServer.handleClient();
        if (touchPoll()) { appState = S_DUMP_WRITE; return; }
        delay(20);
      }
    } else {
      showStatus(("BambuMan Library\nSaved!\n" + saved).c_str());
      ledFlash(0, 255, 0, 2);
      unsigned long t0 = millis();
      while (millis() - t0 < 8000) {
        httpServer.handleClient();
        if (touchPoll()) break;
        delay(20);
      }
    }
    enterBmCatBrowse(3);
  }
}
static void scrollBmCatBrowse(int dir) {
  int backExtra = (bmCatLevel > 0) ? 1 : 0;
  int totalRows = bmCatCount + backExtra;
  int visRows = bmCatVisRows(bmCatLevel);
  if (totalRows <= visRows) return;
  bmCatScroll = constrain(bmCatScroll + dir, 0, totalRows - visRows);
  bmCatSel = constrain(bmCatSel, bmCatScroll, bmCatScroll + visRows - 1);
  drawBmCatBrowser();
}
