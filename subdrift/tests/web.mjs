// SPDX-License-Identifier: MPL-2.0
// Run the same WASM and AudioWorklet loaded by the browser. Test the round trip
// from user input through the browser's data area to playback on a fresh boot.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { startEmu } from "../../tests/emu_harness.mjs";

const [, , dir, hz] = process.argv;
const emu = await startEmu(dir, { sampleRate: Number(hz) });
const button = (key) => {
  emu.send({ type: "buttons", mask: 1 << key });
  const peak = emu.run(55);
  emu.send({ type: "buttons", mask: 0 });
  return Math.max(peak, emu.run(55));
};
const midi = (data) => emu.send({ type: "app", part: "midi", data });
const notes = () => emu.take("midi").flatMap(m => m.msgs)
  .filter(m => m[0] < 0xa0).map(m => Array.from(m));
const HOME = 6, SAVE = 7, PLAY = 10, REC = 11;
assert.equal(emu.take("ready").length, 1);
emu.run(700);
const frames = emu.take("frame");
assert(frames.some(f => f.fb?.length === 240*240 && f.fb.some(Boolean)), "LCD did not draw");
assert(frames.some(f => f.buttons & (1 << HOME)), "Song page light");
emu.send({type: "enc", role: 6, n: -1}); // disable count-in
emu.run(80);
const start = emu.ex.web_now();
button(REC);
midi([0x90, 69, 101]);
const peak = emu.run(400);
assert(peak > 0.01 && peak <= 1);
const played = emu.take("frame");
assert(played.some(f => (f.keys & 1 << 16) && (f.buttons & 1 << REC)), "key and record lights");
midi([0x80, 69, 0]);
emu.run(100);
button(PLAY);
assert.deepEqual(notes(), [], "live MIDI must not echo back to its source");
assert(Math.abs(emu.ex.web_now() - start - 720) < 16, "audio clock drifted");
assert(emu.take("frame").at(-1).buttons & 1 << SAVE, "unsaved indicator");
button(SAVE);
assert(!(emu.take("frame").at(-1).buttons & 1 << SAVE), "save did not finish");
emu.send({type: "app", part: "data", dump: 1});
const saved = emu.take("data").at(-1);
assert(saved.dump && Buffer.from(saved.data).includes("SDR1"), "no project in browser storage");
const wasm = Uint8Array.from(readFileSync(dir + "/app.wasm")).buffer;
await emu.send({type: "load", wasm, master: 4096, parts: { data: saved.data }});
assert.equal(emu.take("ready").length, 1);
emu.run(750);
button(PLAY);
assert(emu.run(800) > 0.01, "no audio from reloaded performance");
assert.deepEqual(notes(), [[0x90, 69, 101], [0x80, 69, 0]]);
assert(!(emu.take("frame").at(-1).buttons & 1 << PLAY), "song failed to stop");
console.log("Emulator recording, lights, MIDI, persistence and playback passed at", hz, "Hz.");
