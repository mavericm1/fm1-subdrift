// SPDX-License-Identifier: MPL-2.0
// A Web MIDI peer for the browser test. It requests both passes over flash.bin
// in 512-byte packets, compares every answer to the local release, and reboots.
export function virtualFM1({ image64, offset, length, product }) {
  const source = atob(image64);
  const midi = new EventTarget();
  const sim = window.sim = {
    text: "ota-FM-1_900", kind: 1, chip: 0x856014, uid: 7, starts: 0, bytes: 0,
    checks: 0, invalid: [], disconnected: false, running: false, rebootAs: product,
  };
  const input = { name: "FM-1 Update", state: "connected", open: async () => {} };
  const output = { ...input, send };
  midi.inputs = new Map([["in", input]]);
  midi.outputs = new Map([["out", output]]);
  Object.defineProperty(navigator, "requestMIDIAccess", { value: async ({ sysex }) => {
    if (!sysex) throw new Error("Missing SysEx permission");
    return midi;
  }});
  sim.cable = on => {
    input.state = output.state = on ? "connected" : "disconnected";
    midi.dispatchEvent(new Event("statechange"));
  };
  function bits(bytes, from, to) {
    const out = [];
    let n = 0, value = 0;
    for (const byte of bytes) {
      value |= byte << n;
      n += from;
      while (n >= to) {
        out.push(value & ((1 << to) - 1));
        n -= to;
        value >>>= to;
      }
    }
    if (to === 7 && n) out.push(value);
    return out;
  }
  function reply(cmd, body) {
    const sum = body.reduce((a, b) => a + b, 0);
    const frame = [0, 0x59, cmd, body.length & 255, body.length >>> 8, 0, ...body, ~sum & 255];
    const data = Uint8Array.from([0xf0, ...bits(frame, 8, 7), 0xf7]);
    queueMicrotask(() => input.onmidimessage?.({ data }));
  }

  let address, size, requests;
  function next() {
    [address, size] = requests.shift();
    reply(0x30, [0, address & 255, (address >>> 8) & 255, (address >>> 16) & 255,
      address >>> 24, size & 255, size >>> 8, 0]);
  }
  function send(packet) {
    if (packet.toString() === "240,34,36,53,127,247") {
      sim.starts++;
      if (sim.disconnected) { sim.cable(false); return; }
      requests = [[0, 64], [64, 80], [offset + 0x4000, 32]];
      function region(at, end) {
        for (; at < end; at += 512) requests.push([offset + at, 512]);
      }
      region(0, length);
      region(0x5000, length);
      region(0x4000, 0x5000);
      requests.push([0xf0000000, 8]);
      next();
      return;
    }
    const p = bits(packet.slice(1, -1), 7, 8);
    if (p[0] !== 0 || p[1] !== 0x59 || p.slice(6).reduce((a, b) => (a + b) & 255, 0) !== 255)
      sim.invalid.push("Invalid framing");
    if (p[2] === 0x11) {
      const id = new Uint8Array(27);
      const text = sim.running ? sim.rebootAs : sim.text;
      id.set(new TextEncoder().encode(sim.running && !p[3] ? text.slice(0, 8) : text));
      reply(0x11, id);
    } else if (p[2] === 0x12) {
      sim.checks++;
      const info = new Uint8Array(32);
      info.set([77, 66, 79, 79, 84, 1, sim.kind, 1]);
      new DataView(info.buffer).setUint32(10, 0x100000, true);
      new DataView(info.buffer).setUint32(14, sim.chip, true);
      info[18] = sim.uid;
      info.set([51, 46, 49], 28);
      reply(0x12, info);
    } else if (p[2] === 0x30 && sim.starts) {
      const view = new DataView(Uint8Array.from(p).buffer);
      if (view.getUint32(7, true) !== address || view.getUint16(11, true) !== size ||
          p.length !== size + 15) sim.invalid.push("Unexpected address or length");
      if (address === 0xf0000000) {
        if (String.fromCharCode(...p.slice(14, 21)) !== "success") sim.invalid.push("Bad completion");
        sim.running = true;
        input.name = output.name = "Subdrift FM-1";
        return;
      }
      if (source.slice(address, address + size) !== String.fromCharCode(...p.slice(14, -1)))
        sim.invalid.push("Unexpected firmware bytes");
      sim.bytes += size;
      next();
    } else {
      sim.invalid.push("Unexpected command " + p[2]);
    }
  }
}
