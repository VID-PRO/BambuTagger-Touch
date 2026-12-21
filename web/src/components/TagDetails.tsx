import { ExternalLink } from 'lucide-react';
import {
  colorHex,
  formatTigerTagDate,
  formatTigerTagProductId,
  formatTransmissionDistance,
  signatureStatusLabel,
  tagSourceLabel,
} from '../lib/format';
import type { TagInfo } from '../lib/types';
import { Badge, Callout, Card, MetaRow } from './ui';

export function TagDetails({ tag }: { tag: TagInfo }) {
  const valid = Boolean(tag?.valid && tag?.uid);
  const swatch = valid ? colorHex(tag.colorR || 0, tag.colorG || 0, tag.colorB || 0) : '#000000';
  const isTigerTag = String(tag?.tagSource || '').toLowerCase() === 'tigertag';
  const kindLabel = isTigerTag && tag.tagKind ? tag.tagKind : tagSourceLabel(tag?.tagSource || '');
  const productIdLabel = isTigerTag ? formatTigerTagProductId(tag.productId) : null;
  const color2 = tag.color2R || tag.color2G || tag.color2B ? colorHex(tag.color2R || 0, tag.color2G || 0, tag.color2B || 0) : null;
  const color3 = tag.color3R || tag.color3G || tag.color3B ? colorHex(tag.color3R || 0, tag.color3G || 0, tag.color3B || 0) : null;
  const tigerDate = isTigerTag ? formatTigerTagDate(tag.twinTimestamp) : null;
  const td = isTigerTag ? formatTransmissionDistance(tag.transmissionDistanceRaw) : null;
  const weightUnit = tag.measureUnit || 'g';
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
              <span className="muted small">Farbe · {kindLabel}</span>
            </div>
            <Badge tone="neutral">{tag.uid}</Badge>
          </div>
          <div className="meta-grid">
            <MetaRow label="UID" value={tag.uid} mono />
            <MetaRow label="Tag-Quelle" value={kindLabel} />
            {isTigerTag && productIdLabel && <MetaRow label="Produkt-ID" value={productIdLabel} mono />}
            {isTigerTag && tag.typeLabel && <MetaRow label="Tag-Typ" value={tag.typeLabel} />}
            {isTigerTag && tag.signatureStatus && (
              <MetaRow label="Signatur" value={signatureStatusLabel(tag.signatureStatus)} />
            )}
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
            <MetaRow label="Spulengewicht" value={`${tag.spoolWeight || 0} ${weightUnit}`} />
            {isTigerTag && (tag.remainingWeight || 0) > 0 && (
              <MetaRow label="Restmenge" value={`${tag.remainingWeight} ${weightUnit}`} />
            )}
            {isTigerTag && color2 && (
              <MetaRow
                label="Farbe 2"
                value={
                  <span className="inline-flex gap-xs">
                    <span className="tag-swatch" style={{ background: color2 }} />
                    {color2}
                  </span>
                }
              />
            )}
            {isTigerTag && color3 && (
              <MetaRow
                label="Farbe 3"
                value={
                  <span className="inline-flex gap-xs">
                    <span className="tag-swatch" style={{ background: color3 }} />
                    {color3}
                  </span>
                }
              />
            )}
            {isTigerTag && tag.colorA !== undefined && (
              <MetaRow label="Alpha" value={`0x${(tag.colorA & 0xFF).toString(16).toUpperCase().padStart(2, '0')}`} mono />
            )}
            <MetaRow label="Durchmesser" value={`${Number(tag.diameter || 0).toFixed(2)} mm`} />
            {isTigerTag && td && <MetaRow label="TD (HueForge)" value={td} />}
            <MetaRow label="Länge" value={`${tag.filamentLength || 0} m`} />
            <MetaRow label="Düse" value={`${tag.minNozzleTemp || 0}–${tag.maxNozzleTemp || 0} °C`} />
            <MetaRow label="Bett" value={`${tag.bedTemp || 0} °C`} />
            <MetaRow label="Trocknung" value={`${tag.dryTemp || 0} °C / ${tag.dryTime || 0} h`} />
            {isTigerTag && tigerDate && <MetaRow label="Herstellung" value={tigerDate} />}
            {isTigerTag && (tag.tagCount || 0) > 0 && (
              <MetaRow label="Tag" value={`${tag.tagIndex || '?'} / ${tag.tagCount}`} />
            )}
            {isTigerTag && tag.customMessage && <MetaRow label="Nachricht" value={tag.customMessage} />}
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
