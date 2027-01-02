import { useCallback, useEffect, useState } from 'react';
import {
  Check,
  CloudDownload,
  Cpu,
  Database,
  Eye,
  FolderOpen,
  Github,
  Info,
  LayoutDashboard,
  Link2,
  Plug,
  Settings,
  TriangleAlert,
  X,
} from 'lucide-react';
import logoUrl from './assets/bambutagger.png';
import { ConnectionPill, TouchRail } from './components/TouchRail';
import { Button, Modal, TextField } from './components/ui';
import { useTouch } from './lib/store';
import { BambuManPage } from './pages/BambuManPage';
import { ConfigPage } from './pages/ConfigPage';
import { FirmwarePage } from './pages/FirmwarePage';
import { GithubPage } from './pages/GithubPage';
import { LocalPage } from './pages/LocalPage';
import { OverviewPage } from './pages/OverviewPage';
import { SystemPage } from './pages/SystemPage';

type Route = 'overview' | 'local' | 'github' | 'bambuman' | 'system' | 'firmware' | 'config';

const ROUTES: { id: Route; label: string; icon: React.ReactNode; hash: string }[] = [
  { id: 'overview', label: 'Übersicht', icon: <LayoutDashboard size={18} />, hash: '#/' },
  { id: 'local', label: 'Lokale Bibliothek', icon: <FolderOpen size={18} />, hash: '#/local' },
  { id: 'github', label: 'GitHub-Bibliothek', icon: <Github size={18} />, hash: '#/github' },
  { id: 'bambuman', label: 'BambuMan', icon: <Database size={18} />, hash: '#/bambuman' },
  { id: 'system', label: 'System', icon: <Cpu size={18} />, hash: '#/system' },
  { id: 'firmware', label: 'Firmware', icon: <CloudDownload size={18} />, hash: '#/firmware' },
  { id: 'config', label: 'Konfiguration', icon: <Settings size={18} />, hash: '#/config' },
];

function parseHash(): Route {
  const raw = window.location.hash.replace(/^#\/?/, '').split('?')[0].toLowerCase();
  if (raw === 'library' || raw === 'files' || raw === 'local-library') return 'local';
  if (raw === 'gh' || raw === 'github-library') return 'github';
  if (raw === 'bm' || raw === 'bambuman-library') return 'bambuman';
  if (raw === 'status' || raw === 'device') return 'system';
  if (raw === 'ota' || raw === 'update') return 'firmware';
  if (raw === 'wifi' || raw === 'network' || raw === 'settings') return 'config';
  const found = ROUTES.find((r) => r.id === raw);
  return found ? found.id : 'overview';
}

function useRoute(): Route {
  const [route, setRoute] = useState<Route>(() => parseHash());
  useEffect(() => {
    const onChange = () => {
      setRoute(parseHash());
      window.scrollTo({ top: 0, behavior: 'instant' as ScrollBehavior });
    };
    window.addEventListener('hashchange', onChange);
    return () => window.removeEventListener('hashchange', onChange);
  }, []);
  return route;
}

function Sidebar({ route, onConnect }: { route: Route; onConnect: () => void }) {
  const k = useTouch();
  const s = k.status;
  const addr = s ? (s.network.staConnected ? s.network.ip : s.network.apIp || '—') : '—';
  return (
    <aside className="sidebar">
      <a className="brand" href="#/">
        <img src={logoUrl} className="brand-logo" alt="BambuTagger Logo" />
        <span className="brand-copy">
          <span className="brand-name">BambuTagger</span>
          <span className="brand-sub">TAGBUDDY</span>
        </span>
      </a>

      <nav className="nav" aria-label="Hauptnavigation">
        {ROUTES.map((r) => (
          <a key={r.id} href={r.hash} className={`nav-item ${route === r.id ? 'is-active' : ''}`}>
            {r.icon}
            <span>{r.label}</span>
          </a>
        ))}
      </nav>

      <div className="sidebar-foot">
        <div className="device-card">
          <div className="device-card-top">
            <span className={`conn-dot ${k.mode === 'demo' ? 'is-demo' : k.connected ? 'is-on' : 'is-off'}`} />
            <span className="device-card-title">
              {k.mode === 'demo' ? 'Browser-Demo' : k.connected ? 'TagBuddy online' : 'TagBuddy getrennt'}
            </span>
          </div>
          {k.mode === 'demo' ? (
            <>
              <span className="device-card-sub">Simulation ohne Gerät</span>
              <Button variant="outline" size="sm" icon={<Link2 size={14} />} onClick={onConnect}>
                Gerät verbinden
              </Button>
            </>
          ) : (
            <>
              <span className="device-card-sub">
                v{s?.meta.version ?? '—'} · {addr}
              </span>
              {k.mode === 'remote' && (
                <Button variant="outline" size="sm" icon={<Link2 size={14} />} onClick={onConnect}>
                  Anderes Gerät
                </Button>
              )}
              <button type="button" className="link-btn subtle" onClick={() => k.switchToDemo()}>
                Demo-Modus testen
              </button>
            </>
          )}
        </div>
        <div className="sidebar-credit">
          by <a href="https://www.bambutagger.de" target="_blank" rel="noreferrer">BambuTagger</a>
        </div>
      </div>
    </aside>
  );
}

function ConnectModal({ open, onClose }: { open: boolean; onClose: () => void }) {
  const k = useTouch();
  const [url, setUrl] = useState('');
  const [busy, setBusy] = useState(false);

  useEffect(() => {
    if (open) {
      setUrl(k.mode === 'remote' && k.backend ? k.backend.baseUrl : 'http://BambuTagger-TagBuddy.local');
    }
  }, [open, k.mode, k.backend]);

  const connect = async () => {
    setBusy(true);
    try {
      const ok = await k.connectRemote(url);
      if (ok) onClose();
    } finally {
      setBusy(false);
    }
  };

  return (
    <Modal
      open={open}
      title="Mit einem TagBuddy verbinden"
      onClose={onClose}
      footer={
        <>
          <Button
            variant="ghost"
            onClick={() => {
              k.switchToDemo();
              onClose();
            }}
          >
            Demo-Modus verwenden
          </Button>
          <Button icon={<Plug size={16} />} onClick={() => void connect()} loading={busy}>
            Verbinden
          </Button>
        </>
      }
    >
      <p className="card-text">
        Öffne die Weboberfläche normalerweise direkt vom TagBuddy (<code>http://BambuTagger-TagBuddy.local</code> oder die IP-Adresse). Diese Demo-Oberfläche kann sich aber auch aus dem Browser mit einem Gerät im selben Netzwerk verbinden.
      </p>
      <TextField
        label="Adresse des TagBuddy"
        placeholder="http://192.168.1.76"
        value={url}
        onChange={(e) => setUrl(e.target.value)}
        onKeyDown={(e) => {
          if (e.key === 'Enter') void connect();
        }}
        hint="Der TagBuddy muss im selben Netzwerk erreichbar sein und die Web-API (CORS) freigeben – ist bei dieser Firmware der Fall."
        autoComplete="off"
        spellCheck={false}
      />
    </Modal>
  );
}

function ToastHost() {
  const k = useTouch();
  return (
    <div className="toast-host" aria-live="polite">
      {k.toasts.map((t) => (
        <div key={t.id} className={`toast toast-${t.kind}`}>
          <span className="toast-icon">
            {t.kind === 'ok' ? <Check size={16} /> : t.kind === 'error' ? <TriangleAlert size={16} /> : <Info size={16} />}
          </span>
          <span className="toast-text">{t.text}</span>
          <button type="button" className="toast-close" onClick={() => k.dismissToast(t.id)} aria-label="Schließen">
            <X size={14} />
          </button>
        </div>
      ))}
    </div>
  );
}

export default function App() {
  const k = useTouch();
  const route = useRoute();
  const [connectOpen, setConnectOpen] = useState(false);
  const [drawerOpen, setDrawerOpen] = useState(false);

  useEffect(() => {
    if (!drawerOpen) return;
    const onKey = (e: KeyboardEvent) => e.key === 'Escape' && setDrawerOpen(false);
    window.addEventListener('keydown', onKey);
    return () => window.removeEventListener('keydown', onKey);
  }, [drawerOpen]);

  const closeConnect = useCallback(() => setConnectOpen(false), []);

  if (!k.ready) {
    return (
      <div className="splash">
        <img src={logoUrl} className="splash-logo" alt="BambuTagger Logo" />
        <div className="splash-title">BambuTagger <span>TAGBUDDY</span></div>
        <div className="splash-sub">Verbinde mit deinem TagBuddy …</div>
        <div className="splash-bar"><i /></div>
      </div>
    );
  }

  if (!k.status || !k.config) {
    return (
      <div className="splash">
        <img src={logoUrl} className="splash-logo" alt="BambuTagger Logo" />
        <div className="splash-title">Keine Verbindung</div>
        <div className="splash-sub">{k.lastError || 'Das Gerät antwortet nicht.'}</div>
        <div className="inline-flex gap-sm">
          <Button onClick={() => location.reload()}>Neu laden</Button>
          <Button variant="ghost" onClick={() => k.switchToDemo()}>Demo-Modus</Button>
        </div>
      </div>
    );
  }

  const page =
    route === 'local' ? (
      <LocalPage />
    ) : route === 'github' ? (
      <GithubPage />
    ) : route === 'bambuman' ? (
      <BambuManPage />
    ) : route === 'system' ? (
      <SystemPage />
    ) : route === 'firmware' ? (
      <FirmwarePage />
    ) : route === 'config' ? (
      <ConfigPage />
    ) : (
      <OverviewPage />
    );

  const current = ROUTES.find((r) => r.id === route) ?? ROUTES[0];

  return (
    <div className="app">
      <Sidebar route={route} onConnect={() => setConnectOpen(true)} />

      <div className="main-col">
        <header className="mobile-bar">
          <a className="brand" href="#/">
            <img src={logoUrl} className="brand-logo" alt="BambuTagger Logo" />
            <span className="brand-copy">
              <span className="brand-name">BambuTagger</span>
              <span className="brand-sub">TAGBUDDY</span>
            </span>
          </a>
          <ConnectionPill />
        </header>

        <nav className="mobile-nav" aria-label="Navigation">
          {ROUTES.map((r) => (
            <a key={r.id} href={r.hash} className={`mobile-nav-item ${route === r.id ? 'is-active' : ''}`}>
              {r.icon}
              <span>{r.label}</span>
            </a>
          ))}
        </nav>

        {k.mode === 'demo' && (
          <div className="demo-banner">
            <span className="demo-banner-dot" />
            <span className="demo-banner-text">
              <strong>Demo-Modus:</strong> Simulation im Browser – kein Gerät verbunden.
            </span>
            <button type="button" className="demo-banner-btn" onClick={() => setConnectOpen(true)}>
              <Link2 size={14} /> Mit Gerät verbinden
            </button>
          </div>
        )}
        {k.mode !== 'demo' && !k.connected && (
          <div className="demo-banner is-offline">
            <span className="demo-banner-dot" />
            <span className="demo-banner-text">
              <strong>Verbindung unterbrochen:</strong> {k.lastError || 'Der TagBuddy antwortet nicht.'} Die Seite verbindet sich automatisch wieder.
            </span>
          </div>
        )}

        <div className="content-wrap">
          <main className="content" key={route} data-page={current.id}>
            {page}
          </main>
          <div className="preview-col">
            <div className="preview-sticky">
              <TouchRail />
            </div>
          </div>
        </div>

        <footer className="site-footer">
          <span>© 2026 BambuTagger · BambuTagger-TagBuddy v{k.status.meta.version}</span>
          <span className="footer-sep">·</span>
          <a href="https://www.bambutagger.de" target="_blank" rel="noreferrer">bambutagger.de</a>
          <span className="footer-sep">·</span>
          <span>Kein offizielles Produkt von Bambu Lab.</span>
        </footer>
      </div>

      <button type="button" className="preview-fab" onClick={() => setDrawerOpen(true)} aria-label="Status öffnen">
        <Eye size={20} />
        <span>Status</span>
      </button>

      {drawerOpen && (
        <div className="preview-drawer" role="dialog" aria-modal="true" onMouseDown={(e) => e.target === e.currentTarget && setDrawerOpen(false)}>
          <div className="preview-drawer-inner">
            <button type="button" className="icon-btn preview-drawer-close" onClick={() => setDrawerOpen(false)} aria-label="Status schließen">
              <X size={18} />
            </button>
            <TouchRail compact />
          </div>
        </div>
      )}

      <ConnectModal open={connectOpen} onClose={closeConnect} />
      <ToastHost />
    </div>
  );
}
