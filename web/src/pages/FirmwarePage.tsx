import { useCallback, useEffect, useState } from 'react';
import { CloudDownload, Cpu, FileUp, Monitor, RefreshCw, ShieldAlert, ShieldCheck } from 'lucide-react';
import { PageHeader, PageLoading } from '../components/PageHeader';
import { Badge, Button, Callout, Card, MetaRow, ProgressBar } from '../components/ui';
import { formatUptime } from '../lib/format';
import { useTouch } from '../lib/store';
import type { ReleaseInfo } from '../lib/types';

const sleep = (ms: number) => new Promise<void>((r) => window.setTimeout(r, ms));

type GhPhase = 'idle' | 'checking' | 'starting' | 'installing' | 'done' | 'error';
type UpPhase = 'idle' | 'uploading' | 'installing' | 'done' | 'error';

export function FirmwarePage() {
  const k = useTouch();
  const s = k.status;

  const [release, setRelease] = useState<ReleaseInfo | null>(null);
  const [phase, setPhase] = useState<GhPhase>('idle');
  const [error, setError] = useState<string | null>(null);
  const [upFile, setUpFile] = useState<File | null>(null);
  const [upPhase, setUpPhase] = useState<UpPhase>('idle');
  const [upPct, setUpPct] = useState(0);
  const [upError, setUpError] = useState<string | null>(null);
  const [upDoneSize, setUpDoneSize] = useState<number | null>(null);

  const checkRelease = useCallback(
    async (silent = false) => {
      if (!k.backend) return;
      if (!silent) setError(null);
      setPhase((p) => (p === 'installing' || p === 'starting' ? p : 'checking'));
      try {
        const r = await k.backend.checkRelease();
        setRelease(r);
        setError(null);
        setPhase((p) => (p === 'installing' || p === 'starting' ? p : 'idle'));
      } catch (e) {
        setError(e instanceof Error ? e.message : String(e));
        setPhase((p) => (p === 'installing' || p === 'starting' ? p : 'error'));
      }
    },
    [k.backend],
  );

  useEffect(() => {
    void checkRelease(true);
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  if (!s) return <PageLoading />;

  const m = s.meta;
  const n = s.network;
  const busyGh = phase === 'starting' || phase === 'installing';
  const busyUp = upPhase === 'uploading' || upPhase === 'installing';
  const busy = busyGh || busyUp;

  const waitForDevice = async (minWaitMs: number): Promise<void> => {
    const backend = k.backend;
    if (!backend) throw new Error('Backend nicht bereit');
    const t0 = Date.now();
    let sawOffline = false;
    await sleep(1200);
    while (Date.now() - t0 < 120000) {
      try {
        const st = await backend.getStatus();
        if (sawOffline || k.mode === 'demo' || Date.now() - t0 > minWaitMs) break;
      } catch (e) {
        if (k.mode === 'demo') throw e;
        sawOffline = true;
      }
      await sleep(800);
    }
    if (Date.now() - t0 >= 120000) {
      throw new Error('Das TagBuddy hat sich nach dem Update nicht wieder gemeldet. Bitte Strom prüfen und die Seite neu laden.');
    }
    await k.refresh();
  };

  const installFromGithub = async () => {
    if (!k.backend) return;
    setError(null);
    setPhase('starting');
    try {
      await k.backend.updateFromGithub();
      setPhase('installing');
      await waitForDevice(k.mode === 'demo' ? 1600 : 6500);
      setPhase('done');
      setRelease((r) => (r ? { ...r, update: false } : r));
      k.toast('Firmware-Update von GitHub erfolgreich abgeschlossen', 'ok');
    } catch (e) {
      setError(e instanceof Error ? e.message : String(e));
      setPhase('error');
      void k.refresh();
    }
  };

  const installFromFile = async () => {
    if (!k.backend || !upFile || busyUp) return;
    if (!/\.bin$/i.test(upFile.name)) {
      setUpError('Bitte eine Firmware-Datei mit der Endung .bin auswählen.');
      setUpPhase('error');
      return;
    }
    setUpError(null);
    setUpDoneSize(null);
    setUpPct(0);
    setUpPhase('uploading');
    try {
      const res = await k.backend.uploadFirmware(upFile, (p) => setUpPct(p));
      setUpPct(100);
      setUpPhase('installing');
      await waitForDevice(k.mode === 'demo' ? 1600 : 6500);
      setUpDoneSize(res.size ?? upFile.size);
      setUpPhase('done');
      k.toast('Firmware-Update per Upload erfolgreich abgeschlossen', 'ok');
    } catch (e) {
      setUpError(e instanceof Error ? e.message : String(e));
      setUpPhase('error');
      void k.refresh();
    }
  };

  const statusText =
    phase === 'starting'
      ? 'Verbindung zu GitHub wird aufgebaut …'
      : phase === 'installing'
        ? 'Update wird geladen und geschrieben, TagBuddy startet neu …'
        : '';

  return (
    <>
      <PageHeader
        eyebrow="FIRMWARE · OTA & UPDATE"
        title={
          <>
            Aktuell bleiben. <span className="accent">Ohne USB-Kabel.</span>
          </>
        }
        lead="Prüfe das neueste GitHub-Release und installiere die Firmware direkt auf dem TagBuddy. Deine WLAN-, Token- und Tag-Daten bleiben dabei erhalten."
      />

      <div className="two-col">
        <Card eyebrow="GERÄT" title="Version &amp; Verbindung" action={<Badge tone="accent">v{m.version}</Badge>}>
          <div className="meta-grid">
            <MetaRow label="Firmware" value={`BambuTagger-TagBuddy ${m.version}`} />
            <MetaRow label="Build" value={m.build} mono />
            <MetaRow label="Hostname" value={`${n.hostname}.local`} />
            <MetaRow label="IP-Adresse" value={n.staConnected ? n.ip : n.apActive ? n.apIp : '—'} mono />
            <MetaRow label="Laufzeit" value={formatUptime(m.uptimeSec)} />
            <MetaRow label="Web-Build" value={m.webBuild || '—'} mono />
          </div>
        </Card>

        <Card eyebrow="UPDATE-HINWEIS" title="Sicher aktualisieren" subtitle="Beide Update-Wege nutzen dieselbe Firmware aus dem GitHub-Release.">
          <div className="help-grid">
            <div className="help-item">
              <span className="help-icon"><Monitor size={16} /></span>
              <div>
                <strong>Auch am Touchdisplay</strong>
                <span className="muted small">Über den Menüpunkt OTA Update lässt sich die Firmware ebenfalls direkt am Gerät aktualisieren.</span>
              </div>
            </div>
            <div className="help-item">
              <span className="help-icon"><ShieldCheck size={16} /></span>
              <div>
                <strong>Einstellungen bleiben</strong>
                <span className="muted small">WLAN-Zugang, GitHub-Token und Tag-Dumps im FAT-Speicher bleiben beim Update erhalten.</span>
              </div>
            </div>
            <div className="help-item">
              <span className="help-icon"><CloudDownload size={16} /></span>
              <div>
                <strong>Neustart inklusive</strong>
                <span className="muted small">Nach dem Schreiben startet das TagBuddy automatisch neu. Die Weboberfläche verbindet sich danach wieder selbstständig.</span>
              </div>
            </div>
          </div>
        </Card>
      </div>

      <Card
        eyebrow="GITHUB-RELEASE"
        title="Ein-Klick-Update"
        subtitle="Prüft das neueste Release auf GitHub und installiert die Firmware direkt auf dem TagBuddy."
        action={
          <Button
            variant="outline"
            size="sm"
            icon={<RefreshCw size={14} />}
            onClick={() => void checkRelease()}
            loading={phase === 'checking'}
            disabled={busy}
          >
            Erneut prüfen
          </Button>
        }
      >
        <div className="rel-row">
          <div className="rel-versions">
            <div className="rel-version">
              <span className="field-label">Installiert</span>
              <strong>v{m.version}</strong>
            </div>
            <div className="rel-version">
              <span className="field-label">Neuestes Release</span>
              <strong className="tone-text-accent">
                {release ? release.latest : phase === 'checking' ? 'Prüfe …' : '—'}
              </strong>
            </div>
            {release && phase !== 'checking' && (
              <Badge tone={release.update ? 'warning' : 'accent'} dot>
                {release.update ? 'Update verfügbar' : 'Aktuell'}
              </Badge>
            )}
          </div>
          {statusText && (
            <div className="ota-progress">
              <div className="slider-head">
                <span className="field-label">{statusText}</span>
                <span className="slider-value">Bitte warten</span>
              </div>
              <ProgressBar value={100} tone="accent" />
            </div>
          )}
          {error && (
            <Callout tone={phase === 'error' && release ? 'danger' : 'warning'} title={phase === 'error' && release ? 'Update fehlgeschlagen' : 'Release-Prüfung nicht möglich'}>
              {error}
            </Callout>
          )}
          {error && phase === 'error' && !release && (
            <Callout tone="warning" title="Kein GitHub-Zugriff">
              Prüfe die WLAN-Verbindung des TagBuddy und versuche es erneut. Die Firmware-Prüfung benötigt eine Internetverbindung.
            </Callout>
          )}
          {phase === 'done' && (
            <Callout tone="success" title="Update abgeschlossen">
              Das TagBuddy läuft mit der neuen Firmware. Deine Einstellungen bleiben erhalten.
            </Callout>
          )}
        </div>
        <div className="hero-actions">
          <Button
            icon={<CloudDownload size={16} />}
            onClick={() => void installFromGithub()}
            loading={busy}
            disabled={busy || !release || !release.update}
          >
            {busy ? 'Update läuft …' : release?.update ? `Version ${release.latest} installieren` : 'Kein Update verfügbar'}
          </Button>
          <span className="muted small">Nur mit verbundenem WLAN möglich. Ein Downgrade ist nicht vorgesehen.</span>
        </div>
        <div className="callout callout-info">
          <span className="callout-icon"><ShieldAlert size={16} /></span>
          <div className="callout-body">
            <div className="callout-text">
              Das Update wird von GitHub (<code>VID-PRO/BambuTagger-TagBuddy</code>) geladen, geprüft und in die freie OTA-Partition geschrieben. Das TagBuddy startet danach automatisch neu.
            </div>
          </div>
        </div>
      </Card>

      <Card
        eyebrow="LOKALE FIRMWARE"
        title="Firmware-Datei hochladen"
        subtitle="Spielt eine gebaute firmware.bin direkt über WLAN ein – ohne GitHub und ohne USB-Kabel."
        action={upPhase === 'done' ? <Badge tone="accent" dot>Aktualisiert</Badge> : undefined}
      >
        <div className="ota-file-row">
          <input
            className="ota-file-input"
            type="file"
            accept=".bin,application/octet-stream"
            disabled={busy}
            onChange={(e) => {
              setUpFile(e.target.files?.[0] ?? null);
              setUpError(null);
              setUpDoneSize(null);
              if (upPhase === 'done' || upPhase === 'error') {
                setUpPhase('idle');
                setUpPct(0);
              }
            }}
          />
          <Button
            icon={<FileUp size={16} />}
            onClick={() => void installFromFile()}
            loading={busyUp}
            disabled={busy || !upFile}
          >
            {busyUp ? (upPhase === 'uploading' ? `Upload läuft … ${upPct}%` : 'Update läuft …') : 'Firmware hochladen'}
          </Button>
        </div>
        {(upPhase === 'uploading' || upPhase === 'installing') && (
          <div className="ota-progress">
            <div className="slider-head">
              <span className="field-label">
                {upPhase === 'uploading'
                  ? `Firmware wird übertragen … ${upPct}%`
                  : 'Firmware wird geschrieben, TagBuddy startet neu …'}
              </span>
              <span className="slider-value">{upPct}%</span>
            </div>
            <ProgressBar value={upPct} tone="accent" />
          </div>
        )}
        {upError && (
          <Callout tone="danger" title="Update fehlgeschlagen">{upError}</Callout>
        )}
        {upPhase === 'done' && (
          <Callout tone="success" title="Update abgeschlossen">
            Die Firmware{upDoneSize ? ` (${Math.max(1, Math.round(upDoneSize / 1024))} KB)` : ''} wurde geschrieben und das TagBuddy ist neu gestartet. WLAN, Token und Tag-Dumps bleiben erhalten.
          </Callout>
        )}
        <div className="callout callout-info" style={{ marginBottom: 0 }}>
          <span className="callout-icon"><ShieldCheck size={16} /></span>
          <div className="callout-body">
            <div className="callout-text">
              Die Datei wird per <code>POST /api/ota/upload</code> an das TagBuddy übertragen und in die freie OTA-Partition geschrieben. Der Fortschritt erscheint auch auf dem Touchdisplay.
            </div>
          </div>
        </div>
      </Card>
    </>
  );
}
