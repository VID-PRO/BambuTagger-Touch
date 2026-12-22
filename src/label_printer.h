#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>

// Information printed on the 40 x 30 mm Clabel CT221B spool label.
struct ClabelInfo {
  char brand[40];
  char title[48];
  char subtitle[48];
  char weight[24];
  char diameter[20];
  char temps[28];
  char colorHex[10];
  char footer[48];
  bool valid;
};

// Filled whenever a TigerTag payload is built, so the label prompt after the
// write prints the data that was just stored on the tag.
void labelSetTigerLabel(const char* brand, const char* title, const char* subtitle,
                        uint8_t r, uint8_t g, uint8_t b,
                        uint32_t measure, const char* unitLabel,
                        float diamMm, uint16_t tMin, uint16_t tMax,
                        const char* footer);
void labelClearInfo();
const ClabelInfo& labelGetInfo();

// Renders the current label and prints it on a Clabel CT221B over BLE.
// Finds the printer by itself on the first print and remembers it in NVS.
// Returns false and fills err with a short English reason on failure.
bool labelPrintClabel(char* err, size_t errCap, unsigned long* elapsedMs = nullptr);
