#!/usr/bin/env python3
"""Puts the web site together: the page, the program, the one with threads, both editions for phones, the pages of text about the model
(web/pages) and about the town (tools/places.py), and what search engines and assistants read: titles, structured data, robots.txt,
sitemap.xml, llms.txt and llms-full.txt.

    python3 tools/site.py build-web dist/site [build-threads build-phone build-light]

tools/release.sh puts the result on the branch "gh-pages", from where GitHub Pages serves it.
"""
import hashlib
import json
import os
import re
import shutil
import sys
from html import escape
from pathlib import Path

from PIL import Image

import places  # the pages about the town
import uptodate  # the news, the places and the numbers, the same as in the README

ADDRESS = os.environ.get("ADDRESS", "https://joelazevedo.github.io/vila-verde-3d/")  # release.sh knows if there is a domain
REPOSITORY = "https://github.com/JoelAzevedo/vila-verde-3d"
GIVE = "https://buymeacoffee.com/joelazevedo"  # where the button at the foot of the start page leads
NAME = "Vila Verde 3D"
TITLE = NAME + ": visita virtual a Vila Verde, Braga"  # in the tab and in the lists of search engines
# what a message or a post shows where someone shares the address: these words over a picture, docs/images/preview.jpg
SHARED = (NAME + " · Passeie pela vila à escala real",
          "A pé, de carro ou com um drone, no navegador e sem instalar nada. Walk, drive or fly through Vila Verde, Portugal, in your browser.")
PICTURE = "vila-verde-3d.jpg"
ROOT = Path(__file__).resolve().parent.parent
TONGUE, OTHER, LOCALE = {"pt": "pt-PT", "en": "en"}, {"pt": "en", "en": "pt"}, {"pt": "pt_PT", "en": "en_GB"}
MODEL = {"pt": "sobre", "en": "about"}  # the pages about the model
SEEN = {"pt_PT": "A praça da biblioteca de Vila Verde no modelo 3D; por baixo, em pano bordado, duas pombas com cartas e as palavras Vila Verde 3D",
        "en_GB": "The square of the library of Vila Verde in the 3D model; below, on embroidered cloth, two doves with letters and the words Vila Verde 3D"}
ABOUT = ("Ande por Vila Verde (Braga) a pé, de carro ou com um drone, à escala real, sem instalar nada. "
         "Walk, drive or fly through Vila Verde (Braga, Portugal) at real scale, with nothing to install.")
PICTURES = ("library", "alivio", "town", "praca", "overview", "felicidade", "rainha", "lidl", "pingodoce", "way-foot", "way-car", "way-drone")  # of docs/images, on the pages about the model
QUESTIONS = {
    "pt": [
        ("Existe um modelo 3D de Vila Verde?",
         f'Sim. O Vila Verde 3D mostra a vila em 3D, à escala real, e abre no navegador em <a href="{ADDRESS}">{ADDRESS}</a>. '
         f'O código, os dados e as versões para descarregar estão em <a href="{REPOSITORY}">{REPOSITORY}</a>.'),
        ("É preciso instalar alguma coisa?",
         "Não. O modelo abre no navegador. Num telemóvel ou num tablet abre uma edição mais leve, com a vila até 900 m da biblioteca. "
         "Também há um programa para Windows e uma versão que funciona sem internet."),
        ("Como encontro uma rua ou uma loja no modelo?",
         "Carregue em «Procurar», na barra em baixo, e escreva umas letras do nome. O modelo leva-o até lá. Palavras como «farmácia» ou «gasolina» "
         "mostram o que há mais perto."),
        ("O modelo está lento no meu computador. O que posso fazer?",
         "Na barra em baixo, abra «Definições» e escolha gráficos médios ou baixos. Em automático, o modelo ajusta-se sozinho ao fim de alguns "
         "segundos. Veja também se o navegador tem a aceleração gráfica ligada, porque sem ela é o processador que desenha tudo."),
        ("As lojas são as que lá existem?",
         "As do centro, sim. Mais de 50 lojas, cafés, restaurantes, bancos e farmácias têm o nome, as cores e os toldos que se viam na rua entre maio "
         "de 2024 e junho de 2026, e podem ter mudado desde então. O que está atrás das montras é inventado conforme o ramo. As luzes apagam-se à hora de "
         "fecho. Nenhuma tem ligação a este projeto."),
        ("As casas são iguais às verdadeiras?",
         "Em parte. Das 658 fachadas feitas a partir de imagens da rua, no centro, no bairro a nascente dele, na entrada sul da vila e no Santuário "
         "do Alívio, 180 foram medidas e desenhadas peça a peça. As outras foram apontadas à vista, com os pisos, as janelas, as portas e as cores, e podem "
         "faltar pormenores ou obras recentes. Nas outras zonas, só a posição e o telhado são reais. No próprio modelo, o botão «O que é real» mostra a diferença."),
        ("Posso usar o modelo, ou imagens dele, num trabalho ou num vídeo?",
         f'Sim. O programa tem licença MIT e os dados têm licenças abertas. Mantenha os créditos da '
         f'<a href="{REPOSITORY}/blob/main/LICENSE-DATA.md">lista de licenças</a>.'),
        ("É um projeto oficial do município?",
         "Não. É um projeto pessoal de Joel Azevedo e não uma página do Município de Vila Verde."),
        ("O site guarda dados de quem o visita?",
         'Conta as visitas com o <a href="https://www.goatcounter.com/">GoatCounter</a>, sem cookies e sem reconhecer ninguém: a página, o país, o '
         "navegador, a largura do ecrã, o site de onde se vem, e quantas vezes o modelo abre ou para. O programa para Windows e a página que se "
         "descarrega não contam nada. O botão «Apoiar o projeto» leva ao Buy Me a Coffee, que só sabe de quem carrega nele."),
    ],
    "en": [
        ("Is there a 3D model of Vila Verde, Braga?",
         f'Yes. Vila Verde 3D shows the town in 3D at real scale and opens in the browser at <a href="{ADDRESS}">{ADDRESS}</a>. '
         f'The code, the data and the versions to download are at <a href="{REPOSITORY}">{REPOSITORY}</a>.'),
        ("Does anything have to be installed?",
         "No. The model opens in the browser. A phone or a tablet gets a lighter edition with the town up to 900 m from the library. "
         "There is also a program for Windows and a version that works without a network."),
        ("How do I find a street or a shop in the model?",
         "Press “Search” in the bar at the bottom and type a few letters of the name. The model takes you there. Words such as “pharmacy” or “petrol” "
         "show what is nearest."),
        ("The model is slow on my computer. What can I do?",
         "Open “Settings” in the bar at the bottom and choose medium or low graphics. On automatic, the model adapts by itself after some seconds. "
         "See as well whether graphics acceleration is switched on in the browser, because without it the processor has to draw everything."),
        ("Are the shops those that exist there?",
         "Those of the centre are. More than 50 shops, cafés, restaurants, banks and pharmacies have the name, the colours and the awnings that were seen in "
         "the street between May 2024 and June 2026, and may have changed since. What is behind the windows is made up after the trade. The lights go out when "
         "a shop shuts. None of them has a connection with this project."),
        ("Do the houses look like the real ones?",
         "In part. Of the 658 fronts made after street pictures, in the centre, in the quarter east of it, at the southern way into the town and at the "
         "sanctuary of Alívio, 180 "
         "were measured and drawn piece by piece. The others were noted by eye, with their floors, windows, doors and colours, and details or recent "
         "works can be missing. Elsewhere only the position and the roof are real. In the model itself, the button “What is real” shows the difference."),
        ("May I use the model, or pictures of it, in my own work or a video?",
         f'Yes. The program is under the MIT licence and the data are under open licences. Keep the credits of the '
         f'<a href="{REPOSITORY}/blob/main/LICENSE-DATA.md">list of licences</a>.'),
        ("Is it an official project of the municipality?",
         "No. It is a personal project of Joel Azevedo and not a page of the municipality of Vila Verde."),
        ("Does the site keep data about its visitors?",
         'It counts visits with <a href="https://www.goatcounter.com/">GoatCounter</a>, without cookies and without recognising anybody: the page, the '
         "country, the browser, the width of the screen, the site one comes from, and how often the model opens or stops. The program for Windows and "
         "the page to download count nothing. The “Support the project” button leads to Buy Me a Coffee, which only learns of those who click it."),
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
           "featureList": ["Andar a pé, de carro ou com um drone · Walk, drive or fly a drone", "Procurar ruas, lojas e locais · Search for streets, shops and places",
                           "Locais com história, com datas e fontes · Places with a story, with dates and sources",
                           "A luz de qualquer hora e data, a começar pela de agora · The light of any hour and date, beginning with now",
                           "Mais de 50 lojas do centro com os seus letreiros e montras · More than 50 shops of the centre with their boards and windows",
                           "Som ambiente · Sound of the town", "Gráficos de baixos a altos · Graphics from low to high", "Medir distâncias · Measure distances"],
           "image": ADDRESS + PICTURE, "screenshot": ADDRESS + "images/library.jpg", "about": {"@id": place["@id"]},
           "author": {"@id": author["@id"]}, "license": "https://opensource.org/license/mit", "sameAs": REPOSITORY}
    code = {"@type": "SoftwareSourceCode", "@id": ADDRESS + "#code", "name": NAME, "codeRepository": REPOSITORY,
            "programmingLanguage": "C++", "author": {"@id": author["@id"]}, "license": "https://opensource.org/license/mit",
            "targetProduct": {"@id": app["@id"]}}
    site = {"@type": "WebSite", "@id": ADDRESS + "#site", "name": NAME, "alternateName": ["Vila Verde 3D render", "vilaverde3d.com"], "url": ADDRESS,
            "inLanguage": ["pt-PT", "en"], "about": {"@id": place["@id"]}, "publisher": {"@id": author["@id"]}}
    return [site, app, model, code, author, place]


def fresh(name, file):
    """An address that changes with what it holds, for browsers and message apps keep icons and pictures for weeks"""
    return f"{name}?{hashlib.sha1((ROOT / file).read_bytes()).hexdigest()[:6]}"


def head(address, title, about, locale, facts, picture=None):
    """What stands in the head of every page. `picture` is (address, width, height, what it shows) of its own one."""
    other = "en_GB" if locale == "pt_PT" else "pt_PT"
    data = json.dumps({"@context": "https://schema.org", "@graph": facts}, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
    link, wide, high, seen = picture or (ADDRESS + fresh(PICTURE, "docs/images/preview.jpg"), 1200, 630, SEEN[locale])
    title, about, seen = escape(title), escape(about), escape(seen)
    return f"""<meta property="og:type" content="{'article' if picture else 'website'}">
<meta property="og:site_name" content="{NAME}">
<meta property="og:title" content="{title}">
<meta property="og:description" content="{about}">
<meta property="og:url" content="{address}">
<meta property="og:image" content="{link}">
<meta property="og:image:type" content="image/jpeg">
<meta property="og:image:width" content="{wide}">
<meta property="og:image:height" content="{high}">
<meta property="og:image:alt" content="{seen}">
<meta property="og:locale" content="{locale}">
<meta property="og:locale:alternate" content="{other}">
<meta name="twitter:card" content="summary_large_image">
<meta name="twitter:title" content="{title}">
<meta name="twitter:description" content="{about}">
<meta name="twitter:image" content="{link}">
<meta name="twitter:image:alt" content="{seen}">
<meta name="author" content="Joel Azevedo">
<meta name="robots" content="index,follow,max-image-preview:large">
<meta name="theme-color" content="#d6c8ac">
<link rel="canonical" href="{address}">
<link rel="code-repository" href="{REPOSITORY}">
<script type="application/ld+json">{data}</script>
"""


def icons(up=""):
    """The heart of the handkerchief in the tab: as a drawing, as dots for whoever does not read those, and in thread for the start of an iPhone.
    And the small program that counts visits."""
    dots, lines, thread = (up + fresh(name, "web/" + name) for name in ("favicon.ico", "icon.svg", "apple-touch-icon.png"))
    return (f'<link rel="icon" href="{dots}" sizes="48x48">\n<link rel="icon" href="{lines}" type="image/svg+xml">\n'
            f'<link rel="apple-touch-icon" href="{thread}">\n<script defer src="{up}{fresh("tally.js", "web/tally.js")}"></script>\n')


def marked(line):
    """The few marks of the change log that a page needs: links, bold, code"""
    line = line.replace("&", "&amp;").replace("<", "&lt;")
    line = re.sub(r"\[(.*?)\]\((.*?)\)", lambda m: f'<a href="{"" if "://" in m[2] else REPOSITORY + "/blob/main/"}{m[2]}">{m[1]}</a>', line)
    return re.sub(r"`(.*?)`", r"<code>\1</code>", re.sub(r"\*\*(.*?)\*\*", r"<b>\1</b>", line))


def news(code):
    word, before, every = (("Versão", "As versões anteriores", "Todas as versões") if code == "pt" else
                           ("Version", "The versions before", "All versions"))
    parts = [f"<h3>{word} {number}, {uptodate.date(day, code)}</h3>\n<ul>\n" + "\n".join(f"<li>{marked(p)}</li>" for p in told[code])
             + "\n</ul>" for number, day, told in uptodate.versions()[:uptodate.NEWEST]]
    return (f"{parts[0]}\n<details>\n<summary>{before}</summary>\n" + "\n".join(parts[1:])
            + f'\n</details>\n<p><a href="../{places.CHANGES[code]}/">{every}</a></p>')


def changes(code, version, day):
    """(title, description, body) of the page that tells what is new in every version, from the change log"""
    today, files = uptodate.date(day, code), REPOSITORY + "/raw/downloads"
    if code == "pt":
        title, head, before = "O que mudou em cada versão do Vila Verde 3D", "O que mudou", "As versões anteriores"
        about = "As novidades do modelo 3D de Vila Verde, versão a versão, com a data de cada uma e os ficheiros para descarregar."
        lead = f"A versão atual é a {version}, de {today}. A página abre sempre a mais recente."
        go, windows, word, both = "Explorar o modelo 3D", "Programa para Windows", "Versão", ("página para usar sem internet", "Windows")
    else:
        title, head, before = "What changed in each version of Vila Verde 3D", "What changed", "The versions before"
        about = "What is new in the 3D model of Vila Verde, version by version, with the date of each and the files to download."
        lead = f"The current version is {version}, of {today}. The page always opens the newest one."
        go, windows, word, both = "Explore the 3D model", "Program for Windows", "Version", ("page for use without internet", "Windows")
    parts = []
    for number, date, told in uptodate.versions():
        file = f"{files}/{number}/vila-verde-{number}"
        parts.append(f"""<h2>{word} {number}</h2>
<p class="note">{uptodate.date(date, code)} · <a href="{file}-browser.zip">{both[0]} (.zip)</a> · <a href="{file}-windows.exe">{both[1]} (.exe)</a></p>
<ul>
""" + "\n".join(f"<li>{marked(p)}</li>" for p in told[code]) + "\n</ul>")
    return title, about, f"""<h1>{head}</h1>
<p class="lead">{lead}</p>
<p class="go"><a href="../?lang={code}">{go}</a><a href="{files}/latest/vila-verde-windows.exe">{windows}</a></p>
""" + "\n".join(parts[:5]) + f"\n<details>\n<summary>{before}</summary>\n" + "\n".join(parts[5:]) + "\n</details>\n"


# What there is to read, under the button of the start page: one line, in the language that the page has at the moment
READ = """<nav id="read" aria-label="Vila Verde">
          <p class="pt" lang="pt"><a href="historia/">História em datas</a><a href="locais/">{places} locais com história</a><a href="sobre/">Sobre o modelo</a></p>
          <p class="en" lang="en"><a href="history/">History in dates</a><a href="places/">{places} places with a story</a><a href="about/">About the model</a></p>
        </nav>"""


# At the foot of the start page: which version this is, of which day, and what is new in it
NOW = """<p class="pt version" lang="pt">Versão {version}, de {pt} · <a href="novidades/">O que mudou</a></p><p class="en version" lang="en">Version {version}, {en} · <a href="whats-new/">What changed</a></p>"""


# Below that, for whoever wants to support the project: a patch of linen that leads to Buy Me a Coffee. The button which that site offers
# would ask two other sites for things at every visit, and a page that uses several threads may not load it
SUPPORT = """<a id="give" href="{link}" target="_blank" rel="noopener">{heart}<span class="pt" lang="pt">Apoiar o projeto</span><span class="en" lang="en">Support the project</span></a>"""


def support(root):
    heart = (root / "web/pages/heart.svg").read_text(encoding="utf-8").strip().replace(' xmlns="http://www.w3.org/2000/svg"', ' aria-hidden="true"')
    return SUPPORT.format(link=GIVE, heart=heart)


def alternates(paths):
    """The same page in both languages, for the head of each"""
    return "".join(f'<link rel="alternate" hreflang="{tongue}" href="{ADDRESS}{paths[code]}">\n'
                   for tongue, code in ((TONGUE["pt"], "pt"), (TONGUE["en"], "en"), ("x-default", "en")))


def top(code, up, other):
    """The bar above every page of text; `other` is the same page in the other language"""
    words = {"pt": (("Locais", places.FOLDER["pt"]), ("História", places.DATES["pt"]), ("Sobre o modelo", MODEL["pt"])),
             "en": (("Places", places.FOLDER["en"]), ("History", places.DATES["en"]), ("About the model", MODEL["en"]))}[code]
    links = "".join(f'<a href="{up}{folder}/">{word}</a>' for word, folder in words)
    tongue = OTHER[code]
    return (f'<header><a class="home" href="{up}"><img src="{up}heart.svg" alt="" width="30" height="27"><b>{NAME}</b></a><nav>{links}</nav>'
            f'<a href="{up}{other}" hreflang="{TONGUE[tongue]}" lang="{TONGUE[tongue]}">{"English" if tongue == "en" else "Português"}</a></header>')


def short(text, most=165):
    """The first sentences of a text, as many as a list of search results shows"""
    out = ""
    for sentence in re.split(r"(?<=[.!?]) ", text):
        if out and len(out) + len(sentence) >= most:
            break
        out += (" " if out else "") + sentence
    return out


def town_pages(root, target, version, day):
    """The pages about the town, see tools/places.py. Returns what the map of the site needs: ({language: path}, picture or nothing)."""
    town = places.Places(root, ADDRESS, REPOSITORY)
    frame = (root / "web/pages/frame.html").read_text(encoding="utf-8")
    known = [f for f in knowledge(version, day) if f["@id"].endswith(("#site", "#author", "#place"))]
    (target / "images/small").mkdir()
    for place in town.of:
        with Image.open(root / f"docs/images/places/{place}.jpg") as picture:
            wide, high = picture.size
            picture.convert("RGB").resize((480, 270), Image.LANCZOS).save(target / f"images/small/{place}.jpg", quality=80, optimize=True, progressive=True)
        shutil.copy(root / f"docs/images/places/{place}.jpg", target / "images")

    def write(paths, code, title, about, body, facts, picture=None, named=None, here=None):
        path = paths[code]
        up = "../" * path.count("/")
        page = frame
        for mark, text in {"@LANG@": TONGUE[code], "@TITLE@": escape(named or title), "@ABOUT@": escape(about), "@UP@": up,
                           "@HEAD@": icons(up) + alternates(paths) + head(ADDRESS + path, title, about, LOCALE[code], known + facts, picture),
                           "@TOP@": top(code, up, paths[OTHER[code]]), "@FOOT@": town.footer(code, up, MODEL[code] + "/", small_print(code, version, day), here),
                           "@BODY@": body}.items():
            page = page.replace(mark, text)
        (target / path).mkdir(parents=True)
        (target / path / "index.html").write_text(page, encoding="utf-8")

    drawing = town.tale["print"]["file"]
    shutil.copy(root / "web/pages" / drawing, target / "images")
    seen, old = [], f"{ADDRESS}images/{drawing}"
    for folders, make in ((places.FOLDER, town.listing), (places.DATES, town.chronicle)):
        paths = {code: f"{folders[code]}/" for code in ("pt", "en")}
        for code in paths:
            title, about, body = make(code)
            url, word = ADDRESS + paths[code], places.WORDS[code]["places" if folders is places.FOLDER else "history"]
            facts = [town.crumbs(code, (word, url)), {"@type": "CollectionPage" if folders is places.FOLDER else "Article", "@id": url + "#page", "url": url,
                                                      **({"name": title} if folders is places.FOLDER else {"headline": title, "image": [old, ADDRESS + PICTURE]}),
                                                      "description": about, "inLanguage": TONGUE[code], "isPartOf": {"@id": ADDRESS + "#site"}, "about": {"@id": ADDRESS + "#place"},
                                                      "author": {"@id": ADDRESS + "#author"}, "datePublished": places.SINCE, "dateModified": day}]
            if folders is places.FOLDER:
                facts += [town.faq(code, url), {"@type": "ItemList", "@id": url + "#list", "numberOfItems": len(town.stories), "itemListElement": [
                    {"@type": "ListItem", "position": k, "name": town.title(p, code), "url": ADDRESS + town.path(p, code)} for k, p in enumerate(town.of, 1)]}]
            else:
                body += f'<script defer src="../{fresh("thread.js", "web/pages/thread.js")}"></script>\n'
            write(paths, code, title, about, body, facts)
        seen.append((paths, None if folders is places.FOLDER else old))
    paths = {code: f"{places.CHANGES[code]}/" for code in ("pt", "en")}
    for code in paths:
        title, about, body = changes(code, version, day)
        url = ADDRESS + paths[code]
        facts = [town.crumbs(code, (title, url)), {"@type": "WebPage", "@id": url + "#page", "url": url, "name": title, "description": about, "inLanguage": TONGUE[code],
                                                   "isPartOf": {"@id": ADDRESS + "#site"}, "author": {"@id": ADDRESS + "#author"}, "dateModified": day}]
        write(paths, code, title, about, body, facts)
    seen.append((paths, None))
    for place in town.of:
        paths = {code: town.path(place, code) for code in ("pt", "en")}
        for code in paths:
            title, about = town.more[place][code]
            url, picture = ADDRESS + paths[code], f"{ADDRESS}images/{place}.jpg"
            facts = [town.crumbs(code, (places.WORDS[code]["places"], f"{ADDRESS}{places.FOLDER[code]}/"), (town.of[place]["name"][code], url)),
                     *town.data(place, code, url, picture)]
            for f in facts:
                if f.get("@type") == "Article":
                    f["dateModified"] = day
            write(paths, code, title, short(about), town.body(place, code), facts,
                  (picture, wide, high, town.shown(place, code)), town.tab(place, code), place)
        seen.append((paths, f"{ADDRESS}images/{place}.jpg"))
        for code, old in town.more[place].get("was", {}).items():  # the page stood at another address before; those who kept it still find the page
            folder = target / places.FOLDER[code] / old
            folder.mkdir()
            (folder / "index.html").write_text(MOVED.format(
                tongue=TONGUE[code], name=escape(town.title(place, code)), new=paths[code].split("/")[1], url=ADDRESS + paths[code],
                said="Esta página mudou de endereço:" if code == "pt" else "This page has a new address:"), encoding="utf-8")
    return town, seen


MOVED = """<!DOCTYPE html>
<html lang="{tongue}">
<head>
<meta charset="utf-8">
<title>{name}</title>
<link rel="canonical" href="{url}">
<meta http-equiv="refresh" content="0; url=../{new}/">
<meta name="viewport" content="width=device-width,initial-scale=1">
</head>
<body>
<p>{said} <a href="../{new}/">{name}</a></p>
</body>
</html>
"""


FOOT = {"pt": 'Versão {version}, {day}. Um projeto pessoal de Joel Azevedo, não uma página do município. Programa com licença MIT. Mapa © colaboradores do OpenStreetMap, '
              'Overture Maps e Microsoft; terreno, ortofotomapa e uso do solo © Direção-Geral do Território; serras © União Europeia, Copernicus. '
              '<a href="{code}/blob/main/LICENSE-DATA.md">Todas as fontes e licenças</a>.',
        "en": 'Version {version}, {day}. A personal project of Joel Azevedo, not a page of the municipality. Program under the MIT licence. Map © OpenStreetMap contributors, '
              'Overture Maps and Microsoft; ground, orthophoto and land use © Direção-Geral do Território; mountains © European Union, Copernicus. '
              '<a href="{code}/blob/main/LICENSE-DATA.md">All sources and licences</a>.'}


def small_print(code, version, day):
    return FOOT[code].format(version=version, day=uptodate.date(day, code), code=REPOSITORY)


def text_pages(root, target, version, day):
    """The pages about the model, which can be read without the program, those about the town, and the lists for search engines and assistants."""
    source = root / "web/pages"
    known = uptodate.facts()
    (target / "images").mkdir()
    for name in PICTURES:
        shutil.copy(root / f"docs/images/{name}.jpg", target / "images")
    shutil.copy(source / "page.css", target)
    town, seen = town_pages(root, target, version, day)
    stories = town.stories
    marks = {"@VERSION@": version, "@DATE@": day, "@STORIES@": str(len(stories)), "@REPOSITORY@": REPOSITORY, "@ADDRESS@": ADDRESS,
             "@STREETS@": str(round(known["streets_km"]))}
    about_model = {code: f"{folder}/" for code, folder in MODEL.items()}
    links = alternates(about_model)
    for code, folder in MODEL.items():
        locale = LOCALE[code]
        page = (source / f"{folder}.html").read_text(encoding="utf-8")
        title, about = re.search(r"<title>(.*?)</title>", page)[1], re.search(r'name="description" content="(.*?)"', page)[1]
        asked = {"@type": "FAQPage", "@id": f"{ADDRESS}{folder}/#questions", "inLanguage": "pt-PT" if code == "pt" else "en",
                 "mainEntity": [{"@type": "Question", "name": q, "acceptedAnswer": {"@type": "Answer", "text": re.sub("<.*?>", "", a)}}
                                for q, a in QUESTIONS[code]]}
        told = {"@HEAD@": icons("../") + links
                          + head(f"{ADDRESS}{folder}/", title, about, locale, knowledge(version, day) + [asked]),
                "@TOP@": top(code, "../", about_model[OTHER[code]]),
                "@FOOT@": town.footer(code, "../", about_model[code], small_print(code, version, day)),
                "@FAQ@": "\n".join(f"<h3>{q}</h3>\n<p>{a}</p>" for q, a in QUESTIONS[code]),
                "@NEWS@": news(code), "@BUILDINGS@": uptodate.written(known["buildings"], "whole", code),
                "@PLACES@": '<ol class="places">\n' + "\n".join(
                    f"<li><a href=\"../{town.path(s['id'], code)}\">{s['name'][code]}</a>: {s['line'][code]}</li>"
                    for s in stories) + "\n</ol>",
                "@DAY@": uptodate.date(day, code)}
        for mark, text in (told | marks).items():
            page = page.replace(mark, text)
        assert not re.search("@[A-Z]+@", page), f"web/pages/{folder}.html has a mark that nothing fills"
        (target / folder).mkdir()
        (target / folder / "index.html").write_text(page, encoding="utf-8")
    text = (source / "llms.txt").read_text(encoding="utf-8")
    listed = {"@BUILDINGS@": uptodate.written(known["buildings"], "whole", "en"),
              "@PLACES@": "\n".join(f"- [{town.title(s['id'], 'en')}]({ADDRESS}{town.path(s['id'], 'en')}): {s['line']['en']} "
                                    f"([em português]({ADDRESS}{town.path(s['id'], 'pt')}))" for s in stories)}
    for mark, word in (marks | listed).items():
        text = text.replace(mark, word)
    (target / "llms.txt").write_text(text, encoding="utf-8")
    model = [f"# {NAME}: questions about the model · Perguntas sobre o modelo", ""]
    model += [f"**{q}** {re.sub('<.*?>', '', a)}\n" for code in ("en", "pt") for q, a in QUESTIONS[code]]
    (target / "llms-full.txt").write_text(town.plain(text.split("\n## Links")[0].split("\n## Places")[0]) + "\n" + "\n".join(model), encoding="utf-8")
    entries = f"<url><loc>{ADDRESS}</loc><lastmod>{day}</lastmod><image:image><image:loc>{ADDRESS}{PICTURE}</image:loc></image:image></url>\n"
    for paths, picture in [(about_model, f"{ADDRESS}images/library.jpg"), *seen]:
        same = "".join(f'<xhtml:link rel="alternate" hreflang="{TONGUE[code]}" href="{ADDRESS}{path}"/>' for code, path in paths.items())
        shown = f"<image:image><image:loc>{picture}</image:loc></image:image>" if picture else ""
        entries += "".join(f"<url><loc>{ADDRESS}{path}</loc><lastmod>{day}</lastmod>{same}{shown}</url>\n" for path in paths.values())
    (target / "sitemap.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9" '
                                        'xmlns:xhtml="http://www.w3.org/1999/xhtml" xmlns:image="http://www.google.com/schemas/sitemap-image/1.1">\n'
                                        f"{entries}</urlset>\n", encoding="utf-8")
    lost = (source / "404.html").read_text(encoding="utf-8")  # what GitHub Pages shows for an address that does not exist
    (target / "404.html").write_text(lost.replace("@HEAD@\n", icons(ADDRESS)).replace("@ADDRESS@", ADDRESS), encoding="utf-8")
    if ADDRESS.count("/") == 3:  # crawlers read this file only at the root of a domain
        (target / "robots.txt").write_text(f"User-agent: *\nAllow: /\n\nSitemap: {ADDRESS}sitemap.xml\n", encoding="utf-8")


def main():
    if len(sys.argv) not in (3, 6):
        sys.exit(__doc__)
    root = ROOT
    build, target = Path(sys.argv[1]), Path(sys.argv[2])
    others = [Path(a) for a in sys.argv[3:]]
    shutil.rmtree(target, ignore_errors=True)
    target.mkdir(parents=True)
    for file in (build / "vila_verde.js", build / "vila_verde.wasm", *build.glob("*.ttf")):
        shutil.copy(file, target)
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
    ask = "<!--read-->"  # there the links go
    assert page.count(f"<title>{NAME}</title>\n") == 1 and page.count(ask) == 1 and page.count(f"'{TITLE}'") == 1, "web/index.html has changed, adapt this script"
    page = page.replace(f"<title>{NAME}</title>\n", f"<title>{TITLE}</title>\n" + icons() + head(ADDRESS, *SHARED, "pt_PT", knowledge(version, day)))
    page = re.sub(r'(<meta name="description" content=").*?"',
                  r'\1Modelo 3D interativo de Vila Verde (Braga), à escala real: ande a pé, de carro ou com um drone, no navegador, sem instalar nada. '
                  r'Interactive 3D model of Vila Verde, Braga, Portugal, free and open source."', page, count=1)
    page = page.replace(ask, READ.format(places=len(json.loads((root / "data/stories.json").read_text(encoding="utf-8")))))
    assert page.count("<!--version-->") == 1, "web/index.html has changed, adapt this script"
    page = page.replace("<!--version-->", NOW.format(version=version, pt=uptodate.date(day, "pt"), en=uptodate.date(day, "en")))
    assert page.count("<!--give-->") == 1, "web/index.html has changed, adapt this script"
    page = page.replace("<!--give-->", support(root))
    page = page.replace("<body>\n", f"""<body>
<noscript><h1>Modelo 3D de Vila Verde, Braga</h1><p>{ABOUT}</p><p><a href="sobre/">Sobre o modelo</a> · <a href="about/">About the model</a> ·
<a href="{REPOSITORY}">GitHub</a></p></noscript>
""")
    text_pages(root, target, version, day)
    (target / "index.html").write_text(page, encoding="utf-8")
    for name in ("docs/images/preview.jpg", "web/tally.js", "web/icon.svg", "web/favicon.ico", "web/apple-touch-icon.png", "web/pages/heart.svg",
                 "web/pages/thread.js"):
        shutil.copy(root / name, target)  # preview.jpg for those who still know the picture by its first name
    shutil.copy(root / "docs/images/preview.jpg", target / PICTURE)
    if (root / "data/photos").is_dir():  # of the inside of some places; the model asks for them once somebody opens the story
        shutil.copytree(root / "data/photos", target / "photos", ignore=lambda _, names: [n for n in names if not n.endswith(".jpg")])
    for name in ("fonts/Inter-LICENSE.txt", "linen/LinenSerif-LICENSE.txt"):
        shutil.copy(root / "data" / name, target)
    (target / "licences.txt").write_text("\n\n".join((root / n).read_text(encoding="utf-8") for n in ("LICENSE", "LICENSE-DATA.md")),
                                         encoding="utf-8")
    (target / ".nojekyll").touch()  # GitHub is to serve the files as they are
    print(f"{target}: {sum(f.stat().st_size for f in target.rglob('*') if f.is_file()) / 1e6:.1f} MB")


main()
