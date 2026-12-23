import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CATALOG = ROOT / "docs" / "EFFECT_CATALOG.md"
README = ROOT / "README.md"
GL_TRANSITIONS = ROOT / "third_party" / "gl-transitions" / "transitions"

README_FACTS = {
    "looks": r"(\d+) ready-made looks",
    "builtin": r"(\d+) built-in transitions",
    "languages": r"(\d+) interface languages",
    "themes": r"(\d+) colour themes",
}
STATED = (
    ("README.md", r"(\d+) clips, (\d+) effects and", ("clips", "effects")),
    ("README.md", r"built-in transitions, (\d+) from", ("gltransitions",)),
    ("README.md", r"has (\d+) chapters", ("chapters",)),
    ("README.de.md", r"(\d+) Clips, (\d+) Effekte und (\d+) fertige Looks", ("clips", "effects", "looks")),
    ("README.de.md", r"(\d+) eingebaute Übergänge, (\d+) aus", ("builtin", "gltransitions")),
    ("README.de.md", r"(\d+) Sprachen für die Oberfläche und (\d+) Farbthemen", ("languages", "themes")),
    ("README.de.md", r"hat (\d+) Kapitel", ("chapters",)),
    ("docs/manual/manual.en.md", r"(\d+) clips, \d+ scenes in 3D, (\d+) effects and (\d+) ready looks", ("clips", "effects", "looks")),
    ("docs/manual/manual.en.md", r"The interface has (\d+) languages", ("languages",)),
    ("docs/manual/manual.de.md", r"(\d+) Clips, \d+ Szenen in 3D, (\d+) Effekte und (\d+) fertige Looks", ("clips", "effects", "looks")),
    ("docs/manual/manual.de.md", r"Die Oberfläche gibt es in (\d+) Sprachen", ("languages",)),
)
FACT_RE = re.compile(r'(<([a-z]+) data-fact="([a-z]+)">)([^<]*)(</\2>)')
EMPTY = "#"


def catalog_rows(text, name):
    begin = text.find(f"<!-- {name}:begin -->")
    end = text.find(f"<!-- {name}:end -->")
    if begin < 0 or end < begin:
        return []
    lines = [line for line in text[begin:end].splitlines() if line.startswith("|")]
    return [[cell.strip() for cell in line.strip("|").split("|")] for line in lines[2:]]


def compare_stated(facts, problems):
    for name, pattern, keys in STATED:
        for found in re.finditer(pattern, (ROOT / name).read_text(encoding="utf-8")):
            for key, value in zip(keys, found.groups()):
                if value != facts.get(key):
                    problems.add(f"{name}: says {value} for {key}, the website says {facts.get(key)}")


def load(problems, chapters):
    facts = {"chapters": str(chapters)}
    catalog = CATALOG.read_text(encoding="utf-8")
    facts["clips"] = str(sum(1 for row in catalog_rows(catalog, "sources") if len(row) > 1 and row[1].startswith("generator")))
    facts["effects"] = str(len(catalog_rows(catalog, "effects")))
    readme = README.read_text(encoding="utf-8")
    for name, pattern in README_FACTS.items():
        found = re.search(pattern, readme)
        if found:
            facts[name] = found.group(1)
    facts["gltransitions"] = str(sum(1 for _ in GL_TRANSITIONS.glob("*.glsl")))
    facts["transitions"] = str(int(facts.get("builtin", 0)) + int(facts["gltransitions"]))
    for name in ("clips", "effects", "gltransitions", *README_FACTS):
        if facts.get(name, "0") == "0":
            problems.add(f"site_facts.py: the number of {name} was not found in the documents")
    compare_stated(facts, problems)
    return facts


def blank(text):
    return FACT_RE.sub(lambda m: m.group(1) + EMPTY + m.group(5), text)


def fill(text, facts, name, problems):
    def value(match):
        key = match.group(3)
        if key not in facts:
            problems.add(f"{name}: unknown fact '{key}'")
            return match.group(0)
        return match.group(1) + facts[key] + match.group(5)

    return FACT_RE.sub(value, text)
