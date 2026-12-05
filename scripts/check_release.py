import datetime
import glob
import hashlib
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REQUIRED_DOCS = [
    "docs/RELEASE.md",
    "docs/COMPATIBILITY.md",
    "docs/KNOWN_ISSUES.md",
    "docs/templates/measurement-report.json",
    "docs/templates/test-log.md",
    "tests/hardware/gates.json",
    "scripts/release_gate.py",
    "scripts/release_evidence.py",
    "tests/plugins/abi/FROZEN.sha256",
]
ABI_FOLDER = "tests/plugins/abi"
ABI_HASHES = ABI_FOLDER + "/FROZEN.sha256"
ABI_HEADER_NAME = "nyrexvj_plugin.h"
ABI_LIVE_HEADER = "plugins/include/nyrexvj_plugin.h"
ABI_LAYOUT_TEST = "tests/plugins/abi_layout_v%d_%d.c"
KI_MODES = ["off", "warn", "fail"]
BASELINE_FOLDER = "tests/hardware/baselines"


def read(root, path):
    with open(os.path.join(root, path), encoding="utf-8") as handle:
        return handle.read()


def exists(root, path):
    return os.path.exists(os.path.join(root, path))


def cmake_version(root):
    match = re.search(r"project\(NyrexVJ VERSION (\d+\.\d+\.\d+)", read(root, "CMakeLists.txt"))
    return match.group(1) if match else None


def changelog_top(root, path):
    match = re.search(r"^## (\d+\.\d+\.\d+) - (\d{4}-\d{2}-\d{2})\s*$", read(root, path), re.MULTILINE)
    return (match.group(1), match.group(2)) if match else (None, None)


def version_tuple(text):
    return tuple(int(part) for part in text.split("."))


CHANGE_LABELS = {
    "CHANGELOG.md": ("New", "Change", "Fix", "Removed", "Note"),
    "CHANGELOG.de.md": ("Neu", "\u00c4nderung", "Fix", "Entfernt", "Hinweis"),
}


def changelog_kinds(text, labels):
    kinds = {}
    version = None
    pattern = re.compile(r"^- (%s): \S" % "|".join(re.escape(label) for label in labels))
    for line in text.splitlines():
        heading = re.match(r"^## (\d+\.\d+\.\d+)(?: - |\s*$)", line)
        if heading:
            version = heading.group(1)
            kinds[version] = []
        elif version and line.startswith("- "):
            found = pattern.match(line)
            kinds[version].append(labels.index(found.group(1)) if found else None)
    return kinds


def check_change_labels(root):
    problems = []
    parsed = {}
    for path, labels in CHANGE_LABELS.items():
        kinds = changelog_kinds(read(root, path), labels)
        parsed[path] = kinds
        for version, items in kinds.items():
            for number, kind in enumerate(items, 1):
                if kind is None:
                    problems.append("%s: line %d of version %s does not start with one of %s followed by a colon" % (path, number, version, ", ".join(labels)))
                    break
    for path, kinds in parsed.items():
        for version, items in kinds.items():
            ranks = [kind for kind in items if kind is not None]
            for number in range(1, len(ranks)):
                if ranks[number - 1] > ranks[number]:
                    problems.append("%s: version %s line %d comes after a line of a later kind; the order is New, Change, Fix, Removed, Note" % (path, version, number + 1))
                    break
    english = parsed["CHANGELOG.md"]
    german = parsed["CHANGELOG.de.md"]
    for version in english:
        if version not in german:
            continue
        if len(english[version]) != len(german[version]):
            problems.append("version %s has %d lines in CHANGELOG.md and %d in CHANGELOG.de.md" % (version, len(english[version]), len(german[version])))
            continue
        for number, (a, b) in enumerate(zip(english[version], german[version]), 1):
            if a != b:
                problems.append("version %s line %d has another kind in CHANGELOG.md and CHANGELOG.de.md" % (version, number))
                break
    return problems


def check_versions(root):
    problems = []
    version = cmake_version(root)
    if version is None:
        return ["CMakeLists.txt has no project(NyrexVJ VERSION x.y.z"], None
    for path in ("CHANGELOG.md", "CHANGELOG.de.md"):
        top, date = changelog_top(root, path)
        if top is None:
            problems.append(path + ": no entry like '## 0.1.0 - 2026-01-01' found")
            continue
        if top != version:
            problems.append("%s: newest entry is %s but CMakeLists.txt says %s" % (path, top, version))
        try:
            datetime.date.fromisoformat(date)
        except ValueError:
            problems.append(path + ": the date of the newest entry is not a date: " + date)
        headings = re.findall(r"^## (\d+\.\d+\.\d+) - ", read(root, path), re.MULTILINE)
        if len(set(headings)) != len(headings):
            problems.append(path + ": a version appears twice")
        ordered = [version_tuple(item) for item in headings]
        if ordered != sorted(ordered, reverse=True):
            problems.append(path + ": the entries are not in descending order")
    problems.extend(check_change_labels(root))
    english = re.findall(r"^## (\d+\.\d+\.\d+) - ", read(root, "CHANGELOG.md"), re.MULTILINE)
    german = re.findall(r"^## (\d+\.\d+\.\d+) - ", read(root, "CHANGELOG.de.md"), re.MULTILINE)
    if english != german:
        only = sorted(set(english) ^ set(german), key=version_tuple)
        problems.append("CHANGELOG.md and CHANGELOG.de.md list different versions: " + ", ".join(only))
    status = re.search(r"^> Status: v(\d+\.\d+\.\d+)", read(root, "README.md"), re.MULTILINE)
    if not status or status.group(1) != version:
        problems.append("README.md says status %s but CMakeLists.txt says %s" % (status.group(1) if status else "nothing", version))
    stand = re.search(r"^> Stand: v(\d+\.\d+\.\d+)", read(root, "README.de.md"), re.MULTILINE)
    if not stand or stand.group(1) != version:
        problems.append("README.de.md says Stand %s but CMakeLists.txt says %s" % (stand.group(1) if stand else "nothing", version))
    return problems, version


def check_decisions(root):
    problems = []
    files = sorted(os.path.basename(path) for path in glob.glob(os.path.join(root, "docs", "adr", "[0-9][0-9][0-9][0-9]-*.md")))
    numbers = [name[:4] for name in files]
    if len(set(numbers)) != len(numbers):
        problems.append("two decision files share a number")
    table = read(root, "docs/DECISIONS.md")
    listed = re.findall(r"\| \[(\d{4})\]\(adr/([^)]+)\)", table)
    listed_names = {name for _, name in listed}
    for name in files:
        if name not in listed_names:
            problems.append("docs/DECISIONS.md has no row for docs/adr/" + name)
    for number, name in listed:
        if not name.startswith(number + "-"):
            problems.append("docs/DECISIONS.md: row %s links to %s" % (number, name))
        if not exists(root, "docs/adr/" + name):
            problems.append("docs/DECISIONS.md links to a missing file: docs/adr/" + name)
    if len({number for number, _ in listed}) != len(listed):
        problems.append("docs/DECISIONS.md lists a number twice")
    return problems


def check_options(root):
    problems = []
    options = sorted(set(re.findall(r'arg == "(--[a-z0-9-]+)"', read(root, "src/main.cpp"))))
    texts = [read(root, "README.md"), read(root, "CONTRIBUTING.md"), read(root, "AGENTS.md")]
    for path in glob.glob(os.path.join(root, "docs", "**", "*.md"), recursive=True):
        with open(path, encoding="utf-8") as handle:
            texts.append(handle.read())
    text = "\n".join(texts)
    for option in options:
        if not re.search(re.escape(option) + r"(?![a-z0-9-])", text):
            problems.append("the option %s in src/main.cpp is not named in any document" % option)
    readme = read(root, "README.md")
    german = read(root, "README.de.md")
    for option in options:
        pattern = "`" + option
        if (pattern in readme) != (pattern in german):
            problems.append("the option %s is in the README table of only one language" % option)
    return problems


def check_workflows(root):
    problems = []
    for path in sorted(glob.glob(os.path.join(root, ".github", "workflows", "*.yml"))):
        with open(path, encoding="utf-8") as handle:
            text = handle.read()
        for script in sorted(set(re.findall(r"scripts/[A-Za-z0-9_./-]+\.(?:py|sh|mjs)", text))):
            if not os.path.exists(os.path.join(root, script)):
                problems.append("%s names %s, which does not exist" % (os.path.basename(path), script))
        for gate in sorted(set(re.findall(r"tests/hardware/[A-Za-z0-9_./-]+\.json", text))):
            if not os.path.exists(os.path.join(root, gate)):
                problems.append("%s names %s, which does not exist" % (os.path.basename(path), gate))
    return problems


def header_hash(root, path):
    with open(os.path.join(root, path), "rb") as handle:
        return hashlib.sha256(handle.read().replace(b"\r\n", b"\n")).hexdigest()


def header_version(root, path):
    text = read(root, path)
    major = re.search(r"^#define NYREXVJ_PLUGIN_API_MAJOR (\d+)u?\s*$", text, re.MULTILINE)
    minor = re.search(r"^#define NYREXVJ_PLUGIN_API_MINOR (\d+)u?\s*$", text, re.MULTILINE)
    return (int(major.group(1)), int(minor.group(1))) if major and minor else None


def read_frozen(root):
    frozen = {}
    problems = []
    for number, line in enumerate(read(root, ABI_HASHES).splitlines(), 1):
        if not line.strip():
            continue
        match = re.match(r"^([0-9a-f]{64}) [ *](v\d+_\d+/" + re.escape(ABI_HEADER_NAME) + r")$", line.strip())
        if not match:
            problems.append("%s line %d is not '<sha256>  vMAJOR_MINOR/%s': %s" % (ABI_HASHES, number, ABI_HEADER_NAME, line.strip()))
        elif match.group(2) in frozen:
            problems.append("%s names %s twice" % (ABI_HASHES, match.group(2)))
        else:
            frozen[match.group(2)] = match.group(1)
    return frozen, problems


def check_abi(root):
    if not exists(root, ABI_HASHES):
        return ["the frozen plugin headers have no hash file: " + ABI_HASHES]
    frozen, problems = read_frozen(root)
    versions = {}
    for name, expected in sorted(frozen.items()):
        path = ABI_FOLDER + "/" + name
        if not exists(root, path):
            problems.append("%s names %s, which does not exist" % (ABI_HASHES, path))
            continue
        folder = name.split("/")[0]
        major, minor = (int(part) for part in folder[1:].split("_"))
        if header_hash(root, path) != expected:
            problems.append("%s changed: a frozen header is never edited, it stays as the API %d.%d was released. A new API minor gets its own folder and its own line in %s" % (path, major, minor, ABI_HASHES))
        declared = header_version(root, path)
        if declared != (major, minor):
            problems.append("%s declares API %s, the folder says %d.%d" % (path, "%d.%d" % declared if declared else "nothing", major, minor))
        versions[(major, minor)] = path
        if not exists(root, ABI_LAYOUT_TEST % (major, minor)):
            problems.append("the frozen header %s has no layout test %s" % (path, ABI_LAYOUT_TEST % (major, minor)))
    for path in sorted(glob.glob(os.path.join(root, ABI_FOLDER, "v*_*", ABI_HEADER_NAME))):
        name = os.path.relpath(path, os.path.join(root, ABI_FOLDER)).replace(os.sep, "/")
        if name not in frozen:
            problems.append("%s/%s has no hash in %s: a header there is frozen, add its line when its API version is released" % (ABI_FOLDER, name, ABI_HASHES))
    if exists(root, ABI_LIVE_HEADER):
        live = header_version(root, ABI_LIVE_HEADER)
        if live is None:
            problems.append(ABI_LIVE_HEADER + " declares no API version")
        else:
            if live in versions and header_hash(root, ABI_LIVE_HEADER) != header_hash(root, versions[live]):
                problems.append("%s differs from the frozen header of its own API version %d.%d (%s): a released API is not changed in place" % (ABI_LIVE_HEADER, live[0], live[1], versions[live]))
            if versions and live < max(versions):
                problems.append("%s declares API %d.%d, older than the frozen %d.%d" % (ABI_LIVE_HEADER, live[0], live[1], max(versions)[0], max(versions)[1]))
    return problems


def check_documents(root):
    problems = []
    for path in REQUIRED_DOCS:
        if not exists(root, path):
            problems.append("a release document is missing: " + path)
    return problems


def check_known_issues(root, version):
    path = "docs/KNOWN_ISSUES.md"
    if not exists(root, path):
        return []
    match = re.search(r"^Checked at version: (\d+\.\d+\.\d+)\s*$", read(root, path), re.MULTILINE)
    if not match:
        return [path + ": no line 'Checked at version: x.y.z'"]
    if version_tuple(match.group(1)) > version_tuple(version):
        return [path + ": checked at a newer version than the build (%s > %s)" % (match.group(1), version)]
    return []


def check_release_mode(root, version):
    problems = []
    path = "docs/KNOWN_ISSUES.md"
    match = re.search(r"^Checked at version: (\d+\.\d+\.\d+)\s*$", read(root, path), re.MULTILINE) if exists(root, path) else None
    if not match or match.group(1) != version:
        problems.append("release check: %s must say 'Checked at version: %s' after the issues were walked through again" % (path, version))
    top, date = changelog_top(root, "CHANGELOG.md")
    if date and datetime.date.fromisoformat(date) > datetime.date.today():
        problems.append("release check: the changelog date %s lies in the future" % date)
    return problems


def check_known_issue_matrix(root, mode, notes):
    if mode == "off":
        return []
    try:
        import ki_matrix
    except ImportError:
        notes.append("known issue matrix: scripts/ki_matrix.py cannot be loaded, not checked")
        return []
    matrix, errors = ki_matrix.analyze(root)
    findings = list(errors)
    if matrix is not None:
        findings += ["release blocker %s (proposal): %s" % (item["rule"], item["text"]) for item in matrix["releaseRules"]["blockers"]]
    if mode == "fail":
        return ["known issue matrix: " + finding for finding in findings]
    notes += ["known issue matrix (not enforced): " + finding for finding in findings]
    return []


def check_baselines(root):
    folder = os.path.join(root, BASELINE_FOLDER)
    if not os.path.isdir(folder):
        return []
    try:
        import release_gate
    except ImportError:
        return []
    problems = []
    for name in sorted(os.listdir(folder)):
        if not name.lower().endswith(".json"):
            continue
        try:
            report = release_gate.load_json(os.path.join(folder, name))
        except (OSError, ValueError) as error:
            problems.append("%s/%s: not a readable JSON file: %s" % (BASELINE_FOLDER, name, error))
            continue
        reason = release_gate.baseline_problem(report)
        if reason:
            problems.append("%s/%s: %s" % (BASELINE_FOLDER, name, reason))
    return problems


def run(root, release=False, ki_blockers="off", notes=None):
    notes = [] if notes is None else notes
    problems, version = check_versions(root)
    problems += check_decisions(root)
    problems += check_options(root)
    problems += check_workflows(root)
    problems += check_documents(root)
    problems += check_abi(root)
    problems += check_baselines(root)
    problems += check_known_issue_matrix(root, ki_blockers, notes)
    if version:
        problems += check_known_issues(root, version)
        if release:
            problems += check_release_mode(root, version)
    return problems, version


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    root = ROOT
    release = "--release" in argv
    if "--root" in argv:
        root = argv[argv.index("--root") + 1]
    mode = "warn"
    if "--ki-blockers" in argv:
        index = argv.index("--ki-blockers") + 1
        mode = argv[index] if index < len(argv) else ""
        if mode not in KI_MODES:
            print("--ki-blockers must be one of: " + ", ".join(KI_MODES))
            return 2
    notes = []
    problems, version = run(root, release, mode, notes)
    for note in notes:
        print(note)
    for problem in problems:
        print(problem)
    if problems:
        return 1
    print("release consistency ok: version %s%s" % (version, ", release mode" if release else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
