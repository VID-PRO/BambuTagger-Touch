import { useEffect, useRef, useState } from 'react';
import { ExternalLink, KeyRound, Lock, Monitor, RefreshCw, Router, ShieldCheck, Trash2, Wifi, WifiOff } from 'lucide-react';
import { PageHeader, PageLoading } from '../components/PageHeader';
import { SignalBars } from '../components/SignalBars';
import { Badge, Button, Callout, Card, MetaRow, TextField } from '../components/ui';
import { authLabel } from '../lib/format';
import { useTouch } from '../lib/store';
import type { WifiNetwork } from '../lib/types';

type Feedback = { tone: 'success' | 'danger'; text: string } | null;

export function ConfigPage() {
  const k = useTouch();
  const s = k.status;
  const cfg = k.config;

  const [ssid, setSsid] = useState('');
  const [pass, setPass] = useState('');
  const [touched, setTouched] = useState(false);
  const [savingWifi, setSavingWifi] = useState(false);
  const [wifiFeedback, setWifiFeedback] = useState<Feedback>(null);
  const [scanning, setScanning] = useState(false);
  const [networks, setNetworks] = useState<WifiNetwork[] | null>(null);
  const [scanError, setScanError] = useState<string | null>(null);
  const passRef = useRef<HTMLInputElement>(null);

  const [tokenInput, setTokenInput] = useState('');
  const [tokenBusy, setTokenBusy] = useState(false);
  const [tokenFeedback, setTokenFeedback] = useState<Feedback>(null);

  const [dimMin, setDimMin] = useState(5);
  const [sleepMin, setSleepMin] = useState(10);
  const [savingDisplay, setSavingDisplay] = useState(false);
  const [displayFeedback, setDisplayFeedback] = useState<Feedback>(null);

  useEffect(() => {
    if (!cfg) return;
    setSsid(cfg.wifi.ssid || '');
    setTouched(false);
  }, [cfg?.wifi.ssid]);

  useEffect(() => {
    if (!cfg) return;
    setDimMin(cfg.display?.dimTimeoutMin ?? 5);
    setSleepMin(cfg.display?.sleepTimeoutMin ?? 10);
  }, [cfg?.display?.dimTimeoutMin, cfg?.display?.sleepTimeoutMin]);

  if (!s || !cfg) return <PageLoading />;

  const n = s.network;
  const tokenSet = s.githubTokenSet || cfg.github.tokenSet;
  const hostname = n.hostname || cfg.wifi.hostname || 'BambuTagger-TagBuddy';
  const ssidError = touched && !ssid.trim() ? 'Bitte einen WLAN-Namen (SSID) angeben.' : undefined;
  const canSaveWifi = Boolean(ssid.trim() && !savingWifi);

  const scan = async () => {
    if (!k.backend || scanning) return;
    setScanning(true);
    setScanError(null);
    try {
      const list = await k.backend.scanWifi();
      const filtered = (list || [])
        .filter((net) => (net.ssid || '').trim().length > 0)
        .sort((a, b) => b.rssi - a.rssi);
      setNetworks(filtered);
    } catch (e) {
      setScanError(e instanceof Error ? e.message : String(e));
    } finally {
      setScanning(false);
    }
  };

  const saveWifi = async () => {
    if (!k.backend || !canSaveWifi) {
      setTouched(true);
      return;
    }
    setTouched(true);
    if (!ssid.trim()) return;
    setSavingWifi(true);
    setWifiFeedback(null);
    try {
      const payload: Parameters<typeof k.backend.updateWifi>[0] = { ssid: ssid.trim() };
      if (pass.length > 0) payload.pass = pass;
      const res = await k.backend.updateWifi(payload);
      const message = res.message || (res.success ? 'WLAN gespeichert – Verbindung wird neu aufgebaut.' : 'WLAN konnte nicht gespeichert werden.');
      setWifiFeedback({ tone: res.success ? 'success' : 'danger', text: message });
      k.toast(message, res.success ? 'ok' : 'error');
      if (res.success) {
        setPass('');
        await k.refreshConfig();
        await k.refresh();
        window.setTimeout(() => {
          void k.refreshConfig();
          void k.refresh();
        }, 5000);
      }
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setWifiFeedback({ tone: 'danger', text: msg });
      k.toast(msg, 'error');
    } finally {
      setSavingWifi(false);
    }
  };

  const dimOptions = Array.from(new Set([0, 1, 2, 3, 5, 10, 15, 30, dimMin])).sort((a, b) => a - b);
  const sleepOptions = Array.from(new Set([0, 5, 10, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, sleepMin])).sort((a, b) => a - b);
  const minuteLabel = (m: number) => (m === 0 ? 'Nie' : `${m} Min`);

  const saveDisplay = async () => {
    if (!k.backend || savingDisplay) return;
    setSavingDisplay(true);
    setDisplayFeedback(null);
    try {
      const res = await k.backend.updateDisplay({ dimTimeoutMin: dimMin, sleepTimeoutMin: sleepMin });
      const message = res.message || (res.success ? 'Anzeige-Einstellungen gespeichert.' : 'Anzeige-Einstellungen konnten nicht gespeichert werden.');
      setDisplayFeedback({ tone: res.success ? 'success' : 'danger', text: message });
      k.toast(message, res.success ? 'ok' : 'error');
      if (res.success) await k.refreshConfig();
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setDisplayFeedback({ tone: 'danger', text: msg });
      k.toast(msg, 'error');
    } finally {
      setSavingDisplay(false);
    }
  };

  const saveToken = async (clear = false) => {
    if (!k.backend || tokenBusy) return;
    const value = clear ? '' : tokenInput.trim();
    if (!clear && !value) return;
    setTokenBusy(true);
    setTokenFeedback(null);
    try {
      const res = await k.backend.updateToken(value);
      const message = res.message || (clear ? 'GitHub-Token entfernt.' : 'GitHub-Token gespeichert.');
      setTokenFeedback({ tone: res.success ? 'success' : 'danger', text: message });
      k.toast(message, res.success ? 'ok' : 'error');
      if (res.success) {
        setTokenInput('');
        await k.refreshConfig();
        await k.refresh();
      }
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setTokenFeedback({ tone: 'danger', text: msg });
      k.toast(msg, 'error');
    } finally {
      setTokenBusy(false);
    }
  };

  return (
    <>
      <PageHeader
        eyebrow="KONFIGURATION · WLAN &amp; GITHUB"
        title={
          <>
            Verbunden. <span className="accent">Und bereit für Updates.</span>
          </>
        }
        lead="Verwalte die WLAN-Verbindung des TagBuddy und hinterlege optional einen GitHub-Token für höhere API-Limits beim Durchsuchen der Bibliotheken und bei Firmware-Updates."
      />

      <Card
        eyebrow="AKTUELLER STATUS"
        title={n.staConnected ? n.ssid || 'WLAN verbunden' : n.apActive ? 'Hotspot-Modus' : 'Kein WLAN verbunden'}
        action={
          n.staConnected ? (
            <Badge tone="accent" dot>WLAN verbunden</Badge>
          ) : n.apActive ? (
            <Badge tone="warning" dot>Hotspot aktiv</Badge>
          ) : (
            <Badge tone="danger" dot>Offline</Badge>
          )
        }
      >
        <div className="meta-grid">
          <MetaRow label="WLAN" value={n.staConnected ? n.ssid : '—'} />
          <MetaRow label="IP-Adresse" value={n.staConnected ? n.ip : '—'} mono />
          <MetaRow
            label="Signal"
            value={
              n.staConnected ? (
                <span className="inline-flex">
                  <SignalBars rssi={n.rssi} /> {n.rssi} dBm
                </span>
              ) : (
                '—'
              )
            }
          />
          <MetaRow
            label="Hostname"
            value={
              n.staConnected ? (
                <a className="inline-link" href={`http://${hostname}.local`} target="_blank" rel="noreferrer">
                  http://{hostname}.local <ExternalLink size={12} />
                </a>
              ) : (
                `${hostname}.local`
              )
            }
          />
          <MetaRow label="Hotspot" value={n.apActive ? `Aktiv · ${n.apSsid || cfg.wifi.apSsid}` : 'Inaktiv'} />
          <MetaRow label="Hotspot-IP" value={n.apActive ? n.apIp || '192.168.4.1' : '192.168.4.1'} mono />
          <MetaRow
            label="Modus"
            value={n.staConnected ? 'Nur WLAN (STA)' : n.apActive ? 'Nur Hotspot (AP)' : 'Offline'}
          />
          <MetaRow label="GitHub-Token" value={tokenSet ? 'Gesetzt' : 'Nicht gesetzt'} />
        </div>
        {!n.staConnected && n.apActive && (
          <Callout tone="info" title="So erreichst du den TagBuddy im Hotspot-Modus">
            Verbinde dein Gerät mit dem WLAN <strong>{n.apSsid || cfg.wifi.apSsid || 'BambuTagger-TagBuddy'}</strong> (Passwort <code>987654321</code>) und öffne <code>http://{n.apIp || '192.168.4.1'}</code> im Browser.
          </Callout>
        )}
      </Card>

      <div className="stack-col">
        <Card
          eyebrow="ANZEIGE &amp; SCREENSAVER"
          title="Display schonen"
          subtitle="Wie beim SpoolBuddy dimmt der TagBuddy das Backlight nach Inaktivität und schaltet es später ganz ab. Tippen weckt ihn wieder."
        >
          <div className="form-grid">
            <label className="field">
              <span className="field-label">Dimmen nach</span>
              <select className="input" value={dimMin} onChange={(e) => setDimMin(Number(e.target.value))}>
                {dimOptions.map((m) => (
                  <option key={m} value={m}>{minuteLabel(m)}</option>
                ))}
              </select>
              <span className="field-hint">Backlight auf 20 % – 0 = Nie.</span>
            </label>
            <label className="field">
              <span className="field-label">Schlafen nach</span>
              <select className="input" value={sleepMin} onChange={(e) => setSleepMin(Number(e.target.value))}>
                {sleepOptions.map((m) => (
                  <option key={m} value={m}>{minuteLabel(m)}</option>
                ))}
              </select>
              <span className="field-hint">Backlight aus – 0 = Nie.</span>
            </label>
          </div>
          <div className="hero-actions">
            <Button icon={<Monitor size={16} />} onClick={() => void saveDisplay()} loading={savingDisplay} disabled={savingDisplay}>
              Anzeige speichern
            </Button>
            <span className="muted small">Werte werden im NVS gespeichert und gelten sofort.</span>
          </div>
          {displayFeedback && (
            <Callout tone={displayFeedback.tone} title={displayFeedback.tone === 'success' ? 'Anzeige-Einstellungen gespeichert' : 'Anzeige-Einstellungen konnten nicht gespeichert werden'}>
              {displayFeedback.text}
            </Callout>
          )}
          <Callout tone="info" title="So arbeitet der Screensaver">
            Nach <strong>Dimmen nach</strong> wird das Display auf 20 % abgedunkelt, nach <strong>Schlafen nach</strong> schaltet die Hintergrundbeleuchtung komplett ab. Ein Tippen weckt den TagBuddy; der erste Tipp wird nur zum Aufwecken verwendet. Tag-Scans und laufende Schreib-/Update-Fortschritte wecken ihn ebenfalls.
          </Callout>
        </Card>

        <Card
          eyebrow="WLAN WECHSELN"
          title="Heimnetzwerk"
          subtitle="Wähle das 2,4-GHz-Netzwerk, in dem auch dein Rechner und die Bibliotheken erreichbar sind."
          action={
            <Button variant="outline" size="sm" icon={<RefreshCw size={14} />} onClick={() => void scan()} loading={scanning} disabled={savingWifi}>
              {scanning ? 'Suche …' : 'Netzwerke scannen'}
            </Button>
          }
        >
          {scanError && (
            <Callout tone="danger" title="WLAN-Scan fehlgeschlagen">
              {scanError}
            </Callout>
          )}
          {networks && (
            <div className="wifi-list">
              {networks.length === 0 && <span className="muted small">Keine Netzwerke gefunden. Versuche es erneut.</span>}
              {networks.map((net) => (
                <button
                  key={`${net.ssid}-${net.channel}`}
                  type="button"
                  className={`wifi-item ${ssid === net.ssid ? 'is-active' : ''}`}
                  onClick={() => {
                    setSsid(net.ssid);
                    if (net.auth !== 0) passRef.current?.focus();
                  }}
                >
                  <span className="wifi-item-icon">{net.auth === 0 ? <Wifi size={16} /> : <Lock size={15} />}</span>
                  <span className="wifi-item-copy">
                    <strong>{net.ssid}</strong>
                    <span className="muted small">
                      {authLabel(net.auth)}
                      {net.channel ? ` · Kanal ${net.channel}` : ''}
                    </span>
                  </span>
                  <span className="wifi-item-signal">
                    <SignalBars rssi={net.rssi} />
                    <span className="muted small">{net.rssi} dBm</span>
                  </span>
                </button>
              ))}
            </div>
          )}
          <div className="form-grid">
            <TextField
              label="Netzwerkname (SSID)"
              value={ssid}
              onChange={(e) => setSsid(e.target.value)}
              error={ssidError}
              placeholder="Name deines WLANs"
              autoComplete="off"
              spellCheck={false}
            />
            <TextField
              ref={passRef}
              label="WLAN-Passwort"
              type="password"
              value={pass}
              onChange={(e) => setPass(e.target.value)}
              placeholder={cfg.wifi.passSet ? '•••••••• (gespeichert)' : 'Passwort eingeben'}
              autoComplete="new-password"
              hint="Nur 2,4 GHz wird unterstützt. Leer lassen, um das gespeicherte Passwort zu behalten."
            />
          </div>
          <div className="hero-actions">
            <Button icon={<Wifi size={16} />} onClick={() => void saveWifi()} loading={savingWifi} disabled={!canSaveWifi}>
              Speichern &amp; verbinden
            </Button>
            <span className="muted small">Die Verbindung wird nach dem Speichern neu aufgebaut.</span>
          </div>
          {wifiFeedback && (
            <Callout tone={wifiFeedback.tone} title={wifiFeedback.tone === 'success' ? 'WLAN gespeichert' : 'WLAN konnte nicht gespeichert werden'}>
              {wifiFeedback.text}
            </Callout>
          )}
          <Callout tone="info" title="Neue Adresse nach dem Verbinden">
            Wenn sich der TagBuddy mit einem anderen WLAN verbindet, kann sich seine IP-Adresse ändern. Danach erreichst du ihn unter{' '}
            <code>http://{hostname}.local</code> oder der im Router angezeigten IP-Adresse.
          </Callout>
        </Card>

        <Card
          eyebrow="GITHUB-TOKEN"
          title="Optional: Persönlicher Access Token"
          subtitle="Erhöht das GitHub-API-Limit für die GitHub-Bibliothek und Firmware-Updates."
          action={<Badge tone={tokenSet ? 'accent' : 'neutral'} dot>{tokenSet ? 'Token gesetzt' : 'Kein Token'}</Badge>}
        >
          <TextField
            label="GitHub Personal Access Token"
            type="password"
            value={tokenInput}
            onChange={(e) => setTokenInput(e.target.value)}
            placeholder={tokenSet ? '•••••••• (gespeichert)' : 'ghp_… (optional)'}
            hint="Der Token wird nur lokal im NVS gespeichert und nie im Klartext an den Browser zurückgegeben."
            autoComplete="new-password"
            spellCheck={false}
          />
          <div className="hero-actions">
            <Button
              icon={<KeyRound size={16} />}
              onClick={() => void saveToken(false)}
              loading={tokenBusy}
              disabled={!tokenInput.trim() || tokenBusy}
            >
              Token speichern
            </Button>
            {tokenSet && (
              <Button
                variant="danger-ghost"
                icon={<Trash2 size={16} />}
                onClick={() => void saveToken(true)}
                loading={tokenBusy}
                disabled={tokenBusy}
              >
                Token entfernen
              </Button>
            )}
            <a className="inline-link" href="https://github.com/settings/tokens" target="_blank" rel="noreferrer">
              Token auf GitHub erstellen <ExternalLink size={12} />
            </a>
          </div>
          {tokenFeedback && (
            <Callout tone={tokenFeedback.tone} title={tokenFeedback.tone === 'success' ? 'GitHub-Token aktualisiert' : 'GitHub-Token konnte nicht gespeichert werden'}>
              {tokenFeedback.text}
            </Callout>
          )}
          {!tokenSet && (
            <Callout tone="info" title="Ohne Token funktioniert es auch">
              Die GitHub-Bibliothek und Firmware-Updates funktionieren auch ohne Token. Ein Token erhöht lediglich das API-Limit und vermeidet häufige Drosselung.
            </Callout>
          )}
          <div className="inline-flex gap-sm muted small">
            <ShieldCheck size={14} /> Der Token bleibt ausschließlich auf deinem TagBuddy gespeichert.
          </div>
        </Card>

        <Card
          eyebrow="HOTSPOT"
          title="Fallback-Access-Point"
          subtitle="Ohne erreichbares WLAN öffnet der TagBuddy beim Start einen eigenen Hotspot."
          action={<Badge tone={n.apActive ? 'accent' : 'neutral'} dot>{n.apActive ? 'Aktiv' : 'Inaktiv'}</Badge>}
        >
          <div className="meta-grid">
            <MetaRow label="Hotspot-Name (SSID)" value={n.apSsid || cfg.wifi.apSsid || 'BambuTagger-TagBuddy'} mono />
            <MetaRow label="Verschlüsselung" value="WPA2 (Passwort 987654321)" />
            <MetaRow label="Adresse" value="http://192.168.4.1" mono />
            <MetaRow label="Hostname" value={`${hostname}.local`} mono />
            <MetaRow label="Verhalten" value="Aktiv, wenn kein WLAN konfiguriert oder beim Start nicht erreichbar ist" />
          </div>
          <div className="ap-preview">
            <Router size={16} />
            <span>
              Hotspot: <strong>{n.apSsid || cfg.wifi.apSsid || 'BambuTagger-TagBuddy'}</strong> · Passwort <code>987654321</code> · IP <code>192.168.4.1</code> · {n.apActive ? 'aktuell aktiv' : 'als Fallback verfügbar'}
            </span>
          </div>
          <div className="inline-flex gap-sm muted small">
            {n.apActive ? <WifiOff size={14} /> : <Wifi size={14} />} Tipp: Bei Gastnetzwerken muss die Geräte-Kommunikation erlaubt sein, damit der TagBuddy GitHub und bambuman.ee erreicht.
          </div>
        </Card>
      </div>
    </>
  );
}
