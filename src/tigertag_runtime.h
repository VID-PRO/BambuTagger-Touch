#pragma once
// TigerTag online database sync + offline ECDSA-P256 signature verification.
//
// Tables from the official TigerTag reference database (CC0) are embedded at
// build time via scripts/tigertag_tables.py (src/tigertag_tables.h). At runtime
// this module can additionally sync the live JSON tables from
// https://api.tigertag.io/api:tigertag (GitHub mirror fallback), using the
// last_update manifest so only changed datasets are downloaded. The compact
// result is cached in flash and used until the next update; when offline the
// embedded tables and any previously cached tables keep working.
//
// Shares one implementation between BambuTagger-TagBuddy and BambuTagger-TrayBuddy.

#include <Arduino.h>
#include <FS.h>
#include <stdint.h>
#include <stddef.h>

enum {
  TT_RT_VERSIONS = 0,
  TT_RT_TYPES,
  TT_RT_BRANDS,
  TT_RT_DIAMETERS,
  TT_RT_MATERIALS,
  TT_RT_ASPECTS,
  TT_RT_UNITS,
  TT_RT_DATASET_COUNT
};

enum {
  TT_RT_STATE_IDLE = 0,
  TT_RT_STATE_CHECKING = 1,
  TT_RT_STATE_UPDATING = 2,
  TT_RT_STATE_DONE = 3,
  TT_RT_STATE_ERROR = 4
};

enum {
  TT_SIG_NONE = 0,        // signature area is all zeroes (unsigned TigerTag / TigerTag+)
  TT_SIG_VALID = 1,       // ECDSA-P256 signature verified with the official public key
  TT_SIG_INVALID = 2,     // signature present but does not verify
  TT_SIG_UNVERIFIED = 3   // signature present but no key / verification error
};

struct TtRuntimeStatus {
  bool syncing;
  uint8_t state;
  char message[96];
  uint32_t loadedMask;                      // bit per TT_RT_* dataset
  uint32_t counts[TT_RT_DATASET_COUNT];     // runtime entries (0 if dataset not loaded)
  uint32_t totalCounts[TT_RT_DATASET_COUNT];// built-in embedded entries
  uint64_t stamps[TT_RT_DATASET_COUNT];     // last synced dataset timestamps (ms)
};

void ttRuntimeBegin(fs::FS* fs, const char* dir);
bool ttRuntimeSyncStart();
void ttRuntimeAutoTick(bool wifiConnected);
void ttRuntimeGetStatus(TtRuntimeStatus* out);
void ttRuntimeResetCache();
// Optional hook invoked around flash cache reads/writes (Touch pauses display updates).
typedef void (*TtStorageBusyHook)(bool busy);
void ttRuntimeSetStorageBusyHook(TtStorageBusyHook hook);

// Lookup helpers: runtime (synced) tables first, embedded tables as fallback.
// Return nullptr when an id is unknown.
const char* ttDbMaterialLabel(uint32_t id);
const char* ttDbMaterialType(uint32_t id);
const char* ttDbMaterialFilled(uint32_t id);
const char* ttDbBrand(uint32_t id);
const char* ttDbAspect(uint8_t id);
float ttDbDiameter(uint8_t id, bool* found);
const char* ttDbTypeLabel(uint8_t id);
const char* ttDbUnitLabel(uint8_t id);
const char* ttDbUnitType(uint8_t id);
const char* ttDbPublicKey(uint32_t tagId);

// Verify SHA-256(UID7 || ID TigerTag BE || ID Product BE) against the raw
// 64-byte r||s signature from pages 0x18-0x27.
uint8_t ttVerifySignature(const uint8_t uid7[7], uint32_t tagId,
                          uint32_t productId, const uint8_t sig64[64]);
const char* ttSigStatusName(uint8_t status);
