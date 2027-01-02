import { useState } from 'react';
import { Cpu, HardDrive, RefreshCw, RotateCcw, Wifi } from 'lucide-react';
import { PageHeader, PageLoading } from '../components/PageHeader';
import { TagDetails } from '../components/TagDetails';
import { StorageBreakdownBar, StorageBreakdownList } from '../components/StorageBreakdown';
import { Badge, Button, Callout, Card, MetaRow, Modal, ProgressBar } from '../components/ui';
import { appStateLabel, formatBytes, formatUptime } from '../lib/format';
import { useTouch } from '../lib/store';

export function SystemPage() {
  const k = useTouch();
  const s = k.status;
  const [rebootOpen, setRebootOpen] = useState(false);
  const [rebootBusy, setRebootBusy] = useState(false);
  const [ttBusy, setTtBusy] = useState(false);

  if (!s) return <PageLoading />;

  const m = s.meta;
  const n = s.network;
  const st = s.storage;
  const tt = s.tigertag;

  const syncTigerTag = async () => {
    if (!k.backend || ttBusy) return;
    setTtBusy(true);
    try {
      const r = await k.backend.syncTigerTag();
      k.toast(r.message || (r.ok ? 'TigerTag-Aktualisierung gestartet' : 'TigerTag-Aktualisierung fehlgeschlagen'), r.ok ? 'info' : 'error');
      await k.refresh();
    } catch (e) {
      k.toast(e instanceof Error ? e.message : String(e), 'error');
    } finally {
      setTtBusy(false);
    }
  };
  const heapUsed = Math.max(0, m.heapTotal - m.heapFree);
  const psramUsed = Math.max(0, m.psramTotal - m.psramFree);
  const fatPct = st.fatTotal > 0 ? (st.fatUsed / st.fatTotal) * 100 : 0;

  const doReboot = async () => {
    if (!k.backend || rebootBusy) return;
    setRebootBusy(true);
    try {
      await k.backend.reboot();
      setRebootOpen(false);
      k.toast('Neustart wird durchgeführt …', 'info');
      window.setTimeout(() => void k.refresh(), 4000);
    } catch (e) {
      k.toast(e instanceof Error ? e.message : String(e), 'error');
    } finally {
      setRebootBusy(false);
    }
  };

  return (
    <>
      <PageHeader
        eyebrow="SYSTEM · GERÄT & DIAGNOSE"
        title={
          <>
            Aktuell. Transparent. <span className="accent">Immer erreichbar.</span>
          </>
        }
        lead="Geräteinfo, Speicherbelegung und aktueller Zustand des TagBuddy im Überblick – inklusive des zuletzt gelesenen RFID-Tags."
      />

      {s.appState !== 'MAIN_MENU' && (
        <Callout tone="warning" title="Am Display läuft ein Vorgang">
          Aktueller Gerätezustand: <strong>{appStateLabel(s.appState)}</strong>. Einige Aktionen sind erst nach Abschluss wieder verfügbar.
        </Callout>
      )}

      <div className="two-col">
        <Card eyebrow="SYSTEM" title="Gerät &amp; Version" action={<Badge tone="accent">v{m.version}</Badge>}>
          <div className="meta-grid">
            <MetaRow label="Gerät" value={m.name} />
            <MetaRow label="Firmware" value={`BambuTagger-TagBuddy ${m.version}`} />
            <MetaRow label="Build" value={m.build} mono />
            <MetaRow label="Prozessor" value={m.chip} />
            <MetaRow label="MAC-Adresse" value={m.mac} mono />
            <MetaRow label="Laufzeit" value={formatUptime(m.uptimeSec)} />
            <MetaRow label="Hostname" value={`${n.hostname}.local`} />
            <MetaRow label="Web-Build" value={m.webBuild || '—'} mono />
          </div>
        </Card>

        <Card eyebrow="RESSOURCEN" title="Speicher">
          <div className="res-list">
            <div className="res-row">
              <div className="res-head">
                <span><Cpu size={14} /> Interner RAM</span>
                <span className="mono small">{formatBytes(heapUsed)} / {formatBytes(m.heapTotal)}</span>
              </div>
              <ProgressBar value={heapUsed} max={m.heapTotal} tone={heapUsed / m.heapTotal > 0.85 ? 'warning' : 'accent'} />
            </div>
            <div className="res-row">
              <div className="res-head">
                <span><Cpu size={14} /> PSRAM</span>
                <span className="mono small">{formatBytes(psramUsed)} / {formatBytes(m.psramTotal)}</span>
              </div>
              <ProgressBar value={psramUsed} max={m.psramTotal} tone={psramUsed / m.psramTotal > 0.85 ? 'warning' : 'accent'} />
            </div>
            <div className="res-row">
              <div className="res-head">
                <span><HardDrive size={14} /> FAT-Speicher</span>
                <span className="mono small">{formatBytes(st.fatUsed)} / {formatBytes(st.fatTotal)}</span>
              </div>
              <ProgressBar value={st.fatUsed} max={st.fatTotal} tone={fatPct > 90 ? 'warning' : 'accent'} />
            </div>
          </div>
          <div className="meta-grid" style={{ marginTop: 16 }}>
            <MetaRow label="Tag-Dumps" value={`${st.dumpCount} Dateien`} />
            <MetaRow label="Belegung" value={`${Math.round(fatPct)} %`} />
          </div>
          <div style={{ marginTop: 16 }}>
            <StorageBreakdownBar storage={st} />
            <div style={{ marginTop: 12 }}>
              <StorageBreakdownList storage={st} />
            </div>
          </div>
        </Card>
      </div>

      <Card
        eyebrow="GERÄTEZUSTAND"
        title="Verbindung &amp; ausgewählter Dump"
        action={
          <div className="inline-flex gap-sm">
            <Badge tone={n.staConnected ? 'accent' : n.apActive ? 'warning' : 'danger'} dot>
              {n.staConnected ? 'WLAN verbunden' : n.apActive ? 'Hotspot aktiv' : 'Offline'}
            </Badge>
            <Button variant="outline" size="sm" icon={<RefreshCw size={14} />} onClick={() => void k.refresh()}>
              Aktualisieren
            </Button>
          </div>
        }
      >
        <div className="meta-grid">
          <MetaRow label="App-Status" value={appStateLabel(s.appState)} />
          <MetaRow label="Modus" value={n.staConnected ? 'Station (STA)' : n.apActive ? 'Hotspot (AP)' : 'Offline'} />
          <MetaRow label="WLAN" value={n.staConnected ? `${n.ssid} · ${n.rssi} dBm` : '—'} />
          <MetaRow label="IP-Adresse" value={n.staConnected ? n.ip : n.apActive ? n.apIp : '—'} mono />
          <MetaRow label="Ausgewählter Dump" value={st.selectedDump || '—'} mono />
          <MetaRow label="GitHub-Token" value={s.githubTokenSet ? 'Gesetzt' : 'Nicht gesetzt'} />
          <MetaRow label="WLAN-Passwort" value={s.wifiPassSet ? 'Gespeichert' : 'Nicht gesetzt'} />
          <MetaRow label="WLAN konfiguriert" value={n.stationConfigured ? 'Ja' : 'Nein'} />
        </div>
        <div className="hero-actions">
          <Button variant="outline" icon={<RotateCcw size={16} />} onClick={() => setRebootOpen(true)}>
            Gerät neu starten
          </Button>
          <a className="btn btn-ghost btn-md" href="#/firmware">
            <Wifi size={16} />
            <span>Firmware &amp; Update</span>
          </a>
          <a className="btn btn-ghost btn-md" href="#/local">
            <HardDrive size={16} />
            <span>Tag-Dumps verwalten</span>
          </a>
        </div>
      </Card>

      <Card
        eyebrow="TIGERTAG · ONLINE-DATENBANK"
        title="Tabellen & Signaturprüfung"
        action={
          <div className="inline-flex gap-sm">
            <Badge tone={tt?.loadedMask ? 'accent' : 'neutral'} dot>
              {tt?.syncing ? 'Synchronisiert…' : tt?.loadedMask ? 'Online-Cache aktiv' : 'Eingebettet'}
            </Badge>
            <Button variant="outline" size="sm" icon={<RefreshCw size={14} />} loading={ttBusy} disabled={!n.staConnected} onClick={() => void syncTigerTag()}>
              Online aktualisieren
            </Button>
          </div>
        }
      >
        <div className="meta-grid">
          <MetaRow label="Status" value={tt?.message || 'Eingebaute Tabellen (offline)'} />
          <MetaRow label="Quelle" value={n.staConnected ? 'api.tigertag.io (GitHub-Fallback)' : 'Keine WLAN-Verbindung'} />
          <MetaRow label="Marken" value={tt?.loaded?.brands ? `${tt.counts.brands} / ${tt.total.brands}` : String(tt?.total?.brands ?? 200)} />
          <MetaRow label="Materialien" value={tt?.loaded?.materials ? `${tt.counts.materials} / ${tt.total.materials}` : String(tt?.total?.materials ?? 117)} />
          <MetaRow label="Aspekte" value={tt?.loaded?.aspects ? `${tt.counts.aspects} / ${tt.total.aspects}` : String(tt?.total?.aspects ?? 25)} />
          <MetaRow label="Signaturprüfung" value="ECDSA-P256 · lokal geprüft (TigerTag+ Certified)" />
        </div>
        <p className="muted small">
          Die Referenztabellen werden stündlich nur bei Änderungen aktualisiert. Ohne WLAN bleiben die eingebetteten
          Tabellen und der letzte Cache aktiv; Signaturen werden immer lokal auf dem Gerät geprüft.
        </p>
      </Card>

      <TagDetails tag={s.lastTag} />

      <Modal
        open={rebootOpen}
        title="TagBuddy neu starten?"
        onClose={() => !rebootBusy && setRebootOpen(false)}
        footer={
          <>
            <Button variant="ghost" onClick={() => setRebootOpen(false)} disabled={rebootBusy}>
              Abbrechen
            </Button>
            <Button icon={<RotateCcw size={16} />} loading={rebootBusy} onClick={() => void doReboot()}>
              Jetzt neu starten
            </Button>
          </>
        }
      >
        <p>Das TagBuddy ist für einige Sekunden nicht erreichbar. Danach verbindet es sich automatisch wieder mit dem WLAN.</p>
        <p className="muted small">Gespeicherte WLAN-Daten, GitHub-Token und Tag-Dumps bleiben erhalten.</p>
      </Modal>
    </>
  );
}
