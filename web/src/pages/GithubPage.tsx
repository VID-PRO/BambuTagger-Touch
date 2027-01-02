import { useCallback, useEffect, useState } from 'react';
import { ChevronRight, Download, FileDigit, Folder, FolderOpen, Github, RefreshCw } from 'lucide-react';
import { PageHeader, PageLoading } from '../components/PageHeader';
import { Badge, Button, Callout, Card, Spinner } from '../components/ui';
import { useTouch } from '../lib/store';
import type { GitHubEntry } from '../lib/types';

export function GithubPage() {
  const k = useTouch();
  const backend = k.backend;
  const [path, setPath] = useState('');
  const [entries, setEntries] = useState<GitHubEntry[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  const [busyPath, setBusyPath] = useState<string | null>(null);
  const [feedback, setFeedback] = useState<{ tone: 'success' | 'danger'; text: string } | null>(null);

  const load = useCallback(
    async (dir: string, background = false) => {
      if (!backend) return;
      if (!background) setLoading(true);
      setError(null);
      try {
        const res = await backend.listGitHub(dir);
        const sorted = [...res].sort((a, b) => Number(b.type === 'dir') - Number(a.type === 'dir') || a.name.localeCompare(b.name));
        setEntries(sorted);
      } catch (e) {
        setError(e instanceof Error ? e.message : String(e));
      } finally {
        if (!background) setLoading(false);
      }
    },
    [backend],
  );

  useEffect(() => {
    if (!backend) return;
    setPath('');
  }, [backend]);

  useEffect(() => {
    if (!backend) return;
    let cancelled = false;
    setLoading(true);
    setError(null);
    setFeedback(null);
    backend
      .listGitHub(path)
      .then((res) => {
        if (cancelled) return;
        const sorted = [...res].sort((a, b) => Number(b.type === 'dir') - Number(a.type === 'dir') || a.name.localeCompare(b.name));
        setEntries(sorted);
      })
      .catch((e) => {
        if (!cancelled) setError(e instanceof Error ? e.message : String(e));
      })
      .finally(() => {
        if (!cancelled) setLoading(false);
      });
    return () => {
      cancelled = true;
    };
  }, [backend, path]);

  if (!k.status) return <PageLoading />;

  const parts = path ? path.split('/').filter(Boolean) : [];
  const navigate = (next: string) => {
    const clean = next.replace(/^\/+|\/+$/g, '');
    setPath(clean);
  };

  const download = async (entry: GitHubEntry) => {
    if (!backend || busyPath) return;
    setBusyPath(entry.path);
    setFeedback(null);
    try {
      const res = await backend.downloadGitHub(entry.path, entry.name);
      if (!res.success) {
        const msg = res.message || 'Download fehlgeschlagen.';
        setFeedback({ tone: 'danger', text: msg });
        k.toast(msg, 'error');
        return;
      }
      const text = res.message || `Dump „${entry.name}“ gespeichert.`;
      setFeedback({ tone: 'success', text });
      k.toast(text, 'ok');
      await k.refresh();
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setFeedback({ tone: 'danger', text: msg });
      k.toast(msg, 'error');
    } finally {
      setBusyPath(null);
    }
  };

  const staConnected = k.status.network.staConnected;
  const tokenSet = k.status.githubTokenSet;

  return (
    <>
      <PageHeader
        eyebrow="GITHUB-BIBLIOTHEK · RFID-TAG-ARCHIV"
        title={
          <>
            Über 900 Tags. <span className="accent">Direkt vom Repository.</span>
          </>
        }
        lead="Durchsuche die Bambu-Lab-RFID-Bibliothek auf GitHub direkt vom Gerät und lade passende Tag-Dumps in den lokalen FAT-Speicher."
      />

      {!staConnected && (
        <Callout tone="warning" title="Keine WLAN-Verbindung">
          Für die GitHub-Bibliothek muss der TagBuddy mit einem WLAN verbunden sein. Wechsle unter{' '}
          <a className="inline-link" href="#/config">
            Konfiguration
          </a>{' '}
          in dein Heimnetzwerk.
        </Callout>
      )}
      {!tokenSet && (
        <Callout tone="info" title="Optional: GitHub-Token hinterlegen">
          Ohne persönlichen GitHub-Token gelten niedrigere API-Limits. Unter{' '}
          <a className="inline-link" href="#/config">
            Konfiguration
          </a>{' '}
          kannst du einen Token speichern.
        </Callout>
      )}

      <Card
        eyebrow="REPOSITORY"
        title="Bambu-Lab-RFID-Library"
        subtitle="queengooborg/Bambu-Lab-RFID-Library · Dumps werden als 1024-Byte-.bin im FAT-Speicher gespeichert."
        action={
          <div className="inline-flex gap-sm">
            <Badge tone="neutral" dot>
              <Github size={12} /> GitHub
            </Badge>
            <Button
              variant="outline"
              size="sm"
              icon={<RefreshCw size={14} />}
              onClick={() => void load(path, true)}
              loading={loading && entries.length > 0}
            >
              Aktualisieren
            </Button>
          </div>
        }
      >
        <div className="breadcrumb-bar" aria-label="Repository-Pfad">
          <button type="button" className={`crumb-btn ${parts.length === 0 ? 'is-current' : ''}`} onClick={() => navigate('')}>
            <FolderOpen size={14} /> Repository
          </button>
          {parts.map((part, index) => {
            const next = parts.slice(0, index + 1).join('/');
            return (
              <span key={next} className="inline-flex gap-xs">
                <ChevronRight size={14} className="muted" />
                <button
                  type="button"
                  className={`crumb-btn ${index === parts.length - 1 ? 'is-current' : ''}`}
                  onClick={() => navigate(next)}
                >
                  {part}
                </button>
              </span>
            );
          })}
        </div>

        {feedback && (
          <Callout tone={feedback.tone} title={feedback.tone === 'success' ? 'Download abgeschlossen' : 'Download fehlgeschlagen'}>
            {feedback.text}{' '}
            {feedback.tone === 'success' && (
              <a className="inline-link" href="#/local">
                Zur lokalen Bibliothek
              </a>
            )}
          </Callout>
        )}

        {error && (
          <Callout tone="danger" title="Repository konnte nicht geladen werden">
            {error}
          </Callout>
        )}

        {loading ? (
          <div className="file-loading">
            <Spinner size={20} /> Lade Repository-Inhalt …
          </div>
        ) : error ? null : entries.length === 0 ? (
          <Callout tone="info" title="Keine Einträge gefunden">
            Dieser Ordner enthält keine passenden Ordner oder .bin-Dumps – oder die GitHub-API ist gerade nicht erreichbar. Prüfe die WLAN-Verbindung und versuche es erneut.
          </Callout>
        ) : (
          <div className="file-list">
            {entries.map((entry) => {
              const isDir = entry.type === 'dir';
              return (
                <div key={entry.path} className="file-row">
                  <span className={`file-icon ${isDir ? 'is-dir' : ''}`}>
                    {isDir ? <Folder size={18} /> : <FileDigit size={18} />}
                  </span>
                  <div className="file-copy">
                    <div className="file-name">{entry.name}</div>
                    <div className="file-meta">{isDir ? `Ordner · ${entry.path}` : `Tag-Dump · ${entry.path}`}</div>
                  </div>
                  {isDir ? (
                    <Button variant="outline" size="sm" icon={<FolderOpen size={14} />} onClick={() => navigate(entry.path)}>
                      Öffnen
                    </Button>
                  ) : (
                    <Button
                      variant="primary"
                      size="sm"
                      icon={<Download size={14} />}
                      loading={busyPath === entry.path}
                      disabled={Boolean(busyPath)}
                      onClick={() => void download(entry)}
                    >
                      Herunterladen
                    </Button>
                  )}
                </div>
              );
            })}
          </div>
        )}
      </Card>

      <Card eyebrow="TIPP" title="Schnell zum beschriebenen Tag" subtitle="Heruntergeladene GitHub-Dumps landen automatisch im lokalen FAT-Speicher.">
        <p className="card-text">
          Nach dem Download findest du die Datei unter{' '}
          <a className="inline-link" href="#/local">
            Lokale Bibliothek
          </a>{' '}
          und kannst sie dort direkt auf einen MIFARE-Tag schreiben. Die GitHub-Bibliothek benötigt eine aktive WLAN-Verbindung.
        </p>
      </Card>
    </>
  );
}
