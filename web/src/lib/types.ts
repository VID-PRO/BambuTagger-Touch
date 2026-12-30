export interface DeviceInfo {
  name: string;
  version: string;
  build: string;
  chip: string;
  mac: string;
  uptimeSec: number;
  heapFree: number;
  heapTotal: number;
  psramFree: number;
  psramTotal: number;
  flashUsed: number;
  flashTotal: number;
  webBuild: string;
}

export interface NetworkInfo {
  mode: 'sta' | 'ap' | 'offline';
  staConnected: boolean;
  ssid: string;
  ip: string;
  rssi: number;
  hostname: string;
  apActive: boolean;
  apSsid: string;
  apIp: string;
  stationConfigured: boolean;
}

export interface StorageBreakdown {
  fullDownload: number;
  catalog: number;
  tigerTag: number;
  dumps: number;
}

export interface StorageInfo {
  fatTotal: number;
  fatUsed: number;
  dumpCount: number;
  selectedDump: string;
  fullDownloadInstalled?: boolean;
  fullDownloadTags?: number;
  breakdown?: StorageBreakdown;
}

export type TagSource =
  | 'bambu'
  | 'tigertag'
  | 'openspool'
  | 'opentag3d'
  | 'spoolease'
  | 'unknown_ntag'
  | 'unknown';

export interface TagInfo {
  valid: boolean;
  uid: string;
  filamentType: string;
  detailedType: string;
  variantId: string;
  materialId: string;
  colorR: number;
  colorG: number;
  colorB: number;
  spoolWeight: number;
  diameter: number;
  minNozzleTemp: number;
  maxNozzleTemp: number;
  bedTemp: number;
  dryTemp: number;
  dryTime: number;
  filamentLength: number;
  tagSource: TagSource | string;
  tagUrl?: string;
  // TigerTag extended fields (TigerTag RFID Guide v2.x)
  signatureStatus?: string;
  tagKind?: string;
  productId?: number;
  idType?: number;
  typeLabel?: string;
  colorA?: number;
  color2R?: number;
  color2G?: number;
  color2B?: number;
  color3R?: number;
  color3G?: number;
  color3B?: number;
  tagIndex?: number;
  tagCount?: number;
  twinTimestamp?: number;
  transmissionDistanceRaw?: number;
  remainingWeight?: number;
  measureUnit?: string;
  customMessage?: string;
}

export interface TigerTagRuntimeStatus {
  syncing: boolean;
  state: number;
  message: string;
  loadedMask: number;
  loaded: Record<string, boolean>;
  counts: Record<string, number>;
  total: Record<string, number>;
}

export interface StatusResponse {
  meta: DeviceInfo;
  network: NetworkInfo;
  storage: StorageInfo;
  appState: string;
  lastTag: TagInfo;
  githubTokenSet: boolean;
  wifiPassSet: boolean;
  tigertag?: TigerTagRuntimeStatus;
}

export interface DisplayConfig {
  dimTimeoutMin: number;
  sleepTimeoutMin: number;
}

export type DisplayUpdate = DisplayConfig;

export interface ConfigResponse {
  wifi: {
    ssid: string;
    passSet: boolean;
    hostname: string;
    apSsid: string;
    apIp: string;
  };
  github: {
    tokenSet: boolean;
  };
  display: DisplayConfig;
}

export interface WifiUpdate {
  ssid: string;
  pass?: string;
}

export interface WifiNetwork {
  ssid: string;
  rssi: number;
  auth: number;
  channel: number;
}

export interface FileEntry {
  name: string;
  isDir: boolean;
  size: number;
  virtual?: boolean;
}

export interface FilesResponse {
  path: string;
  entries: FileEntry[];
}

export interface GitHubEntry {
  name: string;
  path: string;
  type: 'dir' | 'file';
}

export interface BambuManFile {
  path: string;
  size: number;
}

export interface BambuManCatalogEntry {
  m: string;
  t: string;
  c: string;
  u: string;
}

export interface ReleaseInfo {
  current: string;
  latest: string;
  update: boolean;
}

export interface ActionResult {
  ok: boolean;
  message?: string;
}
