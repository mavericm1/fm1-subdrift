# Subdrift for the M-VAVE FM-1

[![Build and verify firmware](https://github.com/mavericm1/fm1-subdrift/actions/workflows/firmware.yml/badge.svg)](https://github.com/mavericm1/fm1-subdrift/actions/workflows/firmware.yml)
[![Emulator and installer](https://github.com/mavericm1/fm1-subdrift/actions/workflows/pages.yml/badge.svg)](https://github.com/mavericm1/fm1-subdrift/actions/workflows/pages.yml)

Record a song one part at a time. Play from the beginning to the end, rewind and add another instrument. Only the drum track uses repeating patterns. The three keyboard parts are continuous performances on a shared timeline.

**[Play in your browser](https://mavericm1.github.io/fm1-subdrift/)** · **[Install on FM-1](https://mavericm1.github.io/fm1-subdrift/install/)** · [Playing guide](https://mavericm1.github.io/fm1-subdrift/guide/) · [Offline downloads](https://github.com/mavericm1/fm1-subdrift/releases)

![Song timeline](subdrift/docs/img/song.png)
![Piano roll](subdrift/docs/img/roll.png)
![Drum chain](subdrift/docs/img/chain.png)

## First take

Open the [emulator](https://mavericm1.github.io/fm1-subdrift/) and choose **Switch on**. You can also open **Subdrift.html** from a release offline, or use an FM-1 running Subdrift.

In the original **0.1.0-beta1 offline download**, leave the tab open for at least three seconds after **SAVE** so the browser can finish storing the song. The online emulator saves on the next screen update.

1. Press **REC** and count four clicks. Play as many bars as you like.
2. Press **PLAY** to finish. Press it again to listen.
3. Stop, turn **SELECT** to the next track and press **REC** to play along with the first.
4. Press **EDIT** to correct timing, pitch, velocity and length. Use **ENV** to change the instrument, **LFO** to arm recording of knob moves and **FX** to mix.
5. Press **SEQ** to make a beat. Black keys select drums and white keys set steps. Press **ARP**, then **SEL** to add the beat to the song. Set its length with **K1**.
6. Stop and release the keys, then press **SAVE**. Press **GLO** and **SEL** to undo an edit. Hold **HOME** at any time for help.

The recorder stores note events and synth controls. Capture the finished stereo mix over USB audio if you need a sound file. The offline emulator runs the firmware app in WebAssembly and uses browser storage when available.

## What's in the instrument

- One 16-voice keyboard engine with a separate patch per track, eight starting sounds and seven waveforms.
- Three linear tracks, punch-in overdubbing, optional snap, sustain pedal input, count-in and metronome. Scroll the piano roll from quarter-note steps down to individual ticks.
- Six drum voices, 16 one-bar patterns and 128 chain sections with repeats and rests.
- Per-track level, mute, pan, two-band EQ and send to a shared stereo reverb. The master compressor follows the mix.
- Two song slots with recovery copies and USB backup to `.sdr` files. Each song has 8,192 note and motion events shared across its keyboard tracks. Silence and drum steps cost no events. The timeline is 4/4 at 96 PPQ, 40–240 bpm, up to bar 9,999.
- FM-1 panel, USB and TRS MIDI input, USB MIDI output on channels 1–3 and 10, and stereo USB audio. Bluetooth and USB host mode are disabled.

![Drum editor](subdrift/docs/img/drums.png)
![Synth controls](subdrift/docs/img/synth.png)
![Four-channel mixer](subdrift/docs/img/mix.png)

## Installation

**Install m-bootloader first.** Use [M-Flasher](https://github.com/tidelands/m-flasher/releases/latest) to make a full backup of the FM-1, then choose **Flash bootloader → Install m-bootloader**. Keep the backup files together. See the [M-Flasher instructions](https://github.com/tidelands/m-flasher/blob/main/docs/usage.md) for setup and recovery.

**The first beta is for hardware testing.** It passed the simulator and offline firmware checks. Physical FM-1 timing, sound and installation still need confirmation. Back up the songs and patches on your present firmware first and keep a known working recovery package.

### Browser installer

1. Close M-Flasher and other MIDI apps. Use a USB data cable with one FM-1. Hold **PLAY** at power-on and choose **MIDI MODE** in [m-bootloader](https://github.com/tidelands/m-bootloader) 2.2 or later.
2. Open the [browser installer](https://mavericm1.github.io/fm1-subdrift/install/) in desktop Chrome or Edge. Confirm the preparation steps, choose **Connect FM-1** and allow MIDI with SysEx.
3. Choose **Flash Subdrift** and review the detected device, release and bootloader version. Choose **Start flashing** to confirm. Keep power, the USB cable and the tab open until the restart is confirmed.

After installation the [Songs page](https://mavericm1.github.io/fm1-subdrift/songs/) can transfer saved Subdrift songs between the emulator and your FM-1. Use M-Flasher for whole-device backups.

### Offline Python installer

1. Download the **Subdrift ZIP** from [Releases](https://github.com/mavericm1/fm1-subdrift/releases). Extract it and open a terminal in the Subdrift directory. Use only the `.fwsc` package for an M-VAVE FM-1.
2. Connect one FM-1 with a USB data cable. Close programs using its MIDI port. The included installer needs Python 3, `mido` and `python-rtmidi`. On Linux or macOS, identify the device first.

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install mido python-rtmidi
python3 tools/fm1_install.py --info
```

3. Check that the reported unit is the right one. Run the following from the extracted directory with its single firmware file. Review the installer prompt before accepting. Leave power and USB connected until the restart completes.

```sh
python3 tools/fm1_install.py subdrift*.fwsc
```

For project backup and restore see [Save, undo and back up](subdrift/docs/MANUAL.md#6-save-undo-and-back-up). Standalone downloads and the ZIP are listed in the release's `SHA256SUMS` file.

## Build and test

Clone with the pinned board support package. On x86-64 Linux with Nix flakes, `nix build` builds and tests the device package, simulator and browser emulator in one command. `nix flake check` adds the randomized sanitizer test. `nix develop` includes the USB tools' Python dependencies.

```sh
git clone --recurse-submodules https://github.com/mavericm1/fm1-subdrift.git
cd fm1-subdrift
nix build
nix flake check
```

On Ubuntu x86-64 with Git, a C compiler, Python 3.11 or later, curl, tar and xz, use the same pinned tools as CI.

```sh
git submodule update --init --recursive
tools/setup_toolchain.sh --only uv,python,jieli,ac79-sdk,zig,node,fm1-reader
export PATH="$PWD/.venv/bin:$PWD/.toolchain/node/bin:$PATH"
python3 subdrift/build.py
```

The ready-to-use files are in `subdrift/build/release/` or `result/` for Nix. For a firmware-only development build use `python3 tools/build.py subdrift`. The panel scripts, timing and capacity tests, audio measurements, power-loss scenarios and worklet tests are in [subdrift/tests](subdrift/tests).

## Releases

[GitHub Actions](.github/workflows/firmware.yml) runs the instrument checks on main and pull requests. A manual run also builds downloadable artifacts. Pushing a tag of the form `vX.Y.Z` runs those checks and publishes the tested files. A suffix such as `-beta1` marks a prerelease. Each number must be in the range 0–99. For a local rehearsal run `python3 subdrift/build.py --release 0.1.0-beta1`. The release job never needs a personal access token.

[GitHub Pages](.github/workflows/pages.yml) deploys on site changes and after publishing a release. The site uses the most recently published stable version, or the newest prerelease while there is no stable release. The build verifies release digests, checksums and the FM-1 product ID, then tests audio, backups and a simulated MIDI update in Chrome. Run these checks locally with Python 3.11+, GitHub CLI, Node 24, npm and Chrome or Chromium installed.

```sh
python3 subdrift/site/tests/release.py
python3 subdrift/site/build.py
node tests/checkufw_test.mjs subdrift/build/pages/firmware/*.fwsc
npm ci --prefix subdrift/site/tests --ignore-scripts
node subdrift/site/tests/verify.mjs
```

## Credits

The design follows [scottasin12343's request for a long-form songwriting sequencer](https://www.reddit.com/r/MVaveFM1/comments/1yv0k2a/comment/19utydrboo1cy/). The application is in [subdrift](subdrift). It uses [fm1-base](https://github.com/tidelands/fm1-base) and [felucca-bsp](https://github.com/hugelton/felucca-bsp). The platform's original [README](FM1-BASE.md), [credits](CREDITS.md) and [licensing notes](LICENSING.md) are included. Subdrift's source is [MPL-2.0](LICENSE).
