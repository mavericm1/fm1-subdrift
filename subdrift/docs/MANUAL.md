# Subdrift

Record a complete keyboard performance on the M-VAVE FM-1, rewind and play a second part against the first. Three keyboard tracks share one synth engine. A fourth track plays your drum patterns in order. Every keyboard take can have its own length.

![The empty song with track 1 selected and the count set to one bar](img/ready.png "A new song starts at 120 bpm.")
![The first eight bars of a song with three keyboard parts and a drum arrangement](img/song.png "Each row is a track. The white line is the playhead.")

## 1. Make your first recording

1. Start with the volume low. The first keyboard track, **1 Keys**, is selected. Play a key to check the sound.
2. Press **REC**. Count four clicks, then play. You can keep going across as many bars as the song needs. The counter shows bar and beat, so **2.3** means bar 2, beat 3.
3. Press **PLAY** to finish. The playhead returns to where you started. Press **PLAY** again to hear the take.
4. Stop, then turn **SELECT** one step right to **2 Bass**. Press **OCT−** if you want a lower keyboard range. Press **REC** again. After the count, track 1 plays while you record track 2.
5. Repeat on **3 Strings**. Choose a different instrument with **PRESET**. Each track keeps its own sound.
6. Stop, release the keys and pedal, then press **SAVE**. The little gold square and the SAVE light go out when the song is stored.

**Wrong take?** Stop, press **GLO** and tap **SEL** to undo the last recording. Tap **SEL** again to redo it. Press **HOME** to return to the song.

![Recording indicator with three countdown beats left](img/count.png "In 3 means three clicks remain before recording.")
![On-device control reference with the button shortcuts](img/help.png "Hold HOME for half a second to see the controls.")

## 2. Get around the song

**SELECT** is the track knob. **SEL** is the separate button. The colored row marks the track you play and record. Press **HOME** to get back to Song. Tap **HOME** again while stopped to rewind to bar 1. Switching away from a drum preview stops that preview.

| Control on Song | What it does |
| --- | --- |
| SELECT | Chooses track 1, 2, 3 or D for drums. Stop recording before changing tracks. |
| ALGO | Moves the starting point by whole bars while stopped. |
| PRESET | Chooses a keyboard sound, replacing the edited sound for that track. |
| SEL | Mutes or unmutes this track. An M replaces its number. |
| K1 | Sets tempo from 40 to 240 bpm. |
| K2 | Sets the snap grid for the next keyboard take. Free keeps your timing. |
| K3 | Sets the click to Off, Rec or On. The count-in clicks even when the click is off. |
| K4 | Sets the count-in to Off, 1 bar or 2 bars. |
| OCT− and OCT+ | Shift the live keyboard down or up by as many as four octaves. |

**Overdub.** REC adds notes without erasing the previous pass. To come in halfway through, press PLAY, then REC where you want to enter. This skips the count-in. Press PLAY or REC to finish. To replace an entire part, clear it first from GLO.

**Cue.** Playback starts at the chosen location and returns there when you stop. A note that spans the cue sounds for its remaining length. The song ends at the later of the last keyboard event and one pass of the drum chain. Recording can continue beyond that point. If PLAY reports no music after the cue, return to Song and tap HOME.

**Timing.** A song uses 4/4 with 96 ticks per quarter note. Snap choices include quarter, eighth, eighth triplet, sixteenth, sixteenth triplet and thirty-second notes. Snap shifts new note starts when you stop. It keeps the performed duration, older takes and knob moves intact.

## 3. Put drums under a song

![Drum grid with the hat row selected](img/drums.png "SEQ edits a single one-bar pattern.")
![Chain with three bars of A, a bar of B, three more of A and a bar of C](img/chain.png "ARP arranges the patterns across the song.")

1. Press **SEQ**. Start with pattern **A**. The sixteen white keys are sixteenth-note steps from left to right. Tap the first and ninth white keys to place two kicks. Tap either one again to erase it.
2. Tap the second black key to choose the snare, then tap the fifth and thirteenth white keys. The first six black keys select and play kick, snare, closed hat, open hat, tom and clap.
3. Press **PLAY** to preview this one bar on repeat. Use **ALGO** to select a step, **K1** to select a drum and **K2** for velocity. **SEL** toggles that step. For live drum entry, press **REC** and play the black keys. Hits land on the nearest sixteenth.
4. Stop and choose other patterns with **PRESET**. Patterns **A** through **P** are initially empty. Editing one changes every use of that letter.
5. Press **ARP**, choose the first pattern with **PRESET**, then tap **SEL**. Turn **K1** to set its length in bars. Tap **SEL** again to insert the displayed add pattern after this section. Turn **PRESET** to change the new section to another pattern or a rest.
6. Turn **ALGO** to choose a section. Hold **SEL** for about two thirds of a second to remove it. **K2** chooses Once or Repeat. Repeat keeps the chain going under longer keyboard performances. The song still has an end.
7. Press **HOME** and turn **SELECT** back to a keyboard part. Rewind with **HOME**. Play or record against the chain.

**If you only hear drums on SEQ**, add the pattern to the chain on ARP. A beat saved in the pattern bank does not play in the song until you arrange it. The chain holds 128 sections of 1 to 64 bars each.

## 4. Correct a note or enter a chord

![Piano roll with a selected E4, velocity 72 and gate 120 ticks](img/roll.png "The selected note is white. Bar length shows duration. The inset line shows velocity.")

Press **EDIT** on a keyboard track. Stop playback to make changes. The roll follows the song cue. The horizontal axis is time and the vertical axis is pitch. The bottom row names the four knobs.

| Control | On the roll |
| --- | --- |
| ALGO | Move left or right one grid cell. PRESET jumps a whole bar. |
| K1 | Move the pitch cursor one semitone at a time. |
| K2 | Shorten or lengthen the note. The gate is in ticks. A quarter is 96, an eighth is 48 and a sixteenth is 24. |
| K3 | Change velocity from 1 to 127. |
| K4 | Zoom from a quarter note per cell down to a single tick. Zooming preserves the recorded timing. |
| Panel keys | Insert pitches at the cursor to build a chord. Pressing an existing pitch selects it. |
| SEL | Add a note at the cursor or delete the selected note. |
| EDIT on empty space | Find the next note on this track, wrapping to the beginning if needed. |
| EDIT on a note | Enter Move. Turn ALGO or PRESET to move the note in time and K1 to transpose. Press EDIT again to finish. |

For a small timing correction, select the note, turn **K4** to **1 tick**, press **EDIT**, then turn **ALGO**. An occupied destination leaves the note where it was. Zoom in to separate nearby starts. At fine zoom a label such as **+24t** counts from the current beat.

## 5. Shape a sound and record knob moves

![Single-page synth editor with the Strings preset and Saw waveform](img/synth.png "ENV shows all four synth parameters.")
![Four mixer rows with track 3 selected and a master compressor value of 38](img/mix.png "FX gives each track its own level, pan, EQ and reverb send.")

Press **ENV**. **PRESET** selects Keys, Bass, Strings, Reed, Chime, Organ, Pluck or Pure. **ALGO** chooses the oscillator waveform. **K1 Tone** changes brightness, **K2 Attack** sets how long the note takes to rise, **K3 Body** sets its sustained level and **K4 Release** controls the tail. A dot beside the preset indicates a change.

To record knob movement, press **LFO** so the page says **Armed**. Start a take and turn K1 through K4 after the count-in. You can record movement alone over existing notes. Press PLAY to stop, then LFO to disarm. On playback the moving controls turn coral. Stopping restores the underlying patch. **GLO → Clear motion** removes the moves for the selected track and keeps its notes.

On **FX**, turn SELECT to choose any of the four tracks. Set **K1 Level**, **K2 Low** and **K3 High** (both ±12 dB), and **K4 Reverb**. The sends feed one shared stereo room. **ALGO** sets pan. **PRESET** controls the master compressor for the whole mix, from 0 for off to 100 for the strongest compression. **SEL** mutes the selected track.

## 6. Save, undo and back up

![Song operations with Undo selected and the event counter at top right](img/projects.png "GLO shows the active song, unsaved edits and event count.")

**SAVE** writes the current song into its active slot. Stop and release all keys first. Wait for the Saved message before switching off. The FM-1 opens the last selected slot at power-up. Two songs fit on the device. Each has a second flash copy for recovery from an interrupted write.

Press **GLO** and turn **ALGO** to choose an action. **PRESET** selects song 1 or 2 for Load and Save as. Tap **SEL** twice within 3.5 seconds to confirm. Tap **HOME** to cancel. Only Undo and Redo take one press.

- **Undo or Redo** swaps the last arrangement edit or completed take. Sound, mix and tempo settings stay as they are. The next arrangement edit replaces that one-step history.
- **Save as** replaces the destination and makes it active. **Load** replaces the in-memory song. Loading an empty slot starts a blank song.
- **New song** clears the working song in memory. Save as another slot to keep the previous saved version.
- **Clear track** removes notes and motion on a keyboard track. On D it clears the drum chain. **Clear pattern** clears the selected letter everywhere it is used. **Clear chain** leaves the patterns available.

Each song has **8,192 events** shared by keyboard notes and knob changes. A chord uses one event per note. Drum hits and silent bars use none of that pool. A warning appears with 128 events left. When full, earlier notes stay intact and new events cannot be captured. The timeline reaches bar 9,999. A single sustained note can last 65,535 ticks. The keyboard engine has 16 voices across the three parts.

### Transfer a saved song over USB

Open [Song backups](https://mavericm1.github.io/fm1-subdrift/songs/) to download or restore Subdrift songs. Keep the [online emulator](https://mavericm1.github.io/fm1-subdrift/) running in a second tab, or select **Also look for a USB device** for an FM-1 running Subdrift. Stop playback and press **SAVE** before transferring. Close the backup page before installing firmware.

The release ZIP includes the Python tools. Install the MIDI packages described below and run these commands from its extracted Subdrift folder. Stop and save first. Use a fresh filename for each backup.

```sh
python3 tools/fm1_companion.py ls
python3 tools/fm1_companion.py get song1.sdr first-backup.sdr
```

To restore that file into **song 2**, back up that slot first. The next command replaces its contents.

```sh
python3 tools/fm1_companion.py put first-backup.sdr song2.sdr
```

## 7. Connect a keyboard or computer

The recorder stores notes, velocity, gate length and synth motion. It does not capture microphone or line audio. To keep a stereo recording, record the FM-1 USB audio output into your DAW at 44.1 kHz.

USB MIDI and TRS MIDI play the selected part. Sustain uses CC64. CC120 and CC123 release incoming notes on that channel. MIDI channel 10 plays drums, as does selecting D. Drum note numbers are 36 kick, 38 snare, 42 closed hat, 46 open hat, 45 tom and 39 clap.

Panel and sequenced notes go to USB MIDI channels 1, 2 and 3, with drums on 10. Incoming notes play locally without being echoed straight back. Turn off MIDI monitoring back to Subdrift in the DAW if you hear doubling. This build has no Bluetooth or USB host mode.

## 8. Try it or install it

**[Play in your browser](https://mavericm1.github.io/fm1-subdrift/)** to try the instrument without connecting an FM-1.

**Try without flashing.** Open **Subdrift.html** from the [release downloads](https://github.com/mavericm1/fm1-subdrift/releases) in a desktop browser with AudioWorklet support and choose **Switch on**. Focus the panel. Press **O** for REC, **P** for PLAY, **Escape** for HOME, and **Z** or **X** for octave. Drag knobs vertically. Browser storage belongs to that browser and may be unavailable in private windows. The offline edition uses the system screen reader.

**Hardware beta.** The first beta passed simulator and installer checks. Physical FM-1 behavior still needs testing. Back up the patches and songs from your current firmware before switching. Keep a known working recovery package available. Use the **.fwsc** file for an M-VAVE FM-1 only. Keep power and the USB data cable connected until the installer confirms the restart.

**Install m-bootloader first.** Make a full backup with [M-Flasher](https://github.com/tidelands/m-flasher/releases/latest), then choose **Flash bootloader → Install m-bootloader**. Keep your backup files together for [recovery](https://github.com/tidelands/m-flasher/blob/main/docs/usage.md).

**Browser installation.** Close M-Flasher and other MIDI apps. Hold **PLAY** at power-on and select **MIDI MODE** in m-bootloader 2.2 or later. Open the [browser installer](https://mavericm1.github.io/fm1-subdrift/install/) in desktop Chrome or Edge, check the release and allow MIDI with SysEx. Choose **Flash Subdrift**, review the FM-1 and bootloader version, then choose **Start flashing**. Keep the tab open and the FM-1 connected through restart.

**Offline installation.** The release ZIP includes the Python installer. Close programs that have the MIDI port open. In the extracted Subdrift directory, install the Python MIDI dependencies in a virtual environment and identify the unit first.

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install mido python-rtmidi
python3 tools/fm1_install.py --info
```

Check the reported device. If it is the intended FM-1, run the installer from the extracted folder containing just the one firmware package. It asks before writing. Leave the volume low at first startup.

```sh
python3 tools/fm1_install.py subdrift*.fwsc
```
