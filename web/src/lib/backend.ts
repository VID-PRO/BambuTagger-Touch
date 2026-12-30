import type {
  BambuManCatalogEntry,
  BambuManFile,
  ConfigResponse,
  DeviceInfo,
  DisplayUpdate,
  FilesResponse,
  GitHubEntry,
  ReleaseInfo,
  StatusResponse,
  WifiNetwork,
  WifiUpdate,
} from './types';

export interface Backend {
  kind: 'live' | 'remote' | 'demo';
  baseUrl: string;
  getStatus(): Promise<StatusResponse>;
  getConfig(): Promise<ConfigResponse>;
  updateWifi(update: WifiUpdate): Promise<{ success: boolean; message: string }>;
  updateDisplay(update: DisplayUpdate): Promise<{ success: boolean; message: string }>;
  updateToken(token: string): Promise<{ success: boolean; message: string }>;
  scanWifi(): Promise<WifiNetwork[]>;
  listFiles(dir: string): Promise<FilesResponse>;
  uploadFile(file: File): Promise<{ success: boolean; message: string }>;
  deletePath(name: string): Promise<{ success: boolean }>;
  deleteAll(): Promise<{ count: number }>;
  writeTag(path: string): Promise<{ ok: boolean; message: string }>;
  listGitHub(path: string): Promise<GitHubEntry[]>;
  downloadGitHub(path: string, name: string): Promise<{ success: boolean; message: string }>;
  listBambuMan(): Promise<BambuManFile[]>;
  getBambuManCatalog(): Promise<BambuManCatalogEntry[] | null>;
  syncBambuMan(): Promise<{ ok: boolean; count: number }>;
  fullDownloadBambuMan(): Promise<{ ok: boolean; count: number }>;
  removeFullDownloadBambuMan(): Promise<{ ok: boolean; removed: number; freed?: number }>;
  fetchBambuMan(
    uid: string,
    entry?: { m: string; t: string; c: string },
  ): Promise<{ ok: boolean; path?: string; size?: number; error?: string }>;
  checkRelease(): Promise<ReleaseInfo>;
  updateFromGithub(): Promise<{ ok: boolean; latest?: string }>;
  uploadFirmware(file: File, onProgress?: (pct: number) => void): Promise<{ size?: number }>;
  syncTigerTag(): Promise<{ ok: boolean; syncing?: boolean; message?: string }>;
  reboot(): Promise<void>;
}

export class ApiError extends Error {
  status: number;
  constructor(message: string, status = 0) {
    super(message);
    this.status = status;
  }
}

const FRIENDLY_MESSAGES: Record<string, string> = {
  'WiFi not connected': 'Keine WLAN-Verbindung.',
  'SSID cannot be empty': 'Bitte einen WLAN-Namen angeben.',
  'No WiFi': 'Keine WLAN-Verbindung.',
  'Not synced yet': 'Der Katalog wurde noch nicht synchronisiert.',
  'GitHub API error': 'GitHub-API nicht erreichbar.',
  'Could not fetch release info': 'Release-Informationen konnten nicht geladen werden.',
  'Open failed': 'Datei konnte nicht geöffnet werden.',
  'FFat open failed': 'Speichern im FAT-Speicher fehlgeschlagen.',
  'UID not found on bambuman.ee': 'UID auf bambuman.ee nicht gefunden.',
  'Blocked by Cloudflare (try with your browser)': 'Zugriff durch Cloudflare blockiert – bitte im Browser prüfen.',
  'uid param required (min 4 hex chars)': 'Bitte eine UID mit mindestens 4 Hex-Zeichen angeben.',
  'File not found or wrong size': 'Datei nicht gefunden oder ungültige Größe (1024 Bytes erwartet).',
  'Missing path/name': 'Pfad oder Dateiname fehlt.',
  'ZIP URL not found': 'Download-Quelle auf bambuman.ee nicht gefunden.',
  'Cannot write catalog': 'Katalog konnte nicht geschrieben werden.',
};

function friendly(raw: string): string {
  if (!raw) return raw;
  if (FRIENDLY_MESSAGES[raw]) return FRIENDLY_MESSAGES[raw];
  if (/^HTTP \d+$/.test(raw)) return `Server-Fehler (${raw})`;
  const badSize = /^(?:Bad size|Unexpected file size):\s*(.+)$/.exec(raw);
  if (badSize) return `Unerwartete Dateigröße (${badSize[1].trim()} Bytes) – 1024 Bytes erwartet.`;
  if (raw.startsWith('Incomplete write:')) return 'Datei konnte nicht vollständig gespeichert werden.';
  if (raw.startsWith('Incomplete:')) return 'Datei konnte nicht vollständig gespeichert werden.';
  const bmHttp = /^bambuman\.ee HTTP (\d+)$/.exec(raw);
  if (bmHttp) return `bambuman.ee antwortet mit einem Serverfehler (HTTP ${bmHttp[1]}).`;
  return raw;
}

async function httpJson<T>(base: string, path: string, init: RequestInit = {}, timeoutMs = 9000): Promise<T> {
  const ctrl = new AbortController();
  const timer = window.setTimeout(() => ctrl.abort(), timeoutMs);
  const isForm = typeof FormData !== 'undefined' && init.body instanceof FormData;
  const headers: Record<string, string> = { ...(init.headers as Record<string, string> | undefined) };
  if (typeof init.body === 'string' && !isForm && !headers['Content-Type']) headers['Content-Type'] = 'application/json';
  try {
    const res = await fetch(base + path, { ...init, headers, signal: ctrl.signal, cache: 'no-store' });
    const text = await res.text();
    let data: unknown = null;
    try {
      data = text ? JSON.parse(text) : null;
    } catch {
      /* not json */
    }
    if (!res.ok) {
      const raw =
        (data as { error?: string; message?: string } | null)?.error ||
        (data as { message?: string } | null)?.message ||
        `${res.status} ${res.statusText}`;
      throw new ApiError(friendly(raw), res.status);
    }
    return data as T;
  } catch (err) {
    if (err instanceof ApiError) throw err;
    if ((err as Error).name === 'AbortError') throw new ApiError('Zeitüberschreitung – Gerät antwortet nicht.');
    throw new ApiError(friendly((err as Error).message || 'Netzwerkfehler'));
  } finally {
    window.clearTimeout(timer);
  }
}

export async function probeDevice(base: string, timeoutMs = 1600): Promise<DeviceInfo | null> {
  try {
    return await httpJson<DeviceInfo>(base, '/api/meta', {}, timeoutMs);
  } catch {
    return null;
  }
}

export class HttpBackend implements Backend {
  kind: 'live' | 'remote';
  baseUrl: string;

  constructor(baseUrl: string, kind: 'live' | 'remote') {
    this.baseUrl = baseUrl.replace(/\/+$/, '');
    this.kind = kind;
  }

  getStatus() {
    return httpJson<StatusResponse>(this.baseUrl, '/api/status', {}, 5000);
  }
  getConfig() {
    return httpJson<ConfigResponse>(this.baseUrl, '/api/config');
  }
  updateWifi(update: WifiUpdate) {
    return httpJson<{ success: boolean; message: string }>(this.baseUrl, '/api/wifi', {
      method: 'POST',
      body: JSON.stringify(update),
    }, 20000);
  }
  updateDisplay(update: DisplayUpdate) {
    return httpJson<{ success: boolean; message: string }>(this.baseUrl, '/api/display', {
      method: 'POST',
      body: JSON.stringify(update),
    }, 8000);
  }
  updateToken(token: string) {
    return httpJson<{ success: boolean; message: string }>(this.baseUrl, '/api/token', {
      method: 'POST',
      body: JSON.stringify({ token }),
    }, 8000);
  }
  async scanWifi() {
    const raw = await httpJson<Array<{ ssid: string; rssi: number; auth?: number; channel?: number }>>(
      this.baseUrl,
      '/api/scan',
      {},
      25000,
    );
    return (raw || []).map((n) => ({
      ssid: n.ssid || '',
      rssi: Number(n.rssi) || 0,
      auth: Number(n.auth) || 0,
      channel: Number(n.channel) || 0,
    }));
  }
  async listFiles(dir: string) {
    const raw = await httpJson<FilesResponse>(this.baseUrl, `/api/files?dir=${encodeURIComponent(dir)}`);
    return {
      path: raw.path || dir,
      entries: (raw.entries || []).map((e) => ({
        name: e.name,
        isDir: Boolean(e.isDir),
        size: Number(e.size) || 0,
      })),
    };
  }
  uploadFile(file: File) {
    const form = new FormData();
    form.append('file', file, file.name);
    return httpJson<{ success: boolean; message: string }>(this.baseUrl, '/api/upload', {
      method: 'POST',
      body: form,
    }, 60000);
  }
  deletePath(name: string) {
    return httpJson<{ success: boolean }>(this.baseUrl, '/api/delete', {
      method: 'POST',
      body: JSON.stringify({ name }),
    });
  }
  async deleteAll() {
    const raw = await httpJson<{ ok?: boolean; count?: number }>(this.baseUrl, '/api/deleteall', { method: 'POST' }, 60000);
    return { count: Number(raw?.count) || 0 };
  }
  async writeTag(path: string) {
    try {
      const raw = await httpJson<{ ok: boolean; message?: string }>(this.baseUrl, '/api/writetag', {
        method: 'POST',
        body: JSON.stringify({ path }),
      }, 12000);
      return { ok: Boolean(raw.ok), message: raw.message || '' };
    } catch (err) {
      return { ok: false, message: err instanceof Error ? err.message : String(err) };
    }
  }
  async listGitHub(path: string) {
    const raw = await httpJson<Array<{ name: string; path: string; type: string }>>(
      this.baseUrl,
      `/api/list?path=${encodeURIComponent(path)}`,
      {},
      25000,
    );
    return (raw || []).map((e) => ({
      name: e.name || '',
      path: e.path || '',
      type: e.type === 'dir' ? 'dir' as const : 'file' as const,
    }));
  }
  downloadGitHub(path: string, name: string) {
    return httpJson<{ success: boolean; message: string }>(this.baseUrl, '/api/download', {
      method: 'POST',
      body: JSON.stringify({ path, name }),
    }, 60000);
  }
  async listBambuMan() {
    const raw = await httpJson<Array<{ path: string; size: number }>>(this.baseUrl, '/api/bm/list');
    return (raw || []).map((e) => ({ path: e.path || '', size: Number(e.size) || 0 }));
  }
  async getBambuManCatalog() {
    try {
      const raw = await httpJson<BambuManCatalogEntry[]>(this.baseUrl, '/api/bm/catalog', {}, 20000);
      return Array.isArray(raw) ? raw : [];
    } catch (err) {
      if (err instanceof ApiError && err.status === 404) return null;
      throw err;
    }
  }
  syncBambuMan() {
    return httpJson<{ ok: boolean; count: number }>(this.baseUrl, '/api/bm/sync/quick', { method: 'POST' }, 180000);
  }
  fullDownloadBambuMan() {
    return httpJson<{ ok: boolean; count: number }>(this.baseUrl, '/api/bm/sync', { method: 'POST' }, 900000);
  }
  removeFullDownloadBambuMan() {
    return httpJson<{ ok: boolean; removed: number; freed?: number }>(
      this.baseUrl,
      '/api/bm/full/remove',
      { method: 'POST' },
      60000,
    );
  }
  async fetchBambuMan(uid: string, entry?: { m: string; t: string; c: string }) {
    const params = new URLSearchParams({ uid });
    if (entry) {
      params.set('mat', entry.m);
      params.set('type', entry.t);
      params.set('color', entry.c);
    }
    try {
      const raw = await httpJson<{ ok: boolean; path?: string; size?: number; error?: string }>(
        this.baseUrl,
        `/api/bm/fetch?${params.toString()}`,
        {},
        30000,
      );
      return raw;
    } catch (err) {
      return { ok: false, error: err instanceof Error ? err.message : String(err) };
    }
  }
  async checkRelease(): Promise<ReleaseInfo> {
    const raw = await httpJson<{
      ok?: boolean;
      current?: string;
      latest?: string;
      update_available?: boolean;
      error?: string;
    }>(this.baseUrl, '/api/ota/check', {}, 25000);
    if (raw.ok === false) throw new ApiError(friendly(raw.error || 'GitHub-Release konnte nicht geprüft werden.'));
    return {
      current: raw.current || '',
      latest: raw.latest || raw.current || '',
      update: Boolean(raw.update_available),
    };
  }
  async updateFromGithub() {
    const raw = await httpJson<{ ok: boolean; error?: string }>(this.baseUrl, '/api/ota/update', { method: 'POST' }, 180000);
    if (raw.ok === false) throw new ApiError(friendly(raw.error || 'Update fehlgeschlagen.'));
    return { ok: true };
  }
  uploadFirmware(file: File, onProgress?: (pct: number) => void): Promise<{ size?: number }> {
    return new Promise((resolve, reject) => {
      const xhr = new XMLHttpRequest();
      xhr.open('POST', `${this.baseUrl}/api/ota/upload`);
      xhr.timeout = 180000;
      xhr.upload.onprogress = (e) => {
        if (e.lengthComputable && onProgress) onProgress(Math.round((e.loaded / e.total) * 100));
      };
      xhr.onload = () => {
        let data: { ok?: boolean; size?: number; error?: string } | null = null;
        try {
          data = xhr.responseText ? JSON.parse(xhr.responseText) : null;
        } catch {
          /* not json */
        }
        if (xhr.status >= 200 && xhr.status < 300 && data && data.ok !== false) {
          resolve({ size: data.size });
        } else {
          reject(new ApiError(friendly(data?.error || `${xhr.status} ${xhr.statusText}`), xhr.status));
        }
      };
      xhr.onerror = () => reject(new ApiError('Netzwerkfehler beim Firmware-Upload.'));
      xhr.ontimeout = () => reject(new ApiError('Zeitüberschreitung beim Firmware-Upload.'));
      const fd = new FormData();
      fd.append('firmware', file, file.name);
      xhr.send(fd);
    });
  }
  syncTigerTag() {
    return httpJson<{ ok: boolean; syncing?: boolean; message?: string }>(
      this.baseUrl,
      '/api/tigertag/sync',
      { method: 'POST', body: '{}' },
      8000,
    );
  }
  async reboot() {
    await httpJson(this.baseUrl, '/api/system/reboot', { method: 'POST' }, 4000);
  }
}
