import json
import posixpath
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TABLES = ROOT / "scripts" / "site_translations"

LANGUAGES = [
    ("en", "English"),
    ("de", "Deutsch"),
    ("es", "Español"),
    ("fr", "Français"),
    ("it", "Italiano"),
    ("pt", "Português"),
    ("nl", "Nederlands"),
    ("ja", "日本語"),
    ("pl", "Polski"),
    ("ru", "Русский"),
    ("tr", "Türkçe"),
    ("sv", "Svenska"),
    ("cs", "Čeština"),
    ("da", "Dansk"),
    ("ko", "한국어"),
    ("zh", "简体中文"),
    ("zh-tw", "繁體中文"),
    ("uk", "Українська"),
    ("el", "Ελληνικά"),
    ("hu", "Magyar"),
    ("ro", "Română"),
    ("fi", "Suomi"),
    ("nb", "Norsk bokmål"),
    ("sk", "Slovenčina"),
    ("sl", "Slovenščina"),
    ("hr", "Hrvatski"),
    ("sr", "Српски"),
    ("bg", "Български"),
    ("lt", "Lietuvių"),
    ("lv", "Latviešu"),
    ("et", "Eesti"),
    ("ca", "Català"),
    ("id", "Bahasa Indonesia"),
    ("ms", "Bahasa Melayu"),
    ("vi", "Tiếng Việt"),
    ("fil", "Filipino"),
    ("af", "Afrikaans"),
    ("sw", "Kiswahili"),
    ("is", "Íslenska"),
]
NAMES = dict(LANGUAGES)
TRANSLATED = [code for code, _ in LANGUAGES if code not in ("en", "de")]
PAGES = ("index", "download", "docs", "privacy", "plugins")
MENU_MARK = "<!--language-menu-->"

TAG_RE = re.compile(r'<(/?)([a-zA-Z][a-zA-Z0-9]*)((?:[^>"\']|"[^"]*"|\'[^\']*\')*)>')
BLOCK = {
    "div", "p", "ul", "ol", "li", "section", "article", "h1", "h2", "h3", "h4", "h5", "h6",
    "details", "summary", "header", "footer", "nav", "main", "table", "tr", "td", "th", "body",
    "head", "html", "figure", "figcaption", "dl", "dt", "dd", "title",
}
VOID = {"img", "meta", "link", "br", "hr", "input"}
ATTRIBUTE_RE = re.compile(r'\s(alt|aria-label|title|content)="([^"]*)"')
ALTERNATE_RE = re.compile(r'<link rel="alternate" hreflang="[a-zA-Z-]+" href="[^"]*">\n?')
LANG_ATTRIBUTE_RE = re.compile(r'<html lang="[a-z-]+">')
URL_ATTRIBUTE_RE = re.compile(r'\b(href|src)="([^"]*)"')
SWITCH_RE = re.compile(r'<a class="lang"[^>]*>[^<]*</a>')


class Node:
    def __init__(self, tag, start, inner_start, parent):
        self.tag = tag
        self.start = start
        self.inner_start = inner_start
        self.inner_end = None
        self.end = None
        self.parent = parent
        self.children = []
        self.attrs = ""


def parse(text):
    root = Node("#root", 0, 0, None)
    root.inner_end = len(text)
    root.end = len(text)
    current = root
    for match in TAG_RE.finditer(text):
        closing, tag, attrs = match.group(1), match.group(2).lower(), match.group(3)
        if closing:
            node = current
            while node is not root and node.tag != tag:
                node = node.parent
            if node is root:
                continue
            node.inner_end = match.start()
            node.end = match.end()
            current = node.parent
        else:
            node = Node(tag, match.start(), match.end(), current)
            node.attrs = attrs
            current.children.append(node)
            if tag in VOID or attrs.rstrip().endswith("/"):
                node.inner_end = node.inner_start
                node.end = node.inner_start
            else:
                current = node
    return root


def has_letters(text):
    text = re.sub(r"<[^>]*>", "", text)
    text = re.sub(r"&[a-zA-Z#0-9]+;", "", text)
    return re.search(r"[^\W\d_]", text) is not None


def descendants(node):
    for child in node.children:
        yield child
        yield from descendants(child)


def direct_text(node, text):
    position = node.inner_start
    parts = []
    for item in node.children:
        parts.append(text[position:item.start])
        position = item.end if item.end is not None else item.start
    parts.append(text[position:node.inner_end])
    return "".join(parts)


def collect(text):
    root = parse(text)
    spans = []
    problems = []

    def strip_span(node):
        start, end = node.inner_start, node.inner_end
        while start < end and text[start].isspace():
            start += 1
        while end > start and text[end - 1].isspace():
            end -= 1
        return start, end

    def attribute_spans(node, names):
        for match in ATTRIBUTE_RE.finditer(text[node.start:node.inner_start]):
            if match.group(1) in names and has_letters(match.group(2)):
                begin = node.start + match.start(2)
                spans.append((begin, begin + len(match.group(2)), match.group(2)))

    def walk(node):
        for child in node.children:
            if child.inner_end is None:
                child.inner_end = len(text)
                child.end = len(text)
            if child.tag in ("script", "style"):
                continue
            if child.tag == "head":
                for item in child.children:
                    if item.tag == "title":
                        start, end = strip_span(item)
                        spans.append((start, end, text[start:end]))
                    if item.tag == "meta" and ('name="description"' in item.attrs or 'property="og:' in item.attrs):
                        attribute_spans(item, ("content",))
                continue
            attribute_spans(child, ("alt", "aria-label", "title"))
            if child.tag in VOID or child.tag in ("html", "body"):
                walk(child)
                continue
            blocks = any(item.tag in BLOCK for item in descendants(child))
            direct = direct_text(child, text)
            if has_letters(direct):
                if blocks:
                    problems.append(f"text between block elements in <{child.tag}>: {direct.strip()[:60]!r}")
                    walk(child)
                else:
                    start, end = strip_span(child)
                    spans.append((start, end, text[start:end]))
                continue
            walk(child)

    walk(root)
    spans.sort()
    return spans, problems


def skeleton(text):
    return [(m.group(1), m.group(2).lower(), re.sub(r"\s+", " ", m.group(3)).strip()) for m in TAG_RE.finditer(text)]


APOSTROPHES = ("&#x27;", "&#39;", "&apos;")


def entities(text):
    return sorted(item for item in re.findall(r"&[a-zA-Z#0-9]+;", text) if item not in APOSTROPHES)


def page_file(code, key):
    if code == "en":
        return key + ".html"
    return f"{code}/{key}.html"


def rel_url(from_file, to_file):
    return posixpath.relpath(to_file, posixpath.dirname(from_file) or ".")


def menu_html(code, current_file, key):
    items = []
    for other, name in LANGUAGES:
        href = rel_url(current_file, page_file(other, key))
        mark = ' aria-current="true"' if other == code else ""
        items.append(f'<li><a href="{href}" hreflang="{other}" lang="{other}"{mark}>{name}</a></li>')
    return f'<details class="langmenu"><summary lang="{code}">{NAMES[code]}</summary><ul>' + "".join(items) + "</ul></details>"


def alternates_html(code, current_file, key):
    lines = []
    for other, _ in LANGUAGES:
        if other != code:
            lines.append(f'<link rel="alternate" hreflang="{other}" href="{rel_url(current_file, page_file(other, key))}">')
    return "\n".join(lines) + "\n"


def set_alternates(text, code, current_file, key):
    block = alternates_html(code, current_file, key)
    first = ALTERNATE_RE.search(text)
    if not first:
        return text.replace('<link rel="stylesheet"', block + '<link rel="stylesheet"', 1)
    index = first.start()
    text = ALTERNATE_RE.sub("", text)
    return text[:index] + block + text[index:]


def load_table(code, problems):
    path = TABLES / f"{code}.json"
    if not path.is_file():
        problems.add(f"scripts/site_translations/{code}.json is missing")
        return {}
    try:
        table = json.loads(path.read_text(encoding="utf-8"))
    except ValueError as error:
        problems.add(f"scripts/site_translations/{code}.json: {error}")
        return {}
    if not isinstance(table, dict):
        problems.add(f"scripts/site_translations/{code}.json: not an object")
        return {}
    return table


def check_translation(code, english, text, problems):
    if not isinstance(text, str) or not text.strip():
        problems.add(f"{code}: empty translation for {english[:50]!r}")
        return
    if skeleton(english) != skeleton(text):
        problems.add(f"{code}: markup differs for {english[:50]!r}")
    if entities(english) != entities(text):
        problems.add(f"{code}: character entities differ for {english[:50]!r}")
    if "<" not in english and (">" in text or "<" in text):
        problems.add(f"{code}: markup in a plain text for {english[:50]!r}")
    if '"' in text and '"' not in english and "<" not in english:
        problems.add(f"{code}: quote character in {english[:50]!r}")


def shift_urls(text):
    def fix(match):
        value = match.group(2)
        if value.startswith(("assets/", "manual/", "de/")):
            value = "../" + value
        return f'{match.group(1)}="{value}"'

    return URL_ATTRIBUTE_RE.sub(fix, text)


def translate_page(base, code, key, table, problems):
    spans, found = collect(base)
    for item in found:
        problems.add(f"{key}: {item}")
    out = []
    position = 0
    for start, end, english in spans:
        if start < position:
            continue
        out.append(base[position:start])
        text = table.get(english)
        if text is None:
            problems.add(f"{code}: no translation for {english[:70]!r}")
            text = english
        else:
            check_translation(code, english, text, problems)
        out.append(text)
        position = end
    out.append(base[position:])
    page = "".join(out)
    page = shift_urls(page)
    current_file = page_file(code, key)
    page = LANG_ATTRIBUTE_RE.sub(f'<html lang="{code}">', page, count=1)
    page = set_alternates(page, code, current_file, key)
    return page.replace(MENU_MARK, menu_html(code, current_file, key))


def segments_of(pages):
    seen = []
    known = set()
    for text in pages:
        spans, _ = collect(text)
        for _, _, english in spans:
            if english not in known:
                known.add(english)
                seen.append(english)
    return seen


def unused_entries(code, table, bases):
    wanted = set(segments_of(bases))
    return sorted(set(table) - wanted)
