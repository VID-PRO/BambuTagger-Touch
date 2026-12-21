export function formatBytes(bytes: number): string {
  if (!Number.isFinite(bytes) || bytes <= 0) return '0 B';
  if (bytes < 1024) return `${bytes} B`;
  if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
  return `${(bytes / (1024 * 1024)).toFixed(2)} MB`;
}

export function formatUptime(sec: number): string {
  const s = Math.max(0, Math.floor(sec));
  const d = Math.floor(s / 86400);
  const h = Math.floor((s % 86400) / 3600);
  const m = Math.floor((s % 3600) / 60);
  if (d > 0) return `${d} T ${h} Std`;
  if (h > 0) return `${h} Std ${m} Min`;
  return `${m} Min ${s % 60} Sek`;
}

export function signalLevel(rssi: number): number {
  return rssi >= -55 ? 4 : rssi >= -67 ? 3 : rssi >= -78 ? 2 : rssi >= -90 ? 1 : 0;
}

export function authLabel(auth: number): string {
  if (auth === 0) return 'Offen';
  if (auth >= 4) return 'WPA2/WPA3';
  if (auth === 3) return 'WPA2';
  return 'Verschlüsselt';
}

export function colorHex(r: number, g: number, b: number): string {
  const h = (n: number) => Math.max(0, Math.min(255, Math.round(n))).toString(16).padStart(2, '0').toUpperCase();
  return `#${h(r)}${h(g)}${h(b)}`;
}

const APP_STATES: Record<string, string> = {
  MAIN_MENU: 'Bereit',
  LIBRARY_MENU: 'Bibliothek',
  READ_TAG: 'Tag lesen',
  SHOW_TAG: 'Tag anzeigen',
  CLONE_SRC: 'Klonen: Quelle',
  CLONE_TGT: 'Klonen: Ziel',
  DUMP_SELECT: 'Dump auswählen',
  DUMP_WRITE: 'Tag wird beschrieben',
  WIFI_INFO: 'System',
  GH_BROWSE: 'GitHub-Bibliothek',
  GH_DOWNLOAD: 'GitHub-Download',
  BM_BROWSE: 'BambuMan',
  BM_DOWNLOAD: 'BambuMan-Download',
  BM_CAT_BROWSE: 'BambuMan-Katalog',
  OTA_UPDATE: 'Firmware-Update',
};

export function appStateLabel(state: string): string {
  return APP_STATES[(state || '').toUpperCase()] || state || 'Unbekannt';
}

const TAG_SOURCES: Record<string, string> = {
  bambu: 'Bambu Lab (MIFARE)',
  tigertag: 'TigerTag',
  openspool: 'OpenSpool',
  opentag3d: 'OpenTag3D',
  spoolease: 'SpoolEase',
  unknown_ntag: 'Unbekannter NTAG',
  unknown: 'Unbekannt',
};

export function tagSourceLabel(source: string): string {
  return TAG_SOURCES[(source || '').toLowerCase()] || source || 'Unbekannt';
}

/** TigerTag catalogue product id: 0xFFFFFFFF means standard TigerTag. */
export function formatTigerTagProductId(productId?: number): string | null {
  if (productId === undefined || productId === null || (productId >>> 0) === 0xFFFFFFFF) return null;
  return `0x${(productId >>> 0).toString(16).toUpperCase().padStart(8, '0')}`;
}

/** TigerTag twin tag timestamp: seconds since 2000-01-01 UTC. */
export function formatTigerTagDate(timestamp?: number): string | null {
  if (!timestamp || timestamp <= 0) return null;
  const d = new Date(Date.UTC(2000, 0, 1) + timestamp * 1000);
  return Number.isNaN(d.getTime()) ? null : d.toISOString().slice(0, 10);
}

export function formatTransmissionDistance(raw?: number): string | null {
  if (!raw) return null;
  return (raw / 10).toFixed(1);
}

export function signatureStatusLabel(status?: string): string {
  switch ((status || '').toLowerCase()) {
    case 'valid':
      return 'Gültig (TigerTag+ Certified)';
    case 'invalid':
      return 'Ungültig';
    case 'unverified':
      return 'Nicht prüfbar';
    default:
      return 'Nicht signiert';
  }
}

export function filenameFromPath(path: string): string {
  const p = path.replace(/\/+$/, '');
  const i = p.lastIndexOf('/');
  return i >= 0 ? p.slice(i + 1) : p;
}

export function parentPath(path: string): string {
  const p = path.replace(/\/+$/, '');
  const i = p.lastIndexOf('/');
  return i > 0 ? p.slice(0, i) : '/';
}
