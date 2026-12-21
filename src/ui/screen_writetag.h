// screen_writetag.h — extracted from main.cpp

// ── FAT local file browser ─────────────────────────────────────
#define FAT_MAX_ENTRIES 640
struct FatEntry {
  char name[48];  // last path segment only
  bool isDir;
};
// Allocated once in PSRAM (fallback internal RAM) so a full color folder with
// up to several hundred Full-Download UIDs fits on the display as well.
static FatEntry* fatEntries = nullptr;
static bool fatEnsureEntries() {
  if (fatEntries) return true;
  fatEntries = (FatEntry*)heap_caps_malloc(sizeof(FatEntry) * FAT_MAX_ENTRIES, MALLOC_CAP_SPIRAM);
  if (!fatEntries) fatEntries = (FatEntry*)heap_caps_malloc(sizeof(FatEntry) * FAT_MAX_ENTRIES, MALLOC_CAP_8BIT);
  return fatEntries != nullptr;
}
static int fatCount = 0;   // entries in current dir (excl. <BACK)
static int fatSel = 0;     // selected row (0 = <BACK when depth>0)
static int fatScroll = 0;  // top-visible row index
#define FAT_MAX_DEPTH 8
static String fatDirStack[FAT_MAX_DEPTH];  // ancestor paths
static int fatDepth = 0;
static String fatCurPath = "/";  // directory currently shown

inline int fatTotalRows() {
  return fatCount + (fatDepth > 0 ? 1 : 0);
}

// Forward declarations
void enterFatBrowser();
static void processCreateOpenTag3D();
static void processCreateOpenSpool();
static void processCreateTigerTag();

void drawFatBrowser() {
  g_navTab = 2;
  uiSetStatus("Local FAT library", COL_ACC);
  lcd.fillScreen(COL_BG);

  drawStatusBar(); drawSubHeader("Write Tag");

  // Breadcrumb / caption line
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(ML_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BG);
  if (fatDepth > 0) {
    String crumb = fatCurPath;
    if (crumb.length() > 44) crumb = "..." + crumb.substring(crumb.length() - 41);
    lcd.drawString(crumb.c_str(), LIST_X, 88);
  } else {
    lcd.drawString("Local FAT storage", LIST_X, 88);
  }

  int total = fatTotalRows();
  int scroll = fatScroll;
  for (int i = 0; i < LIST_MAX_VIS && (scroll + i) < total; i++) {
    int rowIdx = scroll + i;
    int y = LIST_ROW_Y0 + i * LIST_ROW_H;
    bool sel = (rowIdx == fatSel);

    String label;
    bool mutedRow = false;
    if (rowIdx == 0 && fatDepth > 0) {
      label = "< BACK";
      mutedRow = true;
    } else {
      int ei = (fatDepth > 0) ? rowIdx - 1 : rowIdx;
      label = String(fatEntries[ei].name);
      if (fatEntries[ei].isDir) {
        label += "/";
      } else if (label.endsWith(".bin")) {
        label = label.substring(0, label.length() - 4);
      }
      if (label.length() > 30) label = label.substring(0, 29) + "~";
    }

    uiRow(LIST_X, y, LIST_BTN_W, LIST_BTN_H, label.c_str(), sel, mutedRow, false);
  }
  if (fatCount == 0 && fatDepth > 0) {
    int delY = LIST_ROW_Y0 + LIST_ROW_H;
    uiRow(LIST_X, delY, LIST_BTN_W, LIST_BTN_H, "DELETE EMPTY FOLDER", false, false, true);
  }
  if (total > 0) drawScrollbar(scroll, total, LIST_ROW_Y0, LIST_MAX_VIS * LIST_ROW_H);
  drawFooter(); lcdUpdate();
}
void apiWriteTag() {
  DisplayPauseGuard _dpg;
  DBGLN("[HTTP]  POST /api/writetag");
  DynamicJsonDocument req(256);
  deserializeJson(req, httpServer.arg("plain"));
  String path = req["path"] | "";
  DynamicJsonDocument resp(256);
  if (path.isEmpty()) {
    resp["ok"] = false;
    resp["message"] = "Pfad erforderlich.";
    String out;
    serializeJson(resp, out);
    httpServer.send(400, "application/json", out);
    return;
  }
  File f = FFat.open(path);
  if (!f || f.size() != DUMP_SIZE) {
    if (f) f.close();
    // Virtual Full-Download tags are extracted on demand from /BM/pack.bin.
    String uid = path.substring(path.lastIndexOf('/') + 1);
    int dot = uid.lastIndexOf('.');
    if (dot > 0) uid = uid.substring(0, dot);
    uid.toUpperCase();
    if (uid.length() >= 4 && bmPackExtract(uid, path)) {
      f = FFat.open(path);
    }
  }
  if (!f || f.size() != DUMP_SIZE) {
    if (f) f.close();
    resp["ok"] = false;
    resp["message"] = "Datei nicht gefunden oder ungültige Größe (1024 Bytes erwartet).";
    String out;
    serializeJson(resp, out);
    httpServer.send(404, "application/json", out);
    return;
  }
  f.read(dumpBuf, DUMP_SIZE);
  f.close();
  strncpy(selectedDumpPath, path.c_str(), sizeof(selectedDumpPath) - 1);
  selectedDumpPath[sizeof(selectedDumpPath) - 1] = '\0';
  g_webWrite = true;           // flag: show OLED progress during write
  appState = S_DUMP_WRITE;
  resp["ok"] = true;
  resp["message"] = "Tag innerhalb von 20 s auf den Reader legen.";
  String out;
  serializeJson(resp, out);
  httpServer.send(200, "application/json", out);
}
void drawWriteScreen(const char* phase, int sectDone, int sectTotal) {
  int pct = (sectTotal > 0) ? (sectDone * 100 / sectTotal) : 0;
  char info[24];
  snprintf(info, sizeof(info), "%d / %d sec", sectDone, sectTotal);
  drawProgressBar(pct, "Write Tag", info);
}
static void writeProgressCbFn(int done, int total) {
  if (displayIsPaused()) return;  // keep display quiet during card write
  drawWriteScreen(g_webWrite ? "Web: writing..." : "writing...", done, total);
}
static String fatLastSeg(const char* fp) {
  String s(fp);
  int sl = s.lastIndexOf('/');
  return (sl >= 0) ? s.substring(sl + 1) : s;
}
static bool fatVirtualEnabled() {
  DisplayPauseGuard _dpg;
  return FFat.exists("/BM/pack.bin") && FFat.exists("/BM/pack.idx") && FFat.exists("/BM/catalog.json");
}

static bool fatEntryExists(const String& name, bool isDir) {
  for (int i = 0; i < fatCount; i++) {
    if (fatEntries[i].isDir == isDir && String(fatEntries[i].name).equalsIgnoreCase(name)) return true;
  }
  return false;
}

static void fatAddEntry(const String& name, bool isDir) {
  if (!fatEntries || name.isEmpty() || fatCount >= FAT_MAX_ENTRIES) return;
  if (fatEntryExists(name, isDir)) return;
  strncpy(fatEntries[fatCount].name, name.c_str(), 47);
  fatEntries[fatCount].name[47] = '\0';
  fatEntries[fatCount].isDir = isDir;
  fatCount++;
}

static void fatSortEntries() {
  if (!fatEntries) return;
  for (int i = 1; i < fatCount; i++) {
    FatEntry key = fatEntries[i];
    int j = i - 1;
    while (j >= 0) {
      bool keyDir = key.isDir;
      bool curDir = fatEntries[j].isDir;
      bool keyFirst = (keyDir == curDir) ? (strcasecmp(key.name, fatEntries[j].name) < 0)
                                         : (keyDir && !curDir);
      if (!keyFirst) break;
      fatEntries[j + 1] = fatEntries[j];
      j--;
    }
    fatEntries[j + 1] = key;
  }
}

// Append virtual folders/tags from the compact Full-Download catalog
// (/BM/catalog.json + /BM/pack.bin) to the local FAT listing. Selecting a
// virtual dump extracts it on demand into the visible local path.
static void fatAppendVirtualCatalog(const String& p) {
  if (!fatVirtualEnabled()) return;
  String seg[3];
  int nseg = 0;
  int start = 1;
  int len = (int)p.length();
  for (int i = 1; i <= len; i++) {
    if (i == len || p[i] == '/') {
      if (i > start) {
        if (nseg < 3) seg[nseg] = p.substring(start, i);
        nseg++;
      }
      start = i + 1;
    }
  }
  if (p == "/" || p.isEmpty()) nseg = 0;
  if (nseg > 3) return;

  DisplayPauseGuard _dpg;
  File f = FFat.open("/BM/catalog.json", "r");
  if (!f) return;
  char buf[256];
  String obj;
  bool inObj = false;
  while (true) {
    int n = f.read((uint8_t*)buf, sizeof(buf));
    if (n <= 0) break;
    for (int i = 0; i < n; i++) {
      char c = buf[i];
      if (!inObj) {
        if (c == '{') { inObj = true; obj = "{"; }
        continue;
      }
      if (obj.length() < 220) obj += c;
      if (c != '}') continue;
      inObj = false;
      StaticJsonDocument<192> doc;
      if (deserializeJson(doc, obj) != DeserializationError::Ok) continue;
      const char* u = doc["u"] | "";
      const char* m = doc["m"] | "";
      const char* ty = doc["t"] | "";
      const char* co = doc["c"] | "";
      if (!u[0] || !m[0] || !ty[0] || !co[0]) continue;
      if (nseg == 0) {
        fatAddEntry(String(m), true);
      } else if (nseg == 1) {
        if (String(m).equalsIgnoreCase(seg[0])) fatAddEntry(String(ty), true);
      } else if (nseg == 2) {
        if (String(m).equalsIgnoreCase(seg[0]) && String(ty).equalsIgnoreCase(seg[1]))
          fatAddEntry(String(co), true);
      } else {
        if (String(m).equalsIgnoreCase(seg[0]) && String(ty).equalsIgnoreCase(seg[1]) &&
            String(co).equalsIgnoreCase(seg[2]))
          fatAddEntry(String(u) + ".bin", false);
      }
    }
  }
  f.close();
  fatSortEntries();
}

void fatLoadDir(const String& path) {
  DisplayPauseGuard _dpg;
  fatCount = 0;
  fatSel = 0;
  fatScroll = 0;
  if (!fatEnsureEntries()) return;
  String p = path.isEmpty() ? "/" : path;

  File dir = FFat.open(p);
  if (dir && dir.isDirectory()) {
    // Pass 1: real subdirectories
    File f = dir.openNextFile();
    while (f && fatCount < FAT_MAX_ENTRIES) {
      if (f.isDirectory()) {
        String seg = fatLastSeg(f.name());
        if (!isInternalFatDirName(seg)) fatAddEntry(seg, true);
      }
      f = dir.openNextFile();
    }
    dir.close();

    // Pass 2: real .bin files
    dir = FFat.open(p);
    f = dir.openNextFile();
    while (f && fatCount < FAT_MAX_ENTRIES) {
      String n(f.name());
      if (!f.isDirectory() && (n.endsWith(".bin") || fatLastSeg(f.name()).endsWith(".bin"))) {
        fatAddEntry(fatLastSeg(f.name()), false);
      }
      f = dir.openNextFile();
    }
    dir.close();
  }

  fatAppendVirtualCatalog(p);
}

void fatNavigateTo(const String& filePath) {
  int last = filePath.lastIndexOf('/');
  String par = (last > 0) ? filePath.substring(0, last) : "/";
  if (par.isEmpty()) par = "/";

  fatDepth = 0;
  fatCurPath = "/";

  if (par != "/") {
    // Walk segments to build ancestor stack
    for (int i = 1; i <= (int)par.length(); i++) {
      if (i == (int)par.length() || par[i] == '/') {
        if (fatDepth < FAT_MAX_DEPTH) fatDirStack[fatDepth++] = fatCurPath;
        fatCurPath = par.substring(0, i);
      }
    }
  }
  fatLoadDir(fatCurPath);

  // Try to pre-select the downloaded file
  String target = filePath.substring(last + 1);
  bool hasBack = (fatDepth > 0);
  for (int i = 0; i < fatCount; i++) {
    if (!fatEntries[i].isDir && String(fatEntries[i].name) == target) {
      fatSel = i + (hasBack ? 1 : 0);
      break;
    }
  }
}
#define WRITE_MENU_X   140
#define WRITE_MENU_Y   92
#define WRITE_MENU_W   520
#define WRITE_MENU_H   54
#define WRITE_MENU_GAP 10

static void drawWriteMenuButtons() {
  static const char* labels[4] = { "Write Bambu Tag", "Create TigerTag", "Create OpenSpool", "Create OpenTag3D" };
  static const uint8_t styles[4] = { UI_BTN_PRIMARY, UI_BTN_CARD, UI_BTN_CARD, UI_BTN_CARD };
  for (int i = 0; i < 4; i++) {
    int y = WRITE_MENU_Y + i * (WRITE_MENU_H + WRITE_MENU_GAP);
    uiButton(WRITE_MENU_X, y, WRITE_MENU_W, WRITE_MENU_H, labels[i], styles[i]);
  }
}

void enterWriteTag() {
  g_navTab = 2;
  uiSetStatus("Write mode", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("Write Tag");
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BG);
  lcd.drawString("Write a dump to MIFARE or create an NTAG tag", LCD_WIDTH / 2, 84);
  drawWriteMenuButtons();
  drawFooter(); lcdUpdate();

  unsigned long t0 = millis();
  while (millis() - t0 < 15000) {
    httpServer.handleClient();
    int tx, ty;
    if (touchGet(&tx, &ty)) {
      while (touchGet(&tx, &ty)) { delay(10); }
      if (ty >= UI_NAV_Y) {
        int tab = tx / (LCD_WIDTH / UI_NAV_TABS);
        if (tab < 0) tab = 0;
        if (tab > UI_NAV_TABS - 1) tab = UI_NAV_TABS - 1;
        if (tab == 0) { enterReadTag(); return; }
        if (tab == 1) { enterCloneSource(); return; }
        if (tab == 3) { enterLibraryMenu(); return; }
        if (tab == 4) { g_navTab = 4; appState = S_GEN4_MANAGE; return; }
        if (tab == 5) { enterWifiInfo(); return; }
        // tab == 2: already on the Write menu
      } else if (ty < UI_HEADER_H) {
        enterReadTag(); return;
      } else if (tx >= WRITE_MENU_X && tx <= WRITE_MENU_X + WRITE_MENU_W) {
        for (int i = 0; i < 4; i++) {
          int y = WRITE_MENU_Y + i * (WRITE_MENU_H + WRITE_MENU_GAP);
          if (ty >= y && ty <= y + WRITE_MENU_H) {
            if (i == 0) enterFatBrowser();
            else if (i == 1) processCreateTigerTag();
            else if (i == 2) processCreateOpenSpool();
            else processCreateOpenTag3D();
            return;
          }
        }
      }
    }
    delay(10);
  }
  enterReadTag();
}
void enterFatBrowser() {
  DBGLN("[STATE] -> FAT_BROWSE (S_DUMP_SELECT)");
  appState = S_DUMP_SELECT;
  fatDepth = 0;
  fatCurPath = "/";
  fatLoadDir("/");
  drawFatBrowser();
}
static void countDumpFiles(const String& path, int& count) {
  DisplayPauseGuard _dpg;
  File dir = FFat.open(path);
  if (!dir || !dir.isDirectory()) return;
  File f = dir.openNextFile();
  while (f) {
    String n = f.name();
    int sl = n.lastIndexOf('/');
    String seg = sl >= 0 ? n.substring(sl + 1) : n;
    if (f.isDirectory()) {
      if (!isInternalFatDirName(seg)) {
        String sub = path == "/" ? String("/") + n : path + "/" + n;
        countDumpFiles(sub, count);
      }
    } else if (seg.endsWith(".bin")) {
      count++;
    }
    f = dir.openNextFile();
  }
  dir.close();
}
// ---------------------------------------------------------------------------
//  Create-tag material picker: smooth drag scrolling + search
// ---------------------------------------------------------------------------
#define PICK_SEARCH_Y   80
#define PICK_SEARCH_H   36
#define PICK_ROW_Y0     122
#define PICK_ROW_H      52
#define PICK_BTN_H      48
#define PICK_VIS_ROWS   5
#define PICK_ROWS_H     (PICK_VIS_ROWS * PICK_ROW_H)
#define PICK_SCROLL_X   776
#define PICK_SCROLL_W   10

static int  pickMatFiltered[256];
static int  pickMatFilteredCount = 0;
static char pickMatQuery[32] = "";

static char pickLowerCh(char c) {
  return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}
static bool pickContainsCI(const char* hay, const char* needle, size_t nlen) {
  if (nlen == 0) return true;
  for (const char* p = hay; *p; ++p) {
    size_t i = 0;
    while (i < nlen && p[i] && pickLowerCh(p[i]) == pickLowerCh(needle[i])) i++;
    if (i == nlen) return true;
  }
  return false;
}
static bool pickQueryMatches(const char* query, const char* label, const char* matType,
                             const char* filledType, uint32_t id) {
  char hay[128];
  snprintf(hay, sizeof(hay), "%s %s %s %lu", label ? label : "", matType ? matType : "",
           filledType ? filledType : "", (unsigned long)id);
  const char* p = query;
  while (*p) {
    while (*p == ' ') p++;
    if (!*p) break;
    const char* q = p;
    while (*p && *p != ' ') p++;
    if (!pickContainsCI(hay, q, (size_t)(p - q))) return false;
  }
  return true;
}
static void pickBuildFilter() {
  pickMatFilteredCount = 0;
  for (int i = 0; i < ttMaterialsCount && pickMatFilteredCount < (int)(sizeof(pickMatFiltered) / sizeof(pickMatFiltered[0])); i++) {
    if (!pickMatQuery[0] ||
        pickQueryMatches(pickMatQuery, ttMaterials[i].label, ttMaterials[i].matType,
                         ttMaterials[i].filledType, ttMaterials[i].id)) {
      pickMatFiltered[pickMatFilteredCount++] = i;
    }
  }
}
static void pickDrawSearchBar(int width) {
  lcd.fillRoundRect(LIST_X, PICK_SEARCH_Y, width, PICK_SEARCH_H, 8, COL_BAR);
  lcd.drawRoundRect(LIST_X, PICK_SEARCH_Y, width, PICK_SEARCH_H, 8, COL_BORDER);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(ML_DATUM);
  if (pickMatQuery[0]) {
    lcd.setTextColor(COL_TEXT, COL_BAR);
    lcd.drawString(pickMatQuery, LIST_X + 14, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  } else {
    lcd.setFont(&fonts::FreeSans9pt7b);
    lcd.setTextColor(COL_MUTED, COL_BAR);
    lcd.drawString("Search materials...", LIST_X + 14, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  }
}
static void pickRedrawList(const char* title, int scrollPx) {
  g_navTab = 2;
  char st[48];
  snprintf(st, sizeof(st), "%d / %d materials  -  swipe to scroll", pickMatFilteredCount, ttMaterialsCount);
  uiSetStatus(st, COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader(title);
  pickDrawSearchBar(LIST_BTN_W);
  if (pickMatQuery[0]) {
    lcd.setFont(&fonts::FreeSansBold9pt7b);
    lcd.setTextDatum(MR_DATUM);
    lcd.setTextColor(COL_ACC, COL_BAR);
    lcd.drawString("CLEAR", LIST_X + LIST_BTN_W - 12, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  }
  lcd.setClipRect(LIST_X, PICK_ROW_Y0, LIST_BTN_W, PICK_ROWS_H);
  lcd.fillRect(LIST_X, PICK_ROW_Y0, LIST_BTN_W, PICK_ROWS_H, COL_BG);
  int first = scrollPx / PICK_ROW_H;
  for (int r = first; r < pickMatFilteredCount; r++) {
    int y = PICK_ROW_Y0 + r * PICK_ROW_H - scrollPx;
    if (y >= PICK_ROW_Y0 + PICK_ROWS_H) break;
    int idx = pickMatFiltered[r];
    uiRow(LIST_X, y, LIST_BTN_W, PICK_BTN_H, ttMaterials[idx].label, r == first, false, false);
  }
  lcd.clearClipRect();
  if (pickMatFilteredCount == 0) {
    lcd.setFont(&fonts::FreeSansBold12pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(COL_MUTED, COL_BG);
    lcd.drawString("No materials match", LCD_WIDTH / 2, PICK_ROW_Y0 + PICK_ROWS_H / 2);
  }
  if (pickMatFilteredCount > PICK_VIS_ROWS) {
    int maxScroll = (pickMatFilteredCount - PICK_VIS_ROWS) * PICK_ROW_H;
    int thumbH = max(22, PICK_ROWS_H * PICK_VIS_ROWS / pickMatFilteredCount);
    int thumbY = PICK_ROW_Y0 + (PICK_ROWS_H - thumbH) * scrollPx / maxScroll;
    lcd.fillRoundRect(PICK_SCROLL_X, PICK_ROW_Y0, PICK_SCROLL_W, PICK_ROWS_H, 5, COL_BAR);
    lcd.fillRoundRect(PICK_SCROLL_X, thumbY, PICK_SCROLL_W, thumbH, 5, COL_ACC);
  }
  drawFooter(); lcdUpdate();
}

// ---- On-screen keyboard for the material search ----
#define KB_CELL_W   72
#define KB_CELL_H   44
#define KB_GAP      6
#define KB_Y0       132
#define KB_NONE     0
#define KB_DEL      (-1)
#define KB_CLR      (-2)
#define KB_OK       (-3)
#define KB_CANCEL   (-4)
#define KB_SPACE    (-5)

static const char* const kbRows[4] = {
  "0123456789", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.+"
};
static const int kbBottomX[5] = { 14, 232, 360, 488, 646 };
static const int kbBottomW[5] = { 210, 120, 120, 150, 140 };
static const char* const kbBottomL[5] = { "SPACE", "DEL", "CLR", "CANCEL", "OK" };
static const int kbBottomC[5] = { KB_SPACE, KB_DEL, KB_CLR, KB_CANCEL, KB_OK };

static void kbDrawQuery() {
  int width = LCD_WIDTH - 2 * LIST_X;
  lcd.fillRoundRect(LIST_X, PICK_SEARCH_Y, width, PICK_SEARCH_H, 8, COL_BAR);
  lcd.drawRoundRect(LIST_X, PICK_SEARCH_Y, width, PICK_SEARCH_H, 8, COL_BORDER);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(ML_DATUM);
  if (pickMatQuery[0]) {
    lcd.setTextColor(COL_TEXT, COL_BAR);
    lcd.drawString(pickMatQuery, LIST_X + 16, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  } else {
    lcd.setTextColor(COL_MUTED, COL_BAR);
    lcd.drawString("Type to search...", LIST_X + 16, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  }
  lcdUpdate();
}
static void kbDrawAll() {
  g_navTab = 2;
  uiSetStatus("Search material", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("Search Materials");
  kbDrawQuery();
  for (int r = 0; r < 4; r++) {
    int n = (int)strlen(kbRows[r]);
    int totalW = n * KB_CELL_W + (n - 1) * KB_GAP;
    int x0 = (LCD_WIDTH - totalW) / 2;
    int y = KB_Y0 + r * (KB_CELL_H + KB_GAP);
    for (int i = 0; i < n; i++) {
      char lbl[2] = { kbRows[r][i], 0 };
      uiButton(x0 + i * (KB_CELL_W + KB_GAP), y, KB_CELL_W, KB_CELL_H, lbl, UI_BTN_CARD);
    }
  }
  int by = KB_Y0 + 4 * (KB_CELL_H + KB_GAP);
  for (int i = 0; i < 5; i++) {
    uint8_t style = (kbBottomC[i] == KB_OK) ? UI_BTN_PRIMARY : UI_BTN_CARD;
    uiButton(kbBottomX[i], by, kbBottomW[i], 46, kbBottomL[i], style);
  }
  drawFooter(); lcdUpdate();
}
static int kbHitKey(int tx, int ty) {
  for (int r = 0; r < 4; r++) {
    int n = (int)strlen(kbRows[r]);
    int totalW = n * KB_CELL_W + (n - 1) * KB_GAP;
    int x0 = (LCD_WIDTH - totalW) / 2;
    int y = KB_Y0 + r * (KB_CELL_H + KB_GAP);
    if (ty < y || ty > y + KB_CELL_H) continue;
    for (int i = 0; i < n; i++) {
      int x = x0 + i * (KB_CELL_W + KB_GAP);
      if (tx >= x && tx <= x + KB_CELL_W) return (unsigned char)kbRows[r][i];
    }
    return KB_NONE;
  }
  int by = KB_Y0 + 4 * (KB_CELL_H + KB_GAP);
  if (ty < by || ty > by + 46) return KB_NONE;
  for (int i = 0; i < 5; i++) {
    if (tx >= kbBottomX[i] && tx <= kbBottomX[i] + kbBottomW[i]) return kbBottomC[i];
  }
  return KB_NONE;
}
static bool kbAppendChar(char c) {
  size_t len = strlen(pickMatQuery);
  if (len + 1 >= sizeof(pickMatQuery)) return false;
  pickMatQuery[len] = c;
  pickMatQuery[len + 1] = '\0';
  return true;
}
// Returns true when OK is pressed, false on CANCEL.
static bool editSearchQuery() {
  kbDrawAll();
  bool wasDown = false, haveDoneAction = false, done = false, ok = false;
  int action = KB_NONE;
  while (!done) {
    httpServer.handleClient();
    int tx, ty;
    bool down = touchGet(&tx, &ty);
    if (down && !wasDown) {
      action = kbHitKey(tx, ty);
      if (action > 0) {
        if (kbAppendChar((char)action)) kbDrawQuery();
        action = KB_NONE;
      } else if (action == KB_SPACE) {
        if (kbAppendChar(' ')) kbDrawQuery();
        action = KB_NONE;
      } else if (action == KB_DEL) {
        size_t len = strlen(pickMatQuery);
        if (len > 0) { pickMatQuery[len - 1] = '\0'; kbDrawQuery(); }
        action = KB_NONE;
      } else if (action == KB_CLR) {
        pickMatQuery[0] = '\0';
        kbDrawQuery();
        action = KB_NONE;
      } else if (action == KB_OK || action == KB_CANCEL) {
        haveDoneAction = true;
      }
    } else if (!down && wasDown) {
      if (haveDoneAction) {
        ok = (action == KB_OK);
        done = true;
        haveDoneAction = false;
      }
    }
    wasDown = down;
    delay(6);
  }
  return ok;
}

// Returns material index into ttMaterials, -1 on timeout/cancel, -2 on nav tap.
static int pickCreateMaterial(const char* title) {
  pickMatQuery[0] = '\0';
  pickBuildFilter();
  int scrollPx = 0;
  pickRedrawList(title, scrollPx);
  unsigned long lastActivity = millis();
  bool wasDown = false, moved = false;
  int startX = 0, startY = 0, lastX = 0, lastY = 0;

  while (millis() - lastActivity < 60000) {
    httpServer.handleClient();
    int tx, ty;
    bool down = touchGet(&tx, &ty);
    if (down) {
      lastActivity = millis();
      if (!wasDown) {
        startX = lastX = tx; startY = lastY = ty; moved = false;
      } else {
        if (!moved && (abs(ty - startY) > 10 || abs(tx - startX) > 10)) moved = true;
        if (moved) {
          int maxScroll = max(0, (pickMatFilteredCount - PICK_VIS_ROWS) * PICK_ROW_H);
          int newScroll = constrain(scrollPx - (ty - lastY), 0, maxScroll);
          if (newScroll != scrollPx) {
            scrollPx = newScroll;
            pickRedrawList(title, scrollPx);
          }
          lastY = ty;
        }
      }
    } else if (wasDown) {
      wasDown = false;
      if (!moved) {
        if (ty >= UI_NAV_Y) {
          if (uiHandleNavTap(tx, ty)) return -2;
        } else if (ty < UI_HEADER_H) {
          enterReadTag();
          return -2;
        } else if (tx >= LIST_X && tx <= LIST_X + LIST_BTN_W &&
                   ty >= PICK_SEARCH_Y && ty <= PICK_SEARCH_Y + PICK_SEARCH_H) {
          if (pickMatQuery[0] && tx >= LIST_X + LIST_BTN_W - 90) {
            pickMatQuery[0] = '\0';
          } else {
            editSearchQuery();
          }
          pickBuildFilter();
          scrollPx = 0;
          pickRedrawList(title, scrollPx);
        } else if (tx >= PICK_SCROLL_X - 10 && tx <= PICK_SCROLL_X + PICK_SCROLL_W + 10 &&
                   ty >= PICK_ROW_Y0 && ty <= PICK_ROW_Y0 + PICK_ROWS_H &&
                   pickMatFilteredCount > PICK_VIS_ROWS) {
          int maxScroll = (pickMatFilteredCount - PICK_VIS_ROWS) * PICK_ROW_H;
          int thumbH = max(22, PICK_ROWS_H * PICK_VIS_ROWS / pickMatFilteredCount);
          int thumbY = PICK_ROW_Y0 + (PICK_ROWS_H - thumbH) * scrollPx / maxScroll;
          if (ty < thumbY) scrollPx = max(0, scrollPx - PICK_VIS_ROWS * PICK_ROW_H);
          else if (ty > thumbY + thumbH) scrollPx = min(maxScroll, scrollPx + PICK_VIS_ROWS * PICK_ROW_H);
          pickRedrawList(title, scrollPx);
        } else if (ty >= PICK_ROW_Y0 && ty <= PICK_ROW_Y0 + PICK_ROWS_H && pickMatFilteredCount > 0) {
          int row = (ty - PICK_ROW_Y0 + scrollPx) / PICK_ROW_H;
          if (row >= 0 && row < pickMatFilteredCount) return pickMatFiltered[row];
        }
      }
      moved = false;
    }
    wasDown = down;
    delay(6);
  }
  return -1;
}

static bool writeCreatedTag(const char* successMsg) {
  showStatus("Write Tag\nPlace NTAG card\non reader");
  ledSet(255, 200, 0);
  unsigned long wt0 = millis();
  bool written = false;
  while (millis() - wt0 < 20000) {
    httpServer.handleClient();
    if (touchPoll()) { enterReadTag(); return false; }
    if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
      written = rfidWriteNTAGPages(ntagWriteBuf, ntagWritePages);
      rfid.PICC_HaltA(); rfid.PCD_StopCrypto1();
      break;
    }
    delay(18);
  }
  if (written) {
    showStatus(successMsg);
    ledFlash(0, 255, 0, 2);
  } else {
    showStatus("Write Tag\nWrite failed!\nTry NTAG card.");
    ledFlash(255, 0, 0, 2);
  }
  delay(3000);
  enterReadTag();
  return written;
}

static void processCreateOpenSpool() {
  int matSel = pickCreateMaterial("Select Material");
  if (matSel == -2) return;
  if (matSel < 0) { enterReadTag(); return; }
  const char* matLabel = ttMaterials[matSel].label;
  uint8_t r = 128, g = 128, b = 128;
  pickColor(r, g, b);
  uint16_t tMin = 200, tMax = 220;
  pickTemp(tMin, tMax);
  buildOpenSpool(matLabel, "Generic", r, g, b, 1000, 1.75f, tMin, tMax);
  writeCreatedTag((String("Write Tag\nOpenSpool written!\n") + matLabel + "").c_str());
}

static void processCreateOpenTag3D() {
  int matSel = pickCreateMaterial("Select Material");
  if (matSel == -2) return;
  if (matSel < 0) { enterReadTag(); return; }
  const char* matLabel = ttMaterials[matSel].label;
  uint8_t r = 128, g = 128, b = 128;
  pickColor(r, g, b);
  uint16_t tMin = 200, tMax = 220;
  pickTemp(tMin, tMax);
  buildOpenTag3D(matLabel, "Generic", r, g, b, 1000, 1.75f, tMin, tMax);
  writeCreatedTag((String("Write Tag\nOpenTag3D written!\n") + matLabel + "").c_str());
}

static void processCreateTigerTag() {
  int matSel = pickCreateMaterial("Select Material");
  if (matSel == -2) return;
  if (matSel < 0) { enterReadTag(); return; }
  const char* matLabel = ttMaterials[matSel].label;
  uint16_t matId = (uint16_t)ttMaterials[matSel].id;
  uint16_t brandId = 65535;
  uint8_t r = 128, g = 128, b = 128;
  pickColor(r, g, b);
  uint16_t tMin = 200, tMax = 220;
  pickTemp(tMin, tMax);
  buildTigerTag(matId, brandId, r, g, b, 1000, 1.75f, tMin, tMax);
  writeCreatedTag((String("Tag Tool\nTigerTag written!\n") + matLabel + "").c_str());
}

void processDumpWrite() {
  DBGF("[DUMP]  processDumpWrite: file=%s  waiting for card (20 s)...\n",
       selectedDumpPath);
  // Show the dump's filament colour while waiting so the user can preview it
  TagInfo preview;
  flatToTag(dumpBuf, &preview);
  DBGF("[DUMP]  Preview: %s / %s  color=#%02X%02X%02X  wt=%.0fg\n",
       preview.filamentType, preview.detailedType,
       preview.colorR, preview.colorG, preview.colorB,
       preview.spoolWeight);
  ledSetTagColor(&preview);

  // Install sector-progress callback for both OLED-native and web-triggered flows
  g_writeSectorCb = writeProgressCbFn;
  // Show initial waiting screen
  drawWriteScreen(g_webWrite ? "Web: waiting..." : "waiting...", 0, NUM_SECTORS);

  unsigned long deadline = millis() + 20000;
  unsigned long lastDraw  = 0;
  while (millis() < deadline) {
    httpServer.handleClient();
    if (touchPoll()) {
      g_webWrite = false;
      g_writeSectorCb = nullptr;
      enterReadTag();
      return;
    }
    // Refresh countdown every 500 ms
    if (millis() - lastDraw > 500) {
      int secsLeft = (int)((deadline - millis()) / 1000);
      char ph[24];
      snprintf(ph, sizeof(ph), g_webWrite ? "Web: wait %ds..." : "wait %ds...", secsLeft);
      drawWriteScreen(ph, 0, NUM_SECTORS);
      lastDraw = millis();
    }
    if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
      DBGF("[DUMP]  Card detected UID: %02X %02X %02X %02X â starting write...\n",
           rfid.uid.uidByte[0], rfid.uid.uidByte[1],
           rfid.uid.uidByte[2], rfid.uid.uidByte[3]);
      ledSet(255, 255, 0);  // yellow = writing
      drawWriteScreen(g_webWrite ? "Web: writing..." : "writing...", 0, NUM_SECTORS);
      int sectOk = rfidWriteDump(dumpBuf, true);
      DBGF("[DUMP]  Write result: %d/%d sectors OK\n", sectOk, NUM_SECTORS);
      g_writeSectorCb = nullptr;
      bool ok = (sectOk == NUM_SECTORS);
      bool partial = (sectOk > 0 && sectOk < NUM_SECTORS);
      if (ok) {
        ledFlash(0, 255, 0, 3);  // 3Ã green = success
        drawWriteScreen(g_webWrite ? "Web: Done!" : "Done!", NUM_SECTORS, NUM_SECTORS);
        delay(1500);
        showStatus("Write Tag\nWrite complete!");
      } else if (partial) {
        ledFlash(255, 165, 0, 3); // 3Ã amber = partial write
        char ph2[28];
        snprintf(ph2, sizeof(ph2), g_webWrite ? "Web: %d/16 partial" : "%d/16 partial", sectOk);
        drawWriteScreen(ph2, sectOk, NUM_SECTORS); delay(1500);
        char msg[64];
        snprintf(msg, sizeof(msg), "Partial! %d/16 sec\nCard keyed wrong?", sectOk);
        showStatus((String("Write Tag\n") + msg).c_str());
      } else {
        ledFlash(255, 0, 0, 3);  // 3Ã red = fail
        drawWriteScreen(g_webWrite ? "Web: FAILED!" : "FAILED!", 0, NUM_SECTORS);
        delay(1500);
        showStatus("Write Tag\nWrite failed!\nTry a magic/FUID\ncard.");
      }
      g_webWrite = false;
      appState = S_WIFI_INFO;
      return;
    }
    delay(18);
  }
  DBGLN("[DUMP]  processDumpWrite: timeout â no card.");
  ledFlash(255, 0, 0, 2);
  drawWriteScreen(g_webWrite ? "Web: timeout!" : "timeout!", 0, NUM_SECTORS);
  delay(1500);
  showStatus("Write Tag\nTimeout. No card.");
  g_webWrite = false;
  g_writeSectorCb = nullptr;
  appState = S_WIFI_INFO;
}
static void fatDeleteCurrent() {
  char msg[128];
  snprintf(msg, sizeof(msg), "Delete empty folder?\n%s", fatCurPath.c_str());
  showStatus((String("Write Tag\n") + msg).c_str());
  unsigned long deadline = millis() + 10000;
  while (millis() < deadline) {
    httpServer.handleClient();
    int tx, ty;
    if (touchGet(&tx, &ty)) {
      while (touchGet(&tx, &ty)) { delay(10); httpServer.handleClient(); }
      bool ok;
      { DisplayPauseGuard _dpg; ok = FFat.remove(fatCurPath.c_str()); }
      if (ok) {
        fatDepth--; fatCurPath = fatDirStack[fatDepth];
        fatLoadDir(fatCurPath); drawFatBrowser();
      } else {
        showStatus("Write Tag\nDelete failed");
        while (!touchPoll()) { delay(10); httpServer.handleClient(); }
        enterReadTag();
      }
      return;
    }
    delay(10);
  }
  showStatus("Write Tag\nTimeout");
  while (!touchPoll()) { delay(10); httpServer.handleClient(); }
  enterReadTag();
}
static void processFatBrowserTap() {
  if (fatSel == 0 && fatDepth > 0) {
    fatDepth--; fatCurPath = fatDirStack[fatDepth];
    fatLoadDir(fatCurPath); drawFatBrowser();
    return;
  }
  int ei = (fatDepth > 0) ? fatSel - 1 : fatSel;
  if (fatEntries[ei].isDir) {
    if (fatDepth < FAT_MAX_DEPTH) fatDirStack[fatDepth++] = fatCurPath;
    fatCurPath = (fatCurPath == "/") ? String("/") + fatEntries[ei].name
                                     : fatCurPath + "/" + fatEntries[ei].name;
    fatLoadDir(fatCurPath); drawFatBrowser();
    return;
  }
  String fullPath = (fatCurPath == "/") ? String("/") + fatEntries[ei].name
                                        : fatCurPath + "/" + fatEntries[ei].name;
  strncpy(selectedDumpPath, fullPath.c_str(), sizeof(selectedDumpPath) - 1);
  bool badFile = false;
  {
    DisplayPauseGuard _dpg;
    File f = FFat.open(fullPath, FILE_READ);
    if (!f || f.size() != DUMP_SIZE) { if (f) f.close(); badFile = true; }
    else { f.read(dumpBuf, DUMP_SIZE); f.close(); }
  }
  if (badFile) {
    // Virtual Full-Download dump: extract it on demand into the real FAT path.
    String uid = fullPath.substring(fullPath.lastIndexOf('/') + 1);
    int dot = uid.lastIndexOf('.');
    if (dot > 0) uid = uid.substring(0, dot);
    uid.toUpperCase();
    if (uid.length() >= 4 && bmPackExtract(uid, fullPath)) {
      DisplayPauseGuard _dpg;
      File f = FFat.open(fullPath, FILE_READ);
      if (f && f.size() == DUMP_SIZE) { f.read(dumpBuf, DUMP_SIZE); f.close(); badFile = false; }
      else if (f) f.close();
    }
  }
  if (badFile) {
    showStatus("Browser\nBad tag file!");
    appState = S_WIFI_INFO; return;
  }
  TagInfo preview; flatToTag(dumpBuf, &preview);
  char msg[128];
  snprintf(msg, sizeof(msg), "Write tag:%s\n%s\n#%0lX%0lX%0lX\n\nPlace blank card",
           preview.filamentType, preview.detailedType,
           preview.colorR, preview.colorG, preview.colorB);
  showStatus((String("Browser\n") + msg).c_str()); appState = S_DUMP_WRITE;
}
static void scrollFatBrowser(int dir) {
  int total = fatTotalRows();
  int visRows = LIST_MAX_VIS;
  if (total <= visRows) return;
  fatScroll = constrain(fatScroll + dir, 0, total - visRows);
  fatSel = constrain(fatSel, fatScroll, fatScroll + visRows - 1);
  drawFatBrowser();
}
