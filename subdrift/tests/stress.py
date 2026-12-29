#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Reproducible mixed MIDI, encoder and panel input for a sanitizer build."""
from pathlib import Path
import os
import random
import subprocess
import sys
import tempfile


def actions():
    r = random.Random(32769)
    buttons = "FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+".split()
    encoders = "SELECT ALGO PRESET K1 K2 K3 K4".split()
    amounts = [-10000, -6500, -200, -4, -1, 1, 2, 7, 150, 400, 8100, 9999, 10000]
    keys = r.sample(range(27), 27)
    yield "wait 200\nspin K4 -1\nlisten\nwait 140"
    for _ in range(30000):
        a = r.randrange(22)
        if a < 6:
            yield "tap " + r.choice(buttons)
        elif a < 11:
            yield f"spin {r.choice(encoders)} {r.choice(amounts)}"
        elif a < 13:
            yield f"tapkey {r.choice(keys)} {r.randrange(1,128)}"
        elif a < 15:
            yield f"key {r.choice(keys)} {r.choice(['down', 'up'])}"
        elif a < 17:
            yield r.choice(["press ", "release "]) + r.choice(buttons)
        elif a < 19:
            yield (f"midi {r.choice(['USB', 'TRS'])} {r.choice(['90', '81', '80', '99', 'B0'])} "
                   f"{r.randrange(128):02X} {r.randrange(128):02X}")
        elif a == 19:
            yield "wait " + str(r.randrange(5, 320))
        elif a == 20:
            yield r.choice(["usb unplug", "usb plug", "midi B0 40 7F", "midi B0 40 00", "midi B0 7B 00"])
        else:
            yield r.choice(["tap HOME", "tap PLAY", "tap GLO", "tap SAVE", "tap REC",
                            "tap SEL", "power", "tap EDIT"])


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        script = Path(tmp) / "stress.txt"
        script.write_text("\n".join(actions()) + "\n")
        env = os.environ.copy()
        env.pop("FM1B_FLASH", None)
        subprocess.run([sys.argv[1], script, tmp], env=env, check=True, stdout=subprocess.DEVNULL)
        print("30,000 randomized panel and MIDI actions passed.")
