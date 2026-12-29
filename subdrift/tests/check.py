#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Drive the public panel and MIDI interface, then check audio and USB transfers."""
from pathlib import Path
import os
import subprocess
import sys
import tempfile

TESTS = Path(__file__).resolve().parent


def run(host, output):
    output.mkdir(parents=True, exist_ok=True)
    env = os.environ.copy()
    env.pop("FM1B_FLASH", None)
    for script in sorted(TESTS.glob("*.txt")):
        result = subprocess.run([host, script, output], env=env, text=True,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if result.returncode:
            sys.exit(f"{script.name} failed\n{result.stdout}")
        print(f"Passed {script.name}", flush=True)
    for script, args in [("audio", [output]), ("companion", [host, output]), ("long_song", [host])]:
        subprocess.run([sys.executable, TESTS / (script + ".py"), *args], env=env, check=True)


if __name__ == "__main__":
    host = Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory() as tmp:
        run(host, Path(sys.argv[2]).resolve() if len(sys.argv) > 2 else Path(tmp))
