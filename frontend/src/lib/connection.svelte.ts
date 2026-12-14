import { parseMessage } from '../protocol';

const NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];

export const telemetry = $state({
  connected: false,
  hz: 0,
  confidence: 0,
  voiced: false,
  noteName: '--',
  cents: 0,
});

function hzToNote(hz: number) {
  if (hz <= 0 || !Number.isFinite(hz)) return { noteName: '--', cents: 0 };
  const midi = 69 + 12 * Math.log2(hz / 440);
  const rounded = Math.round(midi);
  const noteName = `${NOTES[((rounded % 12) + 12) % 12]}${Math.floor(rounded / 12) - 1}`;
  const cents = Math.round(100 * (midi - rounded));
  return { noteName, cents };
}

export const conn = $state({status: 'connecting'});

const WS_URL = 'ws://127.0.0.1:8080';

let ws: WebSocket | null = null;

export function connect() {
    if (ws && (ws.readyState === WebSocket.OPEN || ws.readyState === WebSocket.CONNECTING)) {
        return;
    }

    conn.status = 'connecting';
    const socket = new WebSocket(WS_URL);
    socket.binaryType = 'arraybuffer';
    ws = socket;

    socket.onopen = () => {
        conn.status = 'live';
    };

    socket.onmessage = (e) => {
        if (typeof e.data === 'string') return;

        const msg = parseMessage(e.data);
        if (msg.count === 0) return;

        const i = (msg.count - 1) * msg.stride;
        const hz = msg.records[i];
        const voiced = msg.records[i + 2] > 0.5;

        telemetry.hz = hz;
        telemetry.confidence = msg.records[i + 1];
        telemetry.voiced = voiced;

        const note = voiced ? hzToNote(hz) : { noteName: '--', cents: 0 };
        telemetry.noteName = note.noteName;
        telemetry.cents = note.cents;
    };    

    socket.onclose = (event: CloseEvent) => {
        if (ws !== socket) return;
        ws = null;

        if (event.code === 4000) {
            conn.status = 'taken over';
            return;
        }

        conn.status = 'disconnected';
    };
}

export function disconnect() {
    if (ws) {
        const socket = ws;
        ws = null;
        socket.close();
    }
}
