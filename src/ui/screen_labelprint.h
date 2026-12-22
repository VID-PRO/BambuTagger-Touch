#pragma once
// Shared label info + "print label?" prompt for all write flows.
// Included from main.cpp after the display helpers and tag parsing.

// Fill the label data from a decoded tag (write Bambu dump / clone / NTAG).
static void labelSetFromTag(const TagInfo* t) {
  if (!t) return;
  char brand[40] = "";
  char title[48] = "";
  char subtitle[48] = "";
  const char* src = "Tag";

  switch (t->tagSource) {
    case TAG_SRC_BAMBU:
      src = "Bambu";
      snprintf(brand, sizeof(brand), "Bambu Lab");
      snprintf(title, sizeof(title), "%s", t->filamentType[0] ? t->filamentType : t->detailedType);
      if (strcmp(title, t->detailedType) != 0)
        snprintf(subtitle, sizeof(subtitle), "%s", t->detailedType);
      break;
    case TAG_SRC_TIGERTAG:
      src = (strncmp(t->tagKind, "TigerTag+", 9) == 0) ? "TigerTag+" : "TigerTag";
      snprintf(brand, sizeof(brand), "%s", t->variantId);
      snprintf(title, sizeof(title), "%s", t->filamentType);
      snprintf(subtitle, sizeof(subtitle), "%s", t->detailedType);
      break;
    case TAG_SRC_OPENSPOOL:
      src = "OpenSpool";
      snprintf(brand, sizeof(brand), "%s", t->variantId);
      snprintf(title, sizeof(title), "%s", t->filamentType);
      snprintf(subtitle, sizeof(subtitle), "%s", t->detailedType);
      break;
    case TAG_SRC_OPENTAG3D:
      src = "OpenTag3D";
      snprintf(brand, sizeof(brand), "%s", t->materialId[0] ? t->materialId : t->variantId);
      snprintf(title, sizeof(title), "%s", t->filamentType);
      if (t->variantId[0] && strcmp(t->variantId, brand) != 0)
        snprintf(subtitle, sizeof(subtitle), "%s", t->variantId);
      else if (t->detailedType[0])
        snprintf(subtitle, sizeof(subtitle), "%s", t->detailedType);
      break;
    default:
      snprintf(brand, sizeof(brand), "%s", t->variantId);
      snprintf(title, sizeof(title), "%s", t->filamentType);
      snprintf(subtitle, sizeof(subtitle), "%s", t->detailedType);
      break;
  }

  if (!brand[0]) snprintf(brand, sizeof(brand), "Generic");
  if (!title[0]) snprintf(title, sizeof(title), "%s",
                          subtitle[0] ? subtitle : (t->materialId[0] ? t->materialId : "Filament"));
  if (!subtitle[0] && t->materialId[0] &&
      strcmp(t->materialId, brand) != 0 && strcmp(t->materialId, title) != 0)
    snprintf(subtitle, sizeof(subtitle), "%s", t->materialId);

  char footer[48];
  snprintf(footer, sizeof(footer), "%s %02X%02X%02X%02X", src,
           t->uid[0], t->uid[1], t->uid[2], t->uid[3]);
  char unit[8];
  snprintf(unit, sizeof(unit), "%s", t->measureUnit[0] ? t->measureUnit : "g");
  float dia = (t->diameter > 0.1f) ? t->diameter : 1.75f;
  labelSetTigerLabel(brand, title, subtitle, t->colorR, t->colorG, t->colorB,
                     t->spoolWeight, unit, dia,
                     t->minNozzleTemp, t->maxNozzleTemp, footer);
}

// Ask how many tags to write for any write option.
// Returns 1 or 2; 0 on cancel/timeout/header tap; -1 when nav was handled.
static int pickWriteTagCount(const char* kind) {
  uiSetStatus("Write Tag", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("How Many Tags?");
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BG);
  lcd.drawString("How many tags should be written?", LCD_WIDTH / 2, 96);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextColor(COL_TEXT, COL_BG);
  lcd.drawString(kind ? kind : "", LCD_WIDTH / 2, 128);
  uiButton(100, 166, 280, 100, "1 Tag", UI_BTN_CARD);
  uiButton(420, 166, 280, 100, "2 Tags (Twin)", UI_BTN_PRIMARY);
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextColor(COL_MUTED, COL_BG);
  lcd.drawString("Two tags receive the same data", LCD_WIDTH / 2, 304);
  drawFooter(); lcdUpdate();

  unsigned long t0 = millis();
  while (millis() - t0 < 30000) {
    httpServer.handleClient();
    int tx, ty;
    if (touchGet(&tx, &ty)) {
      while (touchGet(&tx, &ty)) { delay(10); }
      if (ty >= UI_NAV_Y) {
        if (uiHandleNavTap(tx, ty)) return -1;
        continue;
      }
      if (ty < UI_HEADER_H) return 0;
      if (ty >= 166 && ty <= 266) {
        if (tx >= 100 && tx <= 380) return 1;
        if (tx >= 420 && tx <= 700) return 2;
      }
    }
    delay(10);
  }
  return 0;
}

// Ask after writing whether to print the label on the Clabel printer.
// Returns 1 yes, 0 no/timeout/header tap, -1 when nav was handled.
static int askPrintLabel() {
  uiSetStatus("Print label?", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("Print Label");
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_TEXT, COL_BG);
  lcd.drawString("Print label on the Clabel printer?", LCD_WIDTH / 2, 112);
  const ClabelInfo& li = labelGetInfo();
  char sub[96];
  snprintf(sub, sizeof(sub), "%.60s %.80s", li.brand, li.title);
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextColor(COL_MUTED, COL_BG);
  lcd.drawString(sub, LCD_WIDTH / 2, 144);
  uiButton(90, 186, 290, 88, "Print Label", UI_BTN_PRIMARY);
  uiButton(420, 186, 290, 88, "No", UI_BTN_CARD);
  drawFooter(); lcdUpdate();

  unsigned long t0 = millis();
  while (millis() - t0 < 25000) {
    httpServer.handleClient();
    int tx, ty;
    if (touchGet(&tx, &ty)) {
      while (touchGet(&tx, &ty)) { delay(10); }
      if (ty >= UI_NAV_Y) {
        if (uiHandleNavTap(tx, ty)) return -1;
        continue;
      }
      if (ty < UI_HEADER_H) return 0;
      if (ty >= 186 && ty <= 274) {
        if (tx >= 90 && tx <= 380) return 1;
        if (tx >= 420 && tx <= 710) return 0;
      }
    }
    delay(10);
  }
  return 0;
}

// Runs the label prompt and, when confirmed, prints and shows the result.
// Returns false when a navigation tap was handled (caller should not change
// the app state); true otherwise.
static bool offerLabelPrint() {
  int pr = askPrintLabel();
  if (pr < 0) return false;
  if (pr == 1) {
    uiSetStatus("Printing label...", COL_AMBER);
    lcd.fillScreen(COL_BG);
    drawStatusBar(); drawSubHeader("Clabel Printer");
    lcd.setFont(&fonts::FreeSansBold12pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(COL_TEXT, COL_BG);
    lcd.drawString("Printing label...", LCD_WIDTH / 2, 190);
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextColor(COL_MUTED, COL_BG);
    lcd.drawString("Searching for the Clabel printer / sending data", LCD_WIDTH / 2, 228);
    drawFooter(); lcdUpdate();

    char err[48];
    err[0] = '\0';
    bool ok = labelPrintClabel(err, sizeof(err));
    if (ok) {
      showStatus("Clabel Printer\nLabel printed!");
      ledFlash(0, 255, 0, 2);
    } else {
      char msg[96];
      snprintf(msg, sizeof(msg), "Clabel Printer\nPrint failed!\n%s", err);
      showStatus(msg);
      ledFlash(255, 0, 0, 2);
    }
    delay(2800);
  }
  return true;
}
