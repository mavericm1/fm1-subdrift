# SPDX-License-Identifier: MPL-2.0
"""Exercise full-length takes and a completely occupied song via the FM-1 simulator."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile


def run(host, directory, commands, *, restore=False):
    script = directory / "panel.txt"
    script.write_text("\n".join(commands) + "\n")
    env = os.environ.copy()
    env.pop("FM1B_FLASH", None)
    if restore:
        env["FM1B_FLASH"] = str(directory / "take.bin")
    result = subprocess.run([host, script, directory], env=env, text=True,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    if result.returncode:
        raise AssertionError(result.stdout)
    events = []
    for line in (directory / "midi_out.txt").read_text().splitlines():
        ms, _, status, key, velocity, _, port = line.split()
        assert port == "USB", line
        events.append((int(ms), int(status, 16), int(key, 16), int(velocity, 16)))
    return events


def long_song(host, directory):
    # At 137 BPM the 138th downbeat lands precisely four minutes after the first.
    # Vary the diagnostic velocity by track and bar so accidental looping shows.
    def velocity(track, bar):
        return 24 + (31*track + bar) % 100

    bars = 138
    lengths = [160, 200, 240]
    times = [round(i * 240000 / 137) for i in range(bars)]
    commands = [
        "wait 240", "spin K1 17", "spin K2 1", "spin K3 -1", "spin K4 -1",
        "tap SEQ", "tapkey w0", "tap ARP", "tap SEL", "spin K1 63", "spin K2 1",
        "expect bars 64", "tap HOME", "spin SELECT -3",
    ]
    for track, duration in enumerate(lengths):
        if track:
            commands.append("spin SELECT 1")
        commands.extend([f"expect track {track+1}", "tap REC", "expect recording 1"])
        for i, ts in enumerate(times):
            # The simulator advances 2 ms per MIDI command. K2 snaps the note
            # arriving just after each downbeat to the quarter-note grid.
            if i:
                commands.append(f"wait {ts-times[i-1]-duration-2}")
            commands.extend([f"midi 90 3C {velocity(track, i):02X}", f"wait {duration-2}", "midi 80 3C 00"])
        commands.extend([f"expect bar {bars}", "tap PLAY", "expect bar 1", f"expect notes {bars}"])
    commands.extend(["tap SAVE", "expect dirty 0", "flash_dump out:take.bin"])
    run(host, directory, commands)

    # Boot a fresh process from flash, play from a late cue, then rewind and
    # check every note and drum timestamp until the natural end of the song.
    events = run(host, directory, [
        "wait 240", "expect bpm 137", f"expect events {bars*3}", "spin ALGO 121",
        "tap PLAY", "wait 300", "tap PLAY", "expect bar 122", "expect playing 0",
        "tap HOME", "expect bar 1", "tap PLAY", "wait 240500", "expect playing 0", "expect bar 1",
    ], restore=True)
    assert len(events) == (bars+1)*8, len(events)
    errors = []
    for j, i in enumerate([121, *range(bars)]):
        group = events[8*j:8*j+8]
        ons = {(st, key, vel) for _, st, key, vel in group[:4]}
        expected = {(0x90+t, 60, velocity(t, i)) for t in range(3)} | {(0x99, 36, 100)}
        assert ons == expected, (i, group)
        assert len({ts for ts, *_ in group[:4]}) == 1, (i, group)
        offs = {(st, key): ts - group[0][0] for ts, st, key, vel in group[4:] if vel == 0}
        assert set(offs) == {(st-16, key) for st, key, _ in ons}, (i, group)
        for track, duration in enumerate(lengths):
            assert abs(offs[0x80+track, 60] - duration) < 12, (i, group)
        if j:
            errors.append(abs(group[0][0] - events[8][0] - i*240000/137))
    # The log timestamps each 128-frame block in integer milliseconds.
    assert max(errors) < 4, max(errors)
    print(f"Three four-minute takes and a repeating drum chain passed. Max timing error {max(errors):.2f} ms.")


def full_song(host, directory):
    # Saturate the event pool and send one extra note with a unique pitch.
    # Rapid taps stay separated at this tempo, even with block-quantized MIDI.
    count = 8192
    commands = ["wait 240", "spin K1 120", "spin K3 -1", "spin K4 -1", "tap REC"]
    for i in range(count):
        commands.extend([f"midi 90 3C {32+i%95:02X}", "wait 4", "midi 80 3C 00", "wait 4"])
    commands.extend([
        "midi 90 3D 7F", "wait 20", "midi 80 3D 00", "wait 20", "tap PLAY",
        f"expect events {count}", "tap SAVE", "expect dirty 0", "power", "wait 240",
        f"expect notes {count}", "tap PLAY", f"wait {count*12+500}", "expect playing 0",
    ])
    events = run(host, directory, commands)
    assert len(events) == 2*count, len(events)
    for i in range(count):
        on, off = events[2*i:2*i+2]
        assert on[1:] == (0x90, 60, 32+i%95) and off[1:] == (0x80, 60, 0), (i, on, off)
    print(f"All {count} notes survived overflow, save, power cycle and playback.")


if __name__ == "__main__":
    host = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        long_song(host, Path(tmp))
        full_song(host, Path(tmp))
