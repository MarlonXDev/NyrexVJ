import html
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RECENT = 10
LINE_LIMIT = 260
VERSION_RE = re.compile(r"^## (\d+\.\d+\.\d+)(?: - (\d{4})-(\d{2})-(\d{2}))?\s*$")

SOURCES = {"en": "CHANGELOG.md", "de": "CHANGELOG.de.md"}
KINDS = {
    "en": (("New", "New", "{n} new"), ("Change", "Changed", "{n} changed"), ("Fix", "Fixed", "{n} fixed"), ("Removed", "Removed", "{n} removed")),
    "de": (("Neu", "Neu", "{n} neu"), ("Änderung", "Geändert", "{n} geändert"), ("Fix", "Behoben", "{n} behoben"), ("Entfernt", "Entfernt", "{n} entfernt")),
}
MONTHS = {
    "en": ("January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"),
    "de": ("Januar", "Februar", "März", "April", "Mai", "Juni", "Juli", "August", "September", "Oktober", "November", "Dezember"),
}
TEXT = {
    "en": {
        "title": "NyrexVJ changelog - what changed in every version",
        "desc": "What is new, changed, fixed and removed in every version of NyrexVJ, the newest versions in full and the earlier ones in one line each.",
        "skip": "Skip to content",
        "h1": "Changelog",
        "lead": "What is new in NyrexVJ, version by version. The newest version is {version}{date}. The program shows the same notes in its What's new window after an update.",
        "recent": "The newest versions",
        "earlier": "Earlier versions",
        "earlier_lead": "One line for each version, the first change of its list. The complete lists with limits and background are in the changelog on GitHub.",
        "full": "The complete changelog on GitHub",
        "date": "{day} {month} {year}",
        "released": " of {date}",
    },
    "de": {
        "title": "NyrexVJ-Änderungen - was in jeder Version neu ist",
        "desc": "Was in jeder Version von NyrexVJ neu, geändert, behoben und entfernt ist, die neuesten Versionen vollständig und die früheren mit je einer Zeile.",
        "skip": "Zum Inhalt springen",
        "h1": "Änderungen",
        "lead": "Was in NyrexVJ neu ist, Version für Version. Die neueste Version ist {version}{date}. Das Programm zeigt dieselben Hinweise nach einem Update im Fenster Was ist neu.",
        "recent": "Die neuesten Versionen",
        "earlier": "Frühere Versionen",
        "earlier_lead": "Eine Zeile je Version, die erste Änderung ihrer Liste. Die vollständigen Listen mit Grenzen und Hintergrund stehen im Changelog auf GitHub.",
        "full": "Das vollständige Changelog auf GitHub",
        "date": "{day}. {month} {year}",
        "released": " vom {date}",
    },
}


class Version:
    def __init__(self, number, date):
        self.number = number
        self.date = date
        self.lines = []


def read(lang):
    versions = []
    for line in (ROOT / SOURCES[lang]).read_text(encoding="utf-8").splitlines():
        head = VERSION_RE.match(line)
        if head:
            versions.append(Version(head.group(1), tuple(int(part) for part in head.groups()[1:]) if head.group(2) else None))
        elif line.startswith("- ") and versions:
            kind, colon, text = line[2:].partition(": ")
            if colon and any(kind == name for name, _, _ in KINDS[lang]):
                versions[-1].lines.append((kind, text.strip()))
    return versions


def inline(text):
    out = []
    for index, piece in enumerate(re.split(r"`([^`]*)`", text)):
        if index % 2 == 1:
            out.append(f"<code>{html.escape(piece, quote=False)}</code>")
            continue
        piece = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", piece).replace("**", "")
        out.append(html.escape(piece, quote=False))
    return "".join(out)


def capital(text):
    return text[:1].upper() + text[1:]


def first_sentence(text):
    found = re.match(r"(.+?[.!?])(?=\s+[A-ZÄÖÜ`(*]|\s*$)", text)
    return found.group(1) if found else text


def headline(version):
    sentences = [first_sentence(text) for _, text in version.lines]
    short = [text for text in sentences if len(text) <= LINE_LIMIT]
    return short[0] if short else min(sentences, key=len, default="")


def date_text(version, lang):
    if not version.date:
        return ""
    year, month, day = version.date
    return TEXT[lang]["date"].format(day=day, month=MONTHS[lang][month - 1], year=year)


def changes_html(version, lang):
    parts = []
    for kind, label, _ in KINDS[lang]:
        lines = [text for name, text in version.lines if name == kind]
        if lines:
            items = "".join(f"<li>{inline(capital(text))}</li>" for text in lines)
            parts.append(f"<div><h3>{label}</h3><ul>{items}</ul></div>")
    return '<div class="changes">' + "".join(parts) + "</div>"


def counts_text(version, lang):
    counts = [(sum(1 for name, _ in version.lines if name == kind), text) for kind, _, text in KINDS[lang]]
    return ", ".join(text.format(n=count) for count, text in counts if count)


def page(lang, name, head, header, footer, full_url):
    t = TEXT[lang]
    versions = [version for version in read(lang) if version.lines]
    newest = versions[0]
    released = t["released"].format(date=date_text(newest, lang)) if newest.date else ""
    recent = []
    for index, version in enumerate(versions[:RECENT]):
        state = " open" if index < 2 else ""
        recent.append(
            f'<details class="version"{state}><summary><b>{version.number}</b><span>{date_text(version, lang)}</span><span>{counts_text(version, lang)}</span></summary>{changes_html(version, lang)}</details>'
        )
    earlier = []
    for version in versions[RECENT:]:
        earlier.append(f"<div><dt>{version.number}</dt><dd>{inline(capital(headline(version)))}</dd></div>")
    parts = [
        head(lang, t["title"], t["desc"], name),
        "<body>",
        f'<a class="skip" href="#main">{t["skip"]}</a>',
        header,
        '<main id="main">',
        '<div class="head"><div class="wrap">',
        f'<h1>{t["h1"]}</h1>',
        f'<p class="lead">{t["lead"].format(version=newest.number, date=released)}</p>',
        "</div></div>",
        '<section class="sec follow"><div class="wrap">',
        f'<h2>{t["recent"]}</h2>',
        "\n".join(recent),
        "</div></section>",
        '<section class="sec band"><div class="wrap">',
        f'<h2>{t["earlier"]}</h2>',
        f'<p class="lead">{t["earlier_lead"]} <a href="{full_url}" target="_blank" rel="noopener noreferrer">{t["full"]}</a></p>',
        '<dl class="spec versions">' + "\n".join(earlier) + "</dl>",
        "</div></section>",
        "</main>",
        footer,
        "</body>",
        "</html>",
    ]
    return "\n".join(parts) + "\n"
