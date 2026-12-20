#pragma once
#include <stddef.h>
#include <stdint.h>

struct WebAsset {
  const char *path;
  const char *content_type;
  const uint8_t *data;
  size_t length;
};

/** Finds an embedded asset by path (e.g. "/assets/app.js", "/"). Returns nullptr when unknown. */
const WebAsset *webAssetFind(const char *path);
#define WEB_BUILD_ID "bf35e5421bdc"
