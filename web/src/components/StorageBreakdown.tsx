import { formatBytes } from '../lib/format';
import type { StorageInfo } from '../lib/types';

function roundToTotal(st: StorageInfo) {
  const bd = st.breakdown ?? { fullDownload: 0, catalog: 0, tigerTag: 0, dumps: st.fatUsed };
  return {
    ...bd,
    dumps: st.breakdown ? bd.dumps : Math.max(0, st.fatUsed - bd.fullDownload - bd.catalog - bd.tigerTag),
  };
}

export function storageBreakdownRows(st: StorageInfo) {
  const bd = roundToTotal(st);
  const total = bd.fullDownload + bd.catalog + bd.tigerTag + bd.dumps;
  const fullTags = Number(st.fullDownloadTags) || 0;
  return {
    total,
    rows: [
      {
        key: 'fullDownload',
        label: 'Full Download (Paket, Index & Cache)',
        bytes: bd.fullDownload,
        color: 'var(--accent)',
        note: st.fullDownloadInstalled
          ? `${fullTags.toLocaleString('de-DE')} Tags offline verfügbar`
          : 'nicht installiert',
      },
      {
        key: 'catalog',
        label: 'BambuMan-Katalog (catalog.json)',
        bytes: bd.catalog,
        color: 'var(--warning)',
        note: bd.catalog > 0 ? 'durchsuchbarer Community-Katalog' : 'nicht synchronisiert',
      },
      {
        key: 'tigerTag',
        label: 'TigerTag-Tabellen (Cache)',
        bytes: bd.tigerTag,
        color: '#6ea8fe',
        note: bd.tigerTag > 0 ? 'Online-Cache' : 'eingebettet',
      },
      {
        key: 'dumps',
        label: 'Tag-Dumps & Ordner',
        bytes: bd.dumps,
        color: '#9aa7a3',
        note: `${st.dumpCount.toLocaleString('de-DE')} eigene Dumps`,
      },
    ],
  };
}

/** Segmented FAT-usage bar. */
export function StorageBreakdownBar({ storage }: { storage: StorageInfo }) {
  const { total, rows } = storageBreakdownRows(storage);
  return (
    <div
      aria-hidden="true"
      style={{
        display: 'flex',
        height: 12,
        borderRadius: 999,
        overflow: 'hidden',
        background: 'rgba(255, 255, 255, 0.07)',
      }}
    >
      {rows.map((row) =>
        total > 0 && row.bytes > 0 ? (
          <div
            key={row.key}
            title={`${row.label}: ${formatBytes(row.bytes)}`}
            style={{ width: `${(row.bytes / total) * 100}%`, background: row.color, height: '100%' }}
          />
        ) : null,
      )}
    </div>
  );
}

/** Full list with colour dots, sizes and notes. */
export function StorageBreakdownList({ storage }: { storage: StorageInfo }) {
  const { total, rows } = storageBreakdownRows(storage);
  return (
    <div className="file-list">
      {rows.map((row) => (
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
              {total > 0 ? ` · ${Math.round((row.bytes / total) * 100)} %` : ''} · {row.note}
            </div>
          </div>
        </div>
      ))}
    </div>
  );
}
