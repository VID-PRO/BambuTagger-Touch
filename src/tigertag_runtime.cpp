#include "tigertag_runtime.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tigertag_tables.h"

// ---------------------------------------------------------------------------
// Runtime table storage
// ---------------------------------------------------------------------------
struct RtEntry   { uint32_t id; char* label; };
struct RtMat     { uint32_t id; char* label; char* matType; char* filledType; };
struct RtDiam    { uint8_t id; float mm; };
struct RtUnit    { uint8_t id; char* label; char* type; };
struct RtVersion { uint32_t id; char* publicKey; };

struct RtTables {
  bool loaded[TT_RT_DATASET_COUNT];
  int brandsCount;      RtEntry*   brands;
  int materialsCount;   RtMat*     materials;
  int aspectsCount;     RtEntry*   aspects;
  int diametersCount;   RtDiam*    diameters;
  int typesCount;       RtEntry*   types;
  int unitsCount;       RtUnit*    units;
  int versionsCount;    RtVersion* versions;
};

static fs::FS* sFs = nullptr;
static char sDir[32] = "/tigertag";
static SemaphoreHandle_t sMutex = nullptr;
static RtTables sTables;
static RtTables sRetired;
static bool sHasRetired = false;
static uint64_t sStamps[TT_RT_DATASET_COUNT];
static volatile bool sSyncRunning = false;
static volatile uint8_t sState = TT_RT_STATE_IDLE;
static char sMessage[96] = "Embedded tables active";
static TaskHandle_t sSyncTask = nullptr;
static bool sAutoStarted = false;
static uint32_t sAutoFirstWifiMs = 0;
static uint32_t sAutoLastAttemptMs = 0;
static TtStorageBusyHook sStorageHook = nullptr;

void ttRuntimeSetStorageBusyHook(TtStorageBusyHook hook) { sStorageHook = hook; }

struct RtStoragePause {
  bool active;
  RtStoragePause() {
    if (sStorageHook) { sStorageHook(true); active = true; } else active = false;
  }
  ~RtStoragePause() { if (active) sStorageHook(false); }
};

// Manifest keys / endpoints / GitHub filenames per dataset index
static const char* const kManifestKeys[TT_RT_DATASET_COUNT] = {
  "versions", "types", "brands", "filament_diameters",
  "filament_materials", "aspects", "measure_units"
};
static const char* const kApiPaths[TT_RT_DATASET_COUNT] = {
  "version/get/all", "type/get/all", "brand/get/all",
  "diameter/filament/get/all", "material/get/all", "aspect/get/all",
  "measure_unit/get/all"
};
static const char* const kGhFiles[TT_RT_DATASET_COUNT] = {
  "id_version.json", "id_type.json", "id_brand.json", "id_diameter.json",
  "id_material.json", "id_aspect.json", "id_measure_unit.json"
};
static const char* const kDatasetNames[TT_RT_DATASET_COUNT] = {
  "versions", "types", "brands", "diameters", "materials", "aspects", "units"
};
static const char* const kApiBase = "https://api.tigertag.io/api:tigertag/";
static const char* const kGhBase = "https://raw.githubusercontent.com/TigerTag-Project/TigerTag-RFID-Guide/main/database/";

static char* rtStrdup(const char* s) {
  if (!s) s = "";
  size_t n = strlen(s) + 1;
  char* p = (char*)malloc(n);
  if (p) memcpy(p, s, n);
  return p;
}

static void rtFreeTables(RtTables& t) {
  if (t.brands) {
    for (int i = 0; i < t.brandsCount; i++) free(t.brands[i].label);
    delete[] t.brands;
  }
  if (t.materials) {
    for (int i = 0; i < t.materialsCount; i++) {
      free(t.materials[i].label); free(t.materials[i].matType); free(t.materials[i].filledType);
    }
    delete[] t.materials;
  }
  if (t.aspects) {
    for (int i = 0; i < t.aspectsCount; i++) free(t.aspects[i].label);
    delete[] t.aspects;
  }
  if (t.types) {
    for (int i = 0; i < t.typesCount; i++) free(t.types[i].label);
    delete[] t.types;
  }
  if (t.units) {
    for (int i = 0; i < t.unitsCount; i++) { free(t.units[i].label); free(t.units[i].type); }
    delete[] t.units;
  }
  if (t.versions) {
    for (int i = 0; i < t.versionsCount; i++) free(t.versions[i].publicKey);
    delete[] t.versions;
  }
  if (t.diameters) delete[] t.diameters;
  memset(&t, 0, sizeof(t));
}

static bool rtCloneTables(const RtTables& src, RtTables& dst) {
  memset(&dst, 0, sizeof(dst));
  memcpy(dst.loaded, src.loaded, sizeof(dst.loaded));
  bool ok = true;
  if (src.brandsCount > 0) {
    dst.brands = new RtEntry[src.brandsCount]();
    dst.brandsCount = src.brandsCount;
    for (int i = 0; i < src.brandsCount && ok; i++) {
      dst.brands[i].id = src.brands[i].id;
      dst.brands[i].label = rtStrdup(src.brands[i].label);
      if (!dst.brands[i].label) ok = false;
    }
  }
  if (src.materialsCount > 0) {
    dst.materials = new RtMat[src.materialsCount]();
    dst.materialsCount = src.materialsCount;
    for (int i = 0; i < src.materialsCount && ok; i++) {
      dst.materials[i].id = src.materials[i].id;
      dst.materials[i].label = rtStrdup(src.materials[i].label);
      dst.materials[i].matType = rtStrdup(src.materials[i].matType);
      dst.materials[i].filledType = rtStrdup(src.materials[i].filledType);
      if (!dst.materials[i].label || !dst.materials[i].matType || !dst.materials[i].filledType) ok = false;
    }
  }
  if (src.aspectsCount > 0) {
    dst.aspects = new RtEntry[src.aspectsCount]();
    dst.aspectsCount = src.aspectsCount;
    for (int i = 0; i < src.aspectsCount && ok; i++) {
      dst.aspects[i].id = src.aspects[i].id;
      dst.aspects[i].label = rtStrdup(src.aspects[i].label);
      if (!dst.aspects[i].label) ok = false;
    }
  }
  if (src.diametersCount > 0) {
    dst.diameters = new RtDiam[src.diametersCount]();
    dst.diametersCount = src.diametersCount;
    for (int i = 0; i < src.diametersCount; i++) dst.diameters[i] = src.diameters[i];
  }
  if (src.typesCount > 0) {
    dst.types = new RtEntry[src.typesCount]();
    dst.typesCount = src.typesCount;
    for (int i = 0; i < src.typesCount && ok; i++) {
      dst.types[i].id = src.types[i].id;
      dst.types[i].label = rtStrdup(src.types[i].label);
      if (!dst.types[i].label) ok = false;
    }
  }
  if (src.unitsCount > 0) {
    dst.units = new RtUnit[src.unitsCount]();
    dst.unitsCount = src.unitsCount;
    for (int i = 0; i < src.unitsCount && ok; i++) {
      dst.units[i].id = src.units[i].id;
      dst.units[i].label = rtStrdup(src.units[i].label);
      dst.units[i].type = rtStrdup(src.units[i].type);
      if (!dst.units[i].label || !dst.units[i].type) ok = false;
    }
  }
  if (src.versionsCount > 0) {
    dst.versions = new RtVersion[src.versionsCount]();
    dst.versionsCount = src.versionsCount;
    for (int i = 0; i < src.versionsCount && ok; i++) {
      dst.versions[i].id = src.versions[i].id;
      dst.versions[i].publicKey = rtStrdup(src.versions[i].publicKey);
      if (!dst.versions[i].publicKey) ok = false;
    }
  }
  if (!ok) { rtFreeTables(dst); return false; }
  return true;
}

static void rtEnsureMutex() {
  if (!sMutex) sMutex = xSemaphoreCreateMutex();
}
static void rtLock() {
  rtEnsureMutex();
  if (sMutex) xSemaphoreTake(sMutex, portMAX_DELAY);
}
static void rtUnlock() {
  if (sMutex) xSemaphoreGive(sMutex);
}

static void rtSetState(uint8_t st, const char* fmt, ...) {
  char buf[96];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  rtLock();
  sState = st;
  strncpy(sMessage, buf, sizeof(sMessage) - 1);
  sMessage[sizeof(sMessage) - 1] = '\0';
  rtUnlock();
}

// ---------------------------------------------------------------------------
// Flash persistence: compact binary /tigertag/tables.bin
// ---------------------------------------------------------------------------
template <typename T>
static bool rtWriteVal(File& f, const T& v) {
  return f.write((const uint8_t*)&v, sizeof(T)) == sizeof(T);
}
template <typename T>
static bool rtReadVal(File& f, T& v) {
  return f.read((uint8_t*)&v, sizeof(T)) == sizeof(T);
}
static bool rtWriteStr(File& f, const char* s) {
  uint16_t len = (uint16_t)(s ? strlen(s) : 0);
  if (len > 512) len = 512;
  if (!rtWriteVal(f, len)) return false;
  return len == 0 || f.write((const uint8_t*)s, len) == len;
}
static bool rtReadStrAlloc(File& f, char*& out) {
  uint16_t len = 0;
  if (!rtReadVal(f, len) || len > 512) return false;
  out = (char*)malloc((size_t)len + 1);
  if (!out) return false;
  if (len && f.read((uint8_t*)out, len) != len) { free(out); out = nullptr; return false; }
  out[len] = '\0';
  return true;
}

static bool rtSaveCache(const RtTables& t, const uint64_t stamps[TT_RT_DATASET_COUNT]) {
  if (!sFs) return false;
  RtStoragePause _storagePause;
  if (!sFs->exists(sDir)) sFs->mkdir(sDir);
  String path = String(sDir) + "/tables.bin";
  String tmp = String(sDir) + "/tables.tmp";
  sFs->remove(tmp);
  File f = sFs->open(tmp, "w");
  if (!f) return false;
  bool ok = true;
  uint8_t magic[8] = { 'T','T','D','B','0','0','0','1' };
  ok = ok && f.write(magic, sizeof(magic)) == sizeof(magic);
  ok = ok && rtWriteVal(f, (uint32_t)1);
  uint32_t mask = 0;
  for (int i = 0; i < TT_RT_DATASET_COUNT; i++) if (t.loaded[i]) mask |= (1u << i);
  ok = ok && rtWriteVal(f, mask);
  for (int i = 0; i < TT_RT_DATASET_COUNT; i++) ok = ok && rtWriteVal(f, stamps[i]);
  ok = ok && rtWriteVal(f, (uint32_t)t.brandsCount);
  ok = ok && rtWriteVal(f, (uint32_t)t.materialsCount);
  ok = ok && rtWriteVal(f, (uint32_t)t.aspectsCount);
  ok = ok && rtWriteVal(f, (uint32_t)t.diametersCount);
  ok = ok && rtWriteVal(f, (uint32_t)t.typesCount);
  ok = ok && rtWriteVal(f, (uint32_t)t.unitsCount);
  ok = ok && rtWriteVal(f, (uint32_t)t.versionsCount);
  for (int i = 0; i < t.brandsCount && ok; i++) {
    ok = ok && rtWriteVal(f, t.brands[i].id) && rtWriteStr(f, t.brands[i].label);
  }
  for (int i = 0; i < t.materialsCount && ok; i++) {
    ok = ok && rtWriteVal(f, t.materials[i].id) && rtWriteStr(f, t.materials[i].label)
            && rtWriteStr(f, t.materials[i].matType) && rtWriteStr(f, t.materials[i].filledType);
  }
  for (int i = 0; i < t.aspectsCount && ok; i++) {
    ok = ok && rtWriteVal(f, t.aspects[i].id) && rtWriteStr(f, t.aspects[i].label);
  }
  for (int i = 0; i < t.diametersCount && ok; i++) {
    ok = ok && rtWriteVal(f, t.diameters[i].id) && rtWriteVal(f, t.diameters[i].mm);
  }
  for (int i = 0; i < t.typesCount && ok; i++) {
    ok = ok && rtWriteVal(f, t.types[i].id) && rtWriteStr(f, t.types[i].label);
  }
  for (int i = 0; i < t.unitsCount && ok; i++) {
    ok = ok && rtWriteVal(f, t.units[i].id) && rtWriteStr(f, t.units[i].label) && rtWriteStr(f, t.units[i].type);
  }
  for (int i = 0; i < t.versionsCount && ok; i++) {
    ok = ok && rtWriteVal(f, t.versions[i].id) && rtWriteStr(f, t.versions[i].publicKey);
  }
  f.close();
  if (!ok) { sFs->remove(tmp); return false; }
  if (sFs->exists(path)) sFs->remove(path);
  if (!sFs->rename(tmp, path)) { sFs->remove(tmp); return false; }
  return true;
}

static bool rtLoadCache() {
  if (!sFs) return false;
  RtStoragePause _storagePause;
  String path = String(sDir) + "/tables.bin";
  if (!sFs->exists(path)) return false;
  File f = sFs->open(path, "r");
  if (!f) return false;
  uint8_t magic[8];
  if (f.read(magic, sizeof(magic)) != sizeof(magic) || memcmp(magic, "TTDB0001", 8) != 0) {
    f.close(); return false;
  }
  uint32_t version = 0, mask = 0;
  uint64_t stamps[TT_RT_DATASET_COUNT] = {};
  uint32_t counts[7] = {};
  bool ok = rtReadVal(f, version) && version == 1 && rtReadVal(f, mask);
  for (int i = 0; i < TT_RT_DATASET_COUNT && ok; i++) ok = rtReadVal(f, stamps[i]);
  for (int i = 0; i < 7 && ok; i++) ok = rtReadVal(f, counts[i]);
  // counts[] is in save order: brands, materials, aspects, diameters, types, units, versions
  if (ok && counts[0] > 8192) ok = false;
  if (ok && counts[1] > 8192) ok = false;
  if (ok && counts[2] > 4096) ok = false;
  if (ok && counts[3] > 1024) ok = false;
  if (ok && counts[4] > 1024) ok = false;
  if (ok && counts[5] > 4096) ok = false;
  if (ok && counts[6] > 256)  ok = false;

  RtTables t;
  memset(&t, 0, sizeof(t));
  for (int i = 0; i < TT_RT_DATASET_COUNT; i++) t.loaded[i] = (mask & (1u << i)) != 0;
  if (ok && counts[0] > 0) {
    t.brands = new RtEntry[counts[0]]();
    t.brandsCount = (int)counts[0];
    for (int i = 0; i < t.brandsCount && ok; i++)
      ok = rtReadVal(f, t.brands[i].id) && rtReadStrAlloc(f, t.brands[i].label);
  }
  if (ok && counts[1] > 0) {
    t.materials = new RtMat[counts[1]]();
    t.materialsCount = (int)counts[1];
    for (int i = 0; i < t.materialsCount && ok; i++)
      ok = rtReadVal(f, t.materials[i].id) && rtReadStrAlloc(f, t.materials[i].label)
        && rtReadStrAlloc(f, t.materials[i].matType) && rtReadStrAlloc(f, t.materials[i].filledType);
  }
  if (ok && counts[2] > 0) {
    t.aspects = new RtEntry[counts[2]]();
    t.aspectsCount = (int)counts[2];
    for (int i = 0; i < t.aspectsCount && ok; i++)
      ok = rtReadVal(f, t.aspects[i].id) && rtReadStrAlloc(f, t.aspects[i].label);
  }
  if (ok && counts[3] > 0) {
    t.diameters = new RtDiam[counts[3]]();
    t.diametersCount = (int)counts[3];
    for (int i = 0; i < t.diametersCount && ok; i++)
      ok = rtReadVal(f, t.diameters[i].id) && rtReadVal(f, t.diameters[i].mm);
  }
  if (ok && counts[4] > 0) {
    t.types = new RtEntry[counts[4]]();
    t.typesCount = (int)counts[4];
    for (int i = 0; i < t.typesCount && ok; i++)
      ok = rtReadVal(f, t.types[i].id) && rtReadStrAlloc(f, t.types[i].label);
  }
  if (ok && counts[5] > 0) {
    t.units = new RtUnit[counts[5]]();
    t.unitsCount = (int)counts[5];
    for (int i = 0; i < t.unitsCount && ok; i++)
      ok = rtReadVal(f, t.units[i].id) && rtReadStrAlloc(f, t.units[i].label) && rtReadStrAlloc(f, t.units[i].type);
  }
  if (ok && counts[6] > 0) {
    t.versions = new RtVersion[counts[6]]();
    t.versionsCount = (int)counts[6];
    for (int i = 0; i < t.versionsCount && ok; i++)
      ok = rtReadVal(f, t.versions[i].id) && rtReadStrAlloc(f, t.versions[i].publicKey);
  }
  f.close();
  if (!ok) { rtFreeTables(t); return false; }
  rtLock();
  rtFreeTables(sTables);
  sTables = t;
  memcpy(sStamps, stamps, sizeof(sStamps));
  rtUnlock();
  return true;
}

// ---------------------------------------------------------------------------
// Public API: init / status / reset
// ---------------------------------------------------------------------------
void ttRuntimeBegin(fs::FS* fs, const char* dir) {
  rtEnsureMutex();
  sFs = fs;
  if (dir && dir[0]) {
    strncpy(sDir, dir, sizeof(sDir) - 1);
    sDir[sizeof(sDir) - 1] = '\0';
  }
  if (sFs) rtLoadCache();
}

void ttRuntimeGetStatus(TtRuntimeStatus* out) {
  if (!out) return;
  memset(out, 0, sizeof(*out));
  rtLock();
  out->syncing = sSyncRunning;
  out->state = sState;
  strncpy(out->message, sMessage, sizeof(out->message) - 1);
  for (int i = 0; i < TT_RT_DATASET_COUNT; i++) {
    if (sTables.loaded[i]) out->loadedMask |= (1u << i);
    out->stamps[i] = sStamps[i];
  }
  out->counts[TT_RT_VERSIONS]  = (uint32_t)sTables.versionsCount;
  out->counts[TT_RT_TYPES]     = (uint32_t)sTables.typesCount;
  out->counts[TT_RT_BRANDS]    = (uint32_t)sTables.brandsCount;
  out->counts[TT_RT_DIAMETERS] = (uint32_t)sTables.diametersCount;
  out->counts[TT_RT_MATERIALS] = (uint32_t)sTables.materialsCount;
  out->counts[TT_RT_ASPECTS]   = (uint32_t)sTables.aspectsCount;
  out->counts[TT_RT_UNITS]     = (uint32_t)sTables.unitsCount;
  rtUnlock();
  out->totalCounts[TT_RT_VERSIONS]  = (uint32_t)ttVersionsCount;
  out->totalCounts[TT_RT_TYPES]     = (uint32_t)ttTypesCount;
  out->totalCounts[TT_RT_BRANDS]    = (uint32_t)ttBrandsCount;
  out->totalCounts[TT_RT_DIAMETERS] = (uint32_t)ttDiametersCount;
  out->totalCounts[TT_RT_MATERIALS] = (uint32_t)ttMaterialsCount;
  out->totalCounts[TT_RT_ASPECTS]   = (uint32_t)ttAspectsCount;
  out->totalCounts[TT_RT_UNITS]     = (uint32_t)ttUnitsCount;
}

void ttRuntimeResetCache() {
  rtLock();
  if (sHasRetired) { rtFreeTables(sRetired); sHasRetired = false; }
  rtFreeTables(sTables);
  memset(sStamps, 0, sizeof(sStamps));
  rtUnlock();
  if (sFs) {
    RtStoragePause _storagePause;
    String path = String(sDir) + "/tables.bin";
    if (sFs->exists(path)) sFs->remove(path);
  }
  rtSetState(TT_RT_STATE_IDLE, "Embedded tables active");
}

// ---------------------------------------------------------------------------
// Network sync
// ---------------------------------------------------------------------------
static bool rtHttpBegin(WiFiClientSecure& client, HTTPClient& http, const String& url) {
  client.setInsecure();
  client.setTimeout(12000);
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  if (!http.begin(client, url)) return false;
  http.addHeader("User-Agent", "BambuTagger-TigerTag/1.0");
  return true;
}

static bool rtFetchManifest(bool useApi, uint64_t stamps[TT_RT_DATASET_COUNT]) {
  WiFiClientSecure client;
  HTTPClient http;
  String url = useApi ? String(kApiBase) + "all/last_update" : String(kGhBase) + "last_update.json";
  if (!rtHttpBegin(client, http, url)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); return false; }
  String body = http.getString();
  http.end();
  if (body.length() < 10) return false;

  bool okAll = true;
  memset(stamps, 0, sizeof(uint64_t) * TT_RT_DATASET_COUNT);
  for (int i = 0; i < TT_RT_DATASET_COUNT; i++) {
    String key = String("\"") + kManifestKeys[i] + "\":";
    int pos = body.indexOf(key);
    if (pos < 0) { okAll = false; continue; }
    pos += key.length();
    while (pos < (int)body.length() && (body[pos] == ' ' || body[pos] == '\t')) pos++;
    uint64_t val = strtoull(body.c_str() + pos, nullptr, 10);
    stamps[i] = val;
    if (val == 0) okAll = false;
  }
  return okAll;
}

static bool rtDownloadDataset(int which, bool useApi, RtTables& t) {
  WiFiClientSecure client;
  HTTPClient http;
  String url = useApi ? String(kApiBase) + kApiPaths[which]
                      : String(kGhBase) + kGhFiles[which];
  if (!rtHttpBegin(client, http, url)) return false;
  int code = http.GET();
  if (code != HTTP_CODE_OK) { http.end(); return false; }

  DynamicJsonDocument filter(512);
  size_t cap = 4096;
  switch (which) {
    case TT_RT_VERSIONS:
      filter[0]["id"] = true; filter[0]["public_key"] = true; cap = 6144; break;
    case TT_RT_TYPES:
      filter[0]["id"] = true; filter[0]["label"] = true; cap = 1024; break;
    case TT_RT_BRANDS:
      filter[0]["id"] = true; filter[0]["name"] = true; cap = 16384; break;
    case TT_RT_DIAMETERS:
      filter[0]["id"] = true; filter[0]["label"] = true; cap = 1024; break;
    case TT_RT_MATERIALS:
      filter[0]["id"] = true; filter[0]["label"] = true;
      filter[0]["material_type"] = true; filter[0]["filled_type"] = true; cap = 20480; break;
    case TT_RT_ASPECTS:
      filter[0]["id"] = true; filter[0]["label"] = true; cap = 4096; break;
    case TT_RT_UNITS:
      filter[0]["id"] = true; filter[0]["label"] = true; filter[0]["type"] = true; cap = 2048; break;
  }
  DynamicJsonDocument doc(cap);
  DeserializationError err = deserializeJson(
      doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (err != DeserializationError::Ok) return false;
  JsonArray arr = doc.as<JsonArray>();
  if (arr.isNull()) return false;
  size_t n = arr.size();

  switch (which) {
    case TT_RT_BRANDS: {
      if (t.brands) { for (int i = 0; i < t.brandsCount; i++) free(t.brands[i].label); delete[] t.brands; t.brands = nullptr; t.brandsCount = 0; }
      if (n > 0) {
        t.brands = new RtEntry[n]();
        if (!t.brands) return false;
        size_t k = 0;
        for (JsonObject o : arr) {
          t.brands[k].id = o["id"] | 0u;
          t.brands[k].label = rtStrdup(o["name"] | "");
          if (!t.brands[k].label) { t.brandsCount = (int)k; return false; }
          k++;
        }
        t.brandsCount = (int)k;
      }
      t.loaded[which] = true;
      return true;
    }
    case TT_RT_MATERIALS: {
      if (t.materials) { for (int i = 0; i < t.materialsCount; i++) { free(t.materials[i].label); free(t.materials[i].matType); free(t.materials[i].filledType); } delete[] t.materials; t.materials = nullptr; t.materialsCount = 0; }
      if (n > 0) {
        t.materials = new RtMat[n]();
        if (!t.materials) return false;
        size_t k = 0;
        for (JsonObject o : arr) {
          t.materials[k].id = o["id"] | 0u;
          t.materials[k].label = rtStrdup(o["label"] | "");
          t.materials[k].matType = rtStrdup(o["material_type"] | "");
          t.materials[k].filledType = rtStrdup(o["filled_type"] | "");
          if (!t.materials[k].label || !t.materials[k].matType || !t.materials[k].filledType) { t.materialsCount = (int)k; return false; }
          k++;
        }
        t.materialsCount = (int)k;
      }
      t.loaded[which] = true;
      return true;
    }
    case TT_RT_ASPECTS: {
      if (t.aspects) { for (int i = 0; i < t.aspectsCount; i++) free(t.aspects[i].label); delete[] t.aspects; t.aspects = nullptr; t.aspectsCount = 0; }
      if (n > 0) {
        t.aspects = new RtEntry[n]();
        if (!t.aspects) return false;
        size_t k = 0;
        for (JsonObject o : arr) {
          t.aspects[k].id = o["id"] | 0u;
          t.aspects[k].label = rtStrdup(o["label"] | "");
          if (!t.aspects[k].label) { t.aspectsCount = (int)k; return false; }
          k++;
        }
        t.aspectsCount = (int)k;
      }
      t.loaded[which] = true;
      return true;
    }
    case TT_RT_TYPES: {
      if (t.types) { for (int i = 0; i < t.typesCount; i++) free(t.types[i].label); delete[] t.types; t.types = nullptr; t.typesCount = 0; }
      if (n > 0) {
        t.types = new RtEntry[n]();
        if (!t.types) return false;
        size_t k = 0;
        for (JsonObject o : arr) {
          t.types[k].id = o["id"] | 0u;
          t.types[k].label = rtStrdup(o["label"] | "");
          if (!t.types[k].label) { t.typesCount = (int)k; return false; }
          k++;
        }
        t.typesCount = (int)k;
      }
      t.loaded[which] = true;
      return true;
    }
    case TT_RT_DIAMETERS: {
      if (t.diameters) { delete[] t.diameters; t.diameters = nullptr; t.diametersCount = 0; }
      if (n > 0) {
        t.diameters = new RtDiam[n]();
        if (!t.diameters) return false;
        size_t k = 0;
        for (JsonObject o : arr) {
          t.diameters[k].id = (uint8_t)(o["id"] | 0u);
          const char* lbl = o["label"] | "";
          t.diameters[k].mm = (float)atof(lbl);
          k++;
        }
        t.diametersCount = (int)k;
      }
      t.loaded[which] = true;
      return true;
    }
    case TT_RT_UNITS: {
      if (t.units) { for (int i = 0; i < t.unitsCount; i++) { free(t.units[i].label); free(t.units[i].type); } delete[] t.units; t.units = nullptr; t.unitsCount = 0; }
      if (n > 0) {
        t.units = new RtUnit[n]();
        if (!t.units) return false;
        size_t k = 0;
        for (JsonObject o : arr) {
          t.units[k].id = (uint8_t)(o["id"] | 0u);
          t.units[k].label = rtStrdup(o["label"] | "");
          t.units[k].type = rtStrdup(o["type"] | "");
          if (!t.units[k].label || !t.units[k].type) { t.unitsCount = (int)k; return false; }
          k++;
        }
        t.unitsCount = (int)k;
      }
      t.loaded[which] = true;
      return true;
    }
    case TT_RT_VERSIONS: {
      if (t.versions) { for (int i = 0; i < t.versionsCount; i++) free(t.versions[i].publicKey); delete[] t.versions; t.versions = nullptr; t.versionsCount = 0; }
      if (n > 0) {
        t.versions = new RtVersion[n]();
        if (!t.versions) return false;
        size_t k = 0;
        for (JsonObject o : arr) {
          t.versions[k].id = o["id"] | 0u;
          t.versions[k].publicKey = rtStrdup(o["public_key"] | "");
          if (!t.versions[k].publicKey) { t.versionsCount = (int)k; return false; }
          k++;
        }
        t.versionsCount = (int)k;
      }
      t.loaded[which] = true;
      return true;
    }
  }
  return false;
}

static void rtCommit(RtTables& next) {
  rtLock();
  if (sHasRetired) {
    rtFreeTables(sRetired);
    sHasRetired = false;
  }
  sRetired = sTables;      // keep previous generation alive for in-flight pointer users
  sHasRetired = true;
  sTables = next;
  memset(&next, 0, sizeof(next));
  rtUnlock();
}

static void rtSyncTask(void* param) {
  (void)param;
  RtTables working;
  memset(&working, 0, sizeof(working));
  bool haveWorking = false;
  uint64_t localStamps[TT_RT_DATASET_COUNT];
  memset(localStamps, 0, sizeof(localStamps));

  rtSetState(TT_RT_STATE_CHECKING, "Checking TigerTag database updates...");

  bool sourceApi = true;
  uint64_t remoteStamps[TT_RT_DATASET_COUNT];
  bool manifestOk = rtFetchManifest(true, remoteStamps);
  if (!manifestOk) {
    sourceApi = false;
    manifestOk = rtFetchManifest(false, remoteStamps);
  }
  if (!manifestOk) {
    rtSetState(TT_RT_STATE_ERROR, "TigerTag API/GitHub unreachable - using local tables");
    sSyncRunning = false;
    vTaskDelete(nullptr);
    return;
  }

  // Snapshot current runtime tables + stamps.
  rtLock();
  memcpy(localStamps, sStamps, sizeof(localStamps));
  bool cloned = rtCloneTables(sTables, working);
  rtUnlock();
  if (!cloned) {
    rtSetState(TT_RT_STATE_ERROR, "Out of memory while syncing TigerTag tables");
    sSyncRunning = false;
    vTaskDelete(nullptr);
    return;
  }
  haveWorking = true;

  bool changedAny = false;
  bool anyError = false;
  int updatedCount = 0;
  for (int i = 0; i < TT_RT_DATASET_COUNT; i++) {
    bool need = !working.loaded[i] || remoteStamps[i] != localStamps[i];
    if (!need) continue;
    rtSetState(TT_RT_STATE_UPDATING, "Updating TigerTag %s...", kDatasetNames[i]);
    bool ok = false;
    if (sourceApi) ok = rtDownloadDataset(i, true, working);
    if (!ok) ok = rtDownloadDataset(i, false, working);
    if (ok) {
      localStamps[i] = remoteStamps[i];
      changedAny = true;
      updatedCount++;
    } else {
      anyError = true;
    }
  }

  if (changedAny) {
    rtSaveCache(working, localStamps);
    rtLock();
    memcpy(sStamps, localStamps, sizeof(sStamps));
    rtUnlock();
    rtCommit(working);
    haveWorking = false;
  }
  if (haveWorking) rtFreeTables(working);

  if (anyError) {
    rtSetState(TT_RT_STATE_ERROR, updatedCount > 0
        ? "TigerTag partially updated (%d tables) - will retry"
        : "TigerTag update failed - using local tables", updatedCount);
  } else if (updatedCount > 0) {
    rtSetState(TT_RT_STATE_DONE, "TigerTag tables updated (%d tables)", updatedCount);
  } else {
    rtSetState(TT_RT_STATE_DONE, "TigerTag tables are up to date");
  }
  sSyncRunning = false;
  vTaskDelete(nullptr);
}

bool ttRuntimeSyncStart() {
  rtEnsureMutex();
  rtLock();
  if (sSyncRunning) { rtUnlock(); return false; }
  sSyncRunning = true;
  rtUnlock();
  rtSetState(TT_RT_STATE_CHECKING, "Starting TigerTag update...");
  BaseType_t ok = xTaskCreate(rtSyncTask, "tt_sync", 14336, nullptr, 1, &sSyncTask);
  if (ok != pdPASS) {
    rtLock(); sSyncRunning = false; rtUnlock();
    rtSetState(TT_RT_STATE_ERROR, "Could not start TigerTag update task");
    return false;
  }
  return true;
}

void ttRuntimeAutoTick(bool wifiConnected) {
  if (!wifiConnected) return;
  if (sSyncRunning) return;
  uint32_t now = millis();
  if (!sAutoStarted) {
    if (sAutoFirstWifiMs == 0) { sAutoFirstWifiMs = now ? now : 1; return; }
    if ((uint32_t)(now - sAutoFirstWifiMs) < 4000u) return;
    sAutoStarted = true;
    sAutoLastAttemptMs = now;
    ttRuntimeSyncStart();
    return;
  }
  uint32_t interval = (sState == TT_RT_STATE_ERROR) ? (15UL * 60UL * 1000UL)
                                                     : (24UL * 60UL * 60UL * 1000UL);
  if ((uint32_t)(now - sAutoLastAttemptMs) >= interval) {
    sAutoLastAttemptMs = now;
    ttRuntimeSyncStart();
  }
}

// ---------------------------------------------------------------------------
// Lookups with embedded-table fallback
// ---------------------------------------------------------------------------
const char* ttDbMaterialLabel(uint32_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_MATERIALS])
    for (int i = 0; i < sTables.materialsCount; i++)
      if (sTables.materials[i].id == id) { const char* r = sTables.materials[i].label; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttMaterialsCount; i++) if (ttMaterials[i].id == id) return ttMaterials[i].label;
  return nullptr;
}
const char* ttDbMaterialType(uint32_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_MATERIALS])
    for (int i = 0; i < sTables.materialsCount; i++)
      if (sTables.materials[i].id == id) { const char* r = sTables.materials[i].matType; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttMaterialsCount; i++) if (ttMaterials[i].id == id) return ttMaterials[i].matType;
  return nullptr;
}
const char* ttDbMaterialFilled(uint32_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_MATERIALS])
    for (int i = 0; i < sTables.materialsCount; i++)
      if (sTables.materials[i].id == id) { const char* r = sTables.materials[i].filledType; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttMaterialsCount; i++) if (ttMaterials[i].id == id) return ttMaterials[i].filledType;
  return nullptr;
}
const char* ttDbBrand(uint32_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_BRANDS])
    for (int i = 0; i < sTables.brandsCount; i++)
      if (sTables.brands[i].id == id) { const char* r = sTables.brands[i].label; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttBrandsCount; i++) if ((uint32_t)ttBrands[i].id == id) return ttBrands[i].label;
  return nullptr;
}
const char* ttDbAspect(uint8_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_ASPECTS])
    for (int i = 0; i < sTables.aspectsCount; i++)
      if ((uint8_t)sTables.aspects[i].id == id) { const char* r = sTables.aspects[i].label; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttAspectsCount; i++) if ((uint8_t)ttAspects[i].id == id) return ttAspects[i].label;
  return nullptr;
}
float ttDbDiameter(uint8_t id, bool* found) {
  if (found) *found = false;
  rtLock();
  if (sTables.loaded[TT_RT_DIAMETERS])
    for (int i = 0; i < sTables.diametersCount; i++)
      if (sTables.diameters[i].id == id) {
        float mm = sTables.diameters[i].mm;
        rtUnlock();
        if (found) *found = true;
        return mm;
      }
  rtUnlock();
  for (int i = 0; i < ttDiametersCount; i++)
    if (ttDiameters[i].id == id) {
      if (found) *found = true;
      return ttDiameters[i].mm;
    }
  return 0.0f;
}
const char* ttDbTypeLabel(uint8_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_TYPES])
    for (int i = 0; i < sTables.typesCount; i++)
      if ((uint8_t)sTables.types[i].id == id) { const char* r = sTables.types[i].label; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttTypesCount; i++) if ((uint8_t)ttTypes[i].id == id) return ttTypes[i].label;
  return nullptr;
}
const char* ttDbUnitLabel(uint8_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_UNITS])
    for (int i = 0; i < sTables.unitsCount; i++)
      if ((uint8_t)sTables.units[i].id == id) { const char* r = sTables.units[i].label; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttUnitsCount; i++) if ((uint8_t)ttUnits[i].id == id) return ttUnits[i].label;
  return nullptr;
}
const char* ttDbUnitType(uint8_t id) {
  rtLock();
  if (sTables.loaded[TT_RT_UNITS])
    for (int i = 0; i < sTables.unitsCount; i++)
      if ((uint8_t)sTables.units[i].id == id) { const char* r = sTables.units[i].type; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttUnitsCount; i++) if ((uint8_t)ttUnits[i].id == id) return ttUnits[i].type;
  return nullptr;
}
const char* ttDbPublicKey(uint32_t tagId) {
  rtLock();
  if (sTables.loaded[TT_RT_VERSIONS])
    for (int i = 0; i < sTables.versionsCount; i++)
      if (sTables.versions[i].id == tagId) { const char* r = sTables.versions[i].publicKey; rtUnlock(); return r; }
  rtUnlock();
  for (int i = 0; i < ttVersionsCount; i++)
    if ((uint32_t)ttVersions[i].id == tagId) return ttVersions[i].publicKey;
  return nullptr;
}

// ---------------------------------------------------------------------------
// Offline ECDSA-P256 signature verification
// ---------------------------------------------------------------------------
static size_t rtDerInt(const uint8_t* p, uint8_t* out) {
  size_t i = 0;
  while (i < 32 && p[i] == 0) i++;
  if (i == 32) { out[0] = 0x02; out[1] = 0x01; out[2] = 0x00; return 3; }
  const uint8_t* v = p + i;
  size_t len = 32 - i;
  bool pad = (v[0] & 0x80) != 0;
  out[0] = 0x02;
  out[1] = (uint8_t)(len + (pad ? 1 : 0));
  size_t pos = 2;
  if (pad) out[pos++] = 0x00;
  memcpy(out + pos, v, len);
  return pos + len;
}
static size_t rtEncodeRawSig(const uint8_t raw64[64], uint8_t der[80]) {
  uint8_t rder[40], sder[40];
  size_t rl = rtDerInt(raw64, rder);
  size_t sl = rtDerInt(raw64 + 32, sder);
  der[0] = 0x30;
  der[1] = (uint8_t)(rl + sl);
  memcpy(der + 2, rder, rl);
  memcpy(der + 2 + rl, sder, sl);
  return 2 + rl + sl;
}

uint8_t ttVerifySignature(const uint8_t uid7[7], uint32_t tagId,
                          uint32_t productId, const uint8_t sig64[64]) {
  bool any = false;
  for (int i = 0; i < 64; i++) if (sig64[i]) { any = true; break; }
  if (!any) return TT_SIG_NONE;
  const char* pem = ttDbPublicKey(tagId);
  if (!pem || !pem[0]) return TT_SIG_UNVERIFIED;

  // Signed message: UID raw bytes (7) + ID TigerTag BE (4) + ID Product BE (4)
  uint8_t msg[15];
  memcpy(msg, uid7, 7);
  msg[7]  = (tagId >> 24) & 0xFF;      msg[8]  = (tagId >> 16) & 0xFF;
  msg[9]  = (tagId >> 8) & 0xFF;       msg[10] = tagId & 0xFF;
  msg[11] = (productId >> 24) & 0xFF;  msg[12] = (productId >> 16) & 0xFF;
  msg[13] = (productId >> 8) & 0xFF;   msg[14] = productId & 0xFF;
  uint8_t digest[32];
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  if (mbedtls_sha256(msg, sizeof(msg), digest, 0) != 0) return TT_SIG_UNVERIFIED;
#else
  if (mbedtls_sha256_ret(msg, sizeof(msg), digest, 0) != 0) return TT_SIG_UNVERIFIED;
#endif
  uint8_t der[80];
  size_t derLen = rtEncodeRawSig(sig64, der);

  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  int rc = mbedtls_pk_parse_public_key(&pk, (const unsigned char*)pem, strlen(pem) + 1);
  if (rc == 0)
    rc = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, digest, sizeof(digest), der, derLen);
  mbedtls_pk_free(&pk);
  return rc == 0 ? TT_SIG_VALID : TT_SIG_INVALID;
}

const char* ttSigStatusName(uint8_t status) {
  switch (status) {
    case TT_SIG_VALID: return "valid";
    case TT_SIG_INVALID: return "invalid";
    case TT_SIG_UNVERIFIED: return "unverified";
    default: return "none";
  }
}
