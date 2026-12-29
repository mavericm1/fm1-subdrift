// SPDX-License-Identifier: MPL-2.0
// Exercise the actual Pages artifact in Chrome. HTTPS requests are served in
// memory from the build directory and Web MIDI is always virtual.
import assert from "node:assert/strict";
import { existsSync, readFileSync, readdirSync } from "node:fs";
import { join, resolve } from "node:path";
import { chromium } from "playwright-core";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { productOf, logicalImage, ufwEntries } from "../../../web/fm1pkg.js";
import { unzip } from "../../../web/companion/zip.js";
import { virtualFM1 } from "./midi.mjs";

const here = fileURLToPath(new URL(".", import.meta.url));
const root = resolve(here, "../../build/pages");
const url = "https://mavericm1.github.io/fm1-subdrift/";
const capture = process.argv.includes("--screenshots");
const chrome = process.env.CHROME || execFileSync("/bin/sh", ["-c", "command -v google-chrome || command -v chromium"], { encoding: "utf8" }).trim();
const browser = await chromium.launch({ executablePath: chrome, chromiumSandbox: true });
const errors = [];
const type = { html: "text/html", css: "text/css", js: "text/javascript", svg: "image/svg+xml", fwsc: "application/octet-stream" };
console.log("Chromium", browser.version());

async function session(mock = false) {
  const ctx = await browser.newContext({ viewport: { width: 1366, height: 800 } });
  ctx.setDefaultTimeout(12000);
  ctx.on("page", p => p.on("pageerror", err => errors.push(err.message)));
  await ctx.route("**/*", async route => {
    const request = route.request();
    const path = request.url().split("?")[0];
    const name = path.slice(url.length) + (path.endsWith("/") ? "index.html" : "");
    const file = join(root, name);
    if (!path.startsWith(url) || !existsSync(file)) {
      errors.push("Unexpected request: " + path);
      return route.abort();
    }
    const body = readFileSync(file);
    if (name.endsWith(".fwsc") && request.frame().url().endsWith("?bad")) body[42] ^= 1;
    await route.fulfill({ contentType: type[name.split(".").at(-1)], body });
  });
  if (!mock) await ctx.addInitScript(() => {
    window.midiRequests = 0;
    Object.defineProperty(navigator, "requestMIDIAccess", { configurable: true, value: async () => {
      window.midiRequests++;
      throw new DOMException("MIDI disabled in this test", "NotAllowedError");
    }});
  });
  return ctx;
}

async function picture(page, name) {
  await page.evaluate(() => document.fonts.ready);
  const width = await page.evaluate(() => document.documentElement.scrollWidth - innerWidth);
  assert.equal(width, 0, name + " overflows viewport");
  if (capture) await page.screenshot({ path: join(root, "../" + name + ".png"), fullPage: true });
}

async function emulator() {
  const ctx = await session();
  const page = await ctx.newPage();
  await page.addInitScript(() => {
    const connect = AudioNode.prototype.connect;
    AudioNode.prototype.connect = function(target, ...rest) {
      if (target instanceof AudioDestinationNode) {
        const analyser = this.context.createAnalyser();
        window.audioClock = () => this.context.currentTime;
        connect.call(this, analyser);
        window.peak = () => {
          const samples = new Float32Array(analyser.fftSize);
          analyser.getFloatTimeDomainData(samples);
          return Math.max(...samples.map(Math.abs));
        };
      }
      return connect.call(this, target, ...rest);
    };
  });
  await page.goto(url);
  await picture(page, "emulator");
  await page.getByRole("button", { name: "Switch on" }).click();
  await page.waitForFunction(() => document.querySelector("#start").hidden || document.querySelector("#alert").textContent);
  assert.equal(await page.locator("#alert").textContent(), "");
  await page.waitForFunction(() => {
    const c = document.querySelector("#screen");
    return c.getContext("2d").getImageData(0, 0, c.width, c.height).data.some((v, i) => i % 4 !== 3 && v);
  });
  await page.keyboard.down("q");
  await page.waitForFunction(() => window.peak() > 0.001);
  await page.keyboard.up("q");
  await picture(page, "playing");
  assert.equal(await page.evaluate(() => window.midiRequests), 0);
  console.log("Switch on, panel display, keyboard note and live Web Audio passed");

  // Wait for the count-in on the audio clock. Reload right after SAVE, well
  // before the first beta's periodic data check would have stored the take.
  const playFor = async seconds => {
    const until = await page.evaluate(n => window.audioClock() + n, seconds);
    await page.waitForFunction(t => window.audioClock() >= t, until);
  };
  await page.keyboard.press("o", { delay: 80 });
  await playFor(2.4);
  for (const key of ["q", "a", "w"]) {
    await page.keyboard.press(key, { delay: 160 });
    await playFor(0.09);
  }
  await page.keyboard.press("p", { delay: 80 });
  await page.getByRole("button", { name: /^SAVE/ }).click({ delay: 100 });
  await page.waitForFunction(() => document.querySelector("#said").textContent.includes("Saved Song 1"));
  await page.reload();
  await page.locator("#go").click();
  await page.waitForFunction(() => document.querySelector("#start").hidden);
  await playFor(0.25);
  await page.keyboard.press("p", { delay: 80 });
  await page.waitForFunction(() => window.peak() > 0.001);
  await page.keyboard.press("p", { delay: 80 });
  console.log("Recorded a take, reloaded immediately after saving and heard playback");

  const songs = await ctx.newPage();
  await songs.goto(url + "songs/");
  await songs.locator("#connect").click();
  await songs.waitForFunction(() => !document.querySelector("#filesCard").hidden || document.querySelector("#alert").textContent);
  assert.equal(await songs.locator("#alert").textContent(), "");
  assert.match(await songs.locator("#status").textContent(), /Subdrift/);
  await songs.locator("#files").getByText("song1.sdr", { exact: false }).first().waitFor();
  assert.equal(await songs.evaluate(() => window.midiRequests), 0);
  const download = songs.waitForEvent("download");
  await songs.locator("#backupAll").click();
  const zip = readFileSync(await (await download).path());
  const files = new Map((await unzip(new Uint8Array(zip))).map(f => [f.name, f.data]));
  assert.ok(files.has("files/song2.sdr"));
  const song = files.get("files/song1.sdr");
  assert.equal(String.fromCharCode(...song.slice(0, 4)), "SDR1");
  assert.equal(song.length, 1852 + 3 * 8, "three recorded events in the exported song");
  await picture(songs, "songs");
  console.log("Emulator song backup ZIP downloaded in another tab without Web MIDI");

  const guide = await ctx.newPage();
  await guide.goto(url + "guide/");
  assert.ok(await guide.locator("img").count() > 3);
  await guide.evaluate(() => Promise.all([...document.images].map(i => {
    i.loading = "eager";
    return i.decode();
  })));
  for (const view of [page, songs, guide]) {
    await view.setViewportSize({ width: 375, height: 812 });
    await picture(view, "phone-" + (view.url().slice(url.length).split("/")[0] || "emulator"));
  }
  console.log("Playing guide illustrations and small-screen layouts passed");
  await ctx.close();
}

async function installer() {
  const ctx = await session();
  const page = await ctx.newPage();
  await page.goto(url + "install/");
  await page.locator("#boot:enabled").waitFor();
  await picture(page, "installer");
  await page.setViewportSize({ width: 375, height: 812 });
  await picture(page, "phone-installer");
  assert.ok(await page.getByText("Install m-bootloader first", { exact: true }).isVisible());
  assert.ok(await page.locator("#connect").isDisabled());
  await page.locator("#boot").check();
  assert.ok(await page.locator("#connect").isDisabled());
  await page.locator("#backup").check();
  assert.ok(await page.locator("#connect").isEnabled());
  assert.ok(await page.locator("#flash").isDisabled());
  assert.equal(await page.evaluate(() => window.midiRequests), 0);
  await page.locator("#connect").click();
  await page.locator('#message[data-state="error"]').waitFor();
  assert.match(await page.locator("#message").textContent(), /denied/);
  assert.ok(await page.locator("#flash").isDisabled());
  await page.goto(url + "install/?bad");
  await page.locator('#message[data-state="error"]').waitFor();
  assert.match(await page.locator("#message").textContent(), /verification failed/);
  assert.equal(await page.evaluate(() => window.midiRequests), 0);
  assert.ok(await page.locator("#connect").isDisabled());
  await page.addInitScript(() => Object.defineProperty(navigator, "requestMIDIAccess", { value: undefined }));
  await page.goto(url + "install/");
  await page.locator('#message[data-state="error"]').waitFor();
  assert.match(await page.locator("#message").textContent(), /unavailable/);
  assert.ok(await page.locator("#connect").isDisabled());
  console.log("Bootloader and backup warnings, denied access, corrupted download and unsupported browser passed");
  await ctx.close();
}

async function transfer() {
  const ctx = await session(true);
  const page = await ctx.newPage();
  const [fw] = readdirSync(join(root, "firmware"));
  const file = new Uint8Array(readFileSync(join(root, "firmware", fw)));
  const image = logicalImage(file);
  const { off, len } = ufwEntries(image)[0];
  await page.addInitScript(virtualFM1, {
    image64: Buffer.from(image).toString("base64"), offset: off, length: len, product: productOf(file),
  });
  await page.goto(url + "install/");
  const connect = page.locator("#connect"), flash = page.locator("#flash");
  const review = page.locator("#review"), start = page.locator("#start-flash");
  const ready = () => page.locator("#flash:enabled").waitFor();
  const confirm = async () => {
    await page.locator("#boot").check();
    await page.locator("#backup").check();
  };
  async function refused(reason) {
    await page.locator('#message[data-state="error"]').waitFor();
    assert.match(await page.locator("#message").textContent(), reason);
    assert.ok(await flash.isDisabled());
    assert.equal(await page.evaluate(() => sim.starts), 0);
  }
  await confirm();
  for (const text of ["FM-1_016", "ota-FM-1_016", "ota-SMK-37 Pro_900"]) {
    await page.evaluate(id => sim.text = id, text);
    await connect.click();
    await refused(/m-bootloader/);
  }
  await page.evaluate(() => { sim.text = "ota-FM-1_900"; sim.kind = 2; });
  await connect.click();
  await refused(/m-bootloader/);
  await page.evaluate(() => { sim.kind = 1; sim.chip = 0x123456; });
  await connect.click();
  await refused(/flash chip/);
  await page.evaluate(() => sim.chip = 0x856014);
  const rect = await connect.boundingBox();
  await page.mouse.dblclick(rect.x + rect.width / 2, rect.y + rect.height / 2, { delay: 60 });
  await ready();
  assert.ok(await review.isHidden());
  assert.equal(await page.evaluate(() => sim.starts), 0, "double-clicking Connect must be read-only");
  await flash.click();
  await review.waitFor();
  assert.equal(await page.evaluate(() => document.activeElement.id), "cancel");
  assert.match(await review.textContent(), /m-bootloader 3.1/);
  const startBounds = await start.boundingBox();
  assert.ok(await start.isDisabled());
  // A rapid second click can land where the dialog appeared.
  await page.mouse.click(startBounds.x + 10, startBounds.y + 10);
  assert.ok(await review.isVisible());
  await page.locator("#start-flash:enabled").waitFor();
  await picture(page, "review");
  await page.locator("#cancel").click();
  assert.equal(await page.evaluate(() => sim.starts), 0);
  await flash.click();
  await page.keyboard.press("Escape");
  await review.waitFor({ state: "hidden" });
  await flash.click();
  await page.evaluate(() => sim.cable(false));
  assert.ok(await review.isHidden());
  await refused(/disconnected/);
  console.log("Double-click, cancel, Escape and disconnect during review sent no firmware");
  await page.evaluate(() => sim.cable(true));
  await connect.click();
  await ready();
  await page.locator("#boot").uncheck();
  assert.ok(await flash.isDisabled());
  await confirm();
  await connect.click();
  await ready();
  await flash.click();
  await page.evaluate(() => sim.uid++);
  await start.click();
  await refused(/changed/);
  console.log("Stock, wrong model, RAM stage, unknown flash, unplug, withdrawn consent and device swap blocked");
  await page.evaluate(() => { sim.chip = 0xb36014; sim.disconnected = true; });
  await confirm();
  await connect.click();
  await flash.click();
  await start.click();
  await page.locator('#message[data-state="error"]').waitFor();
  assert.match(await page.locator("#message").textContent(), /stopped/);
  assert.ok(await flash.isDisabled());
  assert.ok(!await page.locator("#boot").isChecked());
  await page.evaluate(() => { sim.cable(true); sim.disconnected = false; });
  await confirm();
  await connect.click();
  await ready();
  assert.equal(await page.evaluate(() => sim.starts), 1);
  await flash.click();
  await start.click();
  assert.ok(await flash.isDisabled());
  await page.locator("#finished").waitFor({ timeout: 90000 });
  const result = await page.evaluate(() => [sim.starts, sim.bytes, sim.invalid, sim.running]);
  assert.deepEqual(result, [2, 64 + 80 + 32 + 2 * len - 0x4000, [], true]);
  assert.match(await page.locator("#message").textContent(), /is running/);
  console.log("Interrupted write, retry, complete two-pass transfer and reboot identity passed (" + result[1] + " bytes)");
  await ctx.close();
}

try {
  await emulator();
  await installer();
  await transfer();
  assert.deepEqual(errors, []);
} finally {
  await browser.close();
}
