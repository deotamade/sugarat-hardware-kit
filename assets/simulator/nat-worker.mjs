// Sidecar for esp32sim's documented socket-level NAT protocol. It moves only guest network traffic.
export function openNatSocket(url, timeoutMs = 1600) {
  return new Promise((resolve) => {
    const socket = new WebSocket(url);
    socket.binaryType = 'arraybuffer';
    const timer = setTimeout(() => { socket.close(); resolve(null); }, timeoutMs);
    socket.onopen = () => { clearTimeout(timer); resolve(socket); };
    socket.onerror = () => { clearTimeout(timer); socket.close(); resolve(null); };
    socket.onclose = () => { clearTimeout(timer); resolve(null); };
  });
}

export function bridgeNat(socket, wasm, emu) {
  const inbound = [];
  const transmit = (data) => {
    if (socket.readyState === WebSocket.OPEN) socket.send(data);
  };
  socket.onmessage = ({ data }) => {
    if (data instanceof ArrayBuffer && data.byteLength >= 9 && inbound.length < 128) {
      inbound.push({ packet: new DataView(data), at: 9 });
    }
  };

  function deliver() {
    while (inbound.length) {
      const { packet, at } = inbound[0];
      const kind = packet.getUint8(0);
      const id = packet.getUint32(1, true);
      const arg = packet.getUint32(5, true);
      const length = packet.byteLength - at;
      const ptr = length ? wasm.esp32sim_alloc(length) : 0;
      let applied;
      try {
        if (length) new Uint8Array(wasm.memory.buffer, ptr, length).set(new Uint8Array(packet.buffer, at));
        applied = wasm.esp32sim_nat_event(emu, kind, id, arg, ptr, length);
      } finally {
        if (ptr) wasm.esp32sim_free(ptr, length);
      }
      if (kind === 3) {
        if (applied < length) { inbound[0].at += applied; break; }
        // Resume the host socket only once the guest has accepted this chunk.
        const ack = new DataView(new ArrayBuffer(9));
        ack.setUint8(0, 0);
        ack.setUint32(1, id, true);
        transmit(ack.buffer);
      }
      inbound.shift();
    }
  }

  function flush() {
    deliver();
    const bytes = wasm.esp32sim_nat_take(emu);
    if (bytes) transmit(new Uint8Array(wasm.memory.buffer, wasm.esp32sim_nat_ptr(emu), bytes));
  }
  return { flush };
}
