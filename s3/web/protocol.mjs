export const wakeCommand = Uint8Array.of(0x74);

export function toHex(bytes) {
  return Array.from(bytes, byte => byte.toString(16).padStart(2, '0').toUpperCase()).join(' ');
}

export function encodePayload(value, format) {
  let bytes;
  if (format === 'hex') {
    const hex = value.replace(/\s+/g, '');
    if (!/^[\da-f]*$/i.test(hex) || hex.length % 2) {
      throw new Error('HEX 需要每两位表示一个字节，例如 74 或 74 0A。');
    }
    bytes = Uint8Array.from(hex.match(/../g) ?? [], pair => Number.parseInt(pair, 16));
  } else {
    bytes = new TextEncoder().encode(value);
  }
  if (bytes.length > 128) throw new Error('单次串口写入最多 128 字节。');
  return bytes;
}

export function decodeStatus(value) {
  if (value.byteLength < 20) throw new Error(`状态包过短（${value.byteLength} 字节）。`);
  const byte = offset => value.getUint8(offset);
  const word = offset => value.getUint16(offset, true);
  const state = {
    padReady: byte(2) === 5,
    packets: word(9),
    badFrames: word(11),
    receiveDrops: word(13),
    hidDrops: word(15),
    reports: word(17),
    hidReady: Boolean(byte(19) & 1),
    ui: null,
    drag: value.byteLength >= 56 ? byte(55) >> 2 : null,
    raw: toHex(new Uint8Array(value.buffer, value.byteOffset, value.byteLength)),
  };
  if (value.byteLength >= 40 && byte(20) === 1) {
    const flags = byte(21);
    const settings = byte(39);
    state.ui = {
      screen: Boolean(flags & 1),
      externalPower: Boolean(flags & 4),
      usbHost: Boolean(flags & 8),
      page: byte(22),
      battery: byte(36) <= 100 ? byte(36) : null,
      millivolts: word(37),
      brightness: settings & 3,
      sensitivity: (settings >> 2) & 3,
      reverseScroll: Boolean(settings & 16),
      gestures: Boolean(settings & 32),
    };
  }
  return state;
}
