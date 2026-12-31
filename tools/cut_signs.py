#!/usr/bin/env python3
"""Cuts the typefaces of the shop signs down to the letters that data/fronts.txt and the courthouse use, for data/fonts/signs.

    python3 tools/cut_signs.py FOLDER

FOLDER holds the npm packages of Fontsource, unpacked: @fontsource/montserrat and so on. All of them are under the SIL Open Font
License; the cut files carry names of their own. Needs fonttools with brotli.
"""
import re
import sys
from pathlib import Path

from fontTools import subset
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parent.parent
FROM = {  # word in fronts.txt: package, weight and slope
    "light": ("montserrat", "300-normal"),
    "plain": ("montserrat", "500-normal"),
    "bold": ("montserrat", "700-normal"),
    "heavy": ("montserrat", "900-normal"),
    "lean": ("barlow-condensed", "800-italic"),
    "slim": ("oswald", "600-normal"),
    "serif": ("playfair-display", "700-normal"),
    "thin": ("josefin-sans", "300-normal"),
    "clear": ("fira-sans", "500-normal"),
    "firm": ("fira-sans", "600-normal"),
    "round": ("quicksand", "600-normal"),
    "fine": ("quicksand", "300-normal"),
    "script": ("lobster-two", "700-italic"),
    "hand": ("dancing-script", "700-normal"),
    "hewn": ("piedra", "400-normal"),
}
ELSEWHERE = {"hewn": "CASA DA JUSTI\u00c7A"}  # letters that the program itself sets: src/court.cpp


def main():
    used = {name: set(letters) for name, letters in ELSEWHERE.items()}
    for line in (ROOT / "data/fronts.txt").read_text(encoding="utf-8").splitlines():
        m = re.search(r'^\s*(?:letters|blade) .*?"(.*)".*? font=(\w+)', line)
        if m:
            used.setdefault(m[2], set()).update(m[1])
    out = ROOT / "data/fonts/signs"
    out.mkdir(parents=True, exist_ok=True)
    for old in out.glob("*.ttf"):
        if old.stem not in used:
            old.unlink()
    for name, letters in sorted(used.items()):
        package, style = FROM[name]
        found = list(Path(sys.argv[1]).rglob(f"{package}-latin-{style}.woff2"))
        assert found, f"{package} {style} is not in {sys.argv[1]}"
        font = TTFont(found[0])
        options = subset.Options(hinting=False, layout_features=[], name_IDs=[], notdef_outline=True, desubroutinize=True)
        cut = subset.Subsetter(options)
        cut.populate(text="V" + "".join(sorted(letters)))  # the height of a V is the size of the letters
        cut.subset(font)
        table = font["name"]
        table.names = []
        for k, text in ((1, f"Town Sign {name}"), (2, "Regular"), (4, f"Town Sign {name}"), (6, f"TownSign-{name}"), (13, "SIL Open Font License 1.1")):
            table.setName(text, k, 3, 1, 0x409)
        font.flavor = None
        font.save(out / f"{name}.ttf")
        print(name, len(letters), "letters", (out / f"{name}.ttf").stat().st_size, "bytes")


if __name__ == "__main__":
    main()
