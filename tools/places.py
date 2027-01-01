"""The pages that tell of Vila Verde itself: one for each place with a story, their list, and the history of the town in dates, all of them
in Portuguese and in English. They hold what the cards of the model say, so that search engines, assistants and people without the
model can read it as well. Besides llms-full.txt, the same in plain text. tools/site.py calls write().

The texts come from data/stories.json and data/history.json; web/pages/places.json adds the full name of each place, a few words on
where it is, and what every source is called and where it can be read. web/pages/tale.json tells the history of the town in one piece,
for the head of the page with the dates; beside these a needle sews a thread while one reads (web/pages/thread.js).
"""
import json
import math
import re
import unicodedata
from html import escape

LAT0, LON0, KX, KY = 41.64925280, -8.43605065, 83300.4, 111070.6  # the library, and metres for a degree there, as in src/osm.h
FOLDER = {"pt": "locais", "en": "places"}
DATES = {"pt": "historia", "en": "history"}
CHANGES = {"pt": "novidades", "en": "whats-new"}  # what is new in each version, see tools/site.py
ROUND = {"pt": "norte nordeste nascente sudeste sul sudoeste poente noroeste".split(),
         "en": "north north-east east south-east south south-west west north-west".split()}
SINCE = "2026-12-30"  # the day of the first of these pages
AGES = ((1500, "Idade Média", "Middle Ages"), (1800, "Séculos XVI a XVIII", "16th to 18th century"), (1900, "Século XIX", "19th century"),
        (2000, "Século XX", "20th century"), (9999, "Século XXI", "21st century"))
NEEDLE = ('<svg class="needle" viewBox="0 0 10 74" width="10" height="74" aria-hidden="true"><path d="M5 73 2.4 14C1.6 5 3 1 5 1s3.4 4 2.6 13z" fill="#8f959b"/>'
          '<path d="M5 5.5c.9 0 1.2 2 1.1 6.5S5.7 17 5 17s-1-.5-1.1-5S4.1 5.5 5 5.5z" fill="#e9dfc9"/></svg>')

WORDS = {
    "pt": {"places": "Locais", "history": "História", "near": "Aqui perto", "sources": "Fontes", "where": "Onde fica",
           "story": "A história", "open": "Ver este local no modelo 3D", "all": "Todos os locais", "map": "Ver no OpenStreetMap",
           "seen": "{} no modelo 3D de Vila Verde, à escala real.", "drawn": "{} Imagem do modelo 3D.", "alt": "{}, no modelo 3D de Vila Verde",
           "away": "a {d} a {r} da biblioteca municipal de Vila Verde", "far": "Num telemóvel, o modelo só chega a 900 m da biblioteca. "
           "Este local vê-se no computador.", "source": "Fonte", "before": "Anterior", "after": "Seguinte"},
    "en": {"places": "Places", "history": "History", "near": "Close by", "sources": "Sources", "where": "Where it is",
           "story": "Its story", "open": "See this place in the 3D model", "all": "All places", "map": "See it on OpenStreetMap",
           "seen": "{} in the 3D model of Vila Verde, at real scale.", "drawn": "{} Picture from the 3D model.", "alt": "{}, in the 3D model of Vila Verde",
           "away": "{d} {r} of the municipal library of Vila Verde", "far": "On a phone the model reaches only 900 m from the library. "
           "This place can be seen on a computer.", "source": "Source", "before": "Previous", "after": "Next"},
}
ASKED = {  # about the town, answered with what the stories say; [name](id) becomes a link to the page of that place
    "pt": [
        ("Onde fica Vila Verde?",
         "Vila Verde é uma vila do Minho, no norte de Portugal, e a sede de um município do distrito de Braga. Fica a cerca de 11 km a norte da cidade de Braga, em linha reta."),
        ("O que visitar em Vila Verde?",
         "No centro: a [Praça do Município](praca-do-municipio) com o monumento aos [Lenços de Namorados](lencos-de-namorados), a "
         "[Capela de Santo António](capela-de-santo-antonio), a [Praça da República](praca-da-republica) e a [Casa do Conhecimento](casa-do-conhecimento). "
         "Mais longe: a [igreja velha](igreja-velha), onde apareceram frescos do Renascimento, e o [Santuário do Alívio](santuario-do-alivio), em Soutelo."),
        ("O que são os Lenços de Namorados?",
         "São lenços que as raparigas do Minho bordavam com uma mensagem para o rapaz de quem gostavam. Se ele o usasse em público, aceitava o namoro. "
         "Desde 26 de maio de 2026 são protegidos em toda a União Europeia. Ainda se bordam em Vila Verde, na [Aliança Artesanal](alianca-artesanal)."),
        ("Quando é o feriado municipal de Vila Verde?", "A 13 de junho, dia de [Santo António](capela-de-santo-antonio)."),
        ("Quando é a feira de Vila Verde?", "De quinze em quinze dias, ao sábado, alternando com Pico de Regalados. É no [Campo da Feira](campo-da-feira), que hoje se chama Praça das Comunidades Geminadas."),
        ("Desde quando é que Vila Verde é sede de concelho?", "Desde 24 de outubro de 1855, por decreto. A [primeira reunião da Câmara](praca-do-municipio) foi a 5 de dezembro."),
        ("Quem foi o Abade de Priscos?",
         "Manuel Joaquim Machado Rebelo (1834–1930), padre e cozinheiro, nascido em Turiz, no concelho de Vila Verde. Cozinhou para o rei D. Luís, e o pudim com o seu nome ainda hoje se faz. "
         "Leia a [história do Abade de Priscos](abade-de-priscos)."),
    ],
    "en": [
        ("Where is Vila Verde?",
         "Vila Verde is a town in the Minho region in the north of Portugal, and the seat of a municipality in the district of Braga. It lies about 11 km north of the city of Braga, as the crow flies."),
        ("What is there to see in Vila Verde, Portugal?",
         "In the centre: the [town square](praca-do-municipio) with the memorial to the [sweetheart handkerchiefs](lencos-de-namorados), the "
         "[chapel of Santo António](capela-de-santo-antonio), [Praça da República](praca-da-republica) and the [House of Knowledge](casa-do-conhecimento). "
         "Farther out: the [old church](igreja-velha), where Renaissance frescoes came to light, and the [sanctuary of Alívio](santuario-do-alivio) in Soutelo."),
        ("What are Lenços de Namorados?",
         "Handkerchiefs that young women of the Minho embroidered with a message for the man they liked. If he wore it in public, they were a couple. "
         "Since 26 May 2026 they are protected in the whole European Union. In Vila Verde they are still embroidered at [Aliança Artesanal](alianca-artesanal)."),
        ("When is the municipal holiday of Vila Verde?", "On 13 June, the day of [Santo António](capela-de-santo-antonio)."),
        ("When is the fair of Vila Verde?", "Every second Saturday, in turn with Pico de Regalados. It is held on the [fairground](campo-da-feira), which is called Praça das Comunidades Geminadas today."),
        ("Since when has Vila Verde been the seat of a municipality?", "Since 24 October 1855, by decree. The [first session of the council](praca-do-municipio) was on 5 December."),
        ("Who was the Abbot of Priscos?",
         "Manuel Joaquim Machado Rebelo (1834–1930), a priest and cook born in Turiz, in the municipality of Vila Verde. He cooked for King Luís, and the pudding that has his name is still made. "
         "Read the [story of the Abbot of Priscos](abade-de-priscos)."),
    ],
}


def bare(answer):
    """An answer without its links"""
    return re.sub(r"\[(.*?)\]\(.*?\)", r"\1", answer)


def told(value, code):
    return value if isinstance(value, str) else value[code]


def metres(d, code):
    if d >= 1000:
        return f"{d / 1000:.1f} km".replace(".", "," if code == "pt" else ".")
    return f"{round(d / 10) * 10 if d >= 100 else round(d)} m"


def bearing(e, n, code):
    return ROUND[code][round(math.degrees(math.atan2(e, n)) / 45) % 8]


def year(when):
    """The year by which an event stands in the list of dates, or None where the card says "Hoje" or "Porquê 1941" """
    if not re.match(r"\d|Século|\w+ de \d", when):
        return None
    if m := re.search(r"\b(1[0-9]{3}|20[0-9]{2})\b", when):
        return int(m[1])
    if m := re.search(r"Século ([XVI]+)", when):
        value = [{"X": 10, "V": 5, "I": 1}[c] for c in m[1]]
        return (sum(-v if v < w else v for v, w in zip(value, value[1:] + [0])) - 1) * 100 + 50
    return None


def brief(y, when):
    """The year that stands beside the needle; the century where nobody knows the year"""
    if str(y) in when:
        return str(y)
    return re.sub(r"^Século (\w+).*", r"séc. \1", re.sub(r"^(\w+).* century$", r"\1 c.", when))


def anchor(words):
    """What an address calls a part of a page"""
    plain = unicodedata.normalize("NFKD", words.lower()).encode("ascii", "ignore").decode()
    return re.sub(r"\W+", "-", plain).strip("-")


class Places:
    def __init__(self, root, address, repository):
        self.address, self.repository = address, repository
        self.stories = json.loads((root / "data/stories.json").read_text(encoding="utf-8"))
        self.facts = json.loads((root / "data/history.json").read_text(encoding="utf-8"))
        more = json.loads((root / "web/pages/places.json").read_text(encoding="utf-8"))
        self.more, self.names = more["places"], more["sources"]
        self.tale = json.loads((root / "web/pages/tale.json").read_text(encoding="utf-8"))
        assert [s["id"] for s in self.stories] == list(self.more), "web/pages/places.json has to name the places of data/stories.json, in that order"
        self.of = {s["id"]: s for s in self.stories}

    def path(self, place, code):
        return f"{FOLDER[code]}/{place if code == 'pt' else self.more[place]['en-path']}/"

    def title(self, place, code):
        return self.more[place][code][0]

    def tab(self, place, code):
        """What stands in the tab of the browser and in the lists of search engines"""
        name = self.title(place, code)
        if "Vila Verde" not in name and "Vilaverdense" not in name:
            name += ", Vila Verde"
        longer = name + (": história e modelo 3D" if code == "pt" else ": history and 3D model")
        return longer if len(longer) <= 66 else name

    def spot(self, place):
        e, n = self.of[place]["at"]
        return LAT0 + n / KY, LON0 + e / KX

    def chart(self, place):
        lat, lon = self.spot(place)
        return f"https://www.openstreetmap.org/?mlat={lat:.5f}&mlon={lon:.5f}#map=18/{lat:.5f}/{lon:.5f}"

    def source(self, key, place, code):
        """(name, address or nothing) of one source of a place"""
        pt, en, link = self.names[key]
        link = self.more[place].get("links", {}).get(key, link) if place else link
        link = told(link, code).replace("@MAP@", self.chart(place) if place else "https://www.openstreetmap.org/").replace("@REPOSITORY@", self.repository)
        return (pt if code == "pt" else en), link

    def events(self, place):
        """What the page of a place tells: the card in the model, and what there was no room for on it"""
        return self.of[place]["events"] + self.more[place].get("also", [])

    def sources(self, place, code):
        out = {}
        for event in self.events(place):
            for key in event["source"].split("; "):
                name, link = self.source(key, place, code)
                out.setdefault((name, link), None)
        return list(out)

    def by(self, event, code):
        """The short names of the sources of one event, as the card has them"""
        return "; ".join(k.split("|")[-1 if code == "pt" else 0] for k in event["source"].split("; "))

    def close(self, place, count=4):
        e, n = self.of[place]["at"]
        away = sorted((math.hypot(s["at"][0] - e, s["at"][1] - n), s["id"]) for s in self.stories if s["id"] != place)
        return away[:count]

    def shown(self, place, code):
        """What one sees in the picture of a place, for those who cannot"""
        return WORDS[code]["alt"].format(self.more[place].get("shows", {}).get(code, self.title(place, code)).split(". ")[0].rstrip("."))

    def card(self, place, code, up, note, first=False):
        s = self.of[place]
        return (f'<a class="card" href="{up}{self.path(place, code)}"><img{"" if first else " loading=\"lazy\""} src="{up}images/small/{place}.jpg" width="480" height="270" '
                f'alt="{escape(self.shown(place, code))}"><b>{escape(s["name"][code])}</b><span>{escape(note)}</span></a>')

    def where(self, place, code):
        s, w = self.of[place], WORDS[code]
        lat, lon = self.spot(place)
        e, n = s["at"]
        d = math.hypot(e, n)
        street = self.more[place].get("street", "")
        town = self.more[place].get("parish", "")
        spot = f"{lat:.5f}° N, {-lon:.5f}° {'O' if code == 'pt' else 'W'}"
        away = w["away"].format(d=metres(d, code), r=bearing(e, n, code)) if d > 40 else ""
        if code == "pt":
            spot = spot.replace(".", ",").replace(", ", "; ")
            at = f"{'no' if re.match('Largo|Beco|Campo', street) else 'na'} {street}" if street else ""
            line = ", ".join(x for x in (at, f"em {town}" if town else "", away) if x)
            line = f"Fica {line}." if line else ""
            return f'{escape(line)} Coordenadas: {spot}. <a href="{escape(self.chart(place))}">{w["map"]}</a>.'
        line = ", ".join(x for x in (f"in {street}" if street else "", f"in {town}" if town else "", away) if x)
        line = f"It stands {line}." if line else ""
        return f'{escape(line)} Coordinates: {spot}. <a href="{escape(self.chart(place))}">{w["map"]}</a>.'

    def body(self, place, code):
        s, w = self.of[place], WORDS[code]
        title, about = self.more[place][code]
        k = self.stories.index(s)
        dates = "\n".join(f'<div><dt>{escape(told(e["when"], code))}</dt><dd>{escape(e[code])} <small>{w["source"]}: {escape(self.by(e, code))}</small></dd></div>'
                          for e in self.events(place))
        listed = "\n".join(f'<li><a href="{escape(link)}">{escape(name)}</a></li>' if link else f"<li>{escape(name)}</li>" for name, link in self.sources(place, code))
        near = "\n".join(self.card(p, code, "../../", metres(d, code)) for d, p in self.close(place))
        shows = self.more[place].get("shows")
        seen = w["drawn"].format(shows[code]) if shows else w["seen"].format(s["name"][code])
        far = f'\n<p class="note">{w["far"]}</p>' if math.hypot(*s["at"]) > 900 else ""
        side = []
        for word, other in (("before", k - 1), ("after", k + 1)):
            if 0 <= other < len(self.stories):
                p = self.stories[other]
                side.append(f'<a href="../../{self.path(p["id"], code)}">{w[word]}: {escape(p["name"][code])}</a>')
        return f"""<nav class="way"><a href="../../">Vila Verde 3D</a> › <a href="../">{w["places"]}</a> › {escape(s["name"][code])}</nav>
<h1>{escape(title)}</h1>
<p class="lead">{escape(about)}</p>
<figure><img src="../../images/{place}.jpg" srcset="../../images/small/{place}.jpg 480w, ../../images/{place}.jpg 1280w" sizes="(max-width:1080px) 100vw, 1000px" width="1280" height="720" fetchpriority="high" alt="{escape(self.shown(place, code))}"><figcaption>{escape(seen)}</figcaption></figure>
<p class="go"><a href="../../?lang={code}&amp;place={place}">{w["open"]}</a><a href="../">{w["all"]}</a></p>{far}

<h2>{w["story"]}</h2>
<dl class="dates">
{dates}
</dl>

<h2>{w["where"]}</h2>
<p>{self.where(place, code)}</p>

<h2>{w["near"]}</h2>
<div class="cards">
{near}
</div>

<h2>{w["sources"]}</h2>
<ul>
{listed}
</ul>
<p class="side">{" · ".join(side)}</p>
"""

    def data(self, place, code, url, picture):
        """What the page says, in the words of schema.org"""
        title, about = self.more[place][code]
        more, lat_lon = self.more[place], self.spot(place)
        parent = self.address + "#place"
        names = more.get("spot", {c: self.title(place, c) for c in ("pt", "en")})  # of the place itself, where the title says more
        spot = {"@type": more.get("type", "Place"), "@id": url + "#place", "name": names[code], "description": about, "url": url, "image": picture,
                "alternateName": sorted({names["en" if code == "pt" else "pt"], self.of[place]["name"][code]} - {names[code]}),
                "geo": {"@type": "GeoCoordinates", "latitude": round(lat_lon[0], 5), "longitude": round(lat_lon[1], 5)},
                "address": {"@type": "PostalAddress", **({"streetAddress": more["street"]} if "street" in more else {}),
                            "addressLocality": f"{more['parish']}, Vila Verde" if "parish" in more else "Vila Verde", "addressRegion": "Braga", "addressCountry": "PT"},
                "hasMap": self.chart(place), "containedInPlace": {"@id": parent}, **({"sameAs": more["same"]} if "same" in more else {}),
                **({"openingHours": more["hours"]} if "hours" in more else {})}
        theme = [{"@id": spot["@id"]}] if "type" in more else [{"@id": parent}]
        people = []
        if person := more.get("person"):
            born = {"@type": "Place", "name": person["birthPlace"]}
            people = [{"@type": "Person", "@id": url + "#person", **person, "birthPlace": born}]
            theme.insert(0, {"@id": people[0]["@id"]})
        article = {"@type": "Article", "@id": url + "#page", "headline": title, "description": about, "inLanguage": "pt-PT" if code == "pt" else "en",
                   "image": picture, "datePublished": SINCE, "author": {"@id": self.address + "#author"}, "publisher": {"@id": self.address + "#author"},
                   "mainEntityOfPage": url, "about": theme, "isPartOf": {"@id": self.address + "#site"},
                   "citation": [{"@type": "CreativeWork", "name": n, **({"url": u} if u else {})} for n, u in self.sources(place, code)]}
        if run := more.get("run-by"):
            people.append({"@type": "Organization", "@id": url + "#run-by", **run, "founder": [{"@type": "Person", "name": n} for n in run["founder"]],
                           "location": {"@id": spot["@id"]}})
        return [article, *([spot] if "type" in more else []), *people]

    def crumbs(self, code, *steps):
        items = [("Vila Verde 3D", self.address), *steps]
        return {"@type": "BreadcrumbList", "itemListElement": [{"@type": "ListItem", "position": k, "name": n, "item": u} for k, (n, u) in enumerate(items, 1)]}

    def linked(self, answer, code, up):
        text = escape(answer, quote=False)
        return re.sub(r"\[(.*?)\]\((.*?)\)", lambda m: f'<a href="{up}{self.path(m[2], code)}">{m[1]}</a>', text)

    def faq(self, code, url):
        return {"@type": "FAQPage", "@id": url + "#questions", "inLanguage": "pt-PT" if code == "pt" else "en",
                "mainEntity": [{"@type": "Question", "name": q, "acceptedAnswer": {"@type": "Answer", "text": bare(a)}} for q, a in ASKED[code]]}

    def listing(self, code):
        """(title, description, body) of the list of all places"""
        n = len(self.stories)
        if code == "pt":
            title, about = f"O que ver em Vila Verde, Braga: {n} locais com história", (
                f"Igrejas, praças, esculturas, casas e lendas de Vila Verde, no distrito de Braga: {n} locais com história, com datas, fontes e imagens de um modelo 3D à escala real.")
            lead = (f"Estes são os {n} locais de Vila Verde que contam a sua história no modelo 3D: igrejas, praças, esculturas, casas, pessoas e lendas. "
                    "Cada página tem as datas, as fontes, o sítio no mapa e um atalho para lá ir no modelo.")
            asked = "Perguntas sobre Vila Verde"
        else:
            title, about = f"What to see in Vila Verde, Portugal: {n} places with a story", (
                f"Churches, squares, sculptures, houses and legends of Vila Verde near Braga, Portugal: {n} places with their dates, sources and pictures from a 3D model at real scale.")
            lead = (f"These are the {n} places in Vila Verde that tell their story in the 3D model: churches, squares, sculptures, houses, people and legends. "
                    "Each page has the dates, the sources, the spot on the map and a short cut to the place in the model.")
            asked = "Questions about Vila Verde"
        w = WORDS[code]
        cards = "\n".join(self.card(s["id"], code, "../", s["line"][code], k < 4) for k, s in enumerate(self.stories))
        answers = "\n".join(f"<h3>{escape(q)}</h3>\n<p>{self.linked(a, code, '../')}</p>" for q, a in ASKED[code])
        return title, about, f"""<nav class="way"><a href="../">Vila Verde 3D</a> › {w["places"]}</nav>
<h1>{escape(title)}</h1>
<p class="lead">{escape(lead)}</p>
<div class="cards">
{cards}
</div>

<h2>{asked}</h2>
{answers}
"""

    def dates(self, code):
        """[(year, when, text, place or None, sources)] of everything that has a date, the oldest first"""
        out, years = [], set()
        for s in self.stories:
            for e in s["events"]:
                when = told(e["when"], "pt")
                if (y := year(when)) is not None:
                    out.append((y, len(out), told(e["when"], code), e[code], s["id"], self.by(e, code)))
                    years.add(y)
        for e in self.facts:  # those of the loading screen that no place tells
            when = told(e["when"], "pt")
            if (y := year(when)) is not None and y not in years:
                out.append((y, len(out), told(e["when"], code), e[code], None, self.by(e, code)))
        return sorted(out)

    def chronicle(self, code):
        """(title, description, body) of the history of the town: told in one piece, then date by date with a thread that grows as one reads"""
        rows, w, drawing = self.dates(code), WORDS[code], self.tale["print"]
        first, n = rows[0][0], len(rows)
        if code == "pt":
            title, about = "História de Vila Verde (Braga), das origens até hoje", (
                f"Dos castros e da escritura de {first} à vila de hoje e aos planos para depois: a história de Vila Verde, no distrito de Braga, com {n} datas e as suas fontes.")
            heading, given, line = f"A história em {n} datas", "Fontes", "Linha do tempo"
        else:
            title, about = "History of Vila Verde, Portugal, from its beginnings to today", (
                f"From hill forts and a deed of {first} to the town of today and the plans for later: the history of Vila Verde near Braga, with {n} dates and their sources.")
            heading, given, line = f"The history in {n} dates", "Sources", "Line of time"
        told_so = "\n".join(f"<p>{self.linked(p, code, '../')}</p>" for part in self.tale["parts"] for p in part[code].split("|"))
        books = "; ".join(f'<a href="{escape(link)}">{escape(name)}</a>' for name, link in (self.source(k, None, code) for k in self.tale["sources"]))
        wide, high = drawing["size"]
        lists, marks = [], []
        for k, (last, *names) in enumerate(AGES):
            age, since = names[code == "en"], AGES[k - 1][0] if k else 0
            mine = [r for r in rows if since < r[0] <= last]
            if not mine:
                continue
            marks.append(f'<a href="#{anchor(age)}">{age}</a>')
            lists.append(f'<h3 id="{anchor(age)}">{age}</h3>\n<dl class="dates">')
            for y, _, when, text, place, by in mine:
                link = f'<a href="../{self.path(place, code)}">{escape(self.of[place]["name"][code])}</a>: ' if place else ""
                lists.append(f'<div data-year="{brief(y, when)}"><dt>{escape(when)}</dt>'
                             f"<dd>{link}{escape(text)} <small>{w['source']}: {escape(by)}</small></dd></div>")
            lists.append("</dl>\n")
        return title, about, f"""<nav class="way"><a href="../">Vila Verde 3D</a> › {w["history"]}</nav>
<h1>{escape(title)}</h1>
<div class="opening">
<div>
{told_so}
<p class="note">{given}: {books}.</p>
</div>
<figure><a href="{escape(drawing["from"])}"><img src="../images/{drawing["file"]}" width="{wide}" height="{high}" fetchpriority="high" alt="{escape(drawing["alt"][code])}"></a><figcaption>{escape(drawing[code])}</figcaption></figure>
</div>

<h2>{heading}</h2>
<div class="seam">
<div>
""" + "\n".join(lists) + f"""</div>
<nav class="thread" aria-label="{line}"><div class="track"><i class="holes"></i><i class="sewn"></i><b class="year" aria-hidden="true"></b>{NEEDLE}{"".join(marks)}</div></nav>
</div>
"""

    def footer(self, code, up, model, small, here=None):
        """The foot of every page of text: first the history of the town with all its pages, then the model, then the small print"""
        first, n = self.dates(code)[0][0], len(self.stories)
        if code == "pt":
            head, lead = "A história de Vila Verde", f"Contam-na {n} locais, de {first} até hoje, com datas, fontes e imagens do modelo 3D."
            buttons, label = ("A história em datas", f"Os {n} locais"), "Locais com história"
            links = (("O modelo 3D no navegador", up), ("Sobre o modelo", up + model), ("O que mudou em cada versão", f"{up}{CHANGES[code]}/"),
                     ("Código no GitHub", self.repository))
        else:
            head, lead = "The history of Vila Verde", f"{n} places tell it, from {first} until today, with dates, sources and pictures from the 3D model."
            buttons, label = ("History in dates", f"The {n} places"), "Places with a story"
            links = (("The 3D model in the browser", up), ("About the model", up + model), ("What changed in each version", f"{up}{CHANGES[code]}/"),
                     ("Code on GitHub", self.repository))
        listed = "\n".join(f'<li><a href="{up}{self.path(s["id"], code)}"{" aria-current=\"page\"" if s["id"] == here else ""}>{escape(s["name"][code])}</a></li>'
                           for s in self.stories)
        return f"""<footer>
<div class="tale">
<section>
<h2>{head}</h2>
<p>{lead}</p>
<p class="go"><a href="{up}{DATES[code]}/">{buttons[0]}</a><a href="{up}{FOLDER[code]}/">{buttons[1]}</a></p>
</section>
<nav aria-label="{label}">
<ul>
{listed}
</ul>
</nav>
</div>
<div class="small">
<p class="links">{"".join(f'<a href="{link}">{word}</a>' for word, link in links)}</p>
<p>{small}</p>
</div>
</footer>"""

    def plain(self, text_about):
        """llms-full.txt: the texts of all pages, in both languages, for assistants"""
        out = [text_about.strip(), "\n# Vila Verde: places with a story · Locais com história\n"]
        for k, s in enumerate(self.stories, 1):
            p = s["id"]
            lat, lon = self.spot(p)
            out.append(f"## {k}. {self.title(p, 'en')} · {self.title(p, 'pt')}\n")
            for code in ("en", "pt"):
                out.append(f"{self.more[p][code][1]}\n")
                out += [f"- {told(e['when'], code)}: {e[code]}" for e in self.events(s["id"])]
                out.append("")
            out.append(f"Coordinates: {lat:.5f}, {lon:.5f}. Sources: " + "; ".join(n + (f" <{u}>" if u else "") for n, u in self.sources(p, "en")) + ".")
            out.append(f"Pages: {self.address}{self.path(p, 'en')} · {self.address}{self.path(p, 'pt')}\n")
        for code, heading in (("en", "# History of Vila Verde, Portugal"), ("pt", "# História de Vila Verde")):
            out.append(heading + "\n")
            out += [bare(p) + "\n" for part in self.tale["parts"] for p in part[code].split("|")]
            out.append(f"{len(self.dates(code))} dates with their sources: {self.address}{DATES[code]}/\n" if code == "en" else
                       f"{len(self.dates(code))} datas com as suas fontes: {self.address}{DATES[code]}/\n")
        for code, heading in (("en", "# Questions about Vila Verde"), ("pt", "# Perguntas sobre Vila Verde")):
            out.append(heading + "\n")
            out += [f"**{q}** {bare(a)}\n" for q, a in ASKED[code]]
        return "\n".join(out)
