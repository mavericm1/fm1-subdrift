// SPDX-License-Identifier: MPL-2.0
// Use only m-bootloader's MIDI mode. It checks the image, preserves the boot
// area and restarts the unit itself. No automatic switch from running firmware.
import { Updater, pack7, parseFrame, hasLoader } from "./fm1ota.js";
import { pairs } from "./fm1ports.js";
import { productOf, logicalImage, checkUfw, sha256hex, ufwEntries } from "./fm1pkg.js";

const $ = (id) => document.getElementById(id);
const release = document.querySelector("main").dataset;
const boot = $("boot"), backup = $("backup"), connect = $("connect"), flash = $("flash");
const progress = $("progress"), pick = $("pick"), port = $("port"), message = $("message");
const review = $("review"), startFlash = $("start-flash");
let image, flashSize, midi, selected, busy = false, writing = false, done = false;
const agreed = () => boot.checked && backup.checked;
const live = (pair) => pairs(midi).some(p => p.input === pair.input && p.output === pair.output);

function say(text, state = "") {
  message.dataset.state = state;
  message.textContent = text;
}

function buttons() {
  boot.disabled = backup.disabled = !image || busy || done;
  // Keep both buttons in their own positions. A second click on Connect
  // must never land on Flash, even when MIDI permission is already granted.
  port.disabled = !!selected || busy || !agreed();
  connect.hidden = flash.hidden = done;
  connect.disabled = !!selected || !image || busy || !agreed() || (!pick.hidden && !port.value);
  flash.disabled = !selected || !agreed() || busy || done;
}

function reset() {
  if (review.open) review.close();
  selected = null;
  pick.hidden = true;
  port.replaceChildren();
  connect.textContent = "Connect FM-1";
  $("hint").textContent = "Connecting only checks the device. You’ll review the installation before writing.";
  buttons();
}

async function prepare() {
  boot.checked = backup.checked = false;
  try {
    const response = await fetch(release.file, { cache: "no-store" });
    if (!response.ok) throw new Error("Firmware download failed.");
    const bytes = new Uint8Array(await response.arrayBuffer());
    if (await sha256hex(bytes) !== release.sha256 || productOf(bytes) !== release.product ||
        !/^FM-1_78[0-9]{6}$/.test(release.product)) throw new Error("Wrong firmware or checksum.");
    const logical = logicalImage(bytes);
    checkUfw(logical);
    const part = ufwEntries(logical)[0];
    if (!hasLoader(logical) || !part || part.len <= 0x4000 || part.len > 0xff000 || part.len % 4096)
      throw new Error("Unsupported FM-1 flash layout.");
    $("checked").textContent = "File verified";
    $("checked").dataset.state = "ok";
    if (!window.isSecureContext || !navigator.requestMIDIAccess) {
      say("USB MIDI is unavailable here. Open this page over HTTPS in desktop Chrome or Edge. The emulator works without MIDI.", "error");
      return;
    }
    image = logical;
    flashSize = part.len;
    say("Confirm both preparation steps to connect.");
    buttons();
  } catch (error) {
    $("checked").textContent = "File unavailable";
    say("Firmware verification failed. Reload this page before trying again. " + error.message, "error");
  }
}

// m-bootloader docs/SPEC.md `11.6. ota-FM-1_900 alone could be a different
// updater. The INFO frame must identify the installed loader, not a RAM stage.
const INFO = [0xf0, ...pack7([0, 0x59, 0x12, 0, 0, 0, 0xff]), 0xf7];
const noBoot = "Could not verify m-bootloader. Install the current version with M-Flasher, then hold PLAY at startup and select MIDI MODE.";

async function identify(link) {
  link.drain();
  if (!link.send(INFO)) throw new Error("The USB port disconnected.");
  const end = Date.now() + 2000;
  while (Date.now() < end) {
    const packet = await link.read(end - Date.now());
    if (!packet) break;
    const frame = parseFrame(packet);
    if (frame?.cmd !== 0x12) continue;
    const b = Uint8Array.from(frame.body);
    if (b.length < 29 || String.fromCharCode(...b.slice(0, 5)) !== "MBOOT" ||
        b[5] !== 1 || b[6] !== 1 || b.at(-1) !== 0) break;
    const view = new DataView(b.buffer);
    if (view.getUint32(10, true) !== 0x100000 || ![0x856014, 0xb36014].includes(view.getUint32(14, true)))
      throw new Error("Unsupported flash chip. This release is for the 1 MiB FM-1 only.");
    // Keep the unit identifier only in this tab for the second check, never in the UI or storage.
    return { uid: b.slice(18, 26).join(","), version: String.fromCharCode(...b.slice(28, -1)) };
  }
  throw new Error(noBoot);
}

function choosePort() {
  const ports = pairs(midi).filter(p => p.name);
  if (!ports.length) throw new Error("No USB MIDI pair found. Check the data cable and select MIDI MODE on the FM-1.");
  const candidates = ports.filter(p => /fm-?1/i.test(p.name));
  const name = !pick.hidden ? port.value : candidates.length === 1 ? candidates[0].name : null;
  if (!name) {
    port.replaceChildren(new Option("Select the FM-1 port…", ""));
    for (const p of ports) port.add(new Option(p.name, p.name));
    pick.hidden = false;
    connect.textContent = "Check port";
    say("Choose only the MIDI port for your FM-1, then check the device.");
    return null;
  }
  const matches = ports.filter(p => p.name === name);
  if (matches.length !== 1 || ports.some(p => p !== matches[0] && p.output === matches[0].output))
    throw new Error("The port is missing or ambiguous. Connect only one FM-1 and try again.");
  return matches[0];
}

async function checkDevice(up, pair, use) {
  if (!live(pair)) throw new Error("The selected USB port disappeared. Reconnect the FM-1.");
  const dev = await up.find(null, pair.name);
  if (!dev) throw new Error("No answer. Close other MIDI apps and check that the FM-1 shows MIDI MODE.");
  try {
    if (dev.link.input !== pair.input || dev.link.output !== pair.output || dev.id.text !== "ota-FM-1_900")
      throw new Error(noBoot);
    const info = await identify(dev.link);
    if (dev.link.lost || !live(pair)) throw new Error("The device disconnected. Check the cable and reconnect.");
    await use(dev, info);
  } finally {
    dev.link.close();
  }
}

for (const box of [boot, backup]) box.addEventListener("change", () => {
  reset();
  say(agreed() ? "Ready to check the FM-1 in MIDI mode." : "Confirm both preparation steps to connect.");
});
port.addEventListener("change", buttons);

connect.addEventListener("click", async () => {
  if (connect.disabled || busy || !image || !agreed()) return;
  busy = true;
  buttons();
  say("Checking the USB MIDI connection…");
  try {
    if (!midi) {
      midi = await navigator.requestMIDIAccess({ sysex: true });
      midi.addEventListener("statechange", () => {
        if (!busy && !done && selected && !live(selected.pair)) {
          reset();
          say("FM-1 disconnected. Reconnect and check the device again.", "error");
        }
      });
    }
    const pair = choosePort();
    if (!pair) return;
    const up = new Updater(midi);
    up.classic = true; // m-bootloader requests at most 512 bytes per message
    up.setNames(["subdrift"]);
    await checkDevice(up, pair, (_dev, info) => {
      selected = { up, pair, uid: info.uid };
      connect.textContent = "FM-1 connected";
      $("target").textContent = `Install Subdrift ${release.version} on ${pair.name} using m-bootloader ${info.version}.`;
      say(`FM-1 verified on ${pair.name} · m-bootloader ${info.version} · MIDI MODE`, "ok");
      $("hint").textContent = "Flashing replaces the current firmware. Leave the cable and power connected until the FM-1 restarts.";
    });
  } catch (error) {
    reset();
    say(["NotAllowedError", "SecurityError"].includes(error.name)
      ? "MIDI access was denied. Allow MIDI with SysEx in this site’s permissions and try again."
      : error.message, "error");
  } finally {
    busy = false;
    buttons();
  }
});

function guard(event) {
  event.preventDefault();
  event.returnValue = "";
}

async function install(lock) {
  if (!lock) throw new Error("Another tab is using the installer. Finish that operation first.");
  const { up, pair, uid } = selected;
  await checkDevice(up, pair, async (dev, info) => {
    if (info.uid !== uid || !agreed()) throw new Error("The device or confirmation changed. Reconnect and check again.");
    writing = true;
    window.addEventListener("beforeunload", guard);
    flash.textContent = "Installing…";
    progress.hidden = false;
    progress.value = 0;
    say("The FM-1 is checking the package. Keep USB connected.");
    let last = -1;
    // MIDI mode first verifies all of flash.bin and then rereads the app
    // sectors to program them. Leave the last step for the restart check.
    const result = await up.write(dev, image, (step, _reads, bytes) => {
      if (step !== "write") return;
      const pct = Math.min(99, Math.floor(100 * bytes / (2 * flashSize - 0x4000)));
      if (pct === last) return;
      last = pct;
      progress.value = pct;
      if (bytes >= flashSize && message.dataset.state !== "write")
        say("Writing Subdrift. Keep this tab open and do not unplug the FM-1.", "write");
    });
    if (!result.finished) throw new Error("The transfer stopped before the FM-1 confirmed completion. See recovery instructions below.");
  });
  say("Transfer complete. Waiting for Subdrift to start…");
  const back = await up.waitFor(id => id.model === "FM-1", 45000);
  if (back) await up.settle(back, release.product);
  if (back?.id.text !== release.product)
    throw new Error("The transfer finished, but the running version could not be confirmed. Check the FM-1 screen before taking any further action.");
  done = true;
  progress.value = 100;
  say(`Subdrift ${release.version} is running on your FM-1.`, "ok");
  $("finished").hidden = false;
  $("hint").textContent = "You can disconnect the USB cable now.";
}

let armReview;
flash.addEventListener("click", () => {
  if (flash.disabled || busy || !selected || !agreed() || done) return;
  // At some scroll positions the dialog can cover the click that opened
  // it. Do not let the second press of a double-click accept the dialog.
  clearTimeout(armReview);
  startFlash.disabled = true;
  review.showModal();
  armReview = setTimeout(() => { startFlash.disabled = false; }, 650);
});
$("cancel").addEventListener("click", () => review.close());
startFlash.addEventListener("click", async event => {
  if (!review.open || startFlash.disabled || event.detail > 1 || busy || !selected || !agreed() || done) return;
  review.close();
  busy = true;
  buttons();
  say("Rechecking m-bootloader on the same FM-1…");
  try {
    await navigator.locks.request("subdrift-flash", { ifAvailable: true }, install);
  } catch (error) {
    reset();
    boot.checked = backup.checked = false;
    progress.hidden = true;
    flash.textContent = "Flash Subdrift " + release.version;
    say(error.message + (writing ? "" : " No firmware was sent."), "error");
  } finally {
    window.removeEventListener("beforeunload", guard);
    writing = busy = false;
    buttons();
  }
});

prepare();
