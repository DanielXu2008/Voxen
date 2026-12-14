export const conn = $state({status: 'connecting'});

const WS_URL = 'ws://127.0.0.1:8080';

let ws: WebSocket | null = null;

export function connect() {
    if (ws && (ws.readyState === WebSocket.OPEN || ws.readyState === WebSocket.CONNECTING)) {
        return;
    }

    conn.status = 'connecting';
    const socket = new WebSocket(WS_URL);
    ws = socket;

    socket.onopen = () => {
        conn.status = 'live';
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
