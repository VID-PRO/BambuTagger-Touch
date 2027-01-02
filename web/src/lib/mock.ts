import type { Backend } from './backend';
import { ApiError } from './backend';
import type {
  BambuManCatalogEntry,
  BambuManFile,
  ConfigResponse,
  DisplayUpdate,
  DeviceInfo,
  FileEntry,
  FilesResponse,
  GitHubEntry,
  NetworkInfo,
  ReleaseInfo,
  StatusResponse,
  TagInfo,
  WifiNetwork,
  WifiUpdate,
} from './types';

const sleep = (ms: number) => new Promise<void>((r) => window.setTimeout(r, ms));

const DEMO_NETWORKS: WifiNetwork[] = [
  { ssid: 'Demo-WLAN', rssi: -56, auth: 3, channel: 6 },
  { ssid: 'Werkstatt-2.4G', rssi: -63, auth: 3, channel: 1 },
  { ssid: 'Gast-offen', rssi: -84, auth: 0, channel: 6 },
  { ssid: 'Nachbarn', rssi: -79, auth: 3, channel: 11 },
];

const DEMO_CATALOG: BambuManCatalogEntry[] = [
  { m: 'PLA', t: 'Basic', c: 'Orange', u: '9510C2A3' },
  { m: 'PLA', t: 'Matte', c: 'Charcoal', u: 'C0FFEE01' },
  { m: 'PLA', t: 'Silk', c: 'Gold', u: 'A1B2C3D4' },
  { m: 'PETG', t: 'HF', c: 'Black', u: 'B4D5E6F7' },
  { m: 'PETG', t: 'Translucent', c: 'Light Blue', u: '778899AA' },
  { m: 'ABS', t: 'Basic', c: 'Blue', u: 'D4E5F607' },
  { m: 'TPU', t: '95A', c: 'Orange', u: '13579BDF' },
  { m: 'ASA', t: 'Basic', c: 'Olive', u: '2468ACE0' },
];

const GITHUB_TREE: Record<string, GitHubEntry[]> = {
  '': [
    { name: 'PLA', path: 'PLA', type: 'dir' },
    { name: 'PETG', path: 'PETG', type: 'dir' },
    { name: 'ABS', path: 'ABS', type: 'dir' },
  ],
  PLA: [
    { name: 'PLA Basic', path: 'PLA/PLA Basic', type: 'dir' },
    { name: 'PLA Matte', path: 'PLA/PLA Matte', type: 'dir' },
  ],
  'PLA/PLA Basic': [
    { name: 'Black', path: 'PLA/PLA Basic/Black', type: 'dir' },
    { name: 'White', path: 'PLA/PLA Basic/White', type: 'dir' },
  ],
  'PLA/PLA Basic/Black': [
    { name: '3AD82DAD.bin', path: 'PLA/PLA Basic/Black/3AD82DAD/3AD82DAD.bin', type: 'file' },
    { name: 'C12E1FFF.bin', path: 'PLA/PLA Basic/Black/C12E1FFF/C12E1FFF.bin', type: 'file' },
  ],
  'PLA/PLA Basic/White': [
    { name: 'A7B8C9D0.bin', path: 'PLA/PLA Basic/White/A7B8C9D0/A7B8C9D0.bin', type: 'file' },
  ],
  'PLA/PLA Matte': [
    { name: 'Charcoal', path: 'PLA/PLA Matte/Charcoal', type: 'dir' },
  ],
  'PLA/PLA Matte/Charcoal': [
    { name: 'C0FFEE01.bin', path: 'PLA/PLA Matte/Charcoal/C0FFEE01/C0FFEE01.bin', type: 'file' },
  ],
  PETG: [
    { name: 'PETG HF', path: 'PETG/PETG HF', type: 'dir' },
  ],
  'PETG/PETG HF': [
    { name: 'Black', path: 'PETG/PETG HF/Black', type: 'dir' },
  ],
  'PETG/PETG HF/Black': [
    { name: 'A1B2C3D4.bin', path: 'PETG/PETG HF/Black/A1B2C3D4/A1B2C3D4.bin', type: 'file' },
  ],
  ABS: [
    { name: 'Basic', path: 'ABS/Basic', type: 'dir' },
  ],
};

export class MockBackend implements Backend {
  kind = 'demo' as const;
  baseUrl = '';
  private version = '2.0.0';
  private latestVersion = '2.1.0';
  private startedAt = Date.now();
  private baseUptime = 4312;

  private config: ConfigResponse = {
    wifi: {
      ssid: 'Demo-WLAN',
      passSet: true,
      hostname: 'BambuTagger-TagBuddy',
      apSsid: 'BambuTagger-TagBuddy',
      apIp: '192.168.4.1',
    },
    github: { tokenSet: true },
    display: { dimTimeoutMin: 5, sleepTimeoutMin: 10 },
  };

  private wifiConnected = true;
  private apMode = false;
  private ip = '192.168.1.76';

  private files = new Map<string, number>([
    ['/Bambu Lab/PLA Basic/Black/3AD82DAD.bin', 1024],
    ['/OpenTag3D/PETG/Clear/4B5C6D7E.bin', 1024],
    ['/TigerTag/PLA/Orange/9510C2A3.bin', 1024],
    ['/TigerTag_PLA_Orange_9510C2A3.bin', 1024],
    ['/OpenSpool_PETG_Black_A1B2C3D4.bin', 1024],
  ]);

  private bmFiles = new Map<string, number>([
    ['/BM/PLA/PLA_BASIC/ORANGE/9510C2A3.bin', 1024],
    ['/BM/PETG/PETG_HF/BLACK/A1B2C3D4.bin', 1024],
  ]);

  private bmSynced = true;
  private fullPack = false;
  private catalog: BambuManCatalogEntry[] = [...DEMO_CATALOG];
  private selectedDump = 'TigerTag_PLA_Orange_9510C2A3.bin';
  private appState = 'MAIN_MENU';
  private writeUntil = 0;

  private lastTag: TagInfo = {
    valid: true,
    uid: '9510C2A3',
    filamentType: 'PLA',
    detailedType: 'PLA Basic',
    variantId: '1',
    materialId: 'GFA00',
    colorR: 255,
    colorG: 108,
    colorB: 47,
    spoolWeight: 1000,
    diameter: 1.75,
    minNozzleTemp: 190,
    maxNozzleTemp: 230,
    bedTemp: 60,
    dryTemp: 55,
    dryTime: 8,
    filamentLength: 330,
    tagSource: 'tigertag',
    tagKind: 'TigerTag+ Certified',
    signatureStatus: 'valid',
    productId: 0x00001234,
    idType: 142,
    typeLabel: 'Filament',
    colorA: 255,
    color2R: 47,
    color2G: 160,
    color2B: 255,
    color3R: 255,
    color3G: 255,
    color3B: 255,
    tagIndex: 1,
    tagCount: 2,
    twinTimestamp: 815184000,
    transmissionDistanceRaw: 32,
    remainingWeight: 750,
    measureUnit: 'g',
    customMessage: 'Orange Sunset',
  };

  async getStatus(): Promise<StatusResponse> {
    await sleep(20);
    if (this.appState === 'DUMP_WRITE' && Date.now() >= this.writeUntil) {
      this.appState = 'MAIN_MENU';
    }
    const now = Date.now();
    const uptimeSec = this.baseUptime + Math.floor((now - this.startedAt) / 1000);
    const heapTotal = 327680;
    const heapFree = Math.max(100000, 152000 - ((uptimeSec % 60) * 90));
    const meta: DeviceInfo = {
      name: 'BambuTagger-TagBuddy',
      version: this.version,
      build: 'Demo-Simulation',
      chip: 'ESP32-S3 rev 0 (Demo)',
      mac: 'CC:BA:97:07:5E:AC',
      uptimeSec,
      heapFree,
      heapTotal,
      psramFree: 7180000,
      psramTotal: 8388608,
      flashUsed: 1280000,
      flashTotal: 2097152,
      webBuild: 'demo',
    };
    const sta = this.wifiConnected && !this.apMode;
    const network: NetworkInfo = {
      mode: sta ? 'sta' : this.apMode ? 'ap' : 'offline',
      staConnected: sta,
      ssid: sta ? this.config.wifi.ssid : '',
      ip: sta ? this.ip : this.apMode ? '192.168.4.1' : '',
      rssi: sta ? Math.round(-56 + Math.sin(now / 9000) * 3) : 0,
      hostname: this.config.wifi.hostname,
      apActive: this.apMode,
      apSsid: this.apMode ? this.config.wifi.apSsid : '',
      apIp: this.apMode ? '192.168.4.1' : '',
      stationConfigured: this.config.wifi.ssid.length > 0,
    };
    const localCount = this.files.size;
    const bmCount = this.bmFiles.size;
    const roundCluster = (n: number) => (n > 0 ? Math.ceil(n / 4096) * 4096 : 0);
    const catalogBytes = this.bmSynced ? roundCluster(651975) : 0;
    const fullBytes = this.fullPack ? roundCluster(7296811) + roundCluster(308520) : 0;
    const tigerTagBytes = 2 * 4096;
    const dumpBytes = (localCount + bmCount) * 4096;
    const used = dumpBytes + catalogBytes + fullBytes + tigerTagBytes;
    return {
      meta,
      network,
      storage: {
        fatTotal: 12 * 1024 * 1024,
        fatUsed: used,
        dumpCount: localCount + bmCount,
        selectedDump: this.selectedDump,
        fullDownloadInstalled: this.fullPack,
        fullDownloadTags: this.fullPack ? this.catalog.length : 0,
        breakdown: {
          fullDownload: fullBytes,
          catalog: catalogBytes,
          tigerTag: tigerTagBytes,
          dumps: dumpBytes,
        },
      },
      appState: this.appState,
      lastTag: { ...this.lastTag },
      githubTokenSet: this.config.github.tokenSet,
      wifiPassSet: this.config.wifi.passSet,
    };
  }

  async getConfig(): Promise<ConfigResponse> {
    await sleep(20);
    return {
      wifi: { ...this.config.wifi },
      github: { ...this.config.github },
      display: { ...this.config.display },
    };
  }

  async updateWifi(update: WifiUpdate) {
    await sleep(350);
    const ssid = update.ssid.trim();
    if (!ssid) return { success: false, message: 'Bitte einen WLAN-Namen angeben.' };
    this.config.wifi.ssid = ssid;
    if (update.pass !== undefined && update.pass.length > 0) this.config.wifi.passSet = true;
    this.wifiConnected = true;
    this.apMode = false;
    return { success: true, message: 'WLAN gespeichert – Verbindung wird neu aufgebaut.' };
  }

  async updateDisplay(update: DisplayUpdate) {
    await sleep(250);
    if (update.dimTimeoutMin < 0 || update.dimTimeoutMin > 1440 ||
        update.sleepTimeoutMin < 0 || update.sleepTimeoutMin > 1440) {
      return { success: false, message: 'Zeitwerte müssen zwischen 0 und 1440 Minuten liegen.' };
    }
    this.config.display = {
      dimTimeoutMin: update.dimTimeoutMin,
      sleepTimeoutMin: update.sleepTimeoutMin,
    };
    return { success: true, message: 'Anzeige-Einstellungen gespeichert.' };
  }

  async updateToken(token: string) {
    await sleep(250);
    const clean = token.trim();
    this.config.github.tokenSet = clean.length > 0;
    return {
      success: true,
      message: clean.length > 0 ? `GitHub-Token gespeichert (${clean.length} Zeichen).` : 'GitHub-Token entfernt.',
    };
  }

  async scanWifi(): Promise<WifiNetwork[]> {
    await sleep(900);
    return DEMO_NETWORKS.map((n) => ({ ...n }));
  }

  private normalizeDir(dir: string): string {
    let p = (dir || '/').trim();
    if (!p.startsWith('/')) p = '/' + p;
    p = p.replace(/\/+/g, '/');
    if (p.length > 1) p = p.replace(/\/+$/, '');
    return p;
  }

  private listLocalEntries(dir: string): FileEntry[] {
    const norm = this.normalizeDir(dir);
    const prefix = norm === '/' ? '/' : norm + '/';
    const dirs = new Set<string>();
    const files: FileEntry[] = [];
    for (const [path, size] of this.files) {
      if (!path.startsWith(prefix)) continue;
      const rest = path.slice(prefix.length);
      const slash = rest.indexOf('/');
      if (slash >= 0) {
        const name = rest.slice(0, slash);
        if (name && name !== 'BM' && name.toLowerCase() !== 'tigertag') dirs.add(name);
      } else if (rest) {
        files.push({ name: rest, isDir: false, size });
      }
    }
    const entries: FileEntry[] = [...dirs]
      .sort((a, b) => a.localeCompare(b))
      .map((name) => ({ name, isDir: true, size: 0 }));
    entries.push(...files.sort((a, b) => a.name.localeCompare(b.name)));
    return entries;
  }

  async listFiles(dir: string): Promise<FilesResponse> {
    await sleep(220);
    const norm = this.normalizeDir(dir);
    const entries = this.listLocalEntries(norm);
    return { path: norm, entries };
  }

  async uploadFile(file: File) {
    await sleep(500);
    if (!file.name.toLowerCase().endsWith('.bin')) {
      return { success: false, message: 'Nur .bin-Dateien werden akzeptiert.' };
    }
    let name = file.name.replace(/\\/g, '/').split('/').pop() || 'upload.bin';
    name = name.replace(/[^A-Za-z0-9_.-]/g, '_');
    if (!name.toLowerCase().endsWith('.bin')) name += '.bin';
    this.files.set(`/${name}`, file.size || 1024);
    return { success: true, message: 'Datei hochgeladen.' };
  }

  async deletePath(name: string) {
    await sleep(250);
    const norm = this.normalizeDir(name);
    if (this.files.has(norm)) {
      this.files.delete(norm);
      return { success: true };
    }
    if (this.bmFiles.has(norm)) {
      this.bmFiles.delete(norm);
      return { success: true };
    }
    // Empty directories aren't materialized in the mock, so a path that
    // still has children counts as non-empty.
    const hasChildren = [...this.files.keys(), ...this.bmFiles.keys()].some((p) => p.startsWith(norm + '/'));
    return { success: !hasChildren && norm !== '/' };
  }

  async deleteAll() {
    await sleep(400);
    const count = this.files.size + this.bmFiles.size;
    this.files.clear();
    this.bmFiles.clear();
    return { count };
  }

  async writeTag(path: string) {
    await sleep(350);
    const norm = this.normalizeDir(path);
    const size = this.files.get(norm) ?? this.bmFiles.get(norm);
    if (size === undefined || size !== 1024) {
      return { ok: false, message: 'Datei nicht gefunden oder ungültige Größe (1024 Bytes erwartet).' };
    }
    this.selectedDump = norm;
    this.appState = 'DUMP_WRITE';
    this.writeUntil = Date.now() + 3200;
    return { ok: true, message: 'Tag innerhalb von 20 s auf den Reader legen.' };
  }

  async listGitHub(path: string): Promise<GitHubEntry[]> {
    await sleep(550);
    const key = (path || '').replace(/^\/+|\/+$/g, '');
    return (GITHUB_TREE[key] || []).map((e) => ({ ...e }));
  }

  async downloadGitHub(path: string, name: string) {
    await sleep(900);
    if (!path || !name) return { success: false, message: 'Pfad oder Dateiname fehlt.' };
    const segments = path.replace(/^\/+/, '').split('/').filter(Boolean);
    segments.pop();
    if (segments.length === 0) return { success: false, message: 'Ungültiger Repository-Pfad.' };
    const normalized = segments.map((s) => s.toUpperCase().replace(/ /g, '_'));
    const dest = '/' + normalized.join('/') + '.bin';
    this.files.set(dest, 1024);
    return { success: true, message: `Gespeichert als ${dest}` };
  }

  async listBambuMan(): Promise<BambuManFile[]> {
    await sleep(200);
    return [...this.bmFiles.entries()].map(([path, size]) => ({ path, size }));
  }

  async getBambuManCatalog(): Promise<BambuManCatalogEntry[] | null> {
    await sleep(220);
    if (!this.bmSynced) return null;
    return this.catalog.map((e) => ({ ...e }));
  }

  async syncBambuMan() {
    await sleep(1500);
    this.bmSynced = true;
    this.catalog = [...DEMO_CATALOG];
    return { ok: true, count: this.catalog.length };
  }

  async fullDownloadBambuMan() {
    await sleep(2500);
    this.bmSynced = true;
    this.fullPack = true;
    this.catalog = [...DEMO_CATALOG];
    return { ok: true, count: this.catalog.length };
  }

  async removeFullDownloadBambuMan() {
    await sleep(700);
    const had = this.fullPack;
    this.fullPack = false;
    return { ok: true, removed: had ? 2 : 0, freed: had ? 7600000 : 0 };
  }

  async fetchBambuMan(uid: string, entry?: { m: string; t: string; c: string }) {
    await sleep(900);
    const upper = uid.trim().toUpperCase();
    if (!/^[0-9A-F]{4,16}$/.test(upper)) {
      return { ok: false, error: 'Bitte eine gültige Hex-UID angeben (mindestens 4 Zeichen).' };
    }
    const match = this.catalog.find((e) => e.u.toUpperCase() === upper);
    const mat = (entry?.m || match?.m || '').trim();
    const typ = (entry?.t || match?.t || '').trim();
    const col = (entry?.c || match?.c || '').trim();
    let path: string;
    if (mat && typ && col) {
      const norm = (s: string) => s.toUpperCase().replace(/ /g, '_');
      path = `/BM/${norm(mat)}/${norm(typ)}/${norm(col)}/${upper}.bin`;
    } else {
      path = `/BM/${upper}.bin`;
    }
    this.bmFiles.set(path, 1024);
    return { ok: true, path, size: 1024 };
  }

  async checkRelease(): Promise<ReleaseInfo> {
    await sleep(600);
    return {
      current: `v${this.version}`,
      latest: `v${this.latestVersion}`,
      update: this.version !== this.latestVersion,
    };
  }

  async updateFromGithub() {
    await sleep(1500);
    if (this.version === this.latestVersion) throw new ApiError(`Bereits aktuell (v${this.version}).`);
    this.version = this.latestVersion;
    this.startedAt = Date.now();
    this.baseUptime = 0;
    return { ok: true, latest: `v${this.version}` };
  }

  async uploadFirmware(file: File, onProgress?: (pct: number) => void): Promise<{ size?: number }> {
    const steps = 10;
    for (let i = 1; i <= steps; i++) {
      await sleep(90);
      onProgress?.(Math.round((i / steps) * 100));
    }
    return { size: file.size };
  }

  async syncTigerTag() {
    await sleep(400);
    return { ok: true, syncing: false, message: 'TigerTag tables are up to date' };
  }

  async reboot() {
    await sleep(300);
    this.startedAt = Date.now();
    this.baseUptime = 0;
  }
}
