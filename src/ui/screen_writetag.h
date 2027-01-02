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
static void processCreateTigerTagCustom();
static void processCreateTigerTagCatalog();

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
  char info[32];
  snprintf(info, sizeof(info), "Sector %d / %d", sectDone, sectTotal);
  drawProgressBar(pct, "Write Tag", info);
}
static void writeProgressCbFn(int done, int total) {
  // rfidWriteDump() holds a DisplayPauseGuard for the card write; temporarily
  // release it so every written sector is visible on the display.
  bool wasPaused = displayIsPaused();
  if (wasPaused) displayResume();
  drawWriteScreen(g_webWrite ? "Web: writing..." : "writing...", done, total);
  if (wasPaused) displayPause();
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

struct PickListItem { uint32_t id; const char* label; const char* extra1; const char* extra2; };
static PickListItem pickItems[256];
static int  pickItemCount = 0;
static const char* pickSearchHint = "Search materials...";
static const char* pickListNoun = "materials";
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
  for (int i = 0; i < pickItemCount && pickMatFilteredCount < (int)(sizeof(pickMatFiltered) / sizeof(pickMatFiltered[0])); i++) {
    if (!pickMatQuery[0] ||
        pickQueryMatches(pickMatQuery, pickItems[i].label, pickItems[i].extra1,
                         pickItems[i].extra2, pickItems[i].id)) {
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
    lcd.drawString(pickSearchHint, LIST_X + 14, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  }
}
static void pickRedrawList(const char* title, int scrollPx) {
  g_navTab = 2;
  char st[48];
  snprintf(st, sizeof(st), "%d / %d %s  -  swipe to scroll", pickMatFilteredCount, pickItemCount, pickListNoun);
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
    uiRow(LIST_X, y, LIST_BTN_W, PICK_BTN_H, pickItems[idx].label, r == first, false, false);
  }
  lcd.clearClipRect();
  if (pickMatFilteredCount == 0) {
    lcd.setFont(&fonts::FreeSansBold12pt7b);
    lcd.setTextDatum(MC_DATUM);
    lcd.setTextColor(COL_MUTED, COL_BG);
    lcd.drawString("No matches", LCD_WIDTH / 2, PICK_ROW_Y0 + PICK_ROWS_H / 2);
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
static char* kbEditBuf = pickMatQuery;
static size_t kbEditCap = sizeof(pickMatQuery);
static const char* kbEditTitle = "Search Materials";
static const char* kbEditHint = "Type to search...";

static void kbDrawQuery() {
  int width = LCD_WIDTH - 2 * LIST_X;
  lcd.fillRoundRect(LIST_X, PICK_SEARCH_Y, width, PICK_SEARCH_H, 8, COL_BAR);
  lcd.drawRoundRect(LIST_X, PICK_SEARCH_Y, width, PICK_SEARCH_H, 8, COL_BORDER);
  lcd.setFont(&fonts::FreeSansBold12pt7b);
  lcd.setTextDatum(ML_DATUM);
  if (kbEditBuf[0]) {
    lcd.setTextColor(COL_TEXT, COL_BAR);
    lcd.drawString(kbEditBuf, LIST_X + 16, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  } else {
    lcd.setTextColor(COL_MUTED, COL_BAR);
    lcd.drawString(kbEditHint, LIST_X + 16, PICK_SEARCH_Y + PICK_SEARCH_H / 2);
  }
  lcdUpdate();
}
static void kbDrawAll() {
  g_navTab = 2;
  uiSetStatus(kbEditTitle, COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader(kbEditTitle);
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
  size_t len = strlen(kbEditBuf);
  if (len + 1 >= kbEditCap) return false;
  kbEditBuf[len] = c;
  kbEditBuf[len + 1] = '\0';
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
        size_t len = strlen(kbEditBuf);
        if (len > 0) { kbEditBuf[len - 1] = '\0'; kbDrawQuery(); }
        action = KB_NONE;
      } else if (action == KB_CLR) {
        kbEditBuf[0] = '\0';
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

// Returns selected pickItems index, -1 on timeout/cancel, -2 on nav tap.
static int pickCreateFromItems(const char* title) {
  pickMatQuery[0] = '\0';
  kbEditBuf = pickMatQuery;
  kbEditCap = sizeof(pickMatQuery);
  kbEditHint = pickSearchHint;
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

static int pickCreateMaterial(const char* title) {
  pickItemCount = 0;
  for (int i = 0; i < ttMaterialsCount && pickItemCount < 256; i++) {
    pickItems[pickItemCount++] = { ttMaterials[i].id, ttMaterials[i].label,
                                   ttMaterials[i].matType, ttMaterials[i].filledType };
  }
  pickSearchHint = "Search materials...";
  pickListNoun = "materials";
  kbEditTitle = "Search Materials";
  return pickCreateFromItems(title);
}

static int pickCreateBrand(const char* title) {
  pickItemCount = 0;
  int genericIdx = -1;
  for (int i = 0; i < ttBrandsCount; i++) {
    if (ttBrands[i].id == 65535) { genericIdx = i; break; }
  }
  if (genericIdx >= 0) {
    // Generic first so tag creation can keep a brand without scrolling.
    pickItems[pickItemCount++] = { ttBrands[genericIdx].id, ttBrands[genericIdx].label, "", "" };
  }
  for (int i = 0; i < ttBrandsCount && pickItemCount < 256; i++) {
    if (i == genericIdx) continue;
    pickItems[pickItemCount++] = { ttBrands[i].id, ttBrands[i].label, "", "" };
  }
  pickSearchHint = "Search brands...";
  pickListNoun = "brands";
  kbEditTitle = "Search Brands";
  return pickCreateFromItems(title);
}

static int pickCreateAspect(const char* title) {
  pickItemCount = 0;
  for (int i = 0; i < ttAspectsCount && pickItemCount < 256; i++) {
    if (ttAspects[i].id == 255) continue;  // duplicate "None"; id 0 is used as no aspect
    const char* label = (ttAspects[i].id == 0) ? "None" : ttAspects[i].label;
    pickItems[pickItemCount++] = { ttAspects[i].id, label, "", "" };
  }
  pickSearchHint = "Search sub types...";
  pickListNoun = "sub types";
  kbEditTitle = "Search Sub Types";
  return pickCreateFromItems(title);
}

// Writes the prepared NTAG payload to one or two tags. For TigerTag writes
// (offerLabel) the label prompt follows a successful write. tigerIndex sets
// the TigerTag tag index/count nibble; NDEF payloads (OpenSpool/OpenTag3D)
// must not be modified.
static bool writeCreatedTag(const char* successMsg, int tagCount = 1, bool offerLabel = false,
                            bool tigerIndex = false) {
  if (tagCount < 1) tagCount = 1;
  if (tagCount > 2) tagCount = 2;

  for (int i = 0; i < tagCount; i++) {
    if (tigerIndex) {
      // Tag index / count nibble at user offset +39 (page 0x0D byte 3):
      // 0x11 single tag, 0x12 first of two, 0x22 second of two.
      ntagWriteBuf[TT_USER_BYTE_START + 39] = (uint8_t)(((i + 1) << 4) | (tagCount & 0x0F));
    }

    char waitMsg[96];
    if (tagCount == 1)
      snprintf(waitMsg, sizeof(waitMsg), "Write Tag\nPlace NTAG card\non reader");
    else if (i == 0)
      snprintf(waitMsg, sizeof(waitMsg), "Write Tag 1 of 2\nPlace tag 1\non reader");
    else
      snprintf(waitMsg, sizeof(waitMsg), "Write Tag 2 of 2\nTag 1 written!\nRemove tag 1\nPlace tag 2");

    showStatus(waitMsg);
    ledSet(255, 200, 0);
    unsigned long wt0 = millis();
    bool written = false;
    while (millis() - wt0 < 20000) {
      httpServer.handleClient();
      if (touchPoll()) { enterReadTag(); return false; }
      if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
        writeWaitAfterDetect();
        written = rfidWriteNTAGPages(ntagWriteBuf, ntagWritePages);
        rfid.PICC_HaltA(); rfid.PCD_StopCrypto1();
        break;
      }
      delay(18);
    }
    if (!written) {
      if (tagCount > 1 && i == 1)
        showStatus("Write Tag\nTag 2 failed!\nTag 1 was written.");
      else
        showStatus("Write Tag\nWrite failed!\nTry NTAG card.");
      ledFlash(255, 0, 0, 2);
      delay(3000);
      enterReadTag();
      return false;
    }
    if (tagCount > 1 && i == 0) {
      ledFlash(0, 255, 0, 1);
      delay(400);
    }
  }

  showStatus(successMsg);
  ledFlash(0, 255, 0, 2);
  delay(1500);

  if (offerLabel) {
    if (!offerLabelPrint()) return true;  // nav already handled
  }
  enterReadTag();
  return true;
}

static void processCreateOpenSpool() {
  int matSel = pickCreateMaterial("Select Material");
  if (matSel == -2) return;
  if (matSel < 0) { enterReadTag(); return; }
  const char* matLabel = pickItems[matSel].label;
  uint8_t r = 128, g = 128, b = 128;
  pickColor(r, g, b);
  uint16_t tMin = 200, tMax = 220;
  pickTemp(tMin, tMax);
  buildOpenSpool(matLabel, "Generic", r, g, b, 1000, 1.75f, tMin, tMax);
  labelSetTigerLabel("Generic", matLabel, "", r, g, b, 1000, "g",
                     1.75f, tMin, tMax, "OpenSpool");
  int tagCount = pickWriteTagCount("OpenSpool");
  if (tagCount < 0) return;
  if (tagCount == 0) { enterReadTag(); return; }
  writeCreatedTag((String("Write Tag\nOpenSpool written!\n") + matLabel + "").c_str(),
                  tagCount, true, false);
}

static void processCreateOpenTag3D() {
  int matSel = pickCreateMaterial("Select Material");
  if (matSel == -2) return;
  if (matSel < 0) { enterReadTag(); return; }
  const char* matLabel = pickItems[matSel].label;
  uint8_t r = 128, g = 128, b = 128;
  pickColor(r, g, b);
  uint16_t tMin = 200, tMax = 220;
  pickTemp(tMin, tMax);
  buildOpenTag3D(matLabel, "Generic", r, g, b, 1000, 1.75f, tMin, tMax);
  labelSetTigerLabel("Generic", matLabel, "", r, g, b, 1000, "g",
                     1.75f, tMin, tMax, "OpenTag3D");
  int tagCount = pickWriteTagCount("OpenTag3D");
  if (tagCount < 0) return;
  if (tagCount == 0) { enterReadTag(); return; }
  writeCreatedTag((String("Write Tag\nOpenTag3D written!\n") + matLabel + "").c_str(),
                  tagCount, true, false);
}

// ---- Catalog search (official TigerTag+ product ids) ----
// Split search: the user filters the catalogue by brand, type/subtype and
// colour. Brand is resolved to the official brand id when possible; the
// remaining fields are sent as full-text terms and verified locally against
// the product's material, aspect and colour metadata.
static CatalogProduct catalogProducts[24];
static int catalogProductCount = 0;
static char catalogBrand[32] = "";
static char catalogType[48] = "";
static char catalogColor[32] = "";

static bool catalogJsonEscape(const char* in, char* out, size_t outCap) {
  size_t p = 0;
  for (; in && *in; in++) {
    unsigned char c = (unsigned char)*in;
    if (c == '"' || c == '\\') {
      if (p + 2 >= outCap) return false;
      out[p++] = '\\'; out[p++] = (char)c;
    } else if (c >= 0x20 && c < 0x7F) {
      if (p + 1 >= outCap) return false;
      out[p++] = (char)c;
    }
  }
  out[p] = '\0';
  return true;
}

static bool catalogEqualsCI(const char* a, const char* b) {
  while (*a && *b) {
    if (pickLowerCh(*a) != pickLowerCh(*b)) return false;
    a++; b++;
  }
  return *a == '\0' && *b == '\0';
}

static bool catalogTokEq(const char* tok, size_t n, const char* lowerWord) {
  if (n != strlen(lowerWord)) return false;
  for (size_t i = 0; i < n; i++)
    if (pickLowerCh(tok[i]) != lowerWord[i]) return false;
  return true;
}

static uint16_t catalogResolveBrandId(const char* brand) {
  if (!brand || !brand[0]) return 0;
  uint16_t matchId = 0;
  for (int i = 0; i < ttBrandsCount; i++) {
    if (ttBrands[i].id == 65535) continue;
    if (catalogEqualsCI(brand, ttBrands[i].label)) return (uint16_t)ttBrands[i].id;
  }
  // Also accept a unique partial brand name (e.g. "Bambu" -> "Bambu Lab").
  int matches = 0;
  size_t n = strlen(brand);
  for (int i = 0; i < ttBrandsCount; i++) {
    if (ttBrands[i].id == 65535) continue;
    if (pickContainsCI(ttBrands[i].label, brand, n)) {
      matches++;
      matchId = (uint16_t)ttBrands[i].id;
      if (matches > 1) return 0;
    }
  }
  return matches == 1 ? matchId : 0;
}

static void catalogTrimCopy(char* dst, size_t cap, const char* src) {
  if (!dst || cap == 0) return;
  if (!src) { dst[0] = '\0'; return; }
  while (*src == ' ' || *src == '\t') src++;
  size_t len = strlen(src);
  while (len > 0 && (src[len - 1] == ' ' || src[len - 1] == '\t')) len--;
  if (len >= cap) len = cap - 1;
  memcpy(dst, src, len);
  dst[len] = '\0';
}

static void catalogCompact(const char* in, char* out, size_t cap) {
  size_t n = 0;
  for (const char* p = in; p && *p && n + 1 < cap; p++) {
    char c = *p;
    if (c == ' ' || c == '\t' || c == '-' || c == '/' || c == '_' || c == '.' || c == '\\') continue;
    out[n++] = pickLowerCh(c);
  }
  out[n] = '\0';
}

static bool catalogTokenMatch(const char* hay, const char* compactHay,
                              const char* tok, size_t n) {
  if (pickContainsCI(hay, tok, n)) return true;
  char ct[48];
  size_t cn = 0;
  for (size_t i = 0; i < n && cn + 1 < sizeof(ct); i++) {
    char c = tok[i];
    if (c == ' ' || c == '\t' || c == '-' || c == '/' || c == '_' || c == '.' || c == '\\') continue;
    ct[cn++] = pickLowerCh(c);
  }
  ct[cn] = '\0';
  if (cn > 0 && strstr(compactHay, ct)) return true;
  if (catalogTokEq(tok, n, "grey") &&
      (pickContainsCI(hay, "gray", 4) || strstr(compactHay, "gray"))) return true;
  if (catalogTokEq(tok, n, "gray") &&
      (pickContainsCI(hay, "grey", 4) || strstr(compactHay, "grey"))) return true;
  return false;
}

static bool catalogIsTokenSep(char c) {
  return c == ' ' || c == '\t' || c == '/';
}

static bool catalogQueryTokensMatch(const char* query, const char* hay,
                                    const char* compactHay) {
  if (!query || !query[0]) return true;
  const char* p = query;
  while (*p) {
    while (catalogIsTokenSep(*p)) p++;
    if (!*p) break;
    const char* q = p;
    while (*p && !catalogIsTokenSep(*p)) p++;
    if (!catalogTokenMatch(hay, compactHay, q, (size_t)(p - q))) return false;
  }
  return true;
}

static void catalogAppendPart(char* hay, size_t cap, const char* part) {
  if (!hay || !part || !part[0]) return;
  size_t len = strlen(hay);
  if (len + 1 >= cap) return;
  if (len > 0) { hay[len++] = ' '; hay[len] = '\0'; }
  strncat(hay, part, cap - len - 1);
}

// Mirrors the official TigerTag catalogue colour families (black, white,
// grey, red, orange, yellow, green, blue, purple, pink, brown, multi).
static const char* catalogColorFamily(const CatalogProduct& p) {
  if (p.multiColor) return "multi";
  float r = p.colorR / 255.0f, g = p.colorG / 255.0f, b = p.colorB / 255.0f;
  float mx = r; if (g > mx) mx = g; if (b > mx) mx = b;
  float mn = r; if (g < mn) mn = g; if (b < mn) mn = b;
  float l = (mx + mn) * 0.5f;
  float c = mx - mn;
  float s = (c == 0.0f) ? 0.0f : c / (1.0f - fabsf(2.0f * l - 1.0f));
  if (l < 0.13f) return "black";
  if (s < 0.14f || c < 0.08f) return l > 0.86f ? "white" : (l < 0.2f ? "black" : "grey");
  if (l > 0.92f) return "white";
  float h = 0.0f;
  if (c > 0.0f) {
    if (mx == r) h = fmodf((g - b) / c, 6.0f);
    else if (mx == g) h = (b - r) / c + 2.0f;
    else h = (r - g) / c + 4.0f;
    h *= 60.0f;
    h = fmodf(h + 360.0f, 360.0f);
  }
  if (h >= 15.0f && h < 50.0f && (l < 0.45f || s < 0.45f)) return "brown";
  if (h < 12.0f || h >= 345.0f) return l > 0.75f ? "pink" : "red";
  if (h < 40.0f) return "orange";
  if (h < 68.0f) return "yellow";
  if (h < 165.0f) return "green";
  if (h < 255.0f) return "blue";
  if (h < 290.0f) return "purple";
  return "pink";
}

static bool catalogProductMatches(const CatalogProduct& p, uint16_t brandId,
                                  const char* brand, const char* type, const char* color) {
  if (brand && brand[0]) {
    if (brandId != 0) {
      if (p.brandId != 0 && p.brandId != brandId) return false;
    } else {
      char hay[96]; hay[0] = '\0';
      catalogAppendPart(hay, sizeof(hay), p.brand);
      catalogAppendPart(hay, sizeof(hay), ttDbBrand(p.brandId));
      char compact[96];
      catalogCompact(hay, compact, sizeof(compact));
      if (!catalogQueryTokensMatch(brand, hay, compact)) return false;
    }
  }
  if (type && type[0]) {
    char hay[320]; hay[0] = '\0';
    catalogAppendPart(hay, sizeof(hay), p.material);
    catalogAppendPart(hay, sizeof(hay), p.aspect1);
    catalogAppendPart(hay, sizeof(hay), p.aspect2);
    catalogAppendPart(hay, sizeof(hay), p.series);
    catalogAppendPart(hay, sizeof(hay), p.title);
    catalogAppendPart(hay, sizeof(hay), ttDbMaterialLabel(p.matId));
    catalogAppendPart(hay, sizeof(hay), ttDbMaterialType(p.matId));
    catalogAppendPart(hay, sizeof(hay), ttDbMaterialFilled(p.matId));
    catalogAppendPart(hay, sizeof(hay), ttDbAspect(p.asp1));
    catalogAppendPart(hay, sizeof(hay), ttDbAspect(p.asp2));
    catalogAppendPart(hay, sizeof(hay), ttDbTypeLabel(p.idType));
    char compact[320];
    catalogCompact(hay, compact, sizeof(compact));
    if (!catalogQueryTokensMatch(type, hay, compact)) return false;
  }
  if (color && color[0]) {
    char hay[160]; hay[0] = '\0';
    catalogAppendPart(hay, sizeof(hay), p.name[0] ? p.name : p.title);
    catalogAppendPart(hay, sizeof(hay), p.colorHex);
    catalogAppendPart(hay, sizeof(hay), catalogColorFamily(p));
    char compact[160];
    catalogCompact(hay, compact, sizeof(compact));
    if (!catalogQueryTokensMatch(color, hay, compact)) return false;
  }
  return true;
}

// Appends full-text search terms understood by the TigerTag API. Some
// TigerTag aspect names differ from the catalogue's product titles (e.g.
// "Carbon" is titled "...-CF"), so those are translated for the API request.
static void catalogAddSearchTokens(const char* src, char* out, size_t cap, bool& first) {
  if (!src) return;
  const char* p = src;
  while (*p) {
    while (catalogIsTokenSep(*p)) p++;
    if (!*p) break;
    const char* q = p;
    while (*p && !catalogIsTokenSep(*p)) p++;
    size_t n = (size_t)(p - q);
    char tok[48];
    size_t tn = n < sizeof(tok) - 1 ? n : sizeof(tok) - 1;
    memcpy(tok, q, tn);
    tok[tn] = '\0';
    char lower[48];
    size_t li = 0;
    for (; li < tn && li + 1 < sizeof(lower); li++) lower[li] = pickLowerCh(tok[li]);
    lower[li] = '\0';

    const char* next = p;
    while (catalogIsTokenSep(*next)) next++;
    const char* nextEnd = next;
    while (*nextEnd && !catalogIsTokenSep(*nextEnd)) nextEnd++;

    const char* mapped = tok;
    if (strcmp(lower, "grey") == 0) mapped = "gray";
    else if (strcmp(lower, "carbon") == 0) {
      if (!catalogTokEq(next, (size_t)(nextEnd - next), "fiber")) mapped = "CF";
    } else if (strcmp(lower, "tricolor") == 0) mapped = "Tri-Color";
    else if (strcmp(lower, "bicolor") == 0 || strcmp(lower, "bi-color") == 0) mapped = "Dual-Color";

    size_t olen = strlen(out), mlen = strlen(mapped);
    size_t need = (first ? 0 : 1) + mlen;
    if (olen + need + 1 > cap) break;
    if (!first) out[olen++] = ' ';
    memcpy(out + olen, mapped, mlen);
    out[olen + mlen] = '\0';
    first = false;
  }
}

// Returns number of matching results (>=0), -1 if the API/network failed,
// or -2 when the API rate limit was hit.
static int catalogSearchProducts(const char* brand, const char* type, const char* color) {
  catalogProductCount = 0;
  if (WiFi.status() != WL_CONNECTED) return -1;

  uint16_t brandId = catalogResolveBrandId(brand);
  char searchRaw[160] = "";
  bool first = true;
  if (!brandId) catalogAddSearchTokens(brand, searchRaw, sizeof(searchRaw), first);
  catalogAddSearchTokens(type, searchRaw, sizeof(searchRaw), first);
  catalogAddSearchTokens(color, searchRaw, sizeof(searchRaw), first);

  char escaped[200];
  if (!catalogJsonEscape(searchRaw, escaped, sizeof(escaped))) strlcpy(escaped, "", sizeof(escaped));
  char payload[320];
  if (brandId)
    snprintf(payload, sizeof(payload),
             "{\"brand_id\":%u,\"search\":\"%s\",\"page\":1,\"per_page\":24}",
             (unsigned)brandId, escaped);
  else
    snprintf(payload, sizeof(payload),
             "{\"search\":\"%s\",\"page\":1,\"per_page\":24}", escaped);

  String body;
  {
    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(20000);
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(20000);
    if (!http.begin(client, "https://api.tigertag.io/api:tigertag/product/get/all")) return -1;
    http.addHeader("Content-Type", "application/json");
    http.addHeader("User-Agent", "BambuTagger-TagBuddy/1.0");
    int code = http.POST((uint8_t*)payload, strlen(payload));
    if (code == 429) { http.end(); return -2; }
    if (code != HTTP_CODE_OK) { http.end(); return -1; }
    body = http.getString();
    http.end();
  }
  if (body.length() < 10) return -1;

  StaticJsonDocument<2048> filter;
  filter["items"][0]["id"] = true;
  filter["items"][0]["title"] = true;
  filter["items"][0]["brand"] = true;
  filter["items"][0]["material"] = true;
  filter["items"][0]["series"] = true;
  filter["items"][0]["aspect1"] = true;
  filter["items"][0]["aspect2"] = true;
  filter["items"][0]["name"] = true;
  filter["items"][0]["color"] = true;
  filter["items"][0]["color_info"]["type"] = true;
  const char* rfFields[] = {
    "id_type", "id_brand", "id_material", "id_aspect1", "id_aspect2", "id_unit",
    "measure", "color_r", "color_g", "color_b", "color_a",
    "data1", "data2", "data3", "data4", "data5", "data6", "data7"
  };
  for (size_t i = 0; i < sizeof(rfFields) / sizeof(rfFields[0]); i++)
    filter["items"][0]["RFID_Data"][rfFields[i]] = true;

  DynamicJsonDocument doc(32768);
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) != DeserializationError::Ok)
    return -1;
  JsonArray items = doc["items"].as<JsonArray>();
  if (items.isNull()) return 0;
  for (JsonObject item : items) {
    if (catalogProductCount >= (int)(sizeof(catalogProducts) / sizeof(catalogProducts[0]))) break;
    JsonObject rf = item["RFID_Data"];
    uint32_t id = item["id"] | 0u;
    if (!rf || id == 0) continue;
    CatalogProduct& p = catalogProducts[catalogProductCount];
    memset(&p, 0, sizeof(p));
    p.id = id;
    p.idType = (uint8_t)(rf["id_type"] | 142);
    p.brandId = (uint16_t)(rf["id_brand"] | 0);
    p.matId = (uint16_t)(rf["id_material"] | 0);
    p.asp1 = (uint8_t)(rf["id_aspect1"] | 0);
    p.asp2 = (uint8_t)(rf["id_aspect2"] | 0);
    p.unit = (uint8_t)(rf["id_unit"] | 21);
    p.measure = (uint32_t)(rf["measure"] | 1000);
    p.colorR = (uint8_t)(rf["color_r"] | 128);
    p.colorG = (uint8_t)(rf["color_g"] | 128);
    p.colorB = (uint8_t)(rf["color_b"] | 128);
    p.colorA = (uint8_t)(rf["color_a"] | 255);
    p.data1 = (uint16_t)(rf["data1"] | 56);
    p.data2 = (uint16_t)(rf["data2"] | 200);
    p.data3 = (uint16_t)(rf["data3"] | 220);
    p.data4 = (uint16_t)(rf["data4"] | 55);
    p.data5 = (uint16_t)(rf["data5"] | 6);
    p.data6 = (uint16_t)(rf["data6"] | 25);
    p.data7 = (uint16_t)(rf["data7"] | 60);
    snprintf(p.title, sizeof(p.title), "%s", item["title"] | "");
    snprintf(p.brand, sizeof(p.brand), "%s", item["brand"] | "");
    snprintf(p.material, sizeof(p.material), "%s", item["material"] | "");
    snprintf(p.series, sizeof(p.series), "%s", item["series"] | "");
    snprintf(p.aspect1, sizeof(p.aspect1), "%s", item["aspect1"] | "");
    snprintf(p.aspect2, sizeof(p.aspect2), "%s", item["aspect2"] | "");
    snprintf(p.name, sizeof(p.name), "%s", item["name"] | "");
    snprintf(p.colorHex, sizeof(p.colorHex), "%s", item["color"] | "");
    const char* colorType = item["color_info"]["type"] | "mono";
    p.multiColor = (strcmp(colorType, "mono") != 0);
    if (!catalogProductMatches(p, brandId, brand, type, color)) continue;
    catalogProductCount++;
  }
  return catalogProductCount;
}

// Show selectable Type (material + optional subtype) and Color lists for the
// TigerTag+ catalogue search instead of requiring free-text keyboard entry.
static bool catalogPickType() {
  // 1) Material / filament type (official TigerTag material table)
  pickItemCount = 0;
  pickItems[pickItemCount++] = { 0, "Any", "", "" };
  for (int i = 0; i < ttMaterialsCount && pickItemCount < 256; i++) {
    if (ttMaterials[i].id == 65535) continue;
    if (strcmp(ttMaterials[i].label, "None") == 0) continue;
    pickItems[pickItemCount++] = { ttMaterials[i].id, ttMaterials[i].label,
                                   ttMaterials[i].matType, ttMaterials[i].filledType };
  }
  pickSearchHint = "Search types...";
  pickListNoun = "types";
  kbEditTitle = "Search Types";
  int matSel = pickCreateFromItems("Select Type");
  if (matSel == -2) return false;   // nav/header handled
  if (matSel < 0) return true;      // timeout: keep previous filter
  char mat[40] = "";
  if (pickItems[matSel].id != 0)
    strlcpy(mat, pickItems[matSel].label, sizeof(mat));

  // 2) Optional subtype / aspect (Silk, Basic, CF, Matte, ...)
  pickItemCount = 0;
  pickItems[pickItemCount++] = { 0, "Any", "", "" };
  for (int i = 0; i < ttAspectsCount && pickItemCount < 256; i++) {
    if (ttAspects[i].id == 0 || ttAspects[i].id == 255) continue;
    if (strcmp(ttAspects[i].label, "-") == 0 || strcmp(ttAspects[i].label, "None") == 0) continue;
    pickItems[pickItemCount++] = { ttAspects[i].id, ttAspects[i].label, "", "" };
  }
  pickSearchHint = "Search subtypes...";
  pickListNoun = "subtypes";
  kbEditTitle = "Search Subtypes";
  int subSel = pickCreateFromItems("Select Subtype");
  if (subSel == -2) return false;
  char sub[40] = "";
  if (subSel > 0) strlcpy(sub, pickItems[subSel].label, sizeof(sub));

  if (mat[0] && sub[0])
    snprintf(catalogType, sizeof(catalogType), "%s %s", mat, sub);
  else if (mat[0])
    strlcpy(catalogType, mat, sizeof(catalogType));
  else if (sub[0])
    strlcpy(catalogType, sub, sizeof(catalogType));
  else
    catalogType[0] = '\0';
  return true;
}

static bool catalogPickColor() {
  static const char* const colors[] = {
    "Black", "White", "Grey", "Red", "Orange", "Yellow",
    "Green", "Blue", "Purple", "Pink", "Brown", "Multi"
  };
  pickItemCount = 0;
  pickItems[pickItemCount++] = { 0, "Any", "", "" };
  for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]) && pickItemCount < 256; i++)
    pickItems[pickItemCount++] = { (uint32_t)(i + 1), colors[i], "", "" };
  pickSearchHint = "Search colors...";
  pickListNoun = "colors";
  kbEditTitle = "Search Colors";
  int sel = pickCreateFromItems("Select Color");
  if (sel == -2) return false;
  if (sel < 0) return true;
  if (pickItems[sel].id == 0) catalogColor[0] = '\0';
  else strlcpy(catalogColor, pickItems[sel].label, sizeof(catalogColor));
  return true;
}

static void catalogDrawForm() {
  g_navTab = 2;
  uiSetStatus("TigerTag+ Search", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("TigerTag+ Search");
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BG);
  lcd.drawString("Tap to choose brand, type/subtype and color", LCD_WIDTH / 2, 96);
  static const char* names[3] = { "Brand", "Type/Subtype", "Color" };
  const char* vals[3] = { catalogBrand, catalogType, catalogColor };
  for (int i = 0; i < 3; i++) {
    char line[96];
    if (vals[i][0]) snprintf(line, sizeof(line), "%s: %s", names[i], vals[i]);
    else snprintf(line, sizeof(line), "%s: Any", names[i]);
    int y = 118 + i * 62;
    uiRow(LIST_X, y, LIST_BTN_W, 54, line, vals[i][0] != '\0', vals[i][0] == '\0', false);
  }
  uiButton(LIST_X, 320, 360, 52, "Search", UI_BTN_PRIMARY);
  uiButton(LIST_X + 372, 320, 180, 52, "Clear", UI_BTN_CARD);
  uiButton(LIST_X + 564, 320, LIST_BTN_W - 564, 52, "Cancel", UI_BTN_CARD);
  drawFooter(); lcdUpdate();
}

static void catalogEditField(char* buf, size_t cap, const char* title, const char* hint) {
  char backup[48];
  catalogTrimCopy(backup, sizeof(backup), buf);
  kbEditBuf = buf;
  kbEditCap = cap;
  kbEditTitle = title;
  kbEditHint = hint;
  bool ok = editSearchQuery();
  if (ok) {
    char tmp[48];
    catalogTrimCopy(tmp, sizeof(tmp), buf);
    strlcpy(buf, tmp, cap);
  } else {
    strlcpy(buf, backup, cap);
  }
}

static void processCreateTigerTagCatalog() {
  while (true) {
    catalogDrawForm();
    unsigned long lastActivity = millis();
    bool doSearch = false, doCancel = false;
    while (millis() - lastActivity < 60000 && !doSearch && !doCancel) {
      httpServer.handleClient();
      int tx, ty;
      if (touchGet(&tx, &ty)) {
        lastActivity = millis();
        while (touchGet(&tx, &ty)) { delay(10); }
        if (ty >= UI_NAV_Y) {
          if (uiHandleNavTap(tx, ty)) return;
        } else if (ty < UI_HEADER_H) {
          enterReadTag(); return;
        } else if (tx >= LIST_X && tx <= LIST_X + LIST_BTN_W) {
          for (int i = 0; i < 3; i++) {
            int y = 118 + i * 62;
            if (ty >= y && ty <= y + 54) {
              if (i == 0) catalogEditField(catalogBrand, sizeof(catalogBrand), "Search Brand", "Brand e.g. Bambu Lab");
              else if (i == 1) { if (!catalogPickType()) return; }
              else { if (!catalogPickColor()) return; }
              catalogDrawForm();
              lastActivity = millis();
              break;
            }
          }
          if (ty >= 320 && ty <= 372) {
            if (tx <= LIST_X + 360) {
              doSearch = true;
            } else if (tx >= LIST_X + 372 && tx <= LIST_X + 372 + 180) {
              catalogBrand[0] = catalogType[0] = catalogColor[0] = '\0';
              catalogDrawForm();
              lastActivity = millis();
            } else if (tx >= LIST_X + 564) {
              doCancel = true;
            }
          }
        }
      }
      delay(10);
    }
    if (doCancel || !doSearch) { enterReadTag(); return; }
    if (!catalogBrand[0] && !catalogType[0] && !catalogColor[0]) {
      showStatus("Catalog Search\nEnter brand, type or color");
      delay(1800);
      continue;
    }
    showStatus("Catalog Search\nSearching TigerTag+...");
    int found = catalogSearchProducts(catalogBrand, catalogType, catalogColor);
    if (found < 0) {
      if (found == -2) showStatus("Catalog Search\nTigerTag API busy\nTry again shortly");
      else showStatus("Catalog Search\nTigerTag API unreachable\nCheck WiFi");
      delay(2800);
      continue;
    }
    if (found == 0) {
      showStatus("Catalog Search\nNo products found");
      delay(2200);
      continue;
    }
    pickItemCount = 0;
    for (int i = 0; i < found && pickItemCount < 256; i++) {
      pickItems[pickItemCount++] = { catalogProducts[i].id, catalogProducts[i].title,
                                     catalogProducts[i].brand, catalogProducts[i].material };
    }
    pickSearchHint = "Filter results...";
    pickListNoun = "products";
    kbEditTitle = "Filter Products";
    int sel = pickCreateFromItems("Select Product");
    if (sel == -2) return;
    if (sel < 0 || sel >= found) { enterReadTag(); return; }
    CatalogProduct p = catalogProducts[sel];
    buildTigerTagProduct(p);
    bool foundDia = false;
    float dia = ttDbDiameter((uint8_t)p.data1, &foundDia);
    if (!foundDia || dia <= 0.0f) dia = 1.75f;
    const char* unitLabel = ttDbUnitLabel((uint8_t)(p.unit ? p.unit : 21));
    char footer[32];
    snprintf(footer, sizeof(footer), "TigerTag+ #%lu", (unsigned long)p.id);
    labelSetTigerLabel(p.brand, p.title, p.material,
                       p.colorR, p.colorG, p.colorB,
                       p.measure, (unitLabel && unitLabel[0]) ? unitLabel : "g",
                       dia, p.data2, p.data3, footer);
    int tagCount = pickWriteTagCount("TigerTag+");
    if (tagCount < 0) return;
    if (tagCount == 0) { enterReadTag(); return; }
    char shortTitle[48];
    snprintf(shortTitle, sizeof(shortTitle), "%.44s", p.title);
    char doneMsg[192];
    snprintf(doneMsg, sizeof(doneMsg),
             "Tag Tool\nTigerTag+ written!\n%s\nBrand: %s\nID: %lu",
             shortTitle, p.brand, (unsigned long)p.id);
    writeCreatedTag(doneMsg, tagCount, true, true);
    return;
  }
}

static void processCreateTigerTagCustom() {
  int brandSel = pickCreateBrand("Select Brand");
  if (brandSel == -2) return;
  if (brandSel < 0) { enterReadTag(); return; }
  char brandLabel[48];
  uint16_t brandId = (uint16_t)pickItems[brandSel].id;
  snprintf(brandLabel, sizeof(brandLabel), "%s", pickItems[brandSel].label);

  int matSel = pickCreateMaterial("Select Type");
  if (matSel == -2) return;
  if (matSel < 0) { enterReadTag(); return; }
  char matLabel[48];
  uint16_t matId = (uint16_t)pickItems[matSel].id;
  snprintf(matLabel, sizeof(matLabel), "%s", pickItems[matSel].label);

  int subSel = pickCreateAspect("Select Sub Type");
  if (subSel == -2) return;
  if (subSel < 0) { enterReadTag(); return; }
  char subLabel[48];
  uint8_t subId = (uint8_t)pickItems[subSel].id;
  snprintf(subLabel, sizeof(subLabel), "%s", pickItems[subSel].label);

  uint8_t r = 128, g = 128, b = 128;
  pickColor(r, g, b);
  uint16_t tMin = 200, tMax = 220;
  pickTemp(tMin, tMax);
  buildTigerTag(matId, brandId, subId, 0, r, g, b, 1000, 1.75f, tMin, tMax);
  bool subNone = (subId == 0 || strcmp(subLabel, "None") == 0);
  labelSetTigerLabel(brandLabel, matLabel, subNone ? "" : subLabel,
                     r, g, b, 1000, "g", 1.75f, tMin, tMax, "TigerTag Custom");
  int tagCount = pickWriteTagCount("TigerTag");
  if (tagCount < 0) return;
  if (tagCount == 0) { enterReadTag(); return; }
  char doneMsg[192];
  snprintf(doneMsg, sizeof(doneMsg),
           "Tag Tool\nTigerTag written!\n%s\nBrand: %s\nSub Type: %s",
           matLabel, brandLabel, subLabel);
  writeCreatedTag(doneMsg, tagCount, true, true);
}

static void processCreateTigerTag() {
  g_navTab = 2;
  uiSetStatus("Create TigerTag", COL_ACC);
  lcd.fillScreen(COL_BG);
  drawStatusBar(); drawSubHeader("Create TigerTag");
  lcd.setFont(&fonts::FreeSans9pt7b);
  lcd.setTextDatum(MC_DATUM);
  lcd.setTextColor(COL_MUTED, COL_BG);
  lcd.drawString("Choose a catalogue product or create a custom tag", LCD_WIDTH / 2, 98);
  uiButton(140, 150, 520, 72, "Catalog (TigerTag+)", UI_BTN_PRIMARY);
  uiButton(140, 238, 520, 72, "Custom (self select)", UI_BTN_CARD);
  drawFooter(); lcdUpdate();

  unsigned long t0 = millis();
  while (millis() - t0 < 30000) {
    httpServer.handleClient();
    int tx, ty;
    if (touchGet(&tx, &ty)) {
      while (touchGet(&tx, &ty)) { delay(10); }
      if (ty >= UI_NAV_Y) {
        if (uiHandleNavTap(tx, ty)) return;
      } else if (ty < UI_HEADER_H) {
        enterReadTag(); return;
      } else if (tx >= 140 && tx <= 660) {
        if (ty >= 150 && ty <= 222) { processCreateTigerTagCatalog(); return; }
        if (ty >= 238 && ty <= 310) { processCreateTigerTagCustom(); return; }
      }
    }
    delay(10);
  }
  enterReadTag();
}

void processDumpWrite() {
  int tagCount = pickWriteTagCount("Write Bambu Tag");
  if (tagCount < 0) { g_webWrite = false; return; }  // nav already handled
  if (tagCount == 0) { g_webWrite = false; enterReadTag(); return; }

  DBGF("[DUMP]  processDumpWrite: file=%s  waiting for card (20 s)...\n",
       selectedDumpPath);
  // Show the dump's filament colour while waiting so the user can preview it
  TagInfo preview;
  flatToTag(dumpBuf, &preview);
  labelSetFromTag(&preview);
  DBGF("[DUMP]  Preview: %s / %s  color=#%02X%02X%02X  wt=%.0fg\n",
       preview.filamentType, preview.detailedType,
       preview.colorR, preview.colorG, preview.colorB,
       preview.spoolWeight);
  ledSetTagColor(&preview);

  // Install sector-progress callback for both OLED-native and web-triggered flows
  g_writeSectorCb = writeProgressCbFn;

  for (int ti = 0; ti < tagCount; ti++) {
    if (tagCount > 1 && ti == 1) {
      showStatus("Write Tag 1 of 2\nTag 1 written!\nRemove tag 1\nPlace tag 2");
      delay(1000);
      drawWriteScreen("tag 2: waiting...", 0, NUM_SECTORS);
    } else {
      drawWriteScreen(g_webWrite ? "Web: waiting..." : "waiting...", 0, NUM_SECTORS);
    }

    unsigned long deadline = millis() + 20000;
    unsigned long lastDraw  = 0;
    bool gotCard = false;
    bool tagOk = false;
    bool partial = false;
    int sectOk = 0;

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
        char ph[32];
        if (ti == 0)
          snprintf(ph, sizeof(ph), g_webWrite ? "Web: wait %ds..." : "wait %ds...", secsLeft);
        else
          snprintf(ph, sizeof(ph), "tag 2: wait %ds...", secsLeft);
        drawWriteScreen(ph, 0, NUM_SECTORS);
        lastDraw = millis();
      }
      if (rfid.PICC_IsNewCardPresent() && rfid.PICC_ReadCardSerial()) {
        gotCard = true;
        DBGF("[DUMP]  Card detected UID: %02X %02X %02X %02X - starting write...\n",
             rfid.uid.uidByte[0], rfid.uid.uidByte[1],
             rfid.uid.uidByte[2], rfid.uid.uidByte[3]);
        writeWaitAfterDetect();
        ledSet(255, 255, 0);  // yellow = writing
        drawWriteScreen(ti == 0 ? (g_webWrite ? "Web: writing..." : "writing...")
                                : "tag 2: writing...", 0, NUM_SECTORS);
        sectOk = rfidWriteDump(dumpBuf, true);
        DBGF("[DUMP]  Write result: %d/%d sectors OK\n", sectOk, NUM_SECTORS);
        tagOk = (sectOk == NUM_SECTORS);
        partial = (sectOk > 0 && sectOk < NUM_SECTORS);
        break;
      }
      delay(18);
    }

    if (!gotCard) {
      g_writeSectorCb = nullptr;
      ledFlash(255, 0, 0, 2);
      drawWriteScreen(ti == 0 ? (g_webWrite ? "Web: timeout!" : "timeout!") : "tag 2: timeout!",
                      0, NUM_SECTORS);
      delay(1500);
      g_webWrite = false;
      if (ti == 0) showStatus("Write Tag\nTimeout. No card.");
      else showStatus("Write Tag\nTag 2 timeout.\nTag 1 was written.");
      appState = S_WIFI_INFO;
      return;
    }

    if (!tagOk) {
      g_writeSectorCb = nullptr;
      g_webWrite = false;
      if (partial) {
        ledFlash(255, 165, 0, 3);  // amber = partial write
        char ph2[36];
        if (ti == 0) snprintf(ph2, sizeof(ph2), "%d/16 partial", sectOk);
        else snprintf(ph2, sizeof(ph2), "tag 2: %d/16 partial", sectOk);
        drawWriteScreen(ph2, sectOk, NUM_SECTORS);
        delay(1500);
        char msg[96];
        if (ti == 0)
          snprintf(msg, sizeof(msg), "Write Tag\nPartial! %d/16 sec\nCard keyed wrong?", sectOk);
        else
          snprintf(msg, sizeof(msg), "Write Tag\nTag 2 partial! %d/16 sec\nTag 1 was written.", sectOk);
        showStatus(msg);
      } else {
        ledFlash(255, 0, 0, 3);
        drawWriteScreen(ti == 0 ? "FAILED!" : "tag 2: FAILED!", 0, NUM_SECTORS);
        delay(1500);
        if (ti == 0) showStatus("Write Tag\nWrite failed!\nTry a magic/FUID\ncard.");
        else showStatus("Write Tag\nTag 2 failed!\nTag 1 was written.");
      }
      appState = S_WIFI_INFO;
      return;
    }

    if (ti < tagCount - 1) {
      ledFlash(0, 255, 0, 2);
      continue;
    }
  }

  g_writeSectorCb = nullptr;
  ledFlash(0, 255, 0, 3);
  drawWriteScreen(g_webWrite ? "Web: Done!" : "Done!", NUM_SECTORS, NUM_SECTORS);
  delay(1500);
  showStatus("Write Tag\nWrite complete!");
  delay(1200);
  if (!offerLabelPrint()) {
    g_webWrite = false;
    return;  // nav already handled
  }
  showStatus("Write Tag\nWrite complete!");
  g_webWrite = false;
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
