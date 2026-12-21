// screen_readtag.h — extracted from main.cpp

void drawTagInfo(const TagInfo* t, int) {
  g_navTab = 1;
  lcd.fillScreen(COL_BG);
  drawStatusBar();
  const char* srcLabel;
  switch (t->tagSource) {
    case TAG_SRC_BAMBU:        srcLabel = "Bambu Tag";  break;
    case TAG_SRC_TIGERTAG:     srcLabel = t->tagKind[0] ? t->tagKind : "TigerTag"; break;
    case TAG_SRC_OPENSPOOL:    srcLabel = "OpenSpool";  break;
    case TAG_SRC_OPENTAG3D:   srcLabel = "OpenTag3D";  break;
    case TAG_SRC_SPOOLEASE:    srcLabel = "SpoolEase";  break;
    case TAG_SRC_UNKNOWN_NTAG: srcLabel = "NTAG";       break;
    default:                   srcLabel = "Tag Info";   break;
  }
  drawSubHeader(srcLabel);

  // Left info card (12 rows)
  uiDrawCard(12, UI_BODY_Y, 470, 308, 10);
  static const char* labels[12] = {
    "Type", "Sub Type", nullptr, nullptr, "UID", "Diameter",
    "Weight", "Length", "Nozzle", "Bed", "Dry Temp", "Dry Time"
  };
  const char* values[12];
  char bufVariant[36], bufMat[36], bufUid[16], bufDia[16], bufWeight[16],
       bufLen[16], bufNoz[20], bufBed[12], bufDry[12], bufDryT[12];
  snprintf(bufVariant, sizeof(bufVariant), "%s", t->variantId);
  snprintf(bufMat, sizeof(bufMat), "%s", t->materialId);
  snprintf(bufUid, sizeof(bufUid), "%02X%02X%02X%02X", t->uid[0], t->uid[1], t->uid[2], t->uid[3]);
  snprintf(bufDia, sizeof(bufDia), "%.2f mm", t->diameter);
  const char* weightUnit = t->measureUnit[0] ? t->measureUnit : "g";
  if (t->remainingWeight > 0 && t->remainingWeight != t->spoolWeight)
    snprintf(bufWeight, sizeof(bufWeight), "%u/%u %s", t->spoolWeight, t->remainingWeight, weightUnit);
  else
    snprintf(bufWeight, sizeof(bufWeight), "%u %s", t->spoolWeight, weightUnit);
  snprintf(bufLen, sizeof(bufLen), "%u m", t->filamentLength);
  if (t->maxNozzleTemp > 0) snprintf(bufNoz, sizeof(bufNoz), "%u-%u C", t->minNozzleTemp, t->maxNozzleTemp);
  else snprintf(bufNoz, sizeof(bufNoz), "%u C", t->minNozzleTemp);
  snprintf(bufBed, sizeof(bufBed), "%u C", t->bedTemp);
  snprintf(bufDry, sizeof(bufDry), "%u C", t->dryTemp);
  snprintf(bufDryT, sizeof(bufDryT), "%u h", t->dryTime);
  const char* matLabel = (t->tagSource == TAG_SRC_BAMBU) ? "Material ID" : "Mat Label";
  const char* varLabel = (t->tagSource == TAG_SRC_BAMBU) ? "Variant" : "Brand";
  values[0] = t->filamentType;
  values[1] = t->detailedType;
  values[2] = bufVariant;
  values[3] = bufMat;
  values[4] = bufUid;
  values[5] = bufDia;
  values[6] = bufWeight;
  values[7] = bufLen;
  values[8] = bufNoz;
  values[9] = bufBed;
  values[10] = bufDry;
  values[11] = bufDryT;
  for (int i = 0; i < 12; i++) {
    int y = UI_BODY_Y + 12 + i * 24;
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(ML_DATUM);
    lcd.setTextColor(COL_MUTED, COL_BAR);
    lcd.drawString(labels[i] ? labels[i] : (i == 2 ? varLabel : matLabel), 24, y);
    lcd.setTextColor(COL_TEXT, COL_BAR);
    lcd.drawString(values[i], 140, y);
  }

  // Right colour card
  uiDrawCard(494, UI_BODY_Y, 294, 308, 10);
  lcd.setFont(&fonts::FreeSansBold9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BAR);
  lcd.drawString("COLOR", 641, UI_BODY_Y + 16);
  uint16_t swatch = lcd.color565(t->colorR, t->colorG, t->colorB);
  bool hasColor2 = (t->color2R || t->color2G || t->color2B);
  bool hasColor3 = (t->color3R || t->color3G || t->color3B);
  bool multiColor = hasColor2 || hasColor3;
  int swatchH = multiColor ? 86 : 136;
  lcd.fillRoundRect(510, UI_BODY_Y + 28, 262, swatchH, 10, swatch);
  lcd.drawRoundRect(510, UI_BODY_Y + 28, 262, swatchH, 10, COL_DIM);
  if (multiColor) {
    if (hasColor2) {
      int w2 = hasColor3 ? 128 : 262;
      lcd.fillRoundRect(510, UI_BODY_Y + 120, w2, 26, 6, lcd.color565(t->color2R, t->color2G, t->color2B));
      lcd.drawRoundRect(510, UI_BODY_Y + 120, w2, 26, 6, COL_DIM);
    }
    if (hasColor3) {
      lcd.fillRoundRect(644, UI_BODY_Y + 120, 128, 26, 6, lcd.color565(t->color3R, t->color3G, t->color3B));
      lcd.drawRoundRect(644, UI_BODY_Y + 120, 128, 26, 6, COL_DIM);
    }
  }
  char hex[12];
  snprintf(hex, sizeof(hex), "#%02X%02X%02X", t->colorR, t->colorG, t->colorB);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextColor(COL_TEXT, COL_BAR);
  lcd.drawString(hex, 641, UI_BODY_Y + (multiColor ? 164 : 186));
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextColor(COL_ACC, COL_BAR);
  lcd.drawString(srcLabel, 641, UI_BODY_Y + 214);
  char uid[16];
  snprintf(uid, sizeof(uid), "UID %02X%02X%02X%02X", t->uid[0], t->uid[1], t->uid[2], t->uid[3]);
  lcd.setTextColor(COL_MUTED, COL_BAR);
  lcd.drawString(uid, 641, UI_BODY_Y + 238);
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextColor(COL_DIM, COL_BAR);
  lcd.drawString("Tap header for menu", 641, UI_BODY_Y + 282);

  char st[48];
  snprintf(st, sizeof(st), "Tag read · %s %s", t->filamentType, t->detailedType);
  uiSetStatus(st, COL_ACC);
  drawFooter(); lcd.display();
}

void enterReadTag() {
  DBGLN("[STATE] -> READ_TAG");
  appState = S_READ_TAG;
  g_navTab = 1;
  showStatus("Read Tag\nPlace Tag on reader");
}

void processReadTag() {
  DBGLN("[RFID] processReadTag: waiting for tag (15 s)...");
  unsigned long deadline = millis() + 15000;
  while (millis() < deadline) {
    httpServer.handleClient();
    if (touchPoll()) {
      enterMainMenu();
      return;
    }
    if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
      MFRC522::PICC_Type pt = rfid.PICC_GetType(rfid.uid.sak);
      bool tagRead = false;
      memset(&currentTag, 0, sizeof(currentTag));

      if (pt == MFRC522::PICC_TYPE_MIFARE_UL) {
        currentTag.tagSource = TAG_SRC_UNKNOWN_NTAG;
        tagRead = rfidReadNTAGTag(&currentTag);
        if (!tagRead) rfid.PICC_HaltA();
      } else {
        rfid.PICC_HaltA();
        rfid.PCD_StopCrypto1();
        rfid.PCD_AntennaOff();
        delay(30);
        rfid.PCD_AntennaOn();
        delay(20);
        tagRead = rfidReadBambuTag(&currentTag);
        if (tagRead) currentTag.tagSource = TAG_SRC_BAMBU;
      }

      if (tagRead) {
        DBGF("[RFID] Tag read OK: %s / %s  color=#%02X%02X%02X\n",
             currentTag.filamentType, currentTag.detailedType,
             currentTag.colorR, currentTag.colorG, currentTag.colorB);
        ledSetTagColor(&currentTag);
        appState = S_SHOW_TAG;
        drawTagInfo(&currentTag, 0);
        return;
      }
    }
    delay(18);
  }
  DBGLN("[RFID] processReadTag: timeout – no tag.");
  ledFlash(255, 0, 0, 2);
  showStatus("Read Tag\nNo tag detected.");
  appState = S_WIFI_INFO;
}
