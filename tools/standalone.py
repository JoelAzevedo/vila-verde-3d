#!/usr/bin/env python3
"""Packs the browser version into one .html file that opens with a double click: no web server, no installation, no network.

    python3 tools/standalone.py build-web dist/vila-verde-browser.html
"""
import base64
import gzip
import re
import sys
import urllib.parse
from pathlib import Path

ICON = (Path(__file__).resolve().parent.parent / "web/icon.svg").read_text(encoding="utf-8")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    build, target = Path(sys.argv[1]), Path(sys.argv[2])
    version = (Path(__file__).resolve().parent.parent / "VERSION").read_text().strip()
    page = (build / "index.html").read_text(encoding="utf-8")
    page = page.replace("@VERSION@", version)
    parts = ""
    for kind in ("js", "wasm"):
        data = (build / f"vila_verde.{kind}").read_bytes()
        text = base64.b64encode(gzip.compress(data, 9, mtime=0)).decode()
        parts += f'<script type="text/plain" id="packed-{kind}">{text}</script>\n'
    for photo in sorted((Path(__file__).resolve().parent.parent / "data/photos").glob("*.jpg")):  # of the inside of some places
        parts += f'<script type="text/plain" id="packed-photo-{photo.stem}">{base64.b64encode(photo.read_bytes()).decode()}</script>\n'
    mark, whole = "</script>\n</body>", "const whole=false;"
    assert page.count(mark) == 1 and page.count(whole) == 1 and page.count("</title>\n") == 1, "web/index.html has changed, adapt this script"
    page = re.sub(r"url\(([\w-]+\.ttf)\)", lambda m: f"url(data:font/ttf;base64,{base64.b64encode((build / m[1]).read_bytes()).decode()})", page)
    icon = urllib.parse.quote(ICON.replace("\n", ""), safe="/:=\" '")
    icon = icon.replace('"', "'")
    page = page.replace("</title>\n", f"</title>\n<meta name=\"version\" content=\"{version}\">\n<link rel=\"icon\" href=\"data:image/svg+xml,{icon}\">\n")
    # the program comes last, so that the opening screen need not wait until all of it has been read
    page = page.replace(whole, "const whole=true; ").replace(mark, "</script>\n" + parts + "</body>")
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(page, encoding="utf-8")
    print(f"{target}: version {version}, {target.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
