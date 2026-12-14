export const PROTOCOL_VERSION = 1;
export const HEADER_BYTES = 24;

export enum MessageType {
  PITCH_BATCH = 1,
}

export interface PitchBatchMessage {
  kind: 'pitchBatch';
  sequence: number;
  sampleIndex: bigint;
  count: number;
  stride: number;
  records: Float32Array;
}

export type ParsedMessage = PitchBatchMessage;

export function parseMessage(buf: ArrayBuffer): ParsedMessage {
  if (buf.byteLength < HEADER_BYTES) {
    throw new Error(`Packet too short: ${buf.byteLength} bytes`);
  }

  const view = new DataView(buf);
  const type = view.getUint16(0, true);
  const version = view.getUint16(2, true);
  const sequence = view.getUint32(4, true);
  const sampleIndex = view.getBigUint64(8, true);
  const count = view.getUint32(16, true);
  const stride = view.getUint32(20, true);

  if (version !== PROTOCOL_VERSION) {
    throw new Error(`Protocol version mismatch: expected ${PROTOCOL_VERSION}, got ${version}`);
  }

  const expectedBytes = HEADER_BYTES + count * stride * 4;
  if (buf.byteLength !== expectedBytes) {
    throw new Error(`Packet size mismatch: expected ${expectedBytes} bytes, got ${buf.byteLength}`);
  }

  const records = new Float32Array(buf, HEADER_BYTES, count * stride);

  switch (type) {
    case MessageType.PITCH_BATCH:
      if (stride !== 3) {
        throw new Error(`Invalid PITCH_BATCH stride: expected 3, got ${stride}`);
      }
      return {
        kind: 'pitchBatch',
        sequence,
        sampleIndex,
        count,
        stride,
        records,
      };
    default:
      throw new Error(`Unknown message type: ${type}`);
  }
}
