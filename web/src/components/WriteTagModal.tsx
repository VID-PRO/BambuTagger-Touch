import { useEffect, useState } from 'react';
import { PenLine } from 'lucide-react';
import { appStateLabel } from '../lib/format';
import { useTouch } from '../lib/store';
import { Button, Callout, Modal, ProgressBar } from './ui';

const sleep = (ms: number) => new Promise<void>((r) => window.setTimeout(r, ms));

type Phase = 'idle' | 'starting' | 'waiting' | 'done' | 'error';

export function WriteTagModal({
  open,
  path,
  name,
  onClose,
  onDone,
}: {
  open: boolean;
  path: string;
  name: string;
  onClose: () => void;
  onDone?: () => void;
}) {
  const k = useTouch();
  const [phase, setPhase] = useState<Phase>('idle');
  const [message, setMessage] = useState('');
  const [stateLabel, setStateLabel] = useState('');

  useEffect(() => {
    if (open) {
      setPhase('idle');
      setMessage('');
      setStateLabel('');
    }
  }, [open, path]);

  const busy = phase === 'starting' || phase === 'waiting';
  const close = () => {
    if (busy) return;
    onClose();
  };

  const start = async () => {
    const b = k.backend;
    if (!b || !path) return;
    setPhase('starting');
    setMessage('Schreibvorgang wird vorbereitet …');
    try {
      const res = await b.writeTag(path);
      if (!res.ok) {
        setPhase('error');
        setMessage(res.message || 'Schreibvorgang konnte nicht gestartet werden.');
        return;
      }
      setMessage(res.message || 'Tag innerhalb von 20 s auf den Reader legen.');
      setPhase('waiting');
      setStateLabel(appStateLabel('DUMP_WRITE'));

      let finalState = 'DUMP_WRITE';
      for (let i = 0; i < 26; i++) {
        await sleep(1000);
        const st = await b.getStatus();
        finalState = st.appState;
        setStateLabel(appStateLabel(st.appState));
        if (st.appState !== 'DUMP_WRITE') break;
      }

      if (finalState === 'DUMP_WRITE') {
        setPhase('error');
        setMessage('Zeitüberschreitung: Es wurde kein Tag erkannt. Lege einen beschreibbaren MIFARE-Tag auf den Reader und versuche es erneut.');
        return;
      }

      setPhase('done');
      setMessage('Tag erfolgreich beschrieben.');
      k.toast('Tag erfolgreich beschrieben.', 'ok');
      await k.refresh();
      onDone?.();
    } catch (e) {
      setPhase('error');
      setMessage(e instanceof Error ? e.message : String(e));
    }
  };

  return (
    <Modal
      open={open}
      title={`Tag schreiben${name ? ` · ${name}` : ''}`}
      onClose={close}
      footer={
        phase === 'idle' ? (
          <>
            <Button variant="ghost" onClick={close}>
              Abbrechen
            </Button>
            <Button icon={<PenLine size={16} />} onClick={() => void start()}>
              Schreiben starten
            </Button>
          </>
        ) : phase === 'done' || phase === 'error' ? (
          <Button onClick={close}>Schließen</Button>
        ) : (
          <Button variant="ghost" disabled loading>
            Bitte warten …
          </Button>
        )
      }
    >
      {phase === 'idle' ? (
        <>
          <p>
            Der Dump <code>{path}</code> wird auf einen MIFARE-Classic-1K-Tag geschrieben. Lege den Tag nach dem Start
            innerhalb von 20 Sekunden auf den RC522-Reader.
          </p>
          <Callout tone="info" title="Hinweis zu Magic-Karten">
            Für eine vollständige Kopie inklusive UID wird eine beschreibbare Magic-Karte (CUID/FUID/Gen2) benötigt.
            Herkömmliche Karten behalten ihre feste UID.
          </Callout>
        </>
      ) : (
        <>
          <div className="ota-progress">
            <div className="slider-head">
              <span className="field-label">
                {phase === 'starting'
                  ? 'Schreibvorgang wird gestartet …'
                  : phase === 'waiting'
                    ? stateLabel === 'Bereit'
                      ? 'Schreibvorgang abgeschlossen'
                      : `Gerätestatus: ${stateLabel || 'Tag wird beschrieben'}`
                    : phase === 'done'
                      ? 'Abgeschlossen'
                      : 'Fehlgeschlagen'}
              </span>
              <span className="slider-value">
                {phase === 'done' ? '100 %' : phase === 'error' ? '—' : 'Bitte warten'}
              </span>
            </div>
            <ProgressBar
              value={phase === 'done' ? 100 : phase === 'error' ? 100 : phase === 'starting' ? 20 : 65}
              tone={phase === 'error' ? 'danger' : phase === 'done' ? 'success' : 'accent'}
            />
          </div>
          {message && (
            <Callout tone={phase === 'error' ? 'danger' : phase === 'done' ? 'success' : 'info'}>
              {message}
            </Callout>
          )}
        </>
      )}
    </Modal>
  );
}
