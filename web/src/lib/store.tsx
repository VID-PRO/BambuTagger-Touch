import React, { createContext, useCallback, useContext, useEffect, useMemo, useRef, useState } from 'react';
import { HttpBackend, probeDevice, type Backend } from './backend';
import { MockBackend } from './mock';
import type { ConfigResponse, StatusResponse } from './types';

const DEVICE_KEY = 'touch.remoteDevice';

export interface ToastItem {
  id: number;
  kind: 'ok' | 'error' | 'info';
  text: string;
}

interface TouchContextValue {
  ready: boolean;
  backend: Backend | null;
  mode: 'live' | 'remote' | 'demo';
  status: StatusResponse | null;
  config: ConfigResponse | null;
  connected: boolean;
  lastError: string | null;
  toasts: ToastItem[];
  toast(text: string, kind?: ToastItem['kind']): void;
  dismissToast(id: number): void;
  refresh(): Promise<void>;
  refreshConfig(): Promise<void>;
  connectRemote(url: string): Promise<boolean>;
  switchToDemo(): void;
}

const TouchContext = createContext<TouchContextValue | null>(null);

function errText(e: unknown): string {
  return e instanceof Error ? e.message : String(e);
}

export function TouchProvider({ children }: { children: React.ReactNode }) {
  const [backend, setBackend] = useState<Backend | null>(null);
  const [status, setStatus] = useState<StatusResponse | null>(null);
  const [config, setConfig] = useState<ConfigResponse | null>(null);
  const [connected, setConnected] = useState(true);
  const [lastError, setLastError] = useState<string | null>(null);
  const [ready, setReady] = useState(false);
  const [toasts, setToasts] = useState<ToastItem[]>([]);
  const failRef = useRef(0);
  const toastId = useRef(1);
  const backendRef = useRef<Backend | null>(null);
  backendRef.current = backend;

  const toast = useCallback((text: string, kind: ToastItem['kind'] = 'info') => {
    const id = toastId.current++;
    setToasts((t) => [...t.slice(-3), { id, kind, text }]);
    window.setTimeout(() => setToasts((t) => t.filter((x) => x.id !== id)), kind === 'error' ? 7000 : 4200);
  }, []);

  const dismissToast = useCallback((id: number) => {
    setToasts((t) => t.filter((x) => x.id !== id));
  }, []);

  // ---- backend detection -------------------------------------------------
  useEffect(() => {
    let cancelled = false;
    (async () => {
      const params = new URLSearchParams(window.location.search);
      const forcedDemo = params.get('demo') === '1';
      const paramDevice = params.get('device');
      try {
        if (paramDevice) localStorage.setItem(DEVICE_KEY, paramDevice);
        if (forcedDemo) localStorage.removeItem(DEVICE_KEY);
      } catch {
        /* ignore */
      }
      let saved: string | null = null;
      try {
        saved = localStorage.getItem(DEVICE_KEY);
      } catch {
        /* ignore */
      }
      const candidates: { base: string; kind: 'remote' | 'live' }[] = [];
      if (saved && !forcedDemo) candidates.push({ base: saved, kind: 'remote' });
      if (/^https?:$/.test(window.location.protocol) && !forcedDemo) candidates.push({ base: '', kind: 'live' });

      let found: Backend | null = null;
      for (const c of candidates) {
        if (c.base && c.base.replace(/\/+$/, '') === window.location.origin) continue;
        const meta = await probeDevice(c.base, c.kind === 'live' ? 2500 : 1600);
        if (meta) {
          found = new HttpBackend(c.base, c.kind);
          break;
        }
      }
      if (!found) found = new MockBackend();
      if (!cancelled) setBackend(found);
    })();
    return () => {
      cancelled = true;
    };
  }, []);

  // ---- initial load + polling --------------------------------------------
  useEffect(() => {
    if (!backend) return;
    let cancelled = false;
    failRef.current = 0;
    (async () => {
      try {
        const cfg = await backend.getConfig();
        if (!cancelled) setConfig(cfg);
      } catch (e) {
        if (!cancelled) setLastError(errText(e));
      }
      try {
        const st = await backend.getStatus();
        if (!cancelled) {
          setStatus(st);
          setConnected(true);
        }
      } catch (e) {
        if (!cancelled) setLastError(errText(e));
      }
      if (!cancelled) setReady(true);
    })();

    let stopped = false;
    let timer = 0;
    const tick = async () => {
      if (stopped) return;
      if (document.hidden) {
        timer = window.setTimeout(tick, 700);
        return;
      }
      try {
        const s = await backend.getStatus();
        if (stopped) return;
        failRef.current = 0;
        setStatus(s);
        setConnected(true);
        setLastError(null);
      } catch (e) {
        failRef.current++;
        if (failRef.current >= 2 && !stopped) {
          setConnected(false);
          setLastError(errText(e));
        }
      }
      if (!stopped) timer = window.setTimeout(tick, backend.kind === 'demo' ? 800 : 1000);
    };
    timer = window.setTimeout(tick, 300);
    const onVisible = () => {
      if (!document.hidden) {
        window.clearTimeout(timer);
        void tick();
      }
    };
    document.addEventListener('visibilitychange', onVisible);
    return () => {
      cancelled = true;
      stopped = true;
      window.clearTimeout(timer);
      document.removeEventListener('visibilitychange', onVisible);
    };
  }, [backend]);

  const refresh = useCallback(async () => {
    const b = backendRef.current;
    if (!b) return;
    try {
      const s = await b.getStatus();
      setStatus(s);
      setConnected(true);
      setLastError(null);
    } catch (e) {
      setLastError(errText(e));
    }
  }, []);

  const refreshConfig = useCallback(async () => {
    const b = backendRef.current;
    if (!b) return;
    try {
      const cfg = await b.getConfig();
      setConfig(cfg);
    } catch (e) {
      setLastError(errText(e));
    }
  }, []);

  const connectRemote = useCallback(
    async (url: string) => {
      const cleaned = url.trim().replace(/\/+$/, '');
      if (!/^https?:\/\//i.test(cleaned)) {
        toast('Bitte eine vollständige Adresse angeben, z. B. http://192.168.1.76', 'error');
        return false;
      }
      const meta = await probeDevice(cleaned, 2500);
      if (!meta) {
        toast(`Kein TagBuddy unter ${cleaned} erreichbar.`, 'error');
        return false;
      }
      try {
        localStorage.setItem(DEVICE_KEY, cleaned);
      } catch {
        /* ignore */
      }
      const b = new HttpBackend(cleaned, 'remote');
      setReady(false);
      setStatus(null);
      setBackend(b);
      toast(`Mit ${meta.name} unter ${cleaned} verbunden`, 'ok');
      return true;
    },
    [toast],
  );

  const switchToDemo = useCallback(() => {
    try {
      localStorage.removeItem(DEVICE_KEY);
    } catch {
      /* ignore */
    }
    (async () => {
      const mock = new MockBackend();
      setReady(false);
      setStatus(null);
      setBackend(mock);
    })();
  }, []);

  const value: TouchContextValue = useMemo(
    () => ({
      ready,
      backend,
      mode: backend?.kind ?? 'demo',
      status,
      config,
      connected,
      lastError,
      toasts,
      toast,
      dismissToast,
      refresh,
      refreshConfig,
      connectRemote,
      switchToDemo,
    }),
    [
      ready,
      backend,
      status,
      config,
      connected,
      lastError,
      toasts,
      toast,
      dismissToast,
      refresh,
      refreshConfig,
      connectRemote,
      switchToDemo,
    ],
  );

  return <TouchContext.Provider value={value}>{children}</TouchContext.Provider>;
}

export function useTouch(): TouchContextValue {
  const ctx = useContext(TouchContext);
  if (!ctx) throw new Error('useTouch must be used inside TouchProvider');
  return ctx;
}
