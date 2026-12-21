import { useCallback, useEffect, useRef, useState } from 'react';
import { ChevronRight, FileDigit, Folder, FolderOpen, PenLine, RefreshCw, Trash2, UploadCloud } from 'lucide-react';
import { PageHeader, PageLoading } from '../components/PageHeader';
import { WriteTagModal } from '../components/WriteTagModal';
import { Badge, Button, Callout, Card, Modal, Spinner } from '../components/ui';
import { filenameFromPath, formatBytes, parentPath } from '../lib/format';
import { useTouch } from '../lib/store';
import type { BambuManCatalogEntry, FileEntry } from '../lib/types';

export function LocalPage() {
  const k = useTouch();
  const backend = k.backend;
  const fullInstalledForEffect = Boolean(k.status?.storage.fullDownloadInstalled);
  const [path, setPath] = useState('/');
  const [entries, setEntries] = useState<FileEntry[]>([]);
  const [loading, setLoading] = useState(true);
  const [error, setError] = useState<string | null>(null);
  const [bmCatalog, setBmCatalog] = useState<BambuManCatalogEntry[] | null>(null);
  const [bmCatalogLoading, setBmCatalogLoading] = useState(false);

  const [uploadBusy, setUploadBusy] = useState(false);
  const [uploadError, setUploadError] = useState<string | null>(null);
  const [dragging, setDragging] = useState(false);
  const fileRef = useRef<HTMLInputElement>(null);

  const [deleteTarget, setDeleteTarget] = useState<{ path: string; name: string; isDir: boolean } | null>(null);
  const [deleting, setDeleting] = useState(false);
  const [deleteAllOpen, setDeleteAllOpen] = useState(false);
  const [deletingAll, setDeletingAll] = useState(false);
  const [removeFullOpen, setRemoveFullOpen] = useState(false);
  const [removeFullBusy, setRemoveFullBusy] = useState(false);

  const [writeTarget, setWriteTarget] = useState<{ path: string; name: string } | null>(null);

  const load = useCallback(
    async (dir: string, background = false) => {
      if (!backend) return;
      if (!background) setLoading(true);
      setError(null);
      try {
        const res = await backend.listFiles(dir);
        const sorted = [...(res.entries || [])].sort(
          (a, b) => Number(b.isDir) - Number(a.isDir) || a.name.localeCompare(b.name),
        );
        setEntries(sorted);
        setPath(res.path || dir);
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
    setPath('/');
  }, [backend]);

  useEffect(() => {
    if (!backend) return;
    let cancelled = false;
    setLoading(true);
    setError(null);
    backend
      .listFiles(path)
      .then((res) => {
        if (cancelled) return;
        const sorted = [...(res.entries || [])].sort(
          (a, b) => Number(b.isDir) - Number(a.isDir) || a.name.localeCompare(b.name),
        );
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

  useEffect(() => {
    if (!backend || !fullInstalledForEffect) {
      setBmCatalog(null);
      setBmCatalogLoading(false);
      return;
    }
    let cancelled = false;
    setBmCatalogLoading(true);
    backend
      .getBambuManCatalog()
      .then((res) => {
        if (!cancelled) setBmCatalog(res);
      })
      .catch(() => {
        if (!cancelled) setBmCatalog(null);
      })
      .finally(() => {
        if (!cancelled) setBmCatalogLoading(false);
      });
    return () => {
      cancelled = true;
    };
  }, [backend, fullInstalledForEffect]);

  if (!k.status) return <PageLoading />;

  const st = k.status.storage;
  const bd = st.breakdown ?? { fullDownload: 0, catalog: 0, tigerTag: 0, dumps: 0 };
  const bdTotal = bd.fullDownload + bd.catalog + bd.tigerTag + bd.dumps;
  const fatPct = st.fatTotal > 0 ? Math.min(100, Math.round((st.fatUsed / st.fatTotal) * 100)) : 0;
  const fullInstalled = Boolean(st.fullDownloadInstalled);
  const fullTags = Number(st.fullDownloadTags) || 0;
  const breakdownRows = [
    { key: 'fullDownload', label: 'Full Download (Paket, Index & Cache)', bytes: bd.fullDownload, color: 'var(--accent)' },
    { key: 'catalog', label: 'BambuMan-Katalog (catalog.json)', bytes: bd.catalog, color: 'var(--warning)' },
    { key: 'tigerTag', label: 'TigerTag-Tabellen (Cache)', bytes: bd.tigerTag, color: '#6ea8fe' },
    { key: 'dumps', label: 'Tag-Dumps & Ordner', bytes: bd.dumps, color: '#9aa7a3' },
  ];

  const parts = path.split('/').filter(Boolean);
  const displayEntries = (() => {
    if (!fullInstalled || !bmCatalog) return entries;
    const segs = path.split('/').filter(Boolean);
    if (segs.length > 3) return entries;
    const virtualDirs = new Set<string>();
    const virtualFiles: FileEntry[] = [];
    for (const e of bmCatalog) {
      if (segs.length === 0) {
        if (e.m) virtualDirs.add(e.m);
      } else if (segs.length === 1) {
        if (e.m === segs[0] && e.t) virtualDirs.add(e.t);
      } else if (segs.length === 2) {
        if (e.m === segs[0] && e.t === segs[1] && e.c) virtualDirs.add(e.c);
      } else if (segs.length === 3 && e.m === segs[0] && e.t === segs[1] && e.c === segs[2]) {
        virtualFiles.push({ name: `${e.u}.bin`, isDir: false, size: 1024, virtual: true });
      }
    }
    const realKeys = new Set(entries.map((e) => `${e.isDir ? 'd' : 'f'}:${e.name}`));
    const out: FileEntry[] = [...entries];
    for (const d of Array.from(virtualDirs).sort((a, b) => a.localeCompare(b))) {
      if (!realKeys.has(`d:${d}`)) out.push({ name: d, isDir: true, size: 0, virtual: true });
    }
    for (const f of virtualFiles) {
      if (!realKeys.has(`f:${f.name}`)) out.push(f);
    }
    return out.sort((a, b) => Number(b.isDir) - Number(a.isDir) || a.name.localeCompare(b.name));
  })();

  const navigate = (next: string) => {
    const clean = next === '/' ? '/' : `/${next.replace(/^\/+|\/+$/g, '')}`;
    if (clean === path) void load(clean, true);
    else setPath(clean);
  };

  const refresh = () => {
    void load(path, true);
    void k.refresh();
  };

  const upload = async (file: File | null | undefined) => {
    if (!file || !backend) return;
    setUploadError(null);
    if (!file.name.toLowerCase().endsWith('.bin')) {
      setUploadError('Bitte eine Tag-Dump-Datei im .bin-Format auswählen.');
      return;
    }
    setUploadBusy(true);
    try {
      const res = await backend.uploadFile(file);
      if (!res.success) {
        setUploadError(res.message || 'Upload fehlgeschlagen.');
        k.toast(res.message || 'Upload fehlgeschlagen.', 'error');
        return;
      }
      k.toast(res.message || 'Datei hochgeladen.', 'ok');
      if (path !== '/') setPath('/');
      else await load('/', true);
      await k.refresh();
    } catch (e) {
      const msg = e instanceof Error ? e.message : String(e);
      setUploadError(msg);
      k.toast(msg, 'error');
    } finally {
      setUploadBusy(false);
    }
  };

  const confirmDelete = async () => {
    if (!deleteTarget || !backend) return;
    setDeleting(true);
    try {
      const res = await backend.deletePath(deleteTarget.path);
      if (res.success) {
        k.toast(deleteTarget.isDir ? 'Ordner gelöscht.' : 'Datei gelöscht.', 'ok');
        setDeleteTarget(null);
        await load(path, true);
        await k.refresh();
      } else {
        k.toast(
          deleteTarget.isDir ? 'Ordner konnte nicht gelöscht werden – er ist möglicherweise nicht leer.' : 'Datei konnte nicht gelöscht werden.',
          'error',
        );
      }
    } catch (e) {
      k.toast(e instanceof Error ? e.message : String(e), 'error');
    } finally {
      setDeleting(false);
    }
  };

  const confirmDeleteAll = async () => {
    if (!backend) return;
    setDeletingAll(true);
    try {
      const res = await backend.deleteAll();
      setDeleteAllOpen(false);
      k.toast(`${res.count} Tag-Dumps gelöscht.`, 'ok');
      if (path !== '/') setPath('/');
      else await load('/', true);
      await k.refresh();
    } catch (e) {
      k.toast(e instanceof Error ? e.message : String(e), 'error');
    } finally {
      setDeletingAll(false);
    }
  };

  const removeFullDownload = async () => {
    if (!backend || removeFullBusy) return;
    setRemoveFullBusy(true);
    try {
      const res = await backend.removeFullDownloadBambuMan();
      setRemoveFullOpen(false);
      k.toast(
        `Full Download entfernt: ${res.removed} Dateien gelöscht, ${formatBytes(res.freed || 0)} freigegeben.`,
        'ok',
      );
      await k.refresh();
    } catch (e) {
      k.toast(e instanceof Error ? e.message : String(e), 'error');
    } finally {
      setRemoveFullBusy(false);
    }
  };

  return (
    <>
      <PageHeader
        eyebrow="LOKALE BIBLIOTHEK · FAT-SPEICHER"
        title={
          <>
            Deine Tag-Dumps. <span className="accent">Lokal verfügbar.</span>
          </>
        }
        lead="Verwalte die Tag-Dumps auf dem Gerät: durchsuche Ordner, lade .bin-Dateien hoch, beschreibe direkt einen Tag oder lösche nicht mehr benötigte Dateien."
      />

      <Card
        eyebrow="FAT-SPEICHER"
        title="Speicheraufschlüsselung"
        subtitle={`${formatBytes(st.fatUsed)} von ${formatBytes(st.fatTotal)} belegt (${fatPct} %)`}
        action={
          fullInstalled ? (
            <Button
              variant="danger-ghost"
              size="sm"
              icon={<Trash2 size={14} />}
              onClick={() => setRemoveFullOpen(true)}
            >
              Full Download entfernen
            </Button>
          ) : undefined
        }
      >
        <div
          aria-hidden="true"
          style={{
            display: 'flex',
            height: 12,
            borderRadius: 999,
            overflow: 'hidden',
            background: 'rgba(255, 255, 255, 0.07)',
            marginBottom: 14,
          }}
        >
          {breakdownRows.map((row) =>
            bdTotal > 0 && row.bytes > 0 ? (
              <div
                key={row.key}
                title={`${row.label}: ${formatBytes(row.bytes)}`}
                style={{ width: `${(row.bytes / bdTotal) * 100}%`, background: row.color, height: '100%' }}
              />
            ) : null,
          )}
        </div>
        <div className="file-list">
          {breakdownRows.map((row) => (
            <div key={row.key} className="file-row">
              <span
                aria-hidden="true"
                style={{
                  width: 12,
                  height: 12,
                  borderRadius: 999,
                  background: row.color,
                  flex: '0 0 12px',
                  marginTop: 4,
                }}
              />
              <div className="file-copy">
                <div className="file-name">{row.label}</div>
                <div className="file-meta">
                  {formatBytes(row.bytes)}
                  {bdTotal > 0 ? ` · ${Math.round((row.bytes / bdTotal) * 100)} %` : ''}
                  {row.key === 'fullDownload'
                    ? fullInstalled
                      ? ` · ${fullTags.toLocaleString('de-DE')} Tags offline verfügbar`
                      : ' · nicht installiert'
                    : ''}
                </div>
              </div>
            </div>
          ))}
        </div>
        <p className="field-hint" style={{ marginTop: 10 }}>
          Interne Bibliotheks- und Cache-Dateien werden im Dateibrowser ausgeblendet und beim Löschen aller Tag-Dumps
          nicht angetastet. Einzelne Full-Download-Dateien lassen sich hier gezielt entfernen.
        </p>
        {fullInstalled && (
          <div className="hero-actions" style={{ marginTop: 10 }}>
            <Button variant="danger-ghost" size="sm" icon={<Trash2 size={14} />} onClick={() => setRemoveFullOpen(true)}>
              Full Download entfernen
            </Button>
          </div>
        )}
      </Card>

      <Card
        eyebrow="HOCHLADEN"
        title="Tag-Dump hinzufügen"
        subtitle="Lade eine passende .bin-Datei (MIFARE Classic 1K, 1024 Bytes) in den Stammordner des FAT-Speichers."
      >
        <input
          ref={fileRef}
          type="file"
          accept=".bin,application/octet-stream"
          hidden
          onChange={(e) => {
            void upload(e.target.files?.[0]);
            e.target.value = '';
          }}
        />
        <div
          role="button"
          tabIndex={0}
          className={`drop-zone ${dragging ? 'is-dragging' : ''}`}
          onClick={() => !uploadBusy && fileRef.current?.click()}
          onKeyDown={(e) => {
            if ((e.key === 'Enter' || e.key === ' ') && !uploadBusy) fileRef.current?.click();
          }}
          onDragOver={(e) => {
            e.preventDefault();
            setDragging(true);
          }}
          onDragLeave={() => setDragging(false)}
          onDrop={(e) => {
            e.preventDefault();
            setDragging(false);
            void upload(e.dataTransfer.files?.[0]);
          }}
        >
          {uploadBusy ? <Spinner size={26} /> : <UploadCloud size={28} />}
          <strong>{uploadBusy ? 'Datei wird hochgeladen …' : 'Tag-Dump hier ablegen oder auswählen'}</strong>
          <span className="muted small">.bin-Datei · wird im Stammverzeichnis gespeichert</span>
          <Button
            variant="outline"
            size="sm"
            icon={<FolderOpen size={14} />}
            loading={uploadBusy}
            onClick={(e) => {
              e.stopPropagation();
              fileRef.current?.click();
            }}
          >
            Datei auswählen
          </Button>
        </div>
        {uploadError && (
          <Callout tone="danger" title="Upload fehlgeschlagen">
            {uploadError}
          </Callout>
        )}
      </Card>

      <Card
        eyebrow="FAT-BIBLIOTHEK"
        title={parts.length === 0 ? 'Stammverzeichnis' : parts[parts.length - 1]}
        subtitle="Ordner öffnen, Dateien beschreiben oder entfernen."
        action={
          <Button variant="outline" size="sm" icon={<RefreshCw size={14} />} onClick={refresh} loading={loading && displayEntries.length > 0}>
            Aktualisieren
          </Button>
        }
      >
        <div className="breadcrumb-bar" aria-label="Pfad">
          <button type="button" className={`crumb-btn ${parts.length === 0 ? 'is-current' : ''}`} onClick={() => navigate('/')}>
            FAT
          </button>
          {parts.map((part, index) => {
            const next = '/' + parts.slice(0, index + 1).join('/');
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

        {fullInstalled && (
          <Callout tone="info" title="BambuMan Full Download aktiv">
            {fullTags.toLocaleString('de-DE')} Tags liegen kompakt im Offline-Paket und erscheinen hier in den
            Materialordnern. Beim Schreiben eines Tags wird der Dump automatisch entpackt und im FAT-Speicher gespeichert.
          </Callout>
        )}

        {k.status.storage.dumpCount > 0 && (
          <div className="hero-actions" style={{ marginTop: 4 }}>
            <Button variant="danger-ghost" size="sm" icon={<Trash2 size={14} />} onClick={() => setDeleteAllOpen(true)}>
              Alle Tag-Dumps löschen
            </Button>
          </div>
        )}

        {error && (
          <Callout tone="danger" title="Ordner konnte nicht geladen werden">
            {error}
          </Callout>
        )}

        {loading || (fullInstalled && bmCatalogLoading && displayEntries.length === 0) ? (
          <div className="file-loading">
            <Spinner size={20} /> Lade Ordner …
          </div>
        ) : error ? null : displayEntries.length === 0 ? (
          <Callout tone="info" title="Dieser Ordner ist leer">
            Lade oben eine .bin-Datei hoch oder lade Dumps über die GitHub- bzw. BambuMan-Bibliothek herunter.
          </Callout>
        ) : (
          <div className="file-list">
            {displayEntries.map((entry) => {
              const fullPath = path === '/' ? `/${entry.name}` : `${path}/${entry.name}`;
              return (
                <div key={`${entry.name}-${entry.isDir}`} className="file-row">
                  <span className={`file-icon ${entry.isDir ? 'is-dir' : ''}`}>
                    {entry.isDir ? <Folder size={18} /> : <FileDigit size={18} />}
                  </span>
                  <div className="file-copy">
                    <div className="file-name">{entry.name}</div>
                    <div className="file-meta">
                      {entry.isDir ? 'Ordner' : `${formatBytes(entry.size)}${entry.size === 1024 ? ' · MIFARE 1K Dump' : ''}${entry.virtual ? ' · Full Download' : ''}`}
                    </div>
                  </div>
                  {entry.isDir ? (
                    <>
                      {entry.virtual ? <Badge tone="accent">Offline</Badge> : <Badge tone="neutral">Ordner</Badge>}
                      <div className="file-actions">
                        <Button
                          variant="outline"
                          size="sm"
                          icon={<FolderOpen size={14} />}
                          onClick={() => navigate(fullPath)}
                        >
                          Öffnen
                        </Button>
                        <Button
                          variant="danger-ghost"
                          size="sm"
                          icon={<Trash2 size={14} />}
                          disabled={entry.virtual}
                          onClick={() => setDeleteTarget({ path: fullPath, name: entry.name, isDir: true })}
                        >
                          Löschen
                        </Button>
                      </div>
                    </>
                  ) : (
                    <div className="file-actions">
                      <Button
                        variant="primary"
                        size="sm"
                        icon={<PenLine size={14} />}
                        onClick={() => setWriteTarget({ path: fullPath, name: entry.name })}
                      >
                        Tag schreiben
                      </Button>
                      <Button
                        variant="danger-ghost"
                        size="sm"
                        icon={<Trash2 size={14} />}
                        disabled={entry.virtual}
                        onClick={() => setDeleteTarget({ path: fullPath, name: entry.name, isDir: false })}
                      >
                        Löschen
                      </Button>
                    </div>
                  )}
                </div>
              );
            })}
          </div>
        )}
      </Card>

      <WriteTagModal
        open={Boolean(writeTarget)}
        path={writeTarget?.path || ''}
        name={writeTarget?.name || ''}
        onClose={() => setWriteTarget(null)}
        onDone={() => void load(path, true)}
      />

      <Modal
        open={Boolean(deleteTarget)}
        title={deleteTarget?.isDir ? 'Ordner löschen?' : 'Datei löschen?'}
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
          {deleteTarget?.isDir ? 'Der Ordner ' : 'Die Datei '}
          <code>{deleteTarget?.name}</code>
          {deleteTarget?.isDir
            ? ' wird unwiderruflich gelöscht. Leere Ordner können entfernt werden; nicht leere Ordner müssen zuerst geleert werden.'
            : ' wird unwiderruflich vom FAT-Speicher gelöscht.'}
        </p>
      </Modal>

      <Modal
        open={deleteAllOpen}
        title="Alle Tag-Dumps löschen?"
        onClose={() => !deletingAll && setDeleteAllOpen(false)}
        footer={
          <>
            <Button variant="ghost" onClick={() => setDeleteAllOpen(false)} disabled={deletingAll}>
              Abbrechen
            </Button>
            <Button variant="danger" icon={<Trash2 size={16} />} loading={deletingAll} onClick={() => void confirmDeleteAll()}>
              Alle löschen
            </Button>
          </>
        }
      >
        <p>
          Alle Tag-Dumps auf dem Gerät – einschließlich heruntergeladener Bibliotheks-Dumps – sowie leere Ordner werden unwiderruflich gelöscht. Dieser Vorgang kann nicht rückgängig gemacht werden.
        </p>
      </Modal>
      <Modal
        open={removeFullOpen}
        title="Full Download entfernen?"
        onClose={() => !removeFullBusy && setRemoveFullOpen(false)}
        footer={
          <>
            <Button variant="ghost" onClick={() => setRemoveFullOpen(false)} disabled={removeFullBusy}>
              Abbrechen
            </Button>
            <Button variant="danger" icon={<Trash2 size={16} />} loading={removeFullBusy} onClick={() => void removeFullDownload()}>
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
