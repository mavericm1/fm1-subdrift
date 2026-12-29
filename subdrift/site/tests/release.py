#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Release selection and integrity checks, without GitHub or a MIDI port."""
from hashlib import sha256
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from build import choose, filenames, verify  # noqa: E402


def release(tag, day, draft=False):
    return dict(tag_name=tag, published_at=f"2026-03-{day:02d}", draft=draft, prerelease="-" in tag)


class TestRelease(unittest.TestCase):
    def test_selection(self):
        beta = release("v0.1.0-beta2", 3)
        options = [release("v0.1.0-beta1", 1), beta, release("v1.0.0", 4, True), release("v../bad", 5)]
        self.assertIs(choose(options), beta)
        stable = release("v0.1.0", 2)
        self.assertIs(choose([stable, *options]), stable)
        with self.assertRaises(ValueError):
            choose([release("v1.2", 1), release("v100.0.0", 1)])

    def test_invalid_assets(self):
        with TemporaryDirectory() as tmp:
            folder = Path(tmp)
            tag = release("v0.1.0-beta1", 1)
            names = filenames(tag["tag_name"])
            for name in names:
                (folder / name).write_bytes(b"placeholder")

            def digest(name):
                return sha256((folder / name).read_bytes()).hexdigest()

            def update_metadata():
                tag["assets"] = [dict(name=n, digest="sha256:" + digest(n)) for n in [*names, "SHA256SUMS"]]
                (folder / "tag.json").write_text(json.dumps(tag))

            (folder / "SHA256SUMS").write_text("".join(f"{digest(n)}  {n}\n" for n in names))
            update_metadata()
            (folder / names[1]).write_bytes(b"incomplete")
            with self.assertRaisesRegex(ValueError, "asset digest mismatch"):
                verify(folder)
            update_metadata()
            with self.assertRaisesRegex(ValueError, "Release checksum mismatch"):
                verify(folder)
            (folder / "SHA256SUMS").write_text("")
            with self.assertRaisesRegex(ValueError, "asset digest mismatch for SHA256SUMS"):
                verify(folder)


if __name__ == "__main__":
    unittest.main()
