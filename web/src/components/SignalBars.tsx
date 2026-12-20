import { signalLevel } from '../lib/format';

export function SignalBars({ rssi, size = 'md' }: { rssi: number; size?: 'sm' | 'md' }) {
  const level = signalLevel(rssi);
  return (
    <span className={`signal-bars ${size === 'sm' ? 'signal-bars-sm' : ''}`} data-level={level} aria-label={`Signal ${rssi} dBm`}>
      {[1, 2, 3, 4].map((i) => (
        <i key={i} className={i <= level ? 'on' : ''} style={{ height: 4 + i * 3 }} />
      ))}
    </span>
  );
}
