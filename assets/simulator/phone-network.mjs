const encoder = new TextEncoder();
const decoder = new TextDecoder();
const REQUEST_LIMIT = 160 * 1024;
const RESPONSE_LIMIT = 512 * 1024;

// The phone can reach HTTP on the connected virtual badge only.
export function phoneRequest({ method, path, contentType, token, body }) {
  if (!['GET', 'POST', 'PUT', 'DELETE'].includes(method) ||
      typeof path !== 'string' || !/^\/(?!\/)[A-Za-z0-9/_%.?=&-]{0,256}$/.test(path) ||
      (token && !/^[a-f0-9]{32}$/.test(token)) ||
      (contentType && contentType !== 'image/jpeg') ||
      !(body instanceof ArrayBuffer) || body.byteLength > REQUEST_LIMIT) {
    throw new Error('Invalid phone request');
  }
  const headers = [
    method + ' ' + path + ' HTTP/1.1',
    'Host: 192.168.4.1',
    'Connection: close',
    'Content-Length: ' + body.byteLength,
  ];
  if (contentType) headers.push('Content-Type: ' + contentType);
  if (token) headers.push('X-Cover-Token: ' + token);
  const header = encoder.encode(headers.join('\r\n') + '\r\n\r\n');
  const request = new Uint8Array(header.length + body.byteLength);
  request.set(header);
  request.set(new Uint8Array(body), header.length);
  return request;
}

export function createPhoneNetwork(wasm, emu, withBytes, post) {
  let watching = false;
  let connected = false;
  const scanBuffer = new Uint8Array(32);
  let nextScan = 0;
  let lastHotspot = null;
  let request;
  const tell = (id, result) => post({ phoneResponse: { id, ...result } }, result.body ? [result.body] : []);

  function reset(clearScan = false) {
    if (request) tell(request.id, { error: true });
    if (clearScan) lastHotspot = null;
    watching = connected = false;
    request = undefined;
  }

  function handle(message) {
    if (message.op === 'phone-join') {
      reset();
      watching = wasm.sugarat_phone_join && withBytes(encoder.encode(message.ssid), (sp, sn) =>
        withBytes(encoder.encode(message.password), (pp, pn) => wasm.sugarat_phone_join(emu(), sp, sn, pp, pn))) === 0;
      if (!watching) post({ phoneState: 'error' });
      return;
    }
    if (message.op === 'phone-leave') {
      reset();
      wasm.sugarat_phone_leave?.(emu());
      return;
    }
    try {
      if (!connected || request) throw new Error('Phone is not ready');
      const raw = phoneRequest(message);
      if (withBytes(raw, (p, n) => wasm.sugarat_phone_request(emu(), p, n)) !== 0) throw new Error('Badge unavailable');
      request = { id: message.id, buffer: new Uint8Array(RESPONSE_LIMIT), size: 0, cursor: 0, deadline: performance.now() + 22000 };
    } catch {
      tell(message.id, { error: true });
    }
  }

  function finish(result) {
    tell(request.id, result);
    request = undefined;
  }

  function pump() {
    const now = performance.now();
    if (wasm.sugarat_phone_scan && now >= nextScan) {
      nextScan = now + 250;
      const hotspot = withBytes(scanBuffer, (pointer) => {
        const result = wasm.sugarat_phone_scan(emu(), pointer);
        const length = result & 0xff;
        if (!length) return null;
        const ssid = decoder.decode(new Uint8Array(wasm.memory.buffer, pointer, length));
        return { ssid, secured: Boolean(result & 0x100) };
      });
      if (hotspot?.ssid !== lastHotspot?.ssid || hotspot?.secured !== lastHotspot?.secured) {
        lastHotspot = hotspot;
        post({ phoneHotspot: hotspot });
      }
    }
    if (request) {
      const length = wasm.sugarat_phone_response(emu());
      const current = request;
      if (current.size + length > RESPONSE_LIMIT || performance.now() > current.deadline) {
        finish({ error: true });
      } else {
        if (length) {
          const pointer = wasm.sugarat_phone_response_ptr(emu());
          current.buffer.set(new Uint8Array(wasm.memory.buffer, pointer, length), current.size);
          current.size += length;
        }
        const closed = wasm.sugarat_phone_closed(emu()) !== 0;
        if (!current.headers) {
          const bytes = current.buffer;
          while (current.cursor + 3 < current.size) {
            const i = current.cursor++;
            if (bytes[i] !== 13 || bytes[i+1] !== 10 || bytes[i+2] !== 13 || bytes[i+3] !== 10) continue;
            const [status, ...headers] = decoder.decode(bytes.subarray(0, i)).split('\r\n');
            current.status = Number(/^HTTP\/1\.[01] (\d{3})\b/.exec(status)?.[1]);
            current.headers = new Map(headers.map(line => {
              const colon = line.indexOf(':');
              return [line.slice(0, colon).toLowerCase(), line.slice(colon + 1).trim()];
            }));
            current.start = i + 4;
            break;
          }
        }
        if (current.headers) {
          const declared = current.headers.get('content-length');
          const end = declared === undefined ? (closed ? current.size : Infinity) : current.start + Number(declared);
          if (!current.status || Number.isNaN(end) || end < current.start || current.headers.has('transfer-encoding')) {
            finish({ error: true });
          } else if (current.size >= end) {
            finish({
              status: current.status,
              contentType: current.headers.get('content-type'),
              location: current.headers.get('location'),
              body: current.buffer.slice(current.start, end).buffer,
            });
          }
        }
        if (request && closed) finish({ error: true });
      }
    }
    if (!watching) return;
    const ready = wasm.sugarat_phone_connected(emu()) !== 0;
    if (ready !== connected) {
      connected = ready;
      post({ phoneState: ready ? 'connected' : 'disconnected' });
    }
  }
  return { handle, pump, reset };
}
