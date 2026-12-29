#!/usr/bin/env python3
"""Puts the web site together: the page, the program, the one with threads, both editions for phones, two pages of text about the model
(web/pages) and what search engines and assistants read: titles, structured data, robots.txt, sitemap.xml and llms.txt.

    python3 tools/site.py build-web dist/site [build-threads build-phone build-light]

tools/release.sh puts the result on the branch "gh-pages", from where GitHub Pages serves it.
"""
import json
import os
import re
import shutil
import sys
from pathlib import Path

import uptodate  # the news, the places and the numbers, the same as in the README

ADDRESS = os.environ.get("ADDRESS", "https://joelazevedo.github.io/vila-verde-3d-render/")  # release.sh knows if there is a domain
REPOSITORY = "https://github.com/JoelAzevedo/vila-verde-3d-render"
NAME = "Vila Verde 3D"
TITLE = NAME + ": visita virtual a Vila Verde, Braga"  # in the tab and in the lists of search engines
# what a message or a post shows where someone shares the address: these words over a picture, docs/images/preview.jpg
SHARED = (NAME + " · Passeie pela vila à escala real",
          "A pé, de carro ou com um drone, no navegador e sem instalar nada. Walk, drive or fly through Vila Verde, Portugal, in your browser.")
PICTURE = "vila-verde-3d.jpg"
SEEN = {"pt_PT": "A praça da biblioteca de Vila Verde no modelo 3D; por baixo, em pano bordado, o brasão e as palavras Vila Verde 3D",
        "en_GB": "The square of the library of Vila Verde in the 3D model; below, on embroidered cloth, the coat of arms and the words Vila Verde 3D"}
ABOUT = ("Ande por Vila Verde (Braga) a pé, de carro ou com um drone, à escala real, sem instalar nada. "
         "Walk, drive or fly through Vila Verde (Braga, Portugal) at real scale, with nothing to install.")
PICTURES = ("library", "alivio", "town", "praca", "overview", "way-foot", "way-car", "way-drone")  # of docs/images, on the pages about the model
QUESTIONS = {
    "pt": [
        ("Existe um modelo 3D de Vila Verde?",
         f'Sim. O Vila Verde 3D mostra a vila em 3D, à escala real, e abre no navegador em <a href="{ADDRESS}">{ADDRESS}</a>. '
         f'O código, os dados e as versões para descarregar estão em <a href="{REPOSITORY}">{REPOSITORY}</a>.'),
        ("É preciso instalar alguma coisa?",
         "Não. O modelo abre no navegador. Num telemóvel ou num tablet abre uma edição mais leve, com a vila até 900 m da biblioteca. "
         "Também há um programa para Windows e uma versão que funciona sem internet."),
        ("As casas são iguais às verdadeiras?",
         "No centro, no bairro a nascente dele e no Santuário do Alívio, os edifícios foram copiados um a um. Nas outras zonas, só a "
         "posição e o contorno são reais. No próprio modelo, o botão «O que é real» mostra a diferença."),
        ("Posso usar o modelo, ou imagens dele, num trabalho ou num vídeo?",
         f'Sim. O programa tem licença MIT e os dados têm licenças abertas. Mantenha os créditos da '
         f'<a href="{REPOSITORY}/blob/main/LICENSE-DATA.md">lista de licenças</a>.'),
        ("É um projeto oficial do município?",
         "Não. É um projeto pessoal de Joel Azevedo e não uma página do Município de Vila Verde. O brasão está aqui por ser o da vila."),
    ],
    "en": [
        ("Is there a 3D model of Vila Verde, Braga?",
         f'Yes. Vila Verde 3D shows the town in 3D at real scale and opens in the browser at <a href="{ADDRESS}">{ADDRESS}</a>. '
         f'The code, the data and the versions to download are at <a href="{REPOSITORY}">{REPOSITORY}</a>.'),
        ("Does anything have to be installed?",
         "No. The model opens in the browser. A phone or a tablet gets a lighter edition with the town up to 900 m from the library. "
         "There is also a program for Windows and a version that works without a network."),
        ("Do the houses look like the real ones?",
         "In the centre, in the quarter east of it and at the sanctuary of Alívio, the buildings were copied one by one. Elsewhere only "
         "their position and outline are real. In the model itself, the button “What is real” shows the difference."),
        ("May I use the model, or pictures of it, in my own work or a video?",
         f'Yes. The program is under the MIT licence and the data are under open licences. Keep the credits of the '
         f'<a href="{REPOSITORY}/blob/main/LICENSE-DATA.md">list of licences</a>.'),
        ("Is it an official project of the municipality?",
         "No. It is a personal project of Joel Azevedo and not a page of the municipality of Vila Verde. The coat of arms is here because it is that of the town."),
    ],
}


def knowledge(version, day):
    """What the page says about the model in the words of schema.org, for search engines and assistants."""
    author = {"@type": "Person", "@id": ADDRESS + "#author", "name": "Joel Azevedo", "url": "https://github.com/JoelAzevedo"}
    place = {"@type": "Place", "@id": ADDRESS + "#place", "name": "Vila Verde",
             "address": {"@type": "PostalAddress", "addressLocality": "Vila Verde", "addressRegion": "Braga", "addressCountry": "PT"},
             "geo": {"@type": "GeoCoordinates", "latitude": 41.64925, "longitude": -8.43605},
             "sameAs": ["https://pt.wikipedia.org/wiki/Vila_Verde", "https://en.wikipedia.org/wiki/Vila_Verde"]}
    model = {"@type": "3DModel", "@id": ADDRESS + "#model", "name": "Modelo 3D de Vila Verde, Braga, à escala real",
             "alternateName": "3D model of Vila Verde, Braga, Portugal, at real scale", "url": ADDRESS, "contentUrl": ADDRESS,
             "contentLocation": {"@id": place["@id"]}, "creator": {"@id": author["@id"]}, "thumbnailUrl": ADDRESS + PICTURE,
             "license": REPOSITORY + "/blob/main/LICENSE-DATA.md", "uploadDate": "2026-12-25", "isAccessibleForFree": True}
    app = {"@type": "WebApplication", "@id": ADDRESS + "#app", "name": NAME,
           "alternateName": ["Vila Verde 3D render", "Modelo 3D de Vila Verde", "3D model of Vila Verde"], "url": ADDRESS, "description": ABOUT,
           "applicationCategory": "MultimediaApplication", "operatingSystem": "Any", "browserRequirements": "WebGL 2",
           "softwareVersion": version, "datePublished": "2026-12-25", "dateModified": day, "inLanguage": ["pt-PT", "en"],
           "isAccessibleForFree": True, "offers": {"@type": "Offer", "price": "0", "priceCurrency": "EUR"},
           "image": ADDRESS + PICTURE, "screenshot": ADDRESS + "images/library.jpg", "about": {"@id": place["@id"]},
           "author": {"@id": author["@id"]}, "license": "https://opensource.org/license/mit", "sameAs": REPOSITORY}
    code = {"@type": "SoftwareSourceCode", "@id": ADDRESS + "#code", "name": NAME, "codeRepository": REPOSITORY,
            "programmingLanguage": "C++", "author": {"@id": author["@id"]}, "license": "https://opensource.org/license/mit",
            "targetProduct": {"@id": app["@id"]}}
    return [app, model, code, author, place]


def head(address, title, about, locale, facts):
    other = "en_GB" if locale == "pt_PT" else "pt_PT"
    data = json.dumps({"@context": "https://schema.org", "@graph": facts}, ensure_ascii=False, separators=(",", ":"))
    return f"""<meta property="og:type" content="website">
<meta property="og:site_name" content="{NAME}">
<meta property="og:title" content="{title}">
<meta property="og:description" content="{about}">
<meta property="og:url" content="{address}">
<meta property="og:image" content="{ADDRESS}{PICTURE}">
<meta property="og:image:type" content="image/jpeg">
<meta property="og:image:width" content="1200">
<meta property="og:image:height" content="630">
<meta property="og:image:alt" content="{SEEN[locale]}">
<meta property="og:locale" content="{locale}">
<meta property="og:locale:alternate" content="{other}">
<meta name="twitter:card" content="summary_large_image">
<meta name="twitter:title" content="{title}">
<meta name="twitter:description" content="{about}">
<meta name="twitter:image" content="{ADDRESS}{PICTURE}">
<meta name="twitter:image:alt" content="{SEEN[locale]}">
<meta name="author" content="Joel Azevedo">
<meta name="robots" content="index,follow,max-image-preview:large">
<meta name="theme-color" content="#d6c8ac">
<link rel="canonical" href="{address}">
<link rel="code-repository" href="{REPOSITORY}">
<script type="application/ld+json">{data}</script>
"""


def icons(up=""):
    """The shield in the tab: as a drawing, as dots for whoever does not read those, and the coat of arms for the start of an iPhone."""
    return (f'<link rel="icon" href="{up}favicon.ico" sizes="48x48">\n<link rel="icon" href="{up}icon.svg" type="image/svg+xml">\n'
            f'<link rel="apple-touch-icon" href="{up}apple-touch-icon.png">\n')


def marked(line):
    """The few marks of the change log that a page needs: links, bold, code"""
    line = line.replace("&", "&amp;").replace("<", "&lt;")
    line = re.sub(r"\[(.*?)\]\((.*?)\)", r'<a href="\2">\1</a>', line)
    return re.sub(r"`(.*?)`", r"<code>\1</code>", re.sub(r"\*\*(.*?)\*\*", r"<b>\1</b>", line))


def news(code):
    word, before, every = (("Versão", "As versões anteriores", "Todas as versões") if code == "pt" else
                           ("Version", "The versions before", "All versions"))
    parts = [f"<h3>{word} {number}, {uptodate.date(day, code)}</h3>\n<ul>\n" + "\n".join(f"<li>{marked(p)}</li>" for p in told[code])
             + "\n</ul>" for number, day, told in uptodate.versions()[:uptodate.NEWEST]]
    return (f"{parts[0]}\n<details>\n<summary>{before}</summary>\n" + "\n".join(parts[1:])
            + f'\n</details>\n<p><a href="{REPOSITORY}/blob/main/CHANGELOG.md">{every}</a></p>')


def text_pages(root, target, version, day):
    """The pages about the model, which can be read without the program, and the lists for search engines and assistants."""
    source = root / "web/pages"
    stories = json.loads((root / "data/stories.json").read_text(encoding="utf-8"))
    known = uptodate.facts()
    (target / "images").mkdir()
    for name in PICTURES:
        shutil.copy(root / f"docs/images/{name}.jpg", target / "images")
    shutil.copy(source / "page.css", target)
    marks = {"@VERSION@": version, "@DATE@": day, "@STORIES@": str(len(stories)), "@REPOSITORY@": REPOSITORY, "@ADDRESS@": ADDRESS,
             "@STREETS@": str(round(known["streets_km"]))}
    links = "".join(f'<link rel="alternate" hreflang="{code}" href="{ADDRESS}{folder}/">\n'
                    for code, folder in (("pt-PT", "sobre"), ("en", "about"), ("x-default", "about")))
    for code, folder, locale in (("pt", "sobre", "pt_PT"), ("en", "about", "en_GB")):
        page = (source / f"{folder}.html").read_text(encoding="utf-8")
        title, about = re.search(r"<title>(.*?)</title>", page)[1], re.search(r'name="description" content="(.*?)"', page)[1]
        asked = {"@type": "FAQPage", "@id": f"{ADDRESS}{folder}/#questions", "inLanguage": "pt-PT" if code == "pt" else "en",
                 "mainEntity": [{"@type": "Question", "name": q, "acceptedAnswer": {"@type": "Answer", "text": re.sub("<.*?>", "", a)}}
                                for q, a in QUESTIONS[code]]}
        told = {"@HEAD@": icons("../") + links
                          + head(f"{ADDRESS}{folder}/", title, about, locale, knowledge(version, day) + [asked]),
                "@FAQ@": "\n".join(f"<h3>{q}</h3>\n<p>{a}</p>" for q, a in QUESTIONS[code]),
                "@NEWS@": news(code), "@BUILDINGS@": uptodate.written(known["buildings"], "whole", code),
                "@PLACES@": '<ol class="places">\n' + "\n".join(
                    f"<li><b>{s['name'][code]}</b>: {s['line'][code]}</li>"
                    for s in stories) + "\n</ol>",
                "@DAY@": uptodate.date(day, code)}
        for mark, text in (told | marks).items():
            page = page.replace(mark, text)
        assert not re.search("@[A-Z]+@", page), f"web/pages/{folder}.html has a mark that nothing fills"
        (target / folder).mkdir()
        (target / folder / "index.html").write_text(page, encoding="utf-8")
    text = (source / "llms.txt").read_text(encoding="utf-8")
    listed = {"@BUILDINGS@": uptodate.written(known["buildings"], "whole", "en"),
              "@PLACES@": "; ".join(f"{s['name']['pt']} ({s['line']['en']})" for s in stories)}
    for mark, word in (marks | listed).items():
        text = text.replace(mark, word)
    (target / "llms.txt").write_text(text, encoding="utf-8")
    places = "".join(f"<url><loc>{ADDRESS}{folder}</loc><lastmod>{day}</lastmod></url>\n" for folder in ("", "sobre/", "about/"))
    (target / "sitemap.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n'
                                        f'<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n{places}</urlset>\n', encoding="utf-8")
    if ADDRESS.count("/") == 3:  # crawlers read this file only at the root of a domain
        (target / "robots.txt").write_text(f"User-agent: *\nAllow: /\n\nSitemap: {ADDRESS}sitemap.xml\n", encoding="utf-8")


def main():
    if len(sys.argv) not in (3, 6):
        sys.exit(__doc__)
    root = Path(__file__).resolve().parent.parent
    build, target = Path(sys.argv[1]), Path(sys.argv[2])
    others = [Path(a) for a in sys.argv[3:]]
    shutil.rmtree(target, ignore_errors=True)
    target.mkdir(parents=True)
    for name in ("vila_verde.js", "vila_verde.wasm", "arms.png", "Inter-Medium-latin.ttf", "Inter-SemiBold-latin.ttf"):
        shutil.copy(build / name, target)
    page = (build / "index.html").read_text(encoding="utf-8")
    for folder, edition in zip(("threads", "phone", "light"), others):
        (target / folder).mkdir()
        for name in ("vila_verde.js", "vila_verde.wasm") + (("vila_verde.worker.js",) if folder == "threads" else ()):
            shutil.copy(edition / name, target / folder)
        size = f"@{folder.upper()}_BYTES@"
        assert page.count(size) == 1, "web/index.html has changed, adapt this script"
        page = page.replace(size, str((edition / "vila_verde.wasm").stat().st_size))
    version = (root / "VERSION").read_text().strip()
    day = re.search(r"^(\d{4}-\d\d-\d\d) ·", (root / "CHANGELOG.md").read_text(encoding="utf-8"), re.M)[1]  # of the newest version
    if others:
        shutil.copy(root / "web/isolate.js", target)
        page = page.replace("@VERSION@", version)
    ask = "Choose a language</p>\n"
    assert page.count(f"<title>{NAME}</title>\n") == 1 and page.count(ask) == 1, "web/index.html has changed, adapt this script"
    page = page.replace(f"<title>{NAME}</title>\n", f"<title>{TITLE}</title>\n" + icons() + head(ADDRESS, *SHARED, "pt_PT", knowledge(version, day)))
    page = re.sub(r'(<meta name="description" content=").*?"',
                  r'\1Modelo 3D interativo de Vila Verde (Braga), à escala real: ande a pé, de carro ou com um drone, no navegador, sem instalar nada. '
                  r'Interactive 3D model of Vila Verde, Braga, Portugal, free and open source."', page, count=1)
    page = page.replace(ask, ask[:-5] + '<small id="about"><a href="sobre/" hreflang="pt-PT" lang="pt-PT">Sobre o modelo</a>&ensp;·&ensp;'
                        '<a href="about/" hreflang="en">About the model</a></small></p>\n')
    page = page.replace("<body>\n", f"""<body>
<noscript><h1>Modelo 3D de Vila Verde, Braga</h1><p>{ABOUT}</p><p><a href="sobre/">Sobre o modelo</a> · <a href="about/">About the model</a> ·
<a href="{REPOSITORY}">GitHub</a></p></noscript>
""")
    text_pages(root, target, version, day)
    (target / "index.html").write_text(page, encoding="utf-8")
    for name in ("docs/images/preview.jpg", "web/icon.svg", "web/favicon.ico", "web/apple-touch-icon.png"):
        shutil.copy(root / name, target)  # preview.jpg for those who still know the picture by its first name
    shutil.copy(root / "docs/images/preview.jpg", target / PICTURE)
    shutil.copy(root / "data/fonts/Inter-LICENSE.txt", target)
    (target / "licences.txt").write_text("\n\n".join((root / n).read_text(encoding="utf-8") for n in ("LICENSE", "LICENSE-DATA.md")),
                                         encoding="utf-8")
    (target / ".nojekyll").touch()  # GitHub is to serve the files as they are
    print(f"{target}: {sum(f.stat().st_size for f in target.rglob('*') if f.is_file()) / 1e6:.1f} MB")


main()
