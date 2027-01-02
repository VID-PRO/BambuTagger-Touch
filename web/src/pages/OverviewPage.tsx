import { ArrowRight, CloudDownload, Copy, Database, FolderOpen, Github, HardDrive, KeyRound, Nfc, RefreshCw, Settings, Wifi } from 'lucide-react';
import { PageHeader, PageLoading } from '../components/PageHeader';
import { TagDetails } from '../components/TagDetails';
import { StorageBreakdownBar, StorageBreakdownList } from '../components/StorageBreakdown';
import { Badge, Button, Callout, Card, MetaRow } from '../components/ui';
import { appStateLabel, formatBytes } from '../lib/format';
import { useTouch } from '../lib/store';

function StatTile({
  label,
  value,
  sub,
  tone,
}: {
  label: string;
  value: React.ReactNode;
  sub?: React.ReactNode;
  tone?: 'accent' | 'warning' | 'danger';
}) {
  return (
    <div className="stat-tile">
      <div className="stat-label">{label}</div>
      <div className={`stat-value ${tone ? `tone-text-${tone}` : ''}`}>{value}</div>
      {sub && <div className="stat-sub">{sub}</div>}
    </div>
  );
}

export function OverviewPage() {
  const k = useTouch();
  const s = k.status;
  if (!s) return <PageLoading />;

  const n = s.network;
  const m = s.meta;
  const st = s.storage;
  const addr = n.staConnected ? n.ip : n.apActive ? n.apIp || '192.168.4.1' : '';
  const fatPct = st.fatTotal > 0 ? Math.min(100, Math.round((st.fatUsed / st.fatTotal) * 100)) : 0;
  const tag = s.lastTag;
  const fullInstalled = Boolean(st.fullDownloadInstalled);
  const fullTags = Number(st.fullDownloadTags) || 0;
  const availableTags = st.dumpCount + (fullInstalled ? fullTags : 0);

  const copy = async (text: string, label: string) => {
    if (!text) return;
    try {
      await navigator.clipboard.writeText(text);
      k.toast(`${label} kopiert: ${text}`, 'ok');
    } catch {
      k.toast(`Kopieren nicht möglich – bitte manuell übernehmen: ${text}`, 'info');
    }
  };

  const statusBadge =
    k.mode === 'demo' ? (
      <Badge tone="warning" dot>Demo-Modus</Badge>
    ) : n.staConnected ? (
      <Badge tone="accent" dot>Online</Badge>
    ) : n.apActive ? (
      <Badge tone="warning" dot>Hotspot-Modus</Badge>
    ) : (
      <Badge tone="danger" dot>Offline</Badge>
    );

  return (
    <>
      <PageHeader
        eyebrow="ÜBERSICHT · NFC TAG-WERKZEUG"
        title={
          <>
            Dein Tag-Werkzeug. <span className="accent">Alles im Griff.</span>
          </>
        }
        lead="Lies, klone und beschreibe Bambu-Lab-Filament-Tags direkt auf dem Touch-Display oder bequem über die eingebettete Weboberfläche."
      />

      {!n.staConnected && n.apActive && (
        <Callout tone="info" title="Hotspot-Modus aktiv">
          Verbinde dein Gerät mit dem WLAN <strong>{n.apSsid || 'BambuTagger-TagBuddy'}</strong> (Passwort <code>bambu1234</code>) und öffne <code>http://{n.apIp || '192.168.4.1'}</code>. Unter{' '}
          <a className="inline-link" href="#/config">
            Konfiguration <ArrowRight size={13} />
          </a>{' '}
          richtest du dein Heim-WLAN ein.
        </Callout>
      )}

      <Card className="hero-status">
        <div className="hero-status-top">
          <div>
            <div className="eyebrow">TAGBUDDY</div>
            <h2 className="hero-name">BambuTagger-TagBuddy</h2>
            <div className="muted small">
              v{m.version} · {n.hostname}.local
            </div>
          </div>
          <div className="hero-status-right">
            {statusBadge}
            {addr && (
              <Button variant="outline" size="sm" icon={<Copy size={14} />} onClick={() => void copy(addr, 'Adresse')}>
                IP kopieren
              </Button>
            )}
          </div>
        </div>

        {s.appState !== 'MAIN_MENU' ? (
          <Callout tone="warning" title="Am Display läuft ein Vorgang">
            Aktueller Gerätezustand: <strong>{appStateLabel(s.appState)}</strong>. Warte, bis der Vorgang abgeschlossen ist, bevor du einen neuen Schreib- oder Lesevorgang startest.
          </Callout>
        ) : !n.staConnected && n.apActive ? (
          <Callout tone="info" title="Einrichtung über den Hotspot">
            Öffne die Weboberfläche unter <code>http://{n.apIp || '192.168.4.1'}</code> und trage auf der Konfigurationsseite dein 2,4-GHz-WLAN ein.
          </Callout>
        ) : (
          <Callout tone="success" title="TagBuddy ist bereit">
            {st.dumpCount > 0
              ? `${st.dumpCount} eigene Tag-Dumps liegen im FAT-Speicher.${fullInstalled ? ` Zusätzlich sind ${fullTags.toLocaleString('de-DE')} Tags im Full Download offline verfügbar.` : ''}`
              : fullInstalled
                ? `Full Download aktiv: ${fullTags.toLocaleString('de-DE')} Tags stehen offline zur Verfügung. Öffne die Lokale Bibliothek oder BambuMan, um sie zu durchsuchen.`
                : 'Noch keine Tag-Dumps auf dem Gerät. Lade eine .bin-Datei hoch oder durchsuche die GitHub- und BambuMan-Bibliotheken.'}
          </Callout>
        )}

        <div className="meta-grid">
          <MetaRow label="Hostname" value={`${n.hostname}.local`} mono />
          <MetaRow label="IP-Adresse" value={addr || '—'} mono />
          <MetaRow
            label="WLAN"
            value={n.staConnected ? `${n.ssid} · ${n.rssi} dBm` : n.apActive ? `Hotspot: ${n.apSsid}` : 'Nicht verbunden'}
          />
          <MetaRow label="Modus" value={n.staConnected ? 'Station (STA)' : n.apActive ? 'Hotspot (AP)' : 'Offline'} />
          <MetaRow
            label="Tag-Dumps"
            value={fullInstalled ? `${st.dumpCount} (+${fullTags.toLocaleString('de-DE')} offline)` : `${st.dumpCount}`}
          />
          <MetaRow label="Firmware" value={`v${m.version}`} />
        </div>
      </Card>

      <div className="stat-grid">
        <StatTile
          label={fullInstalled ? 'Verfügbare Tags' : 'Tag-Dumps'}
          value={fullInstalled ? availableTags.toLocaleString('de-DE') : st.dumpCount}
          sub={
            fullInstalled
              ? `${st.dumpCount.toLocaleString('de-DE')} eigene · ${fullTags.toLocaleString('de-DE')} Full Download`
              : st.dumpCount > 0
                ? 'im FAT-Speicher'
                : 'Noch keine Dateien'
          }
          tone={availableTags > 0 ? 'accent' : undefined}
        />
        <StatTile
          label="FAT-Speicher"
          value={formatBytes(st.fatUsed)}
          sub={`von ${formatBytes(st.fatTotal)} · ${fatPct} % belegt`}
          tone={fatPct > 90 ? 'warning' : undefined}
        />
        <StatTile
          label="Letzter Tag"
          value={tag.valid ? tag.filamentType || tag.uid : '—'}
          sub={tag.valid ? `${tag.detailedType || 'Tag gelesen'} · ${tag.uid}` : 'Noch kein Tag gelesen'}
          tone={tag.valid ? 'accent' : undefined}
        />
        <StatTile label="Gerätestatus" value={appStateLabel(s.appState)} sub="Aktueller Zustand am Display" />
      </div>

      <Card
        eyebrow="FAT-SPEICHER"
        title="Speicheraufschlüsselung"
        subtitle={`${formatBytes(st.fatUsed)} von ${formatBytes(st.fatTotal)} belegt · ${fatPct} %`}
      >
        <StorageBreakdownBar storage={st} />
        <div style={{ marginTop: 14 }}>
          <StorageBreakdownList storage={st} />
        </div>
        <p className="field-hint" style={{ marginTop: 10 }}>
          Interne Bibliotheks- und Cache-Dateien werden im Dateibrowser ausgeblendet; Full-Download-Daten lassen sich auf
          der BambuMan-Seite oder in der Lokalen Bibliothek gezielt entfernen.
        </p>
      </Card>

      <TagDetails tag={tag} />

      <Card
        eyebrow="SCHNELLZUGRIFF"
        title="Bibliotheken & Einstellungen"
        subtitle="Alle Funktionen des TagBuddy sind auch bequem über den Browser erreichbar."
      >
        <p className="card-text">
          Verwalte lokale Tag-Dumps auf dem FAT-Speicher, durchsuche die GitHub- und BambuMan-Bibliotheken, prüfe den Gerätezustand oder aktualisiere die Firmware direkt aus GitHub.
        </p>
        <div className="hero-actions">
          <a className="btn btn-primary btn-md" href="#/local">
            <FolderOpen size={16} />
            <span>Lokale Bibliothek</span>
          </a>
          <a className="btn btn-ghost btn-md" href="#/github">
            <Github size={16} />
            <span>GitHub-Bibliothek</span>
          </a>
          <a className="btn btn-ghost btn-md" href="#/bambuman">
            <Database size={16} />
            <span>BambuMan</span>
          </a>
          <a className="btn btn-ghost btn-md" href="#/firmware">
            <CloudDownload size={16} />
            <span>Firmware &amp; Update</span>
          </a>
          <a className="btn btn-ghost btn-md" href="#/config">
            <Settings size={16} />
            <span>Konfiguration</span>
          </a>
        </div>
        <div className="help-grid">
          <div className="help-item">
            <span className="help-icon"><Nfc size={16} /></span>
            <div>
              <strong>Direkt am Display</strong>
              <span className="muted small">Lesen, Klonen und Beschreiben funktionieren auch ohne Browser direkt über das Touchdisplay und den RC522-Reader.</span>
            </div>
          </div>
          <div className="help-item">
            <span className="help-icon"><HardDrive size={16} /></span>
            <div>
              <strong>Lokaler FAT-Speicher</strong>
              <span className="muted small">Tag-Dumps werden als 1024-Byte-<code>.bin</code>-Dateien gespeichert und können per Upload, GitHub oder BambuMan ergänzt werden.</span>
            </div>
          </div>
          <div className="help-item">
            <span className="help-icon"><KeyRound size={16} /></span>
            <div>
              <strong>GitHub-Token optional</strong>
              <span className="muted small">Ein persönlicher GitHub-Token erhöht das API-Limit für die Bibliothek und Firmware-Updates. Er bleibt lokal auf dem Gerät.</span>
            </div>
          </div>
        </div>
        <div className="hero-actions">
          <a className="inline-link" href="#/local">
            <FolderOpen size={13} /> Lokale Bibliothek öffnen
          </a>
          <a className="inline-link" href="#/system">
            <RefreshCw size={13} /> Gerätestatus prüfen
          </a>
        </div>
      </Card>
    </>
  );
}
