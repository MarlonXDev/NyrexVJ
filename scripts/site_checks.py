import re
import struct

MAX_PICTURE_BYTES = 320 * 1024
MAX_PAGE_BYTES = 400 * 1024
DESCRIPTION_RANGE = (15, 320)
RATIO_TOLERANCE = 0.02

HEADING_RE = re.compile(r"<h([1-6])\b")
IMAGE_RE = re.compile(r"<img\b[^>]*>")
ATTRIBUTE = r'\b{name}="([^"]*)"'
EMOJI_RE = re.compile("[\U0001F000-\U0001FAFF\u2600-\u27BF]")
STRUCTURE_RE = re.compile(r'<(h[1-6]|figure|table|details|dl|ol|section)\b|\sid="([^"]+)"')


def attribute(tag, name):
    found = re.search(ATTRIBUTE.format(name=name), tag)
    return found.group(1) if found else None


def content(text):
    start = text.find("<main")
    end = text.find("</main>")
    return text[start:end] if start >= 0 and end > start else ""


def png_size(data):
    return struct.unpack(">II", data[16:24])


def check_head(name, text, titles, problems):
    title = re.search(r"<title>([^<]*)</title>", text)
    description = re.search(r'<meta name="description" content="([^"]*)">', text)
    if not title or not title.group(1).strip():
        problems.add(f"{name}: no title")
    elif title.group(1) in titles:
        problems.add(f"{name}: same title as {titles[title.group(1)]}")
    else:
        titles[title.group(1)] = name
    if not description:
        problems.add(f"{name}: no description")
    elif not DESCRIPTION_RANGE[0] <= len(description.group(1)) <= DESCRIPTION_RANGE[1]:
        problems.add(f"{name}: the description has {len(description.group(1))} characters, allowed are {DESCRIPTION_RANGE[0]} to {DESCRIPTION_RANGE[1]}")


def check_headings(name, text, problems):
    levels = [int(level) for level in HEADING_RE.findall(content(text))]
    if levels.count(1) != 1:
        problems.add(f"{name}: {levels.count(1)} headings of level 1, one is allowed")
    for before, after in zip(levels, levels[1:]):
        if after > before + 1:
            problems.add(f"{name}: heading of level {after} follows level {before}")
            break


def check_images(name, text, site, resolve, picture_size, problems):
    for tag in IMAGE_RE.findall(content(text)):
        source = attribute(tag, "src") or ""
        alt = attribute(tag, "alt")
        if not alt and not source.endswith(".svg"):
            problems.add(f"{name}: picture without a description: {source}")
        path = site / resolve(name, source)
        if not path.is_file() or path.suffix == ".svg":
            continue
        if path.stat().st_size > MAX_PICTURE_BYTES:
            problems.add(f"{name}: {source} has {path.stat().st_size // 1024} KiB, allowed are {MAX_PICTURE_BYTES // 1024}")
        width, height = png_size(path.read_bytes()) if path.suffix == ".png" else picture_size(path)
        shown_width, shown_height = int(attribute(tag, "width") or 0), int(attribute(tag, "height") or 0)
        if not shown_width or not shown_height or abs(width / height - shown_width / shown_height) > RATIO_TOLERANCE:
            problems.add(f"{name}: {source} is {width} x {height}, the page says {shown_width} x {shown_height}")


def check_page(name, text, language, titles, problems):
    if f'<html lang="{language}">' not in text:
        problems.add(f"{name}: the language of the page is not '{language}'")
    if '<main id="main"' not in text and '<main lang="en" id="main"' not in text:
        problems.add(f"{name}: no main content with the id 'main'")
    if 'class="skip" href="#main"' not in text:
        problems.add(f"{name}: no link that skips to the content")
    if " style=" in text:
        problems.add(f"{name}: inline style")
    if EMOJI_RE.search(text):
        problems.add(f"{name}: emoji or pictogram character")
    if len(text.encode("utf-8")) > MAX_PAGE_BYTES:
        problems.add(f"{name}: larger than {MAX_PAGE_BYTES // 1024} KiB")
    check_head(name, text, titles, problems)
    check_headings(name, text, problems)


def structure(text):
    return [tag or f"#{ident}" for tag, ident in STRUCTURE_RE.findall(content(text))]


def check_same_structure(name, english, german, problems):
    a, b = structure(english), structure(german)
    if a == b:
        return
    place = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
    left = a[place] if place < len(a) else "end"
    right = b[place] if place < len(b) else "end"
    problems.add(f"{name}: English and German differ in structure at element {place + 1}: {left} and {right}")


def check_unused_pictures(site, pages, problems):
    joined = "\n".join(pages.values())
    for path in sorted((site / "assets").rglob("*")):
        if path.is_file() and path.suffix in (".webp", ".png", ".svg", ".jpg") and path.name not in joined:
            problems.add(f"{path.relative_to(site).as_posix()}: picture is not used by any page")


def check_documents(root, pages, problems):
    for name in ("docs.html", "de/docs.html"):
        for path in sorted((root / "docs").glob("*.md")):
            if f"/docs/{path.name}" not in pages.get(name, ""):
                problems.add(f"{name}: docs/{path.name} is not listed")
