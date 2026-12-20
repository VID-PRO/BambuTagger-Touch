import { ExternalLink } from 'lucide-react';
import { colorHex, tagSourceLabel } from '../lib/format';
import type { TagInfo } from '../lib/types';
import { Badge, Callout, Card, MetaRow } from './ui';

export function TagDetails({ tag }: { tag: TagInfo }) {
  const valid = Boolean(tag?.valid && tag?.uid);
  const swatch = valid ? colorHex(tag.colorR || 0, tag.colorG || 0, tag.colorB || 0) : '#000000';
  const title = valid
    ? `${tag.filamentType || 'Filament'}${tag.detailedType ? ` · ${tag.detailedType}` : ''}`
    : 'Noch kein Tag gelesen';

  return (
    <Card
      eyebrow="TAG-INFO"
      title={title}
      action={<Badge tone={valid ? 'accent' : 'muted'} dot>{valid ? 'Gültig' : 'Leer'}</Badge>}
    >
      {!valid ? (
        <Callout tone="info" title="Kein Tag gelesen">
          Lege einen Bambu-Lab- oder NTAG-Filamenttag auf den RC522-Reader, um die Tag-Daten hier anzuzeigen.
        </Callout>
      ) : (
        <>
          <div className="tag-hero">
            <span className="tag-swatch tag-swatch-lg" style={{ background: swatch }} />
            <div className="tag-hero-copy">
              <strong>{swatch}</strong>
              <span className="muted small">Farbe · {tagSourceLabel(tag.tagSource)}</span>
            </div>
            <Badge tone="neutral">{tag.uid}</Badge>
          </div>
          <div className="meta-grid">
            <MetaRow label="UID" value={tag.uid} mono />
            <MetaRow label="Tag-Quelle" value={tagSourceLabel(tag.tagSource)} />
            <MetaRow label="Material" value={tag.filamentType || '—'} />
            <MetaRow label="Typ" value={tag.detailedType || '—'} />
            <MetaRow label="Variante" value={tag.variantId || '—'} />
            <MetaRow label="Material-ID" value={tag.materialId || '—'} mono />
            <MetaRow
              label="Farbe"
              value={
                <span className="inline-flex gap-xs">
                  <span className="tag-swatch" style={{ background: swatch }} />
                  {swatch}
                </span>
              }
            />
            <MetaRow label="Spulengewicht" value={`${tag.spoolWeight || 0} g`} />
            <MetaRow label="Durchmesser" value={`${Number(tag.diameter || 0).toFixed(2)} mm`} />
            <MetaRow label="Länge" value={`${tag.filamentLength || 0} m`} />
            <MetaRow label="Düse" value={`${tag.minNozzleTemp || 0}–${tag.maxNozzleTemp || 0} °C`} />
            <MetaRow label="Bett" value={`${tag.bedTemp || 0} °C`} />
            <MetaRow label="Trocknung" value={`${tag.dryTemp || 0} °C / ${tag.dryTime || 0} h`} />
          </div>
          {tag.tagUrl && (
            <Callout tone="info" title="Tag-URL">
              <a className="inline-link" href={tag.tagUrl} target="_blank" rel="noreferrer">
                {tag.tagUrl} <ExternalLink size={12} />
              </a>
            </Callout>
          )}
        </>
      )}
    </Card>
  );
}
