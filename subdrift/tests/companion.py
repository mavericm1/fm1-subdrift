# SPDX-License-Identifier: MPL-2.0
"""Exercise project transfers via the public USB companion protocol."""
import os
from pathlib import Path
import struct
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from fm1_companion import Client, CompanionError, ServeLink

directory = Path(sys.argv[2])
os.environ["FM1B_FLASH"] = str(directory / "songs.bin")
link = ServeLink([sys.argv[1], "--serve", str(directory)])
try:
    client = Client(link)
    assert [f["name"] for f in client.files()] == ["song1.sdr", "song2.sdr"]
    one, two = client.read(0), client.read(1)
    assert one != two and one.startswith(b"SDR1")
    assert len(one) == 1852+2*8 and len(two) == 1852+3*8
    client.write(0, two, stop_after=500)
    assert client.read(0) == one
    assert client.write(0, two) == 512
    assert client.read(0) == two
    client.write(0, one)
    assert client.read(0) == one
    # CRC-correct but unplayable (zero tempo or illegal track).
    def corrupt(offset, v):
        b = bytearray(one)
        b[offset] = v
        struct.pack_into("<I", b, 4, zlib.crc32(b[8:]))
        return b
    for broken in (one[:40], one[:-1]+b"\xff", corrupt(10, 0), corrupt(1852, 3), corrupt(17, 255)):
        try:
            client.write(0, broken)
        except CompanionError:
            pass
        else:
            raise AssertionError("Invalid project accepted")
        assert client.read(0) == one
    print("USB song backup, interrupted transfer, resume and invalid imports passed.")
finally:
    link.close()
