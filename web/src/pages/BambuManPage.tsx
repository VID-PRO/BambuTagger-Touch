import { useCallback, useEffect, useMemo, useState } from 'react';
import { Database, Download, FileDigit, PenLine, RefreshCw, Search, Trash2 } from 'lucide-react';
import { PageHeader, PageLoading } from '../components/PageHeader';
import { WriteTagModal } from '../components/WriteTagModal';
import { Badge, Button, Callout, Card, Modal, Spinner, TextField } from '../components/ui';
import { filenameFromPath, formatBytes } from '../lib/format';
import { useTouch } from '../lib/store';
import type { BambuManCatalogEntry, BambuManFile } from '../lib/types';

const sleep = (ms: number) => new Promise<void>((r) => window.setTimeout(r, ms));

export function BambuManPage() {
  const k = useTouch();
  const backend = k.backend;

  const [catalog, setCatalog] = useState<BambuManCatalogEntry[] | null | undefined>(undefined);
  const [catalogLoading, setCatalogLoading] = useState(true);
  const [catalogError, setCatalogError] = useState<string | null>(null);
  const [bmFiles, setBmFiles] = useState<BambuManFile[]>([]);
  const [filesLoading, setFilesLoading] = useState(true);

  const [syncBusy, setSyncBusy] = useState(false);
  const [syncError, setSyncError] = useState<string | null>(null);
  const [syncMessage, setSyncMessage] = useState<string | null>(null);
  const [fullBusy, setFullBusy] = useState(false);
  const [fullError, setFullError] = useState<string | null>(null);
  const [fullMessage, setFullMessage] = useState<string | null>(null);
  const [removeBusy, setRemoveBusy] = useState(false);
  const [removeOpen, setRemoveOpen] = useState(false);
  const [removeError, setRemoveError] = useState<string | null>(null);
  const [removeMessage, setRemoveMessage] = useState<string | null>(null);

  const [filterMat, setFilterMat] = useState('');
  const [filterName, setFilterName] = useState('');
  const [visibleLimit, setVisibleLimit] = useState(100);
  const [busyUid, setBusyUid] = useState<string | null>(null);
  const [resultMessage, setResultMessage] = useState<{ tone: 'success' | 'danger'; text: string } | null>(null);

  const [fetchUid, setFetchUid] = useState('');
  const [fetchBusy, setFetchBusy] = useState(false);
  const [fetchError, setFetchError] = useState<string | null>(null);
  const [fetchMessage, setFetchMessage] = useState<string | null>(null);

  const [deleteTarget, setDeleteTarget] = useState<BambuManFile | null>(null);
  const [deleting, setDeleting] = useState(false);
  const [writeTarget, setWriteTarget] = useState<BambuManFile | null>(null);

  const loadCatalog = useCallback(
    async (background = false) => {
      if (!backend) return;
      if (!background) setCatalogLoading(true);
      setCatalogError(null);
      try {
        const res = await backend.getBambuManCatalog();
        setCatalog(res);
      } catch (e) {
        setCatalogError(e instanceof Error ? e.message : String(e));
      } finally {
        if (!background) setCatalogLoading(false);
      }
    },
    [backend],
  );

  const loadFiles = useCallback(
    async (background = false) => {
      if (!backend) return;
      if (!background) setFilesLoading(true);
      try {
        const res = await backend.listBambuMan();
        setBmFiles([...res].sort((a, b) => a.path.localeCompare(b.path)));
      } catch {
        /* handled by the list recovery on next load */
      } finally {
        if (!background) setFilesLoading(false);
      }
    },
    [backend],
  );

  useEffect(() => {
    if (!backend) return;
    setCatalog(undefined);
    setBmFiles([]);
    void loadCatalog();
    void loadFiles();
  }, [backend, loadCatalog, loadFiles]);

  const materials = useMemo(
    () => (catalog ? Array.from(new Set(catalog.map((e) => e.m))).sort() : []),
    [catalog],
  );

  const filtered = useMemo(() => {
    if (!catalog) return [];
    const q = filterName.toLowerCase().trim();
    return catalog.filter((e) => {
      if (filterMat && e.m !== filterMat) return false;
      if (!q) return true;
      return e.t.toLowerCase().includes(q) || e.c.toLowerCase().includes(q) || e.u.toLowerCase().includes(q);
    });
  }, [catalog, filterMat, filterName]);

  useEffect(() => {
    setVisibleLimit(100);
  }, [filterMat, filterName, catalog]);

  if (!k.status) return <PageLoading />;

  const syncCatalog = async () => {
    if (!backend || syncBusy) return;
    setSyncBusy(true);
    setSyncError(null);
    setSyncMessage(null);
    try {
      const res = await backend.syncBambuMan();
      const text = `Katalog synchronisiert: ${res.count} Tags von bambuman.ee geladen.`;
      setSyncMessage(text);
      k.toast(text, 'ok');
      await Promise.all([loadCatalog(true), loadFiles(true), k.refresh()]);
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setSyncError(msg);
      k.toast(msg, 'error');
    } finally {
      setSyncBusy(false);
    }
  };

  const fullDownload = async () => {
    if (!backend || fullBusy) return;
    setFullBusy(true);
    setFullError(null);
    setFullMessage(null);
    try {
      const res = await backend.fullDownloadBambuMan();
      const text = `Full Download abgeschlossen: ${res.count} Tags offline gespeichert.`;
      setFullMessage(text);
      k.toast(text, 'ok');
      await Promise.all([loadCatalog(true), loadFiles(true), k.refresh()]);
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setFullError(msg);
      k.toast(msg, 'error');
    } finally {
      setFullBusy(false);
    }
  };

  const removeFullDownload = async () => {
    if (!backend || removeBusy) return;
    setRemoveBusy(true);
    setRemoveError(null);
    setRemoveMessage(null);
    try {
      const res = await backend.removeFullDownloadBambuMan();
      setRemoveOpen(false);
      const text = `Full Download entfernt: ${res.removed} Dateien gelöscht, ${formatBytes(res.freed || 0)} freigegeben.`;
      setRemoveMessage(text);
      k.toast(text, 'ok');
      await Promise.all([loadFiles(true), k.refresh()]);
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setRemoveError(msg);
      k.toast(msg, 'error');
    } finally {
      setRemoveBusy(false);
    }
  };

  const downloadEntry = async (entry: BambuManCatalogEntry) => {
    if (!backend || busyUid) return;
    setBusyUid(entry.u);
    setResultMessage(null);
    try {
      const res = await backend.fetchBambuMan(entry.u, { m: entry.m, t: entry.t, c: entry.c });
      if (!res.ok) {
        const msg = res.error || 'Download von bambuman.ee fehlgeschlagen.';
        setResultMessage({ tone: 'danger', text: msg });
        k.toast(msg, 'error');
        return;
      }
      const text = `Tag ${entry.u} gespeichert als ${res.path}.`;
      setResultMessage({ tone: 'success', text });
      k.toast(text, 'ok');
      await Promise.all([loadFiles(true), k.refresh()]);
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setResultMessage({ tone: 'danger', text: msg });
      k.toast(msg, 'error');
    } finally {
      setBusyUid(null);
    }
  };

  const fetchByUid = async () => {
    if (!backend || fetchBusy) return;
    setFetchError(null);
    setFetchMessage(null);
    const uid = fetchUid.trim().toUpperCase();
    if (!/^[0-9A-F]{4,16}$/.test(uid)) {
      setFetchError('Bitte eine gültige Hex-UID mit mindestens 4 Zeichen angeben (z. B. 9510C2A3).');
      return;
    }
    setFetchBusy(true);
    try {
      const res = await backend.fetchBambuMan(uid);
      if (!res.ok) {
        setFetchError(res.error || 'Download von bambuman.ee fehlgeschlagen.');
        k.toast(res.error || 'Download fehlgeschlagen.', 'error');
        return;
      }
      const text = `Gespeichert als ${res.path} (${formatBytes(res.size || 1024)}).`;
      setFetchMessage(text);
      k.toast(text, 'ok');
      await Promise.all([loadFiles(true), k.refresh()]);
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setFetchError(msg);
      k.toast(msg, 'error');
    } finally {
      setFetchBusy(false);
    }
  };

  const confirmDelete = async () => {
    if (!deleteTarget || !backend) return;
    setDeleting(true);
    try {
      const res = await backend.deletePath(deleteTarget.path);
      if (res.success) {
        k.toast('BambuMan-Dump gelöscht.', 'ok');
        setDeleteTarget(null);
        await Promise.all([loadFiles(true), k.refresh()]);
      } else {
        k.toast('Datei konnte nicht gelöscht werden.', 'error');
      }
    } catch (e) {
      k.toast(e instanceof Error ? e.message : String(e), 'error');
    } finally {
      setDeleting(false);
    }
  };

  const catalogCount = catalog ? catalog.length : 0;
  const shown = filtered.slice(0, visibleLimit);
  const titleCount = catalog ? catalogCount.toLocaleString('de-DE') : 'Community';
  const storage = k.status.storage;
  const fullInstalled = Boolean(storage.fullDownloadInstalled);
  const fullTags = Number(storage.fullDownloadTags) || 0;

  return (
    <>
      <PageHeader
        eyebrow="BAMBUMAN · COMMUNITY-KATALOG"
        title={
          <>
            {titleCount} Tags. <span className="accent">Durchsuchbar.</span>
          </>
        }
        lead="Synchronisiere den bambuman.ee-Katalog, suche nach Material, Typ, Farbe oder UID und lade passende Tag-Dumps direkt auf das Gerät."
      />

      <Card
        eyebrow="KATALOG"
        title="bambuman.ee Community-Tags"
        subtitle="Der Katalog wird als /BM/catalog.json gespeichert; Downloads landen strukturiert unter /BM."
        action={
          <Badge tone={catalog ? 'accent' : 'neutral'} dot>
            {catalog ? `${catalogCount} Einträge` : 'Nicht synchronisiert'}
          </Badge>
        }
      >
        <div className="hero-actions" style={{ marginTop: 0 }}>
          <Button icon={<RefreshCw size={16} />} loading={syncBusy} disabled={syncBusy || fullBusy || removeBusy} onClick={() => void syncCatalog()}>
            {syncBusy ? 'Synchronisiere …' : 'Katalog synchronisieren'}
          </Button>
          <Button variant="outline" icon={<Download size={16} />} loading={fullBusy} disabled={syncBusy || fullBusy || removeBusy} onClick={() => void fullDownload()}>
            {fullBusy ? 'Lade alle Tags …' : 'Full Download'}
          </Button>
          {fullInstalled && (
            <Button
              variant="danger-ghost"
              icon={<Trash2 size={16} />}
              disabled={syncBusy || fullBusy || removeBusy}
              onClick={() => setRemoveOpen(true)}
            >
              Full Download entfernen
            </Button>
          )}
          <span className="muted small">
            „Katalog synchronisieren“ lädt nur die Tag-Liste. „Full Download“ lädt alle Tag-Dumps kompakt auf das Gerät,
            sodass die Bibliothek offline nutzbar ist (kann einige Minuten dauern).
          </span>
        </div>
        <div className="muted small" style={{ marginTop: 8 }}>
          Full Download:{' '}
          {fullInstalled
            ? `installiert (${fullTags.toLocaleString('de-DE')} Tags offline verfügbar)`
            : 'nicht installiert'}
        </div>
        {(syncBusy || fullBusy) && (
          <div className="ota-progress">
            <div className="slider-head">
              <span className="field-label">
                {fullBusy ? 'Full Download: alle Tags werden von bambuman.ee geladen …' : 'Katalog wird von bambuman.ee geladen …'}
              </span>
              <span className="slider-value">Bitte warten</span>
            </div>
            <div className="progress">
              <div className="progress-fill tone-accent" style={{ width: fullBusy ? '35%' : '65%' }} />
            </div>
          </div>
        )}
        {syncError && (
          <Callout tone="danger" title="Synchronisation fehlgeschlagen">
            {syncError}
          </Callout>
        )}
        {syncMessage && (
          <Callout tone="success" title="Synchronisation abgeschlossen">
            {syncMessage}
          </Callout>
        )}
        {fullError && (
          <Callout tone="danger" title="Full Download fehlgeschlagen">
            {fullError}
          </Callout>
        )}
        {fullMessage && (
          <Callout tone="success" title="Full Download abgeschlossen">
            {fullMessage}
          </Callout>
        )}
        {removeError && (
          <Callout tone="danger" title="Entfernen fehlgeschlagen">
            {removeError}
          </Callout>
        )}
        {removeMessage && (
          <Callout tone="success" title="Full Download entfernt">
            {removeMessage}
          </Callout>
        )}
      </Card>

      <Card
        eyebrow="KATALOG DURCHSUCHEN"
        title="Material, Farbe oder UID finden"
        subtitle={catalog ? `${catalogCount} Einträge verfügbar – suche nach Typ, Farbe oder UID.` : undefined}
        action={
          catalog ? (
            <Badge tone="neutral">
              <Search size={12} /> {filtered.length} Treffer
            </Badge>
          ) : undefined
        }
      >
        {catalogLoading ? (
          <div className="file-loading">
            <Spinner size={20} /> Lade Katalog …
          </div>
        ) : catalogError ? (
          <Callout tone="danger" title="Katalog konnte nicht geladen werden">
            {catalogError}
          </Callout>
        ) : catalog === null ? (
          <Callout tone="info" title="Noch kein Katalog auf dem Gerät">
            Starte oben die Katalog-Synchronisation, um die Community-Tags von bambuman.ee zu durchsuchen.
          </Callout>
        ) : (
          <>
            <div className="form-grid">
              <label className="field">
                <span className="field-label">Material</span>
                <select className="input" value={filterMat} onChange={(e) => setFilterMat(e.target.value)}>
                  <option value="">Alle Materialien ({catalogCount})</option>
                  {materials.map((m) => (
                    <option key={m} value={m}>
                      {m}
                    </option>
                  ))}
                </select>
                <span className="field-hint">Nach Material filtern.</span>
              </label>
              <TextField
                label="Suche nach Typ, Farbe oder UID"
                placeholder="z. B. Basic, Orange, 9510C2A3"
                value={filterName}
                onChange={(e) => setFilterName(e.target.value)}
                autoComplete="off"
                spellCheck={false}
              />
            </div>

            {resultMessage && (
              <Callout tone={resultMessage.tone} title={resultMessage.tone === 'success' ? 'Download abgeschlossen' : 'Download fehlgeschlagen'}>
                {resultMessage.text}
              </Callout>
            )}

            {filtered.length === 0 ? (
              <Callout tone="info" title="Keine passenden Tags gefunden">
                Passe die Suche oder den Materialfilter an.
              </Callout>
            ) : (
              <>
                <div className="gw-table-wrap catalog-scroll">
                  <table className="param-table">
                    <thead>
                      <tr>
                        <th>UID</th>
                        <th>Material</th>
                        <th>Typ</th>
                        <th>Farbe</th>
                        <th>Aktion</th>
                      </tr>
                    </thead>
                    <tbody>
                      {shown.map((entry) => (
                        <tr key={`${entry.u}-${entry.m}-${entry.t}-${entry.c}`}>
                          <td>
                            <code>{entry.u}</code>
                          </td>
                          <td>{entry.m}</td>
                          <td>{entry.t}</td>
                          <td>{entry.c}</td>
                          <td>
                            <Button
                              variant="outline"
                              size="sm"
                              icon={<Download size={14} />}
                              loading={busyUid === entry.u}
                              disabled={Boolean(busyUid)}
                              onClick={() => void downloadEntry(entry)}
                            >
                              Herunterladen
                            </Button>
                          </td>
                        </tr>
                      ))}
                    </tbody>
                  </table>
                </div>
                <div className="hero-actions" style={{ marginTop: 12, alignItems: 'center' }}>
                  <span className="field-hint">
                    Zeige {shown.length.toLocaleString('de-DE')} von {filtered.length.toLocaleString('de-DE')} Einträgen.
                  </span>
                  {filtered.length > shown.length && (
                    <Button
                      variant="outline"
                      size="sm"
                      onClick={() => setVisibleLimit((n) => Math.min(filtered.length, n + 200))}
                    >
                      Mehr anzeigen (+200)
                    </Button>
                  )}
                </div>
              </>
            )}
          </>
        )}
      </Card>

      <div className="two-col">
        <Card
          eyebrow="DOWNLOAD PER UID"
          title="Direkt von bambuman.ee laden"
          subtitle="Lädt data.bin für eine bekannte UID herunter und legt sie im BambuMan-Ordner ab."
        >
          <TextField
            label="Tag-UID"
            placeholder="z. B. 9510C2A3"
            value={fetchUid}
            onChange={(e) => setFetchUid(e.target.value.toUpperCase())}
            hint="4–16 Hex-Zeichen. Wenn die UID im Katalog bekannt ist, wird der passende Ordner verwendet."
            autoComplete="off"
            spellCheck={false}
            className="mono-input"
          />
          <div className="hero-actions">
            <Button icon={<Download size={16} />} loading={fetchBusy} disabled={fetchBusy} onClick={() => void fetchByUid()}>
              Herunterladen
            </Button>
            <span className="muted small">Verbindung zu bambuman.ee erforderlich.</span>
          </div>
          {fetchError && (
            <Callout tone="danger" title="Download fehlgeschlagen">
              {fetchError}
            </Callout>
          )}
          {fetchMessage && (
            <Callout tone="success" title="Download abgeschlossen">
              {fetchMessage}
            </Callout>
          )}
        </Card>

        <Card
          eyebrow="BAMBUMAN-DUMPS"
          title={`Heruntergeladene Dateien (${bmFiles.length})`}
          subtitle="Diese Dumps liegen unter /BM und können direkt beschrieben oder gelöscht werden."
          action={
            <Button variant="outline" size="sm" icon={<RefreshCw size={14} />} onClick={() => void loadFiles(true)} loading={filesLoading}>
              Aktualisieren
            </Button>
          }
        >
          {filesLoading ? (
            <div className="file-loading">
              <Spinner size={20} /> Lade Dateien …
            </div>
          ) : bmFiles.length === 0 ? (
            <Callout tone="info" title="Noch keine BambuMan-Dumps">
              Lade oben einen Eintrag aus dem Katalog oder per UID herunter.
            </Callout>
          ) : (
            <div className="file-list">
              {bmFiles.map((file) => {
                const name = filenameFromPath(file.path);
                return (
                  <div key={file.path} className="file-row">
                    <span className="file-icon is-dir">
                      <FileDigit size={18} />
                    </span>
                    <div className="file-copy">
                      <div className="file-name">{name}</div>
                      <div className="file-meta">
                        {file.path} · {formatBytes(file.size)}
                      </div>
                    </div>
                    <div className="file-actions">
                      <Button variant="primary" size="sm" icon={<PenLine size={14} />} onClick={() => setWriteTarget(file)}>
                        Schreiben
                      </Button>
                      <Button variant="danger-ghost" size="sm" icon={<Trash2 size={14} />} onClick={() => setDeleteTarget(file)}>
                        Löschen
                      </Button>
                    </div>
                  </div>
                );
              })}
            </div>
          )}
        </Card>
      </div>

      <WriteTagModal
        open={Boolean(writeTarget)}
        path={writeTarget?.path || ''}
        name={writeTarget ? filenameFromPath(writeTarget.path) : ''}
        onClose={() => setWriteTarget(null)}
        onDone={() => void loadFiles(true)}
      />

      <Modal
        open={Boolean(deleteTarget)}
        title="BambuMan-Dump löschen?"
        onClose={() => !deleting && setDeleteTarget(null)}
        footer={
          <>
            <Button variant="ghost" onClick={() => setDeleteTarget(null)} disabled={deleting}>
              Abbrechen
            </Button>
            <Button variant="danger" icon={<Trash2 size={16} />} loading={deleting} onClick={() => void confirmDelete()}>
              Löschen
            </Button>
          </>
        }
      >
        <p>
          Die Datei <code>{deleteTarget?.path}</code> wird unwiderruflich vom FAT-Speicher gelöscht.
        </p>
      </Modal>
      <Modal
        open={removeOpen}
        title="Full Download entfernen?"
        onClose={() => !removeBusy && setRemoveOpen(false)}
        footer={
          <>
            <Button variant="ghost" onClick={() => setRemoveOpen(false)} disabled={removeBusy}>
              Abbrechen
            </Button>
            <Button variant="danger" icon={<Trash2 size={16} />} loading={removeBusy} onClick={() => void removeFullDownload()}>
              Entfernen
            </Button>
          </>
        }
      >
        <p>
          Entfernt die komprimierte Offline-Bibliothek (<code>/BM/pack.bin</code>, <code>/BM/pack.idx</code>) sowie den
          extrahierten Offline-Cache unter <code>/BM/cache</code> und gibt damit rund 7,3 MB frei. Der Katalog{' '}
          <code>/BM/catalog.json</code> bleibt erhalten; einzelne Tags können weiterhin bei Bedarf heruntergeladen werden.
        </p>
      </Modal>

    </>
  );
}
