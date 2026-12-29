#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Bundle the generated Subdrift emulator into one file that opens from disk.

Run `python3 tools/build.py subdrift --web` first. Keep the upstream panel,
Web MIDI, IndexedDB and audio worklet, with no HTTP server or npm packages.
"""
from base64 import b64encode
from html import escape
import json
import os
from pathlib import Path
import re

APP = Path(__file__).resolve().parent
BUILD = APP / "build"
EMU = BUILD / "emu"
FONTS = BUILD / "fonts"

GUIDE = """
<section class="help" aria-label="Getting started">
  <div>
    <h2>Try a first take</h2>
    <p>Switch on, press <kbd>O</kbd> to record and wait for four clicks.
    Play a few keys and press <kbd>P</kbd> to stop. Press <kbd>P</kbd> again to listen.
    Turn SELECT to a new track to record over the first.</p>
  </div>
  <div>
    <h2>Play the panel</h2>
    <p>Drag knobs up or down. Click a key to play it or Shift-click to hold it.
    With the panel focused, <kbd>QWERTYUI</kbd> and <kbd>ASDFGHJK</kbd> play the white keys.
    <kbd>1234567890-</kbd> plays the black keys. Hold HOME for help.</p>
  </div>
  <div>
    <h2>Build a beat</h2>
    <p>Press SEQ. Choose a drum with the first six black keys and toggle steps
    with the white keys. Press ARP, then SEL to add the pattern to the song.
    Press HOME and turn SELECT back to a keyboard track.</p>
  </div>
</section>
<p>Stop and press SAVE to keep a song in this browser. Private windows and some
local file settings can prevent saving. Clearing browser data removes saved songs.</p>
"""


def replace(text, before, after):
    """Fail the build when the base changes an integration point."""
    if text.count(before) != 1:
        raise ValueError(f"Expected one {before!r} in the generated emulator")
    return text.replace(before, after)


def between(text, start, end, replacement):
    left = text.index(start)
    right = text.index(end, left)
    return text[:left] + replacement + text[right:]


def encoded(data):
    return b64encode(data).decode("ascii")


def module(path):
    # Static imports in the page's generated ES modules. Identical URLs keep
    # midi.js a singleton shared by the panel and the virtual MIDI port.
    src = re.sub(r'^(import .*?")([.]/[^"]+[.]js)";$',
                 lambda m: m[1] + module(path.parent / m[2]) + '";',
                 path.read_text(), flags=re.M)
    return "data:text/javascript;base64," + encoded(src.encode())


def worklet():
    # Each side-effect import registers one part on globalThis. Keep its
    # bindings private and its original order, then register the processor.
    src = re.sub(r'^import "([.]/[^"]+[.]js)";$',
                 lambda m: "{\n" + (EMU / m[1]).read_text() + "\n}",
                 (EMU / "app_worklet.js").read_text(), flags=re.M)
    return src + "\n" + (EMU / "worklet.js").read_text()


def screen_reader(page):
    # Use the system screen reader and live regions from the page. The
    # separate eSpeak worker belongs to the full hosted emulator.
    page = between(page, '    <label><input type="radio" name="speak" value="voice"',
                   '    <label><input type="radio" name="speak" value="off"', "")
    page = replace(page, '["sr", "voice", "off"]', '["sr", "off"]')
    page = between(page, '  if (speakMode() === "voice") {', 'if (speakMode() === "sr")', '  ')
    page = between(page, "async function voiceOn()", "document.querySelectorAll(", "")
    page = between(page, "  if (tts &&", '  if (speakMode() === "off")', "")
    page = replace(page, '    if (speakMode() === "voice") voiceOn();\n', "")
    # The base also supports builds without fm1-reader. In that case it
    # announces the firmware's own text directly.
    lib = EMU / "reader/words.js"
    lic = Path(os.getenv("FM1_READER") or APP.parent / ".toolchain/fm1-reader/web").parent / "LICENSE"
    if lib.exists() and lic.exists():
        header = (BUILD / "gen/ann_words.h").read_text()
        name = re.search(r'/([0-9a-f]+[.]json)"', header)[1]
        words = (APP / "web/words" / name).read_text().strip().replace("<", r"\u003c")
        page = replace(page, "./reader/words.js", module(lib))
        page = replace(page, "</main>", f"<!-- fm1-reader words.js\n{escape(lic.read_text())} -->\n</main>")
        loader = "async function loadWords() { const lib = await wordsLib; return lib ? lib.wordsOf(" + words + ") : []; }\n"
    else:
        page = between(page, "const wordsLib =", "function sysex(", "")
        loader = "async function loadWords() { return []; }\n"
    return between(page, "// the words file:", "function speak(", loader)


def main():
    page = (EMU / "index.html").read_text()
    css = re.sub(r"url\(([^)]+[.]woff2)\)",
                 lambda m: "url(data:font/woff2;base64," + encoded((FONTS / m[1]).read_bytes()) + ")",
                 (FONTS / "fonts.css").read_text())
    ofl = (FONTS / "OFL.txt").read_text()
    page = replace(page, '<link rel="stylesheet" href="../fonts/fonts.css">',
                   f"<style>/* {ofl} */\n{css}</style>")
    page = replace(page, '<details class="speak"', GUIDE + '<details class="speak"')
    page = screen_reader(page)
    page = replace(page, 'import("./app.js").catch(() => null)', f'import("{module(EMU / "app.js")}")')
    source = json.dumps(worklet()).replace("<", r"\u003c")
    wasm = encoded((EMU / "app.wasm").read_bytes())
    page = between(page, "    const [wasm] =", "    node = new AudioWorkletNode", f"""
    const wasm = Uint8Array.from(atob("{wasm}"), c => c.charCodeAt(0)).buffer;
    const url = URL.createObjectURL(new Blob([{source}], {{ type: "text/javascript" }}));
    try {{ await ac.audioWorklet.addModule(url); }}
    finally {{ URL.revokeObjectURL(url); }}
""")
    out = BUILD / "Subdrift.html"
    out.write_text(page, encoding="utf-8")
    print(f"{out} ({out.stat().st_size:,} bytes)")


if __name__ == "__main__":
    main()
