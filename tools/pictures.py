#!/usr/bin/env python3
"""Makes the pictures of docs/images again, from the places in docs/pictures.txt, with the model as it is now.

    python3 tools/pictures.py build/vila_verde dist/site [name ...]

The first is the program, the second the web page as tools/site.py leaves it, which shows the opening screens. Without names it makes
all pictures, which takes a while. Every picture keeps the number of the version it was made with, and tools/uptodate.py looks at it.
Needs Pillow, and Playwright with its Chromium for the opening screens. On a computer without a screen, put "xvfb-run -a" in front.
"""
import http.server
import io
import subprocess
import sys
import tempfile
import threading
from functools import partial
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
LIST, FOLDER = ROOT / "docs/pictures.txt", ROOT / "docs/images"
WIDE, HIGH, SAMPLES, TOGETHER = 1600, 900, "14", 6  # frames that go into one picture; pictures that one run of the program makes
PLACES = "places/"  # the smaller ones, one for each story
KIND = {"story": "s", "place": "p", "find": "keys:="}  # how the program tells a place with its card, or without, or the search, from a numbered view


def pictures():
    """name: (kind, place, hour or share, options); the kinds are view, story, place, find, page and cam"""
    out = {}
    for line in LIST.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        name, *rest = line.split()
        kind = rest.pop(0) if rest[0] in ("view", "story", "place", "find", "page") else "cam"
        assert name not in out, f"{LIST.name} has {name} twice"
        out[name] = kind, rest[0], rest[1], tuple(rest[2:])
    return out


def made(name):
    """The version a picture was made with"""
    try:
        with Image.open(FOLDER / f"{name}.jpg") as picture:
            return picture.info.get("comment", b"").decode()
    except FileNotFoundError:
        return ""


def keep(picture, name):
    version = (ROOT / "VERSION").read_text().strip()
    (FOLDER / f"{name}.jpg").parent.mkdir(exist_ok=True)
    picture.convert("RGB").save(FOLDER / f"{name}.jpg", quality=82 if name.startswith(PLACES) else 88, optimize=True, progressive=True, comment=version.encode())
    print(name, flush=True)


def from_program(program, names, known):
    kinds = {}
    for name in names:
        kinds.setdefault((known[name][3], name.startswith(PLACES)), []).append(name)
    with tempfile.TemporaryDirectory() as folder:
        for (more, small), group in kinds.items():
            options = [w for m in more for w in {"pt": ("--lang", "pt"), "en": ("--lang", "en"), "source": ("--source",)}.get(m, ())]
            if not {*more} - {"shops"}:
                options.append("--no-ui")
            for k in range(0, len(group), TOGETHER):
                part = group[k:k + TOGETHER]
                size = f"{WIDE * 4 // 5}x{HIGH * 4 // 5}" if small else f"{WIDE}x{HIGH}"
                command = [str(program), "--size", size, "--samples", SAMPLES, "--quality", "2", *options]
                for name in part:
                    kind, place, hour, _ = known[name]
                    command += ["--batch", f"{folder}/{Path(name).name}.png;{KIND.get(kind, '')}{place};{hour}"]
                subprocess.run(command, check=True, cwd=ROOT, stdout=subprocess.DEVNULL)
                for name in part:
                    keep(Image.open(f"{folder}/{Path(name).name}.png"), name)


# one fact is on the sheet, and it has come up in full
FACT = "(f => f.length == 1 && getComputedStyle(f[0]).opacity == 1)(document.querySelectorAll('#facts article'))"


def from_page(site, names, known):
    """The opening screens in the language of the picture: the start page, or the moment when a share of the streets is sewn"""
    from playwright.sync_api import sync_playwright

    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self, *_):
            pass

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), partial(Quiet, directory=str(site)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    with sync_playwright() as p:
        browser = p.chromium.launch(args=["--use-angle=swiftshader", "--enable-unsafe-swiftshader", "--ignore-gpu-blocklist"])
        for name in names:
            _, language, share, _ = known[name]
            page = browser.new_page(viewport={"width": WIDE, "height": HIGH}, locale={"pt": "pt-PT", "en": "en-GB"}[language])
            page.set_default_timeout(240000)  # a busy computer takes its time
            page.goto(f"http://127.0.0.1:{server.server_address[1]}/?one")
            page.wait_for_function("document.documentElement.classList.contains('laid')")
            page.wait_for_timeout(1500)
            if share != "0":
                page.click("#go")
                page.wait_for_function(f"+document.getElementById('town').getAttribute('aria-valuenow') >= {int(share)}", polling=30)
                page.wait_for_timeout(900)
                page.wait_for_function(FACT, polling=30)
            keep(Image.open(io.BytesIO(page.screenshot())), name)
            page.close()
        browser.close()


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    program, site, wanted, known = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), sys.argv[3:], pictures()
    for name in wanted:
        if name not in known:
            sys.exit(f"{LIST} does not know {name}")
    names = wanted or list(known)
    from_program(program, [n for n in names if known[n][0] != "page"], known)
    if opening := [n for n in names if known[n][0] == "page"]:
        from_page(site, opening, known)


if __name__ == "__main__":
    main()
