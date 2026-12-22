// screen_system.h — extracted from main.cpp

// System screen action geometry (shared with handleTouch() in main.cpp)
#define SYS_OTA_BTN_X 80
#define SYS_OTA_BTN_Y 330
#define SYS_OTA_BTN_W 300
#define SYS_OTA_BTN_H 46
#define SYS_DEL_BTN_X 420
#define SYS_DEL_BTN_Y 330
#define SYS_DEL_BTN_W 300
#define SYS_DEL_BTN_H 46
#define SYS_CFM_DEL_X 140
#define SYS_CFM_DEL_Y 286
#define SYS_CFM_DEL_W 240
#define SYS_CFM_DEL_H 46
#define SYS_CFM_CAN_X 420
#define SYS_CFM_CAN_Y 286
#define SYS_CFM_CAN_W 240
#define SYS_CFM_CAN_H 46

static void sysInfoRow(int x, int y, int w, const char* label, const char* value, uint16_t vc = COL_TEXT) {
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(ML_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BAR);
  lcd.drawString(label, x, y);
  lcd.setTextDatum(MR_DATUM);
  lcd.setTextColor(vc, COL_BAR);
  lcd.drawString(value, x + w, y);
}

void enterWifiInfo() {
  DBGLN("[STATE] -> SYSTEM");
  appState = S_WIFI_INFO;
  g_navTab = 5;
  uiSetStatus("System status", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("System");

  bool sta = (WiFi.status() == WL_CONNECTED);
  int dumpCount = 0;
  countDumpFiles("/", dumpCount);
  bool fullInstalled = false;
  int fullTags = 0;
  uint32_t fullBytes = 0, catalogBytes = 0;
  bmGetStorageDetails(fullInstalled, fullTags, fullBytes, catalogBytes);
  // "Tag dumps" counts every available dump: local FAT dumps plus the
  // offline Full Download catalogue when installed.
  int totalDumps = dumpCount + (fullInstalled ? fullTags : 0);

  // ── Network card (left) ──
  uiDrawCard(12, UI_BODY_Y, 388, 164, 10);
  lcd.setFont(&fonts::FreeSansBold9pt7b);
  lcd.setTextDatum(ML_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BAR);
  lcd.drawString("NETWORK", 28, UI_BODY_Y + 18);
  int y = UI_BODY_Y + 42;
  sysInfoRow(28, y, 356, "Status", sta ? "Connected" : (WiFi.getMode() == WIFI_AP ? "Hotspot (AP)" : "Offline"),
             sta ? COL_ACC : COL_AMBER); y += 25;
  sysInfoRow(28, y, 356, "SSID", sta ? WiFi.SSID().c_str() : AP_SSID); y += 25;
  sysInfoRow(28, y, 356, "IP", sta ? WiFi.localIP().toString().c_str() : "192.168.4.1"); y += 25;
  sysInfoRow(28, y, 356, "Mode", sta ? "Station (STA)" : "Access Point (AP)");

  // ── Device card (right) ──
  uiDrawCard(412, UI_BODY_Y, 376, 164, 10);
  lcd.setFont(&fonts::FreeSansBold9pt7b);
  lcd.setTextDatum(ML_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BAR);
  lcd.drawString("DEVICE", 428, UI_BODY_Y + 18);
  y = UI_BODY_Y + 42;
  char vbuf[40];
  snprintf(vbuf, sizeof(vbuf), "%u kB", (unsigned)(ESP.getFreeHeap() / 1024));
  sysInfoRow(428, y, 344, "Free heap", vbuf); y += 25;
  snprintf(vbuf, sizeof(vbuf), "%u / %u kB",
           (unsigned)(FFat.usedBytes() / 1024), (unsigned)(FFat.totalBytes() / 1024));
  sysInfoRow(428, y, 344, "FAT", vbuf); y += 25;
  snprintf(vbuf, sizeof(vbuf), "%d", totalDumps);
  sysInfoRow(428, y, 344, "Tag dumps", vbuf); y += 25;
  snprintf(vbuf, sizeof(vbuf), "v" FIRMWARE_VERSION);
  sysInfoRow(428, y, 344, "Firmware", vbuf);

  // Caption + delete button
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_DIM, COL_BG);
  lcd.drawString("OTA firmware update via GitHub or delete all local tag dumps", LCD_WIDTH / 2, 300);
  uiButton(SYS_OTA_BTN_X, SYS_OTA_BTN_Y, SYS_OTA_BTN_W, SYS_OTA_BTN_H, "OTA Update", UI_BTN_PRIMARY);
  uiButton(SYS_DEL_BTN_X, SYS_DEL_BTN_Y, SYS_DEL_BTN_W, SYS_DEL_BTN_H, "Delete All Tags", UI_BTN_DANGER);

  drawFooter(); lcdUpdate();
}
