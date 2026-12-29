// SPDX-License-Identifier: MPL-2.0
// Run the *packaged* Switch on handler, not the original source or WASM.
// Stub just the DOM and the browser's two ends of an AudioWorklet connection.
import assert from "node:assert/strict";
import { resolveObjectURL } from "node:buffer";
import { readFileSync } from "node:fs";

const html = readFileSync(process.argv[2] || new URL("../build/Subdrift.html", import.meta.url), "utf8");
assert.doesNotMatch(html, /\b(?:src|href)=|\bfetch\s*\(|url\((?!data:)|import\("(?!data:)/);
const [, script] = html.match(/<script>([\s\S]*?)<\/script>/);
const fonts = [...html.matchAll(/url\(data:font\/woff2;base64,([^)]+)\)/g)];
assert.equal(fonts.length, 4);
for (const [, b64] of fonts) assert.equal(Buffer.from(b64, "base64").toString("ascii", 0, 4), "wOF2");

function element() {
  const attrs = {}, handlers = {};
  return {
    classList: { toggle() {} }, style: {}, dataset: {},
    appendChild() {}, append() {}, prepend() {}, insertBefore() {}, focus() {}, querySelector() {},
    setAttribute(k, v) { attrs[k] = v; }, getAttribute(k) { return attrs[k]; },
    getBBox() { return { x: 0, y: 0, width: 10, height: 10 }; },
    getContext() {
      return {
        createImageData: (w, h) => ({ data: new Uint8ClampedArray(w * h * 4) }),
        putImageData() {}, drawImage() {},
      };
    },
    addEventListener(kind, fn) { (handlers[kind] ??= []).push(fn); },
    async dispatch(kind, event) {
      assert.ok(handlers[kind], `missing ${kind} listener`);
      for (const fn of handlers[kind]) await fn(event);
    },
  };
}
const elements = new Map([...html.matchAll(/ id="([^"]+)"/g)].map(([, id]) => [id, element()]));
const byId = (id) => elements.get(id);
byId("shortcuts").checked = true;
const globalEvents = element();
let Processor, proc, client;
const frames = [];
Object.assign(globalThis, {
  window: globalThis, document: {
    head: element(), createElement: element, createElementNS: element, getElementById: byId,
    querySelector: (s) => s === ".bar" ? element() : { value: "sr" }, querySelectorAll: () => [],
  },
  addEventListener: globalEvents.addEventListener, matchMedia: element,
  ResizeObserver: class { observe() {} }, BroadcastChannel: undefined, setInterval: () => 1,
  // Denied local storage must still permit a live session.
  localStorage: undefined, indexedDB: undefined, fetch() { throw Error("unexpected network access"); },
  sampleRate: 48000, currentTime: 0,
  registerProcessor(name, constructor) { assert.equal(name, "fm1"); Processor = constructor; },
  AudioWorkletProcessor: class {
    port = { postMessage(data) {
      if (data.type === "frame") frames.push(data);
      client.onmessage({ data });
    } };
  },
  AudioContext: class {
    sampleRate = globalThis.sampleRate;
    audioWorklet = { async addModule(url) {
      const blob = resolveObjectURL(url);
      assert.equal(blob.type, "text/javascript");
      await import("data:text/javascript;base64," + Buffer.from(await blob.arrayBuffer()).toString("base64"));
    } };
    createGain() { return { gain: {}, connect() {} }; }
    resume() {}
  },
  AudioWorkletNode: class {
    constructor(ac, name) {
      assert.equal(name, "fm1");
      proc = new Processor();
      client = this.port = { postMessage: (data) => proc.port.onmessage({ data }) };
    }
    connect(gain) { return gain; }
  },
});

new Function(script)();
await byId("go").dispatch("click");
assert.ok(byId("start").hidden, byId("alert").textContent);
assert.equal(byId("controls").inert, false);
assert.match(byId("alert").textContent, /could not be read/);
const out = [new Float32Array(128), new Float32Array(128)];
function render(n) {
  let peak = 0;
  for (let i = 0; i < n; ++i) {
    proc.process([], [out]);
    globalThis.currentTime += 128 / sampleRate;
    for (const ch of out) for (const v of ch) peak = Math.max(peak, Math.abs(v));
  }
  return peak;
}
render(300);
assert.ok(frames.some((m) => m.fb?.length === 240 * 240 && m.fb.some(Boolean)));
await byId("controls").dispatch("keydown", { code: "KeyQ", preventDefault() {} });
const peak = render(80);
assert.ok(peak > 0.001 && peak <= 1, `expected a note, peak ${peak}`);
assert.ok(frames.some((m) => m.keys & 1), "white key 1 did not light up");
await globalEvents.dispatch("keyup", { code: "KeyQ" });
await new Promise((resolve) => setImmediate(resolve));
assert.ok(byId("said").textContent, "screen reader output missing");
console.log("Standalone emulator passed at 48 kHz with storage and network unavailable");
