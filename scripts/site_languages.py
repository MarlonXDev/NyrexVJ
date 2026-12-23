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
PAGES = ("index", "features", "vrchat", "events", "compare", "getting-started", "faq", "download", "plugins", "docs", "privacy")
ENGLISH_ALLOWED = ("features", "vrchat", "events", "compare", "getting-started", "faq")
HAND_WRITTEN = ("en", "de")
SHARED_WITH_ENGLISH = ("assets/", "manual/", "de/", "changelog.html")
MENU_MARK = "<!--language-menu-->"

ENGLISH_NOTE = {
    "es": "Esta página todavía no está traducida al español. Aquí la ves en inglés; también existe en {german}.",
    "fr": "Cette page n'est pas encore traduite en français. Elle s'affiche en anglais et existe aussi en {german}.",
    "it": "Questa pagina non è ancora tradotta in italiano. La vedi in inglese ed esiste anche in {german}.",
    "pt": "Esta página ainda não está traduzida para português. É mostrada em inglês e também existe em {german}.",
    "nl": "Deze pagina is nog niet in het Nederlands vertaald. Je ziet de Engelse tekst; de pagina bestaat ook in het {german}.",
    "ja": "このページはまだ日本語に翻訳されていません。英語で表示しています。{german}版もあります。",
    "pl": "Ta strona nie jest jeszcze przetłumaczona na polski. Widzisz ją po angielsku, jest też wersja: {german}.",
    "ru": "Эта страница ещё не переведена на русский. Она показана на английском, есть также версия: {german}.",
    "tr": "Bu sayfa henüz Türkçeye çevrilmedi. İngilizce olarak gösteriliyor; ayrıca {german} sürümü var.",
    "sv": "Den här sidan är inte översatt till svenska än. Den visas på engelska och finns också på {german}.",
    "cs": "Tato stránka ještě není přeložená do češtiny. Zobrazuje se anglicky, existuje také verze: {german}.",
    "da": "Denne side er endnu ikke oversat til dansk. Den vises på engelsk og findes også på {german}.",
    "ko": "이 페이지는 아직 한국어로 번역되지 않았습니다. 영어로 표시되며 {german} 버전도 있습니다.",
    "zh": "本页尚未翻译成简体中文，目前显示英文版，另有{german}版。",
    "zh-tw": "本頁尚未翻譯成繁體中文，目前顯示英文版，另有{german}版。",
    "uk": "Цю сторінку ще не перекладено українською. Вона показана англійською, є також версія: {german}.",
    "el": "Αυτή η σελίδα δεν έχει μεταφραστεί ακόμη στα ελληνικά. Εμφανίζεται στα αγγλικά και υπάρχει επίσης στα {german}.",
    "hu": "Ez az oldal még nincs magyarra fordítva. Angolul látható, és van {german} változata is.",
    "ro": "Această pagină nu este încă tradusă în română. Este afișată în engleză și există și în {german}.",
    "fi": "Tätä sivua ei ole vielä käännetty suomeksi. Se näytetään englanniksi, ja siitä on myös versio: {german}.",
    "nb": "Denne siden er ikke oversatt til norsk ennå. Den vises på engelsk og finnes også på {german}.",
    "sk": "Táto stránka ešte nie je preložená do slovenčiny. Zobrazuje sa po anglicky, existuje aj verzia: {german}.",
    "sl": "Ta stran še ni prevedena v slovenščino. Prikazana je v angleščini, na voljo je tudi različica: {german}.",
    "hr": "Ova stranica još nije prevedena na hrvatski. Prikazana je na engleskom, a postoji i verzija: {german}.",
    "sr": "Ова страница још није преведена на српски. Приказана је на енглеском, а постоји и верзија: {german}.",
    "bg": "Тази страница още не е преведена на български. Показва се на английски, има и версия: {german}.",
    "lt": "Šis puslapis dar neišverstas į lietuvių kalbą. Jis rodomas anglų kalba, yra ir versija: {german}.",
    "lv": "Šī lapa vēl nav pārtulkota latviešu valodā. Tā ir redzama angļu valodā, ir arī versija: {german}.",
    "et": "Seda lehte ei ole veel eesti keelde tõlgitud. Seda näidatakse inglise keeles, olemas on ka versioon: {german}.",
    "ca": "Aquesta pàgina encara no està traduïda al català. La veus en anglès i també existeix en {german}.",
    "id": "Halaman ini belum diterjemahkan ke bahasa Indonesia. Halaman ditampilkan dalam bahasa Inggris dan juga tersedia dalam {german}.",
    "ms": "Halaman ini belum diterjemahkan ke bahasa Melayu. Ia dipaparkan dalam bahasa Inggeris dan juga ada dalam {german}.",
    "vi": "Trang này chưa được dịch sang tiếng Việt. Trang hiển thị bằng tiếng Anh và cũng có bản {german}.",
    "fil": "Hindi pa naisasalin sa Filipino ang pahinang ito. Ipinapakita ito sa Ingles at mayroon ding bersiyong {german}.",
    "af": "Hierdie bladsy is nog nie in Afrikaans vertaal nie. Dit word in Engels gewys en bestaan ook in {german}.",
    "sw": "Ukurasa huu bado haujatafsiriwa kwa Kiswahili. Unaonyeshwa kwa Kiingereza na upo pia kwa {german}.",
    "is": "Þessi síða hefur ekki enn verið þýdd á íslensku. Hún birtist á ensku og er líka til á {german}.",
}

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
KEEP_RE = re.compile(r'\btranslate="no"')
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
            if child.tag in ("script", "style") or KEEP_RE.search(child.attrs):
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


def menu_html(code, current_file, key, codes=tuple(NAMES)):
    items = []
    for other, name in LANGUAGES:
        if other not in codes:
            continue
        href = rel_url(current_file, page_file(other, key))
        mark = ' aria-current="true"' if other == code else ""
        items.append(f'<li><a href="{href}" hreflang="{other}" lang="{other}"{mark}>{name}</a></li>')
    return f'<details class="langmenu" name="top"><summary lang="{code}">{NAMES[code]}</summary><ul>' + "".join(items) + "</ul></details>"


def alternates_html(code, current_file, key, codes):
    lines = []
    for other, _ in LANGUAGES:
        if other != code and other in codes:
            lines.append(f'<link rel="alternate" hreflang="{other}" href="{rel_url(current_file, page_file(other, key))}">')
    return "\n".join(lines) + "\n" if lines else ""


def set_alternates(text, code, current_file, key, codes=tuple(NAMES)):
    block = alternates_html(code, current_file, key, codes)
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
        if value.startswith(SHARED_WITH_ENGLISH):
            value = "../" + value
        return f'{match.group(1)}="{value}"'

    return URL_ATTRIBUTE_RE.sub(fix, text)


def content_range(base):
    start = base.find("<main")
    end = base.find("</main>")
    return start, end


def missing_segments(base, table):
    spans, _ = collect(base)
    return list(dict.fromkeys(english for _, _, english in spans if english not in table))


def is_translated(base, table):
    return not missing_segments(base, table)


def english_note(code, current_file, key):
    german = f'<a href="{rel_url(current_file, page_file("de", key))}" hreflang="de" lang="de">{NAMES["de"]}</a>'
    return f'<div class="langnote"><div class="wrap">{ENGLISH_NOTE[code].replace("{german}", german)}</div></div>\n'


def translate_page(base, code, key, table, problems, codes):
    spans, found = collect(base)
    for item in found:
        problems.add(f"{key}: {item}")
    in_english = key in ENGLISH_ALLOWED and code not in codes
    content_start, content_end = content_range(base)
    head_end = base.find("</head>")
    out = []
    position = 0
    for start, end, english in spans:
        if start < position:
            continue
        if in_english and (start < head_end or content_start <= start < content_end):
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
    page = shift_urls("".join(out))
    current_file = page_file(code, key)
    if in_english:
        page = page.replace("<main ", english_note(code, current_file, key) + '<main lang="en" ', 1)
    page = LANG_ATTRIBUTE_RE.sub(f'<html lang="{code}">', page, count=1)
    page = set_alternates(page, code, current_file, key, codes)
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


def word_total(segments):
    return sum(len(re.sub(r"<[^>]*>", " ", segment).split()) for segment in segments)


def write_table(code, table):
    path = TABLES / f"{code}.json"
    path.write_text(json.dumps(table, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")
