#!/usr/bin/env python3
"""Keeps the README in step with the model.

    python3 tools/uptodate.py                            writes into README.md what follows from other files
    python3 tools/uptodate.py --check [vila_verde]       changes nothing, and stops if something is behind

What it writes: the newest versions from CHANGELOG.md, the list of places from data/stories.json, and the numbers of docs/facts.json,
each at its place in both languages. What it looks at besides: that every picture of docs/pictures.txt was made after the town last
changed (that list says when), that both languages show the same pictures, and that the list of the code leaves no file out. With the
path of the program it also asks the program for the numbers.

tools/release.sh runs the check, so no version goes out with a README that is behind it. tools/site.py uses the same lists for the
pages about the model.
"""
import json
import re
import subprocess
import sys
from pathlib import Path

import places as town

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
PAGES = "https://vilaverde3d.com/"
NEWEST = 3  # versions in the news
MONTHS = {"pt": "janeiro fevereiro março abril maio junho julho agosto setembro outubro novembro dezembro".split(),
          "en": "January February March April May June July August September October November December".split()}

# One number each: the fact, how it is written, and the words round it in Portuguese and in English.
NUMBERS = [
    ("buildings", "whole", r"24 km², com {} edifícios", r"24 km² with {} buildings"),
    ("streets_km", "round", r"edifícios e {} km de\s+ruas", r"buildings and {} km of streets"),
    ("outlines", "whole", r"Contornos e telhados de {} edifícios", r"Outlines and roofs of {} buildings"),
    ("others", "whole", r"Contornos dos outros {} edifícios", r"Outlines of the other {} buildings"),
    ("fronts", "whole", r"Fachadas de {} edifícios", r"Fronts of {} buildings"),
    ("trees_drawn", "whole", r"um a um: {} árvores", r"one by one: {} trees"),
    ("trees_placed", "thousands", r"As {} árvores são postas", r"The {} trees are placed"),
    ("map_points", "spaced", r"para os {} pontos do mapa", r"for all {} map points"),
    ("stories", "whole", r"Os corações, {} ao todo,", r"The hearts, {} in all,"),
]


def text(name):
    return (ROOT / name).read_text(encoding="utf-8")


def facts():
    f = json.loads(text("docs/facts.json"))
    f["others"] = f["buildings"] - f["outlines"]
    f["trees_placed"] = f["trees"] - f["trees_drawn"]
    f["stories"] = len(json.loads(text("data/stories.json")))
    return f


def written(value, how, language):
    if how == "round":
        value = round(value)
    if how == "thousands":
        value = round(value, -3)
    big = value >= 10000 or language == "en"
    return f"{value:,}".replace(",", " " if language == "pt" else ",") if big else str(value)


def versions():
    """(number, day, {language: [points]}) of every version in the change log, the newest first"""
    out = []
    for part in re.split(r"^## ", text("CHANGELOG.md"), flags=re.M)[1:]:
        number, rest = part.split("\n", 1)
        day = re.search(r"^(\d{4}-\d\d-\d\d) ·", rest, re.M)
        told = {}
        for language, title in (("pt", "Português"), ("en", "English")):
            words = re.search(rf"^\*\*{title}\*\*\n(.*?)(?=^\*\*|\Z)", rest, re.M | re.S)
            points = re.findall(r"^- (.*?)(?=^- |^\n|\Z)", words[1] + "\n" if words else "", re.M | re.S)
            told[language] = [" ".join(p.split()) for p in points]
        out.append((number.strip(), day[1] if day else "", told))
    return out


def date(day, language):
    y, m, d = (int(x) for x in day.split("-"))
    name = MONTHS[language][m - 1]
    return f"{d} de {name} de {y}" if language == "pt" else f"{d} {name} {y}"


def news(language):
    """The newest version, and behind a click the ones before"""
    parts = [f"**{number}**, {date(day, language)}\n\n" + "\n".join("- " + p for p in told[language])
             for number, day, told in versions()[:NEWEST]]
    before = "As versões anteriores" if language == "pt" else "The versions before"
    return f"{parts[0]}\n\n<details>\n<summary>{before}</summary>\n\n" + "\n\n".join(parts[1:]) + "\n\n</details>"


def places(language):
    pages = town.Places(ROOT, PAGES, "")
    lines = [f"{k}. [**{s['name'][language]}**]({PAGES}{pages.path(s['id'], language)}) – {s['line'][language]}"
             for k, s in enumerate(pages.stories, 1)]
    head = "Os sítios, pela ordem dos corações" if language == "pt" else "The places, in the order of the hearts"
    return f"<details>\n<summary>{head}</summary>\n\n" + "\n".join(lines) + "\n\n</details>"


def current(page):
    """README.md as it should be"""
    for language in ("pt", "en"):
        for what, words in (("news", news(language)), ("places", places(language))):
            frame = re.compile(rf"(<!-- {what} {language} -->\n).*?(\n<!-- end -->)", re.S)
            if len(frame.findall(page)) != 1:
                sys.exit(f"README.md needs one place for: {what} {language}")
            page = frame.sub(lambda m: m[1] + words + m[2], page)
    known = facts()
    for key, how, *phrases in NUMBERS:
        for language, phrase in zip(("pt", "en"), phrases):
            before, after = phrase.split("{}")
            sentence = re.compile(rf"({before})[\d ,]*\d({after})")
            if len(sentence.findall(page)) != 1:
                sys.exit(f"README.md has no single place for the number {key} ({language}): {phrase}")
            page = sentence.sub(lambda m: m[1] + written(known[key], how, language) + m[2], page)
    return page


def behind(page, program):
    """What is out of date, one line each"""
    out = [] if page == current(page) else ["README.md: run python3 tools/uptodate.py"]
    if program:
        now = json.loads(subprocess.run([program, "--facts"], check=True, capture_output=True, text=True, cwd=ROOT).stdout)
        out += [f"docs/facts.json: {k} is {now[k]} now, not {v}" for k, v in json.loads(text("docs/facts.json")).items() if now[k] != v]
    half = page.index("\n## English\n")
    top = page.index("\n## Português\n")
    shown = [set(re.findall(r"docs/images/([\w-]+)\.jpg", p)) for p in (page[top:half], page[half:])]
    plain = [{re.sub("-(pt|en)$", "", n) for n in s} for s in shown]
    out += [f"README.md: only one language shows {n}.jpg" for n in sorted(plain[0] ^ plain[1])]
    import pictures  # needs Pillow
    order = lambda number: [int(x) for x in re.findall(r"\d+", number)]
    town, panels, shops = re.search(r"in version (\S+), the panels in version (\S+), the shops of the centre in version (\S+)\. ", text("docs/pictures.txt")).groups()
    for name in sorted({*re.findall(r"docs/images/([\w-]+)\.jpg", page)} - {*pictures.pictures()}):
        out.append(f"docs/pictures.txt does not say how {name}.jpg is made")
    for s in json.loads(text("data/stories.json")):
        if f"{pictures.PLACES}{s['id']}" not in pictures.pictures():
            out.append(f"docs/pictures.txt has no picture of the place {s['id']}")
    for name, (_, _, _, more) in pictures.pictures().items():
        made = pictures.made(name)
        if order(made) < max(order(v) for v, shown in [(town, True), (panels, {"pt", "en"} & {*more}), (shops, "shops" in more)] if shown):
            out.append(f"docs/images/{name}.jpg was made with version {made or 'unknown'}: run tools/pictures.py")
    for path in sorted([*ROOT.glob("src/*.cpp"), *ROOT.glob("src/*.h"), *ROOT.glob("tools/*")]):
        stem = re.escape(f"{path.parent.name}/{path.stem}")
        if path.is_file() and not all(re.search(rf"`{stem}[.*`]", p) for p in (page[top:half], page[half:])):
            if path.suffix != ".h" or not path.with_suffix(".cpp").exists():
                out.append(f"README.md: the list of the code leaves out {path.parent.name}/{path.name}")
    return out


def main():
    page = text("README.md")
    if sys.argv[1:2] == ["--check"]:
        wrong = behind(page, sys.argv[2] if len(sys.argv) > 2 else None)
        if wrong:
            sys.exit("\n".join(wrong))
        print(f"README.md is in step with version {text('VERSION').strip()}")
    elif len(sys.argv) > 1:
        sys.exit(__doc__)
    else:
        README.write_text(current(page), encoding="utf-8")


if __name__ == "__main__":
    main()
