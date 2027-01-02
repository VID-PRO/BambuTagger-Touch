import { ArrowLeftRight, Cpu, HardDrive, KeyRound, Nfc, Wifi, WifiOff } from 'lucide-react';
import { appStateLabel, formatBytes, formatUptime } from '../lib/format';
import { useTouch } from '../lib/store';
import { Badge, Spinner } from './ui';
import { SignalBars } from './SignalBars';

export function ConnectionPill() {
  const k = useTouch();
  if (k.mode === 'demo') return <Badge tone="warning" dot>DEMO-MODUS</Badge>;
  if (!k.connected) return <Badge tone="danger" dot>GETRENNT</Badge>;
  return <Badge tone="accent" dot>{k.mode === 'remote' ? 'REMOTE ONLINE' : 'TAGBUDDY ONLINE'}</Badge>;
}

/** Sticky right-hand live status rail (also used in the mobile drawer). */
export function TouchRail({ compact = false }: { compact?: boolean }) {
  const k = useTouch();
  const s = k.status;
  if (!s) {
    return (
      <aside className={`preview-card card ${compact ? 'is-compact' : ''}`} aria-label="TagBuddy-Status">
        <div className="preview-placeholder">
          <Spinner size={26} />
        </div>
      </aside>
    );
  }

  const n = s.network;
  const m = s.meta;
  const st = s.storage;
  const fullInstalled = Boolean(st.fullDownloadInstalled);
  const fullTags = Number(st.fullDownloadTags) || 0;
  const addr = n.staConnected ? n.ip : n.apActive ? n.apIp || '192.168.4.1' : '—';
  const fatPct = st.fatTotal > 0 ? Math.min(100, Math.round((st.fatUsed / st.fatTotal) * 100)) : 0;
  const ramPct = m.heapTotal > 0 ? Math.round((m.heapFree / m.heapTotal) * 100) : 0;

  return (
    <aside className={`preview-card card ${compact ? 'is-compact' : ''}`} aria-label="TagBuddy-Status">
      <header className="preview-head">
        <div>
          <div className="preview-kicker">LIVE-STATUS</div>
          <div className="preview-title">{compact ? 'Status' : 'TagBuddy-Status'}</div>
        </div>
        <ConnectionPill />
      </header>

      <div className="gw-flow" aria-label="Verbindungsweg">
        <div className={`gw-node ${s.appState === 'DUMP_WRITE' ? 'is-mid' : 'is-on'}`}>
          <span className="gw-node-icon"><Nfc size={18} /></span>
          <span className="gw-node-copy">
            <strong>NFC &amp; Tag</strong>
            <span>{appStateLabel(s.appState)}</span>
          </span>
        </div>
        <div className="gw-link-line" aria-hidden="true">
          <span className="gw-link-dot is-on" />
          <ArrowLeftRight size={14} />
          <span className="gw-link-dot is-on" />
        </div>
        <div className="gw-node is-on">
          <span className="gw-node-icon"><Cpu size={18} /></span>
          <span className="gw-node-copy">
            <strong>TagBuddy</strong>
            <span>{addr}</span>
          </span>
        </div>
      </div>

      <div className="gw-status-row">
        <div className="gw-status-tile">
          <span className="gw-tile-label">WLAN</span>
          {n.staConnected ? (
            <>
              <strong className="gw-tile-value">{n.ssid}</strong>
              <span className="gw-tile-sub">
                <SignalBars rssi={n.rssi} size="sm" /> {n.rssi} dBm
              </span>
            </>
          ) : (
            <>
              <strong className="gw-tile-value">{n.apActive ? 'Hotspot-Modus' : 'Getrennt'}</strong>
              <span className="gw-tile-sub">
                {n.apActive ? <Wifi size={13} /> : <WifiOff size={13} />} {n.apActive ? n.apSsid : 'Kein WLAN'}
              </span>
            </>
          )}
        </div>
        <div className="gw-status-tile">
          <span className="gw-tile-label">BIBLIOTHEK</span>
          <strong className={`gw-tile-value ${(st.dumpCount + (fullInstalled ? fullTags : 0)) > 0 ? 'tone-text-accent' : ''}`}>
            {fullInstalled ? `${(st.dumpCount + fullTags).toLocaleString('de-DE')} Tags` : `${st.dumpCount} Dumps`}
          </strong>
          <span className="gw-tile-sub">
            {fullInstalled
              ? `${st.dumpCount.toLocaleString('de-DE')} eigene · ${fullTags.toLocaleString('de-DE')} offline`
              : 'auf dem FAT-Speicher'}
          </span>
        </div>
      </div>

      <div className="preview-divider" />

      <div className="gw-service-list">
        <div className="gw-service-row">
          <span className="gw-service-icon"><HardDrive size={15} /></span>
          <span className="gw-service-copy">
            <strong>FAT-Speicher</strong>
            <span>{formatBytes(st.fatUsed)} von {formatBytes(st.fatTotal)}</span>
          </span>
          <Badge tone={fatPct > 90 ? 'warning' : 'neutral'}>{fatPct} %</Badge>
        </div>
        <div className="gw-service-row">
          <span className="gw-service-icon"><Cpu size={15} /></span>
          <span className="gw-service-copy">
            <strong>Arbeitsspeicher</strong>
            <span>{formatBytes(m.heapFree)} frei von {formatBytes(m.heapTotal)}</span>
          </span>
          <Badge tone={m.heapFree < 40000 ? 'warning' : 'neutral'}>{ramPct} % frei</Badge>
        </div>
        <div className="gw-service-row">
          <span className="gw-service-icon"><KeyRound size={15} /></span>
          <span className="gw-service-copy">
            <strong>GitHub-Token</strong>
            <span>{s.githubTokenSet ? 'Hinterlegt' : 'Nicht hinterlegt'}</span>
          </span>
          <Badge tone={s.githubTokenSet ? 'accent' : 'neutral'}>{s.githubTokenSet ? 'Aktiv' : 'Optional'}</Badge>
        </div>
      </div>

      <div className="preview-divider" />

      <div className="gw-mini-meta">
        <div>
          <span>Adresse</span>
          <strong className="mono">{addr}</strong>
        </div>
        <div>
          <span>Hostname</span>
          <strong className="mono">{n.hostname}.local</strong>
        </div>
        <div>
          <span>Firmware</span>
          <strong>v{m.version}</strong>
        </div>
        <div>
          <span>Laufzeit</span>
          <strong>{formatUptime(m.uptimeSec)}</strong>
        </div>
      </div>

      <p className="preview-note">
        {k.mode === 'demo'
          ? 'Live-Simulation im Browser. Über „Gerät verbinden“ spiegelst du ein echtes TagBuddy.'
          : 'Spiegelt den Zustand deines BambuTagger-TagBuddy in Echtzeit.'}
      </p>
    </aside>
  );
}
