// screen_tagtool.h — extracted from main.cpp

struct PresetColor { const char* name; uint8_t r, g, b; };
static const PresetColor presetColors[] = {
  {"White", 240,240,240}, {"Black", 20,20,20}, {"Grey", 128,128,128},
  {"Red", 220,40,40}, {"Blue", 40,40,220}, {"Green", 40,180,40},
  {"Yellow", 240,220,40}, {"Orange", 240,140,20}, {"Purple", 160,40,200},
  {"Brown", 140,80,40}, {"Pink", 240,120,180}, {"Natural", 220,210,190},
};
static const int presetColorCount = 12;

static bool pickColor(uint8_t& r, uint8_t& g, uint8_t& b) {
  int sel = 0;
  const int cols = 4;
  const int bw = 184, bh = 78, gapX = 12, gapY = 14;
  const int x0 = (LCD_WIDTH - (cols * bw + (cols - 1) * gapX)) / 2;
  const int y0 = 92;
  while (true) {
    g_navTab = 3;
    uiSetStatus("Select color", COL_ACC);
    lcd.fillScreen(COL_BG);
    drawStatusBar(); drawSubHeader("Select Color");
    for (int i = 0; i < presetColorCount; i++) {
      int col = i % cols, row = i / cols;
      int x = x0 + col * (bw + gapX);
      int y = y0 + row * (bh + gapY);
      uint16_t color16 = lcd.color565(presetColors[i].r, presetColors[i].g, presetColors[i].b);
      uint16_t fg = (presetColors[i].r + presetColors[i].g + presetColors[i].b > 380) ? TFT_BLACK : TFT_WHITE;
      if (i == sel) {
        lcd.drawRoundRect(x - 3, y - 3, bw + 6, bh + 6, 11, COL_ACC);
        lcd.drawRoundRect(x - 2, y - 2, bw + 4, bh + 4, 10, COL_ACC);
      }
      lcd.fillRoundRect(x, y, bw, bh, 8, color16);
      lcd.drawRoundRect(x, y, bw, bh, 8, COL_BORDER);
      lcd.setFont(&fonts::FreeSansBold12pt7b);
      lcd.setTextDatum(MC_DATUM);
      lcd.setTextColor(fg, color16);
      lcd.drawString(presetColors[i].name, x + bw / 2, y + bh / 2);
    }
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(COL_MUTED, COL_BG);
    lcd.drawString("Tap a colour swatch to continue", LCD_WIDTH / 2, 372);
    drawFooter(); lcdUpdate();

    unsigned long t0 = millis();
    int tx = -1, ty = -1;
    while (millis() - t0 < 30000) {
      httpServer.handleClient();
      if (touchGet(&tx, &ty)) { while (touchGet(&tx, &ty)) { delay(10); } break; }
      delay(10);
    }
    if (tx < 0 || ty < UI_HEADER_H) return false;

    for (int i = 0; i < presetColorCount; i++) {
      int col = i % cols, row = i / cols;
      int x = x0 + col * (bw + gapX);
      int y = y0 + row * (bh + gapY);
      if (tx >= x && tx <= x + bw && ty >= y && ty <= y + bh) {
        r = presetColors[i].r; g = presetColors[i].g; b = presetColors[i].b;
        return true;
      }
    }
  }
}
static bool pickTemp(uint16_t& tMin, uint16_t& tMax) {
  int sel = 3;  // default: 200-220 (PLA)
  static const uint16_t temps[][2] = {
    {180, 210},  // PLA low
    {200, 220},  // PLA
    {210, 230},  // PLA+
    {220, 250},  // PETG
    {230, 260},  // ABS
    {240, 270},  // ASA
    {250, 280},  // PC
    {260, 300},  // PA/PA-CF
  };
  static const char* tempLabels[] = {
    "PLA Low 180-210", "PLA 200-220", "PLA+ 210-230",
    "PETG 220-250", "ABS 230-260", "ASA 240-270",
    "PC 250-280", "PA 260-300",
  };
  const int tempCount = 8;
  const int bw = 372, bh = 56, gapX = 16, gapY = 10;
  const int x0 = (LCD_WIDTH - (2 * bw + gapX)) / 2;
  const int y0 = 90;

  while (true) {
    g_navTab = 3;
    uiSetStatus("Select temperature", COL_ACC);
    lcd.fillScreen(COL_BG);
    drawStatusBar(); drawSubHeader("Select Temperature");
    for (int i = 0; i < tempCount; i++) {
      int col = i % 2, row = i / 2;
      int x = x0 + col * (bw + gapX);
      int y = y0 + row * (bh + gapY);
      uiButton(x, y, bw, bh, tempLabels[i], (i == sel) ? UI_BTN_SELECTED : UI_BTN_CARD);
    }
    drawFooter(); lcdUpdate();

    unsigned long t0 = millis();
    int tx = -1, ty = -1;
    while (millis() - t0 < 30000) {
      httpServer.handleClient();
      if (touchGet(&tx, &ty)) { while (touchGet(&tx, &ty)) { delay(10); } break; }
      delay(10);
    }
    if (tx < 0 || ty < UI_HEADER_H) return false;

    for (int i = 0; i < tempCount; i++) {
      int col = i % 2, row = i / 2;
      int x = x0 + col * (bw + gapX);
      int y = y0 + row * (bh + gapY);
      if (tx >= x && tx <= x + bw && ty >= y && ty <= y + bh) {
        tMin = temps[i][0]; tMax = temps[i][1];
        return true;
      }
    }
  }
}
// ---- Tag Tool probe helpers -------------------------------------------------
static bool toolAuthSector0(const uint8_t uid4[4]) {
  uint8_t kA[16][6], kB[16][6];
  bambuDeriveKeys(uid4, kA, kB);
  MFRC522::MIFARE_Key mA, mB, mDef;
  memcpy(mA.keyByte, kA[0], 6);
  memcpy(mB.keyByte, kB[0], 6);
  memset(mDef.keyByte, 0xFF, 6);
  return tryAuth(3, &mB, false) || tryAuth(3, &mA, true)
      || tryAuth(3, &mDef, false) || tryAuth(3, &mDef, true);
}
static bool toolReadBlock0(const uint8_t uid4[4], uint8_t out[16]) {
  DisplayPauseGuard _dpg;
  if (!toolAuthSector0(uid4)) return false;
  uint8_t blk[18]; uint8_t sz = 18;
  if (rfid.MIFARE_Read(0, blk, &sz) != MFRC522::STATUS_OK) return false;
  memcpy(out, blk, 16);
  return true;
}
static uint8_t toolReadBlock0AC(const uint8_t uid4[4]) {
  DisplayPauseGuard _dpg;
  if (!toolAuthSector0(uid4)) return 0xFF;
  uint8_t tr[18]; uint8_t sz = 18;
  if (rfid.MIFARE_Read(3, tr, &sz) != MFRC522::STATUS_OK) return 0xFF;
  uint8_t ab[3] = { tr[6], tr[7], tr[8] };
  return mfGetAC(ab, 0);
}
static void toolWaitOrTap(unsigned long ms) {
  unsigned long tw = millis();
  while (millis() - tw < ms) {
    httpServer.handleClient();
    if (touchPoll()) break;
    delay(10);
  }
}

void processGen4Manage() {
  DBGLN("[GEN4] processGen4Manage: waiting for card...");
  g_navTab = 4;
  showStatus("Tag Tool\nPlace card on\nreader");
  ledSet(0, 40, 80);  // teal

  unsigned long deadline = millis() + 20000;
  while (millis() < deadline) {
    httpServer.handleClient();
    if (touchPoll()) { enterMainMenu(); return; }
    ledScanPulse();

    // Wait for any card
    if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) {
      delay(20);
      continue;
    }

    DBGF("[TOOL] Card UID=%02X%02X%02X%02X SAK=0x%02X\n",
         rfid.uid.uidByte[0], rfid.uid.uidByte[1], rfid.uid.uidByte[2],
         rfid.uid.uidByte[3], rfid.uid.sak);

    // NTAG / Ultralight cards are not MIFARE Classic magic cards at all.
    if (rfid.PICC_GetType(rfid.uid.sak) == MFRC522::PICC_TYPE_MIFARE_UL) {
      DBGLN("[TOOL] NTAG/Ultralight card - not a MIFARE Classic magic card");
      rfid.PICC_HaltA();
      showStatus("Tag Tool\nNTAG / Ultralight\nNo MIFARE Classic\nmagic backdoor");
      toolWaitOrTap(5000);
      enterMainMenu(); return;
    }

    // ---- Probe 1: Gen4 (CF 00000000 CC version command) -----------------
    DBGLN("[GEN4] Card present - probing Gen4.");
    bool isG4 = gen4Detect();

    if (!isG4) {
      DBGLN("[GEN4] Not Gen4 - probing Gen1A / Gen3 / Gen2...");
      if (!rfidReSelect()) {
        DBGLN("[TOOL] re-select after Gen4 probe failed");
        ledFlash(255, 128, 0, 2);
        showStatus("Tag Tool\nCard lost after\nGen4 probe");
        toolWaitOrTap(5000);
        enterMainMenu(); return;
      }

      uint8_t uid4[4];
      memcpy(uid4, rfid.uid.uidByte, 4);

      // ---- Probe 2: Gen1A (0x40/0x43 backdoor) --------------------------
      if (gen1aUnlock()) {
        DBGLN("[TOOL] Gen1A magic card detected");
        // Power-cycle to leave backdoor mode and return to a normal card.
        rfidReSelect();
        ledFlash(0, 255, 0, 2);
        showStatus("Tag Tool\nGen1A Magic Card\nUID writable via\n0x40/0x43 backdoor");
        toolWaitOrTap(8000);
        enterMainMenu(); return;
      }
      // A failed Gen1A probe may leave the card in HALT/IDLE state.
      if (!rfidReSelect()) {
        DBGLN("[TOOL] re-select after Gen1A probe failed");
        showStatus("Tag Tool\nCard lost after\nGen1A probe");
        toolWaitOrTap(5000);
        enterMainMenu(); return;
      }
      memcpy(uid4, rfid.uid.uidByte, 4);

      // Read block 0 with known keys (derived / factory) for a non-destructive
      // Gen3 APDU write-back probe and better diagnostics.
      uint8_t blk0[16];
      bool haveBlk0 = toolReadBlock0(uid4, blk0);
      rfid.PCD_StopCrypto1();

      if (haveBlk0) {
        // ---- Probe 3: Gen3 (APDU 90 F0 CC CC 10 <block0>) ---------------
        // Writing the current block-0 bytes back is non-destructive.
        bool isG3 = gen3WriteBlock0(blk0);
        if (isG3) {
          DBGLN("[TOOL] Gen3 (APDU) magic card detected");
          rfidReSelect();
          ledFlash(0, 255, 0, 2);
          showStatus("Tag Tool\nGen3 APDU\nMagic Card\nUID writable via APDU");
          toolWaitOrTap(8000);
          enterMainMenu(); return;
        }
        // Restore card after failed APDU probe
        if (!rfidReSelect()) {
          DBGLN("[TOOL] re-select after Gen3 probe failed");
          showStatus("Tag Tool\nCard lost after\nGen3 probe");
          toolWaitOrTap(5000);
          enterMainMenu(); return;
        }
        memcpy(uid4, rfid.uid.uidByte, 4);
      }

      // ---- Probe 4: Gen2 (normal MIFARE write to block 0) ---------------
      bool isG2 = gen2ProbeWritable(uid4);
      rfid.PCD_StopCrypto1();
      bool g2Locked = false;
      if (!isG2) {
        // A Gen2 card whose block-0 AC was set to 010 (locked) rejects the
        // write probe. Detect that state (AC=010) instead of misreporting it
        // as hardware-locked standard MIFARE.
        uint8_t ac = toolReadBlock0AC(uid4);
        rfid.PCD_StopCrypto1();
        if (ac == 0b010) {
          DBGLN("[TOOL] Gen2 block 0 is locked (AC=010)");
          isG2 = true;
          g2Locked = true;
        }
      }

      if (!isG2) {
        rfid.PICC_HaltA();
        ledFlash(255, 128, 0, 2);
        if (!haveBlk0) {
          DBGLN("[TOOL] MIFARE Classic - auth failed with known keys");
          showStatus("Tag Tool\nMIFARE Classic\nAuth failed\n(unknown keys)");
        } else {
          DBGLN("[TOOL] Standard MIFARE Classic - block 0 read-only");
          showStatus("Tag Tool\nStandard MIFARE\nBlock 0 lock is\nhardware (normal)");
        }
        toolWaitOrTap(5000);
        enterMainMenu(); return;
      }

      // ---- Gen2 confirmed (open or locked) ------------------------------
      if (g2Locked) DBGLN("[TOOL] Gen2 confirmed - block 0 locked (AC=010)");
      else DBGLN("[TOOL] Gen2 confirmed - block 0 writable");
      rfid.PICC_HaltA();
      if (!rfidReSelect()) {
        showStatus("Tag Tool\nGen2 card lost");
        appState = S_WIFI_INFO; return;
      }
      memcpy(uid4, rfid.uid.uidByte, 4);

      char g2hdr[32];
      snprintf(g2hdr, sizeof(g2hdr), g2Locked ? "Gen2 block 0: LOCKED" : "Gen2 block 0: open");
      if (!g2Locked) {
        uint8_t kA[16][6], kB[16][6];
        bambuDeriveKeys(uid4, kA, kB);
        MFRC522::MIFARE_Key mA, mB, mDef;
        memcpy(mA.keyByte, kA[0], 6);
        memcpy(mB.keyByte, kB[0], 6);
        memset(mDef.keyByte, 0xFF, 6);
        if (tryAuth(3, &mB, false) || tryAuth(3, &mA, true)
         || tryAuth(3, &mDef, false) || tryAuth(3, &mDef, true)) {
          uint8_t tr[18]; uint8_t sz2 = 18;
          if (rfid.MIFARE_Read(3, tr, &sz2) == MFRC522::STATUS_OK) {
            uint8_t ab[3] = { tr[6], tr[7], tr[8] };
            uint8_t ac = mfGetAC(ab, 0);
            DBGF("[GEN2] current block 0 AC=%d\n", ac);
            if (ac == 0b010) {
              g2Locked = true;
              snprintf(g2hdr, sizeof(g2hdr), "Gen2 block 0: LOCKED");
            }
          }
        }
        rfid.PCD_StopCrypto1();
        rfid.PICC_HaltA();
      }

      int g2sel = 0;
      drawGen2ActionMenu(g2sel, "Tag Tool", g2hdr);
      unsigned long t0 = millis();
      bool g2confirmed = false;
      while (millis() - t0 < 20000) {
        httpServer.handleClient();
        int tx, ty;
        if (touchGet(&tx, &ty)) {
          while (touchGet(&tx, &ty)) { delay(10); }
          int bw = GEN2_MENU_W, bh = GEN2_MENU_H, gap = GEN2_MENU_GAP, startY = GEN2_MENU_Y;
          int bx = GEN2_MENU_X;
          for (int i = 0; i < 4; i++) {
            int by = startY + i * (bh + gap);
            if (tx >= bx && tx <= bx + bw && ty >= by && ty <= by + bh)
              { g2sel = i; g2confirmed = true; break; }
          }
          if (g2confirmed) break;
        }
        delay(10);
      }

      if (!g2confirmed || g2sel == 0) {
        DBGLN("[GEN2] action skipped / timeout");
        showStatus("Tag Tool\nNo action taken");
      } else {
        if (!rfidReSelect()) {
          showStatus("Tag Tool\nCard removed");
          appState = S_WIFI_INFO; return;
        }
        memcpy(uid4, rfid.uid.uidByte, 4);

        if (g2sel == 1) {
          showStatus("Tag Tool\n\nRepairing tag...");
          bool ok = gen2RepairTag(uid4);
          DBGF("[GEN2] repair: %s\n", ok ? "OK" : "FAIL");
          rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
          if (ok) { ledFlash(0, 255, 0, 2); showStatus("Tag Tool\nTag Repaired!\nTrailer unlocked"); }
          else    { ledFlash(255, 0, 0, 2); showStatus("Tag Tool\nRepair FAILED\nCard may be\nbricked"); }
        } else if (g2sel == 2) {
          showStatus("Tag Tool\n\nLocking Block 0...");
          bool ok = gen2LockBlock0(uid4);
          DBGF("[GEN2] lock: %s\n", ok ? "OK" : "FAIL");
          rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
          if (ok) { ledFlash(0, 255, 0, 2); showStatus("Tag Tool\nBlock 0 Locked!\nRead-only now"); }
          else    { ledFlash(255, 0, 0, 2); showStatus("Tag Tool\nLock FAILED\nTrailer AC may\nblock AC writes"); }
        } else {
          showStatus("Tag Tool\n\nUnlocking Block 0...");
          bool ok = gen2UnlockBlock0(uid4);
          DBGF("[GEN2] unlock: %s\n", ok ? "OK" : "FAIL");
          rfid.PCD_StopCrypto1(); rfid.PICC_HaltA();
          if (ok) { ledFlash(0, 255, 0, 2); showStatus("Tag Tool\nBlock 0 Unlocked!\nWritable again"); }
          else    { ledFlash(255, 0, 0, 2); showStatus("Tag Tool\nUnlock FAILED\nTrailer AC may\nblock AC writes"); }
        }
      }

      toolWaitOrTap(8000);
      enterMainMenu(); return;
    }

    // ---- Gen4 confirmed - read current mode -------------------------------
    uint8_t mode = gen4GetMode();
    DBGF("[GEN4] Current mode byte: 0x%02X\n", mode);
    char hdr[32];
    if (mode == 0xFF)         snprintf(hdr, sizeof(hdr), "Gen4  mode: ???");
    else if (mode == 0x00)    snprintf(hdr, sizeof(hdr), "Gen4  SEALED (0x00)");
    else if (mode == 0x01)    snprintf(hdr, sizeof(hdr), "Gen4  mode 0x01");
    else if (mode == 0x02)    snprintf(hdr, sizeof(hdr), "Gen4  shadow (0x02)");
    else if (mode == 0x03)    snprintf(hdr, sizeof(hdr), "Gen4  magic on (0x03)");
    else                      snprintf(hdr, sizeof(hdr), "Gen4  mode 0x%02X", mode);

    int g4sel = 0;
    drawGen4ActionMenu(g4sel, "Tag Tool", hdr);

    unsigned long t0 = millis();
    bool confirmed = false;
    while (millis() - t0 < 20000) {
      httpServer.handleClient();
      int tx, ty;
      if (touchGet(&tx, &ty)) {
        while (touchGet(&tx, &ty)) { delay(10); }
        int bw = GEN4_MENU_W, bh = GEN4_MENU_H, gap = GEN4_MENU_GAP, startY = GEN4_MENU_Y;
        int bx = GEN4_MENU_X;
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
        showStatus("Tag Tool\n\nSealing...");
        bool ok = gen4Seal();
        DBGF("[GEN4] Seal: %s\n", ok ? "OK" : "FAIL");
        if (ok) { showStatus("Tag Tool\nGen4 Sealed!\nMagic mode OFF\nStandard MIFARE"); ledFlash(0, 255, 0, 2); }
        else    { showStatus("Tag Tool\nGen4 Seal FAIL"); ledFlash(255, 0, 0, 2); }
      } else {
        showStatus("Tag Tool\n\nUnlocking...");
        bool ok = gen4Unlock();
        DBGF("[GEN4] Unlock: %s\n", ok ? "OK" : "FAIL");
        if (ok) { showStatus("Tag Tool\nGen4 Unlocked!\nMagic mode ON"); ledFlash(0, 255, 0, 2); }
        else    { showStatus("Tag Tool\nGen4 Unlock FAIL\n\nNOTE: Sealed cards\ncannot be unlocked\nvia software."); ledFlash(255, 0, 0, 2); }
      }
    } else {
      DBGLN("[GEN4] Action skipped / timeout");
      showStatus("Tag Tool\nNo action taken");
    }

    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();
    toolWaitOrTap(8000);
    enterMainMenu();
    return;
  }

  // Timeout
  DBGLN("[GEN4] Timeout - no card detected");
  ledFlash(255, 0, 0, 2);
  showStatus("Tag Tool\nNo card detected");
  appState = S_WIFI_INFO;
}
