#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Build GitHub Pages from a published Subdrift release, including its emulator."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import shutil
from string import Template
import subprocess
import sys
from tempfile import TemporaryDirectory

SITE = Path(__file__).resolve().parent
ROOT = SITE.parents[1]
WEB = ROOT / "web"
OUT = SITE.parent / "build" / "pages"
REPO = "mavericm1/fm1-subdrift"
TAG = re.compile(r"v(0|[1-9][0-9]?)\.(0|[1-9][0-9]?)\.(0|[1-9][0-9]?)(?:-[a-zA-Z0-9]+)?")
sys.path.insert(0, str(ROOT / "tools"))
import fm1_install  # noqa: E402


def choose(releases):
    """Keep stable firmware on the site once there is a stable release."""
    published = [r for r in releases if not r["draft"] and r["published_at"] and TAG.fullmatch(r["tag_name"])]
    if not published:
        raise ValueError("No published Subdrift release")
    return max(published, key=lambda r: (not r["prerelease"], r["published_at"]))


def filenames(tag):
    return [f"subdrift-{tag[1:]}.fwsc", "Subdrift.html", "Subdrift-Guide.html"]


def download(folder):
    pages = json.loads(subprocess.check_output([
        "gh", "api", "--paginate", "--slurp", f"repos/{REPO}/releases?per_page=100",
    ]))
    release = choose(r for page in pages for r in page)
    tag = release["tag_name"]
    print(f"Using {REPO} release {tag}", flush=True)
    (folder / "tag.json").write_text(json.dumps(release))
    args = ["gh", "release", "download", tag, "--repo", REPO, "--dir", str(folder)]
    for name in ["SHA256SUMS", *filenames(tag)]:
        args.extend(["--pattern", name])
    subprocess.run(args, check=True)


def verify(folder):
    release = json.loads((folder / "tag.json").read_text())
    tag = choose([release])["tag_name"]
    firmware, emulator, guide = filenames(tag)
    digests = {a["name"]: a["digest"] for a in release["assets"]}
    def checked_digest(name):
        digest = sha256((folder / name).read_bytes()).hexdigest()
        if digests.get(name) != f"sha256:{digest}":
            raise ValueError(f"GitHub asset digest mismatch for {name}")
        return digest

    checked_digest("SHA256SUMS")
    sums = {}
    for line in (folder / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split()
        if name in sums:
            raise ValueError(f"Duplicate checksum for {name}")
        sums[name] = digest
    for name in [firmware, emulator, guide]:
        if checked_digest(name) != sums.get(name):
            raise ValueError(f"Release checksum mismatch for {name}")
    product, image, digest = fm1_install.load_package(folder / firmware, force=False)
    expected = "FM-1_78" + "".join(part.zfill(2) for part in TAG.fullmatch(tag).groups())
    if product != expected or fm1_install.LOADER_MARK not in image:
        raise ValueError(f"Wrong package for {tag}, expected {expected}")
    return dict(tag=tag, firmware=firmware, product=product, digest=digest.hex(),
                release=f"https://github.com/{REPO}/releases/tag/{tag}",
                repo=f"https://github.com/{REPO}", beta=release["prerelease"])


def replace(html, before, after):
    if html.count(before) != 1:
        raise ValueError(f"Expected a single {before!r} in the release page")
    return html.replace(before, after)


def template(name, **fields):
    return Template((SITE / name).read_text()).substitute(fields)


def build(folder, out):
    info = verify(folder)
    firmware, emulator, guide = filenames(info["tag"])
    play = (folder / emulator).read_text()
    # The first beta's worklet polls for changed song data every two seconds.
    # Ask its existing data part to flush before a new LCD frame (including
    # "Saved") reaches the tab. The embedded firmware stays byte-for-byte intact.
    # Later releases use the WASM write counter instead of scanning on redraw.
    if "web_data_writes" not in play:
        redraw = "if (blits !== this.sentBlits) {"
        play = replace(play, redraw, redraw + " this.app.message(this, {part:'data', flush:1});")
    # Use the release's embedded Barlow font files and license throughout the site.
    font = play.split("<style>", 1)[1].split("</style>", 1)[0]
    if "Barlow" not in font or "data:font/woff2" not in font:
        raise ValueError("Missing emulator fonts")
    play = replace(play, f"<style>{font}</style>", "")
    play = replace(play, "<header>\n  <h1>Subdrift</h1>\n</header>\n", "")
    play = replace(play, '<h2 class="sr">The FM-1</h2>',
                   '<div class="studio"><div class="instrument"><h1 class="sr">Subdrift FM-1 emulator</h1>')
    play = replace(play, '<p class="turn">Turn your phone sideways for bigger controls.</p>',
                   '<div class="zoom"><label><input type="checkbox" id="zoom"> Enlarge panel</label>'
                   '<span>Turn sideways for bigger controls.</span></div>')
    help_start = play.index('<section class="help"')
    help_end = play.index('<details class="speak"', help_start)
    play = play[:help_start] + play[help_end:]
    play = replace(play, "</main>", '</div>\n' + template("start.html", **info) + '\n</div></main>')

    manual = (folder / guide).read_text()
    manual = replace(manual, '<header class="site"><b>M-VAVE FM-1</b><nav>Playing guide</nav></header>', "")
    # Earlier standalone guides predate the Pages installer.
    if "m-bootloader" not in manual:
        manual = replace(manual, '<p><strong>Try without flashing.</strong>',
                         '<p><strong>Before flashing,</strong> back up the whole FM-1 and install m-bootloader '
                         'with M-Flasher first. Follow the <a href="../install/">browser installer</a> '
                         'for preparation and recovery instructions.</p>\n<p><strong>Try without flashing.</strong>')

    songs = (WEB / "companion/index.html").read_text()
    songs = replace(songs, "<h1>FM-1 Companion</h1>", "<h1>Song backups</h1>")
    songs = songs[:songs.index('<p class="lede">')] + template("songs.html") + songs[songs.index('<div class="status"'):]
    songs = replace(songs, 'if (navigator.requestMIDIAccess) {', 'if ($("usb").checked && navigator.requestMIDIAccess) {')

    warning = ('<strong>Hardware beta.</strong> This build has passed simulator tests. '
               'Installation and playback on a physical FM-1 still need testing.'
               if info["beta"] else 'Installing Subdrift replaces the current firmware on your FM-1.')
    # Use a fresh URL for each UI revision, even if the firmware has not changed.
    script = sha256((SITE / "install.js").read_bytes()).hexdigest()[:12]
    style = sha256((SITE / "site.css").read_bytes()).hexdigest()[:12]
    installer = template("install.html", warning=warning, script=script, **info)
    for path, page in [("play", play), ("guide", manual), ("songs", songs), ("install", installer)]:
        base = "./" if path == "play" else "../"
        dest = out if path == "play" else out / path
        dest.mkdir(parents=True, exist_ok=True)
        head = (f'<link rel="icon" href="{base}mark.svg" type="image/svg+xml">\n'
                f'<link rel="stylesheet" href="{base}barlow.css">\n'
                f'<link rel="stylesheet" href="{base}site.css?v={style}">\n')
        nav = template("nav.html", base=base, **info)
        nav = replace(nav, f'data-tab="{path}"', 'aria-current="page"')
        page = replace(page, "</head>", head + "</head>")
        page = replace(page, "<body>", f'<body class="sd {path}">\n' + nav)
        page = replace(page, "</body>", template("footer.html", **info) + "\n</body>")
        (dest / "index.html").write_text(page)

    (out / "barlow.css").write_text(font)
    for name in ["site.css", "mark.svg", "install.js"]:
        shutil.copyfile(SITE / name, out / name)
    for name in ["fm1ports.js", "fm1pkg.js", "fm1ota.js", "emu/parts/port_client.js"]:
        (out / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(WEB / name, out / name)
    for name in ["companion.js", "zip.js"]:
        shutil.copyfile(WEB / "companion" / name, out / "songs" / name)
    (out / "firmware").mkdir()
    shutil.copyfile(folder / firmware, out / "firmware" / firmware)
    print(f"Prepared {info['tag']} • {info['product']} • {info['digest']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--assets", type=Path, help="Offline release directory with tag.json, SHA256SUMS and assets")
    args = parser.parse_args()
    OUT.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=OUT.parent) as tmp:
        assets = args.assets or Path(tmp)
        if not args.assets:
            download(assets)
        target = Path(tmp) / "site"
        build(assets, target)
        if OUT.exists():
            shutil.rmtree(OUT)
        target.rename(OUT)
    print(OUT)


if __name__ == "__main__":
    main()
