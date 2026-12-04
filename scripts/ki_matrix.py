import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import check_test_matrix as matrix_check
import release_evidence

SCHEMA = "nyrexvj-ki-matrix"
SCHEMA_VERSION = 1
OVERRIDES_SCHEMA = "nyrexvj-ki-overrides"
KNOWN_ISSUES = "docs/KNOWN_ISSUES.md"
OVERRIDES = "tests/hardware/ki_overrides.json"
OUTPUT_JSON = "tests/hardware/ki_matrix.json"
OUTPUT_DOC = "docs/KI_MATRIX.md"
START = "<!-- ki-matrix:start -->"
END = "<!-- ki-matrix:end -->"
STATUSES = ["open", "partly-fixed", "fixed-unconfirmed", "confirmed", "unclear"]
STATUS_LABELS = {"open": "open", "partly-fixed": "partly fixed", "fixed-unconfirmed": "fixed, unconfirmed", "confirmed": "confirmed", "unclear": "unclear"}
OPEN_SECTION = "open"
OVERRIDE_KEYS = {"ki", "owner", "status", "reason", "tests", "noTestReason", "hardware", "blocksRelease", "evidence"}
RULE_KEYS = {"blockingStatuses", "requireConfirmed", "blockOnFailedHardware", "blockOnUnrunHardwareGate"}
DEFAULT_RULES = {"blockingStatuses": ["unclear"], "requireConfirmed": [], "blockOnFailedHardware": True, "blockOnUnrunHardwareGate": False}
VERSION = re.compile(r"^\d+\.\d+\.\d+$")
DATE = re.compile(r"^\d{4}-\d{2}-\d{2}$")
HEADING = re.compile(r"^(#{1,6})\s+(.*?)\s*$")
KI_TITLE = re.compile(r"^KI-(\d+)(?:\s+(.*\S))?\s*$")
FIELD = re.compile(r"^- \*\*(.+?):\*\*\s*(.*)$")
PAREN = re.compile(r"\(([^()]*)\)")
FIXED = re.compile(r"\bfixed\b", re.IGNORECASE)
NOT_FIXED = re.compile(r"\bnot fixed\b", re.IGNORECASE)
CHANGED = re.compile(r"\bchanged at \d+\.\d+\.\d+|\bsince \d+\.\d+\.\d+", re.IGNORECASE)
FIXED_AT = re.compile(r"\bfixed at (\d+\.\d+\.\d+)", re.IGNORECASE)
CAVEAT = re.compile(r"\bnot (?:confirmed|tried|seen|run)\b", re.IGNORECASE)
STILL_OPEN = re.compile(r"\*\*Still open:?\*\*", re.IGNORECASE)
CHANGE_FIELD = re.compile(r"^(?:What changed|What was changed|Checked again|Evidence after the fix)", re.IGNORECASE)
SENTENCES = re.compile(r";|(?<=[a-z])\.(?=\s)")
HISTORY_TOKEN = re.compile(r"KI-(\d+)|\b(to)\b|\b(added|changed)\b|\b(not walked through)\b|\bat (\d+\.\d+\.\d+)")
NVJ = re.compile(r"\bnvj_[a-z0-9_]+\b")
MATRIX_ID = re.compile(r"\b([MA])-([A-Z0-9]+)-(\d+)\b")
RANGE_JOIN = re.compile(r"^`?\s*to\s*`?$")
SCRIPT = re.compile(r"\bscripts/[A-Za-z0-9_./-]+\.(?:py|sh|mjs)\b")
TEST_OPTION = re.compile(r"(?<![\w-])(--(?:[a-z0-9]+-)*(?:selftest|uitest)|--id-audit|--check-shaders)(?![\w-])")
ANY_OPTION = re.compile(r"(?<![\w-])(--[a-z0-9]+(?:-[a-z0-9]+)*)")
LINK = re.compile(r"\[[^\]]*\]\(([^)\s]+)\)")
ADR_TARGET = re.compile(r"^(?:\.\./)?(?:docs/)?adr/(\d{4})-[^/]+\.md$")
NEGATIVE = re.compile(
    r"\b(?:never|nobody|not (?:run|tried|seen|confirmed|measured|heard|tested|compiled|proven|known|checked|exercised|used|looked)|"
    r"no (?:real|graphics card|camera|second|sound|hardware|windows|screen reader|plugin|keyboard|monitor|display|projector|device|recording|run|file|person)|"
    r"nothing (?:was|has been|ran)|without|only (?:run|tried|tested|measured|seen|read|compared))\b",
    re.IGNORECASE,
)
SENTENCE_BREAK = re.compile(r"(?<=[.;])\s+(?=[A-Z`\[(])")
HARDWARE_TAGS = [
    ("windows", re.compile(r"\bWindows\b")),
    ("graphics-card", re.compile(r"\bgraphics cards?\b|\bGPU\b|\bNVIDIA\b|\bAMD\b|\bIntel\b|\bdrivers?\b", re.IGNORECASE)),
    ("display", re.compile(r"\bprojectors?\b|\bmonitors?\b|\bdisplays?\b", re.IGNORECASE)),
    ("audio-device", re.compile(r"sound device|audio device|headphones?|loudspeakers?", re.IGNORECASE)),
    ("camera", re.compile(r"\bcameras?\b|\bwebcam", re.IGNORECASE)),
    ("second-computer", re.compile(r"second computer|two computers|another computer|second machine|two real PCs|second PC|several computers", re.IGNORECASE)),
    ("keyboard", re.compile(r"real keyboard|keyboard layout|AltGr", re.IGNORECASE)),
    ("screen-reader", re.compile(r"screen reader", re.IGNORECASE)),
    ("external-software", re.compile(r"real Mixxx|real Resolume|Denon|Unreal Engine|NDI runtime|real NDI|nginx|Caddy|VRChat|Dolby", re.IGNORECASE)),
]


def read_text(root, path):
    with open(os.path.join(root, path), encoding="utf-8") as handle:
        return handle.read()


def exists(root, path):
    return os.path.exists(os.path.join(root, path))


def ctest_names(root):
    return set(re.findall(r"add_test\(NAME (\w+)", read_text(root, "CMakeLists.txt")))


def cmake_targets(root):
    return set(re.findall(r"add_executable\((\w+)", read_text(root, "CMakeLists.txt")))


def cli_options(root):
    return set(re.findall(r'arg == "(--[a-z0-9-]+)"', read_text(root, "src/main.cpp")))


def parse_document(text):
    issues = []
    errors = []
    preamble = []
    section = ""
    current = None
    field = None
    fenced = False
    seen_section = False
    for number, raw in enumerate(text.splitlines(), 1):
        line = raw.rstrip()
        if line.lstrip().startswith("```"):
            fenced = not fenced
        heading = None if fenced else HEADING.match(line)
        if heading:
            if current is not None:
                issues.append(current)
                current = None
                field = None
            title = heading.group(2)
            if title.startswith("KI-"):
                found = KI_TITLE.match(title)
                if not found:
                    errors.append("%s line %d: the heading %r has no number after KI-" % (KNOWN_ISSUES, number, title[:60]))
                    continue
                current = {"number": int(found.group(1)), "title": (found.group(2) or "").strip(), "section": section, "line": number, "fields": {}, "text": []}
            elif len(heading.group(1)) == 2:
                section = title
                seen_section = True
            continue
        if current is None:
            if not seen_section:
                preamble.append(line)
            continue
        current["text"].append(line)
        match = FIELD.match(line)
        if match:
            field = match.group(1).strip()
            previous = current["fields"].get(field)
            current["fields"][field] = (previous + " " if previous else "") + match.group(2).strip()
        elif line.strip() and field is not None and not line.startswith("- "):
            current["fields"][field] += " " + line.strip()
        elif not line.strip():
            field = None
    if current is not None:
        issues.append(current)
    seen = {}
    for issue in issues:
        if not issue["title"]:
            errors.append("KI-%d (line %d) has no title" % (issue["number"], issue["line"]))
        if issue["number"] in seen:
            errors.append("KI-%d appears twice (lines %d and %d)" % (issue["number"], seen[issue["number"]], issue["line"]))
        seen[issue["number"]] = issue["line"]
    return {"preamble": "\n".join(preamble), "issues": issues, "errors": errors}


def parse_history(preamble):
    events = {}
    flat = " ".join(preamble.split())
    for sentence in SENTENCES.split(flat):
        pending = []
        expect_range = False
        last_group = []
        waiting = []
        for match in HISTORY_TOKEN.finditer(sentence):
            if match.group(1):
                number = int(match.group(1))
                if expect_range and pending and number > pending[-1]:
                    pending.extend(range(pending.pop(), number + 1))
                else:
                    pending.append(number)
                expect_range = False
            elif match.group(2):
                expect_range = bool(pending)
            elif match.group(3):
                expect_range = False
                group = pending or last_group
                for number in group:
                    waiting.append((number, match.group(3)))
                if pending:
                    last_group = pending
                pending = []
            elif match.group(4):
                expect_range = False
                pending = []
                last_group = []
            else:
                expect_range = False
                for number, verb in waiting:
                    events.setdefault(number, {"added": [], "changed": []})[verb].append(match.group(5))
                waiting = []
    return events


def page_version(text):
    found = re.search(r"^Checked at version:\s*(\d+\.\d+\.\d+)\s*$", text, re.MULTILINE)
    return found.group(1) if found else None


def version_key(text):
    return tuple(int(part) for part in text.split("."))


def changelog_dates(root):
    if not exists(root, "CHANGELOG.md"):
        return {}
    return {version: date for version, date in re.findall(r"^## (\d+\.\d+\.\d+) - (\d{4}-\d{2}-\d{2})\s*$", read_text(root, "CHANGELOG.md"), re.MULTILINE)}


def entry_text(issue):
    return issue["title"] + "\n" + "\n".join(issue["text"])


def title_marks(issue):
    return PAREN.findall(issue["title"])


class Context:
    def __init__(self, root, matrix, results, gates):
        self.root = root
        self.matrix = matrix
        self.results = results
        self.gates = gates
        self.ctest = ctest_names(root)
        self.targets = cmake_targets(root)
        self.options = cli_options(root)
        self.tests = matrix_check.tests_of(matrix)
        self.by_ctest = {}
        self.by_script = {}
        self.by_option = {}
        self.needs = {}
        for area in matrix["areas"]:
            for test in area.get("automated", []):
                if test.get("kind") == "ctest":
                    self.by_ctest.setdefault(test.get("name"), []).append(test["id"])
                elif test.get("kind") == "script":
                    for path in SCRIPT.findall(test.get("command", "")):
                        self.by_script.setdefault(path, []).append(test["id"])
                elif test.get("kind") == "cli":
                    for option in ANY_OPTION.findall(test.get("command", "")):
                        self.by_option.setdefault(option, []).append(test["id"])
            for test in area.get("manual", []):
                self.needs[test["id"]] = test.get("needs", "")
        recorded = results.get("results", []) if isinstance(results, dict) else []
        rejected = release_evidence.invalid_results(matrix, results, root)
        self.valid_results = [item for index, item in enumerate(recorded) if isinstance(item, dict) and index not in rejected]
        listed = gates.get("hardwareGates") if isinstance(gates, dict) else None
        self.hardware_gates = set(item for item in listed if isinstance(item, str)) if isinstance(listed, list) else set()


def expand_ranges(text, known):
    found = [(m.start(), m.end(), m.group(0), m.group(1), m.group(2), int(m.group(3))) for m in MATRIX_ID.finditer(text)]
    ids = [item[2] for item in found]
    for left, right in zip(found, found[1:]):
        if left[3] == right[3] and left[4] == right[4] and RANGE_JOIN.match(text[left[1]:right[0]].strip()) and left[5] < right[5] <= left[5] + 50:
            for number in range(left[5] + 1, right[5]):
                candidate = "%s-%s-%d" % (left[3], left[4], number)
                if candidate in known:
                    ids.append(candidate)
    return ids


def references(text, context):
    errors = []
    ctest = set()
    for token in sorted(set(NVJ.findall(text))):
        if token in context.ctest:
            ctest.add(token)
        elif token not in context.targets:
            errors.append("names %s, which is neither a test nor a program in CMakeLists.txt" % token)
    ids = set()
    for item in expand_ranges(text, context.tests):
        if item in context.tests:
            ids.add(item)
        else:
            errors.append("names the test %s, which is not in tests/hardware/matrix.json" % item)
    scripts = set()
    for path in sorted(set(SCRIPT.findall(text))):
        if not exists(context.root, path):
            errors.append("names %s, which does not exist" % path)
        elif os.path.basename(path).startswith("test_") or path in context.by_script:
            scripts.add(path)
    options = set()
    for option in sorted(set(TEST_OPTION.findall(text))):
        if option in context.options:
            options.add(option)
        else:
            errors.append("names the option %s, which is not in src/main.cpp" % option)
    return {"ctest": ctest, "ids": ids, "scripts": scripts, "options": options}, errors


def resolve_extra(entry, context):
    errors = []
    found = {"ctest": set(), "ids": set(), "scripts": set(), "options": set()}
    for item in entry:
        if not isinstance(item, str) or not item.strip():
            errors.append("a test reference is empty or not text")
            continue
        item = item.strip()
        if item in context.ctest:
            found["ctest"].add(item)
        elif item in context.tests:
            found["ids"].add(item)
        elif SCRIPT.fullmatch(item) and exists(context.root, item):
            found["scripts"].add(item)
        elif item in context.options and item.startswith("--"):
            found["options"].add(item)
        else:
            errors.append("%s is not a ctest name, a test id of the matrix, an existing script or a command line option" % item)
    return found, errors


def matrix_ids(refs, context):
    ids = set(refs["ids"])
    for name in refs["ctest"]:
        ids.update(context.by_ctest.get(name, []))
    for path in refs["scripts"]:
        ids.update(context.by_script.get(path, []))
    return ids


def newest_result(ids, results, state):
    newest = {}
    for item in results:
        if item.get("test") in ids and item.get("state") == state:
            key = (str(item.get("date", "")), 1 if item.get("outcome") == "failed" else 0)
            if item["test"] not in newest or key > newest[item["test"]][0]:
                newest[item["test"]] = (key, item)
    return {test: pair[1] for test, pair in newest.items()}


def result_block(ids, context, kind):
    wanted = {test_id for test_id in ids if context.tests.get(test_id, ("", ""))[1] == kind}
    newest = newest_result(wanted, context.valid_results, "hardware" if kind == "manual" else "automated")
    passed = sorted(test for test, item in newest.items() if item.get("outcome") == "passed")
    failed = sorted(test for test, item in newest.items() if item.get("outcome") == "failed")
    latest = max(newest.values(), key=lambda item: str(item.get("date", "")), default=None)
    block = {"tests": len(wanted), "withPassed": len(passed), "withFailed": len(failed), "latestDate": latest.get("date") if latest else None}
    if kind == "automated":
        block["latestBuild"] = latest.get("build") if latest else None
    return block, passed, failed


def sentences_with_negation(text):
    kept = []
    for sentence in SENTENCE_BREAK.split(" ".join(text.split())):
        if NEGATIVE.search(sentence):
            kept.append(sentence)
    return " ".join(kept)


def hardware_tags(issue):
    parts = [issue["title"]] + [value for name, value in issue["fields"].items() if name not in ("Workaround", "Impact") and not name.startswith("Workaround")]
    limits = sentences_with_negation(" ".join(parts))
    return sorted(tag for tag, pattern in HARDWARE_TAGS if pattern.search(limits))


def reference_list(issue, root):
    found = set()
    missing = []
    for target in LINK.findall(entry_text(issue)):
        if re.match(r"^[a-z]+://", target) or target.startswith("#") or target.startswith("mailto:"):
            continue
        path = target.split("#", 1)[0]
        if not path:
            continue
        adr = ADR_TARGET.match(path)
        relative = "docs/" + path[3:] if path.startswith("../") else ("docs/" + path if not path.startswith("docs/") else path)
        if not exists(root, relative):
            missing.append(relative)
        found.add("ADR " + adr.group(1) if adr else relative)
    return sorted(found), sorted(set(missing))


def derive_status(issue, manual_passed, manual_failed, manual_count):
    marks = title_marks(issue)
    fixed = any(FIXED.search(mark) and not NOT_FIXED.search(mark) for mark in marks)
    changed = any(CHANGED.search(mark) for mark in marks)
    caveat = fixed and (any(CAVEAT.search(mark) for mark in marks) or any(name.lower().startswith("not confirmed") for name in issue["fields"]))
    still_open = bool(STILL_OPEN.search("\n".join(issue["text"])))
    change_fields = [name for name in issue["fields"] if CHANGE_FIELD.match(name)]
    fixed_at = None
    found = FIXED_AT.search(issue["title"])
    if found:
        fixed_at = found.group(1)
    if issue["section"].strip().lower() != OPEN_SECTION:
        status = ("unclear", "the entry is in the section %r, not in the section Open" % issue["section"])
    elif fixed and still_open:
        status = ("partly-fixed", "the title says fixed and the entry lists what is still open")
    elif fixed and caveat:
        status = ("fixed-unconfirmed", "the title says fixed and the entry says what was not confirmed")
    elif fixed:
        status = ("fixed-unconfirmed", "the title says fixed; no hardware result and no entry of the maintainer confirms it")
    elif changed:
        status = ("partly-fixed", "the title names a change or a date since which it is better")
    elif still_open:
        status = ("partly-fixed", "the entry has a list of what is still open")
    elif change_fields:
        status = ("unclear", "the entry has the field %r but its title has no marker of a fix or a change" % change_fields[0])
    else:
        status = ("open", "no marker of a fix or a change in the title")
    name, basis = status
    reason = None
    if manual_failed and name in ("fixed-unconfirmed", "partly-fixed"):
        name, reason = "unclear", "a hardware result of a linked test failed (%s) although the entry says it is better" % ", ".join(manual_failed)
    elif manual_count and len(manual_passed) == manual_count and name in ("open", "partly-fixed"):
        name, reason = "unclear", "every linked hardware test passed (%s) but the entry is not marked as fixed" % ", ".join(manual_passed)
    elif manual_count and len(manual_passed) == manual_count and name == "fixed-unconfirmed":
        name, basis = "confirmed", "the title says fixed and every linked hardware test has a passed hardware result (%s)" % ", ".join(manual_passed)
    elif name == "unclear":
        reason = basis
    return name, basis, reason, fixed_at


def validate_overrides(document, numbers, context):
    errors = []
    entries = {}
    seen = set()
    rules = dict(DEFAULT_RULES)
    if not isinstance(document, dict):
        return entries, rules, ["%s is not a JSON object" % OVERRIDES]
    if document.get("schema") != OVERRIDES_SCHEMA:
        errors.append("%s: schema must be %s" % (OVERRIDES, OVERRIDES_SCHEMA))
    if document.get("schemaVersion") != 1:
        errors.append("%s: schemaVersion must be 1" % OVERRIDES)
    items = document.get("issues", [])
    if not isinstance(items, list):
        errors.append("%s: issues must be a list" % OVERRIDES)
        items = []
    for index, item in enumerate(items):
        label = "%s issue %d" % (OVERRIDES, index + 1)
        if not isinstance(item, dict):
            errors.append("%s is not an object" % label)
            continue
        number = item.get("ki")
        if isinstance(number, bool) or not isinstance(number, int):
            errors.append("%s: ki must be the number of an entry" % label)
            continue
        label = "%s (KI-%d)" % (OVERRIDES, number)
        before = len(errors)
        if number not in numbers:
            errors.append("%s: no such entry in %s" % (label, KNOWN_ISSUES))
        if number in seen:
            errors.append("%s: the entry is listed twice" % label)
        seen.add(number)
        for key in sorted(set(item) - OVERRIDE_KEYS):
            errors.append("%s: unknown key %s" % (label, key))
        if "owner" in item and not isinstance(item["owner"], str):
            errors.append("%s: owner must be text" % label)
        if "blocksRelease" in item and not isinstance(item["blocksRelease"], bool):
            errors.append("%s: blocksRelease must be true or false" % label)
        if "noTestReason" in item and (not isinstance(item["noTestReason"], str) or not item["noTestReason"].strip()):
            errors.append("%s: noTestReason must be a text that says why no test can exist" % label)
        if "hardware" in item and (not isinstance(item["hardware"], list) or not all(isinstance(tag, str) and tag.strip() for tag in item["hardware"])):
            errors.append("%s: hardware must be a list of texts" % label)
        status = item.get("status")
        evidence = item.get("evidence")
        if status is not None:
            if status not in STATUSES:
                errors.append("%s: status must be one of %s" % (label, ", ".join(STATUSES)))
            if not isinstance(item.get("reason"), str) or not item["reason"].strip():
                errors.append("%s: a status set by hand needs a reason" % label)
        if evidence is not None:
            if not isinstance(evidence, dict):
                errors.append("%s: evidence must be an object with version, date and reference" % label)
            else:
                if not isinstance(evidence.get("version"), str) or not VERSION.match(evidence["version"]):
                    errors.append("%s: evidence.version must look like 0.110.0" % label)
                if not isinstance(evidence.get("date"), str) or not DATE.match(evidence["date"]):
                    errors.append("%s: evidence.date must look like 2026-12-04" % label)
                reference = evidence.get("reference")
                if not isinstance(reference, str) or not reference.strip():
                    errors.append("%s: evidence.reference must be a link or the path of a file in the repository" % label)
                else:
                    problem = matrix_check.evidence_problem(reference.strip(), context.root)
                    if problem:
                        errors.append("%s: %s" % (label, problem))
        if status == "confirmed" and not isinstance(evidence, dict):
            errors.append("%s: confirmed needs evidence with version, date and reference" % label)
        if "tests" in item:
            if not isinstance(item["tests"], list):
                errors.append("%s: tests must be a list" % label)
            else:
                _, problems = resolve_extra(item["tests"], context)
                for problem in problems:
                    errors.append("%s: %s" % (label, problem))
        if len(errors) == before:
            entries[number] = item
    given = document.get("releaseRules")
    if given is not None:
        if not isinstance(given, dict):
            errors.append("%s: releaseRules must be an object" % OVERRIDES)
        else:
            for key in sorted(set(given) - RULE_KEYS - {"note"}):
                errors.append("%s: releaseRules has the unknown key %s" % (OVERRIDES, key))
            if "blockingStatuses" in given:
                value = given["blockingStatuses"]
                if not isinstance(value, list) or any(item not in STATUSES for item in value):
                    errors.append("%s: releaseRules.blockingStatuses must be a list of %s" % (OVERRIDES, ", ".join(STATUSES)))
                else:
                    rules["blockingStatuses"] = sorted(set(value))
            if "requireConfirmed" in given:
                value = given["requireConfirmed"]
                if not isinstance(value, list) or any(isinstance(item, bool) or not isinstance(item, int) for item in value):
                    errors.append("%s: releaseRules.requireConfirmed must be a list of entry numbers" % OVERRIDES)
                else:
                    for item in value:
                        if item not in numbers:
                            errors.append("%s: releaseRules.requireConfirmed names KI-%d, which does not exist" % (OVERRIDES, item))
                    rules["requireConfirmed"] = sorted(set(value))
            for key in ("blockOnFailedHardware", "blockOnUnrunHardwareGate"):
                if key in given:
                    if not isinstance(given[key], bool):
                        errors.append("%s: releaseRules.%s must be true or false" % (OVERRIDES, key))
                    else:
                        rules[key] = given[key]
    return entries, rules, errors


def load_json(root, path):
    with open(os.path.join(root, path), encoding="utf-8") as handle:
        return json.load(handle)


def build_issue(issue, history, page, dates, context, override):
    findings = []
    errors = []
    text = entry_text(issue)
    refs, problems = references(text, context)
    for problem in problems:
        errors.append("KI-%d: %s" % (issue["number"], problem))
    if override and "tests" in override and isinstance(override["tests"], list):
        extra, _ = resolve_extra(override["tests"], context)
        for key in refs:
            refs[key] |= extra[key]
    ids = matrix_ids(refs, context)
    manual_ids = sorted(test_id for test_id in ids if context.tests[test_id][1] == "manual")
    automated_ids = sorted(test_id for test_id in ids if context.tests[test_id][1] == "automated")
    automated, _, automated_failed = result_block(ids, context, "automated")
    hardware, hardware_passed, hardware_failed = result_block(ids, context, "manual")
    name, basis, reason, fixed_at = derive_status(issue, hardware_passed, hardware_failed, len(manual_ids))
    status_source = "text"
    confirmed_by = None
    evidence_given = override.get("evidence") if override else None
    if override and override.get("status"):
        name, basis, reason, status_source = override["status"], "set by hand: " + override["reason"].strip(), (override["reason"].strip() if override["status"] == "unclear" else None), "override"
    if name == "confirmed":
        if evidence_given:
            confirmed_by = {"source": "override" if status_source == "override" else "text and override", "version": evidence_given["version"], "date": evidence_given["date"], "reference": evidence_given["reference"]}
        elif hardware_passed:
            latest = max(newest_result(set(manual_ids), context.valid_results, "hardware").values(), key=lambda item: str(item.get("date", "")))
            confirmed_by = {"source": "hardware result", "version": str(latest.get("build", "")).split(" ")[0], "date": latest.get("date"), "reference": "tests/hardware/results.json"}
    walked = []
    if history:
        walked = history["added"] + history["changed"]
    if evidence_given and not confirmed_by:
        version, source = evidence_given["version"], "override"
    elif walked:
        version, source = max(walked, key=version_key), "history"
    elif page:
        version, source = page, "page"
    else:
        version, source = None, None
    docs, missing = reference_list(issue, context.root)
    for path in missing:
        findings.append({"level": "warning", "code": "broken-link", "text": "links to %s, which does not exist" % path})
    assigned = bool(refs["ctest"] or refs["ids"] or refs["scripts"] or refs["options"])
    waived = bool(override and override.get("noTestReason"))
    if not assigned and waived:
        findings.append({"level": "info", "code": "no-test-waived", "text": "no test is assigned: " + override["noTestReason"].strip()})
    elif not assigned:
        findings.append({"level": "warning", "code": "no-test", "text": "no test is assigned: the entry names no ctest test, no test script, no self test option and no id of the test matrix"})
    gaps = sorted(["ctest " + n for n in refs["ctest"] if n not in context.by_ctest] + ["script " + p for p in refs["scripts"] if p not in context.by_script] + ["option " + o for o in refs["options"] if o not in context.by_option])
    if gaps:
        findings.append({"level": "info", "code": "not-in-matrix", "text": "named in the entry but not in tests/hardware/matrix.json: " + ", ".join(gaps)})
    if automated_failed:
        findings.append({"level": "warning", "code": "linked-test-failed", "text": "the newest recorded result of %s is a failure" % ", ".join(automated_failed)})
    if hardware_failed:
        findings.append({"level": "warning", "code": "hardware-failed", "text": "the newest hardware result of %s is a failure" % ", ".join(hardware_failed)})
    if name == "unclear":
        findings.append({"level": "warning", "code": "unclear-status", "text": "the status is unclear: " + (reason or basis)})
    needs = sorted({context.needs[test_id] for test_id in manual_ids if context.needs.get(test_id)})
    if override and "hardware" in override:
        tags, tag_source = sorted(set(item.strip() for item in override["hardware"])), "override"
    else:
        tags, tag_source = hardware_tags(issue), "text"
    entry = {
        "number": issue["number"],
        "id": "KI-%d" % issue["number"],
        "title": issue["title"],
        "section": issue["section"],
        "area": issue["fields"].get("Area", ""),
        "status": name,
        "statusSource": status_source,
        "statusBasis": basis,
        "statusReason": reason,
        "fixedAt": fixed_at,
        "addedAt": min(history["added"], key=version_key) if history and history["added"] else None,
        "changedAt": sorted(set(history["changed"]), key=version_key) if history else [],
        "tests": {
            "ctest": sorted(refs["ctest"]),
            "scripts": sorted(refs["scripts"]),
            "options": sorted(refs["options"]),
            "automated": automated_ids,
            "manual": manual_ids,
        },
        "hardware": {"tags": tags, "tagsSource": tag_source, "needs": needs},
        "owner": (override.get("owner") or "").strip() if override else "",
        "blocksRelease": bool(override and override.get("blocksRelease")),
        "evidence": {
            "version": version,
            "versionSource": source,
            "date": dates.get(version) if version else None,
            "references": docs,
            "automatedResults": automated,
            "hardwareResults": hardware,
            "confirmedBy": confirmed_by,
        },
        "findings": findings,
    }
    return entry, errors


def release_blockers(issues, rules, gates_listed, newest_hardware):
    blockers = []
    for entry in issues:
        number = entry["number"]
        label = entry["id"]
        if entry["status"] in rules["blockingStatuses"]:
            blockers.append({"rule": "R1", "ki": number, "text": "%s has the status %s" % (label, STATUS_LABELS[entry["status"]]) + ((": " + entry["statusReason"]) if entry["statusReason"] else "")})
        if number in rules["requireConfirmed"] and entry["status"] != "confirmed":
            blockers.append({"rule": "R2", "ki": number, "text": "%s must be confirmed before a release and is %s" % (label, STATUS_LABELS[entry["status"]])})
        if rules["blockOnFailedHardware"] and entry["evidence"]["hardwareResults"]["withFailed"]:
            blockers.append({"rule": "R3", "ki": number, "text": "%s is linked to a hardware test whose newest result failed" % label})
        if entry["blocksRelease"] and entry["status"] != "confirmed":
            blockers.append({"rule": "R4", "ki": number, "text": "%s is marked as blocking a release and is %s" % (label, STATUS_LABELS[entry["status"]])})
        if rules["blockOnUnrunHardwareGate"]:
            unrun = sorted(test_id for test_id in entry["tests"]["manual"] if test_id in gates_listed and newest_hardware.get(test_id) != "passed")
            if unrun:
                blockers.append({"rule": "R5", "ki": number, "text": "%s is linked to the hardware gate %s, which has no passed hardware result" % (label, ", ".join(unrun))})
    return sorted(blockers, key=lambda item: (item["rule"], item["ki"]))


def gap_ranges(numbers):
    gaps = []
    if not numbers:
        return gaps
    expected = 1
    for number in sorted(numbers):
        if number > expected:
            gaps.append(str(expected) if number - 1 == expected else "%d-%d" % (expected, number - 1))
        expected = number + 1
    return gaps


def analyze(root=ROOT):
    errors = []
    if not exists(root, KNOWN_ISSUES):
        return None, ["%s does not exist" % KNOWN_ISSUES]
    for path in ("CMakeLists.txt", "src/main.cpp", "tests/hardware/matrix.json", "tests/hardware/results.json"):
        if not exists(root, path):
            return None, ["%s does not exist, so the tests of the entries cannot be checked" % path]
    text = read_text(root, KNOWN_ISSUES)
    document = parse_document(text)
    errors += document["errors"]
    loaded = {}
    for path in ("tests/hardware/matrix.json", "tests/hardware/results.json", "tests/hardware/gates.json"):
        if not exists(root, path):
            loaded[path] = {}
            continue
        try:
            loaded[path] = load_json(root, path)
        except ValueError as error:
            return None, ["%s is not valid JSON: %s" % (path, error)]
    matrix, results, gates = loaded["tests/hardware/matrix.json"], loaded["tests/hardware/results.json"], loaded["tests/hardware/gates.json"]
    context = Context(root, matrix, results, gates)
    numbers = {issue["number"] for issue in document["issues"]}
    overrides, rules = {}, dict(DEFAULT_RULES)
    if exists(root, OVERRIDES):
        try:
            overrides, rules, problems = validate_overrides(load_json(root, OVERRIDES), numbers, context)
        except ValueError as error:
            problems = ["%s is not valid JSON: %s" % (OVERRIDES, error)]
        errors += problems
    history = parse_history(document["preamble"])
    page = page_version(text)
    dates = changelog_dates(root)
    issues = []
    for issue in sorted(document["issues"], key=lambda item: (item["number"], item["line"])):
        entry, problems = build_issue(issue, history.get(issue["number"]), page, dates, context, overrides.get(issue["number"]))
        issues.append(entry)
        errors += problems
    newest = {test: item.get("outcome") for test, item in newest_result({tid for tid, (_, kind) in context.tests.items() if kind == "manual"}, context.valid_results, "hardware").items()}
    blockers = release_blockers(issues, rules, context.hardware_gates, newest)
    counts = {status: sum(1 for entry in issues if entry["status"] == status) for status in STATUSES}
    unique = {entry["number"] for entry in issues}
    matrix_doc = {
        "schema": SCHEMA,
        "schemaVersion": SCHEMA_VERSION,
        "source": KNOWN_ISSUES,
        "pageCheckedAtVersion": page,
        "counts": {
            "total": len(issues),
            "byStatus": counts,
            "withoutTest": sum(1 for entry in issues if not (entry["tests"]["ctest"] or entry["tests"]["scripts"] or entry["tests"]["options"] or entry["tests"]["automated"] or entry["tests"]["manual"])),
            "withoutOwner": sum(1 for entry in issues if not entry["owner"]),
            "needHardware": sum(1 for entry in issues if entry["hardware"]["tags"] or entry["hardware"]["needs"]),
            "warnings": sum(1 for entry in issues for finding in entry["findings"] if finding["level"] == "warning"),
        },
        "numbersNotInUse": gap_ranges(unique),
        "releaseRules": {"proposal": True, "rules": rules, "blockers": blockers},
        "issues": issues,
    }
    return matrix_doc, errors


def warning_lines(matrix):
    lines = []
    for entry in matrix["issues"]:
        for finding in entry["findings"]:
            if finding["level"] == "warning":
                lines.append((entry["id"], finding["code"], finding["text"]))
    return lines


def cell(text):
    return str(text).replace("|", "/").replace("\n", " ")


def shorten(text, limit=110):
    text = " ".join(text.split())
    if len(text) <= limit:
        return text
    cut = text[:limit].rsplit(" ", 1)[0]
    return cut + " ..."


def listing(items, shown=4):
    if not items:
        return ""
    head = ", ".join(items[:shown])
    return head + (" (+%d)" % (len(items) - shown) if len(items) > shown else "")


def tests_cell(entry):
    tests = entry["tests"]
    parts = []
    if tests["ctest"]:
        parts.append("ctest " + listing(tests["ctest"]))
    if tests["scripts"]:
        parts.append("script " + listing([os.path.basename(path) for path in tests["scripts"]]))
    if tests["options"]:
        parts.append("option " + listing(tests["options"]))
    if tests["manual"]:
        parts.append("manual " + listing(tests["manual"], 6))
    return "; ".join(parts) if parts else "none"


def evidence_cell(entry):
    evidence = entry["evidence"]
    parts = []
    if evidence["version"]:
        parts.append("%s%s" % (evidence["version"], (", " + evidence["date"]) if evidence["date"] else ""))
    if evidence["references"]:
        parts.append(listing(evidence["references"], 3))
    runs = evidence["automatedResults"]
    if runs["tests"]:
        parts.append("automated %d of %d tests have a result" % (runs["withPassed"] + runs["withFailed"], runs["tests"]))
    if evidence["confirmedBy"]:
        parts.append("confirmed %s" % evidence["confirmedBy"]["date"])
    return "; ".join(parts) if parts else "none recorded"


def hardware_cell(entry):
    tags = entry["hardware"]["tags"]
    return ", ".join(tags) if tags else "none found"


def render_block(matrix):
    counts = matrix["counts"]
    lines = []
    lines.append("%d known issues, the numbers are read from `docs/KNOWN_ISSUES.md` when this table is made." % counts["total"])
    lines.append("")
    lines.append("| Status | Entries |")
    lines.append("| --- | ---: |")
    for status in STATUSES:
        lines.append("| %s | %d |" % (STATUS_LABELS[status], counts["byStatus"][status]))
    lines.append("")
    lines.append("Without any test: %d. Without an owner: %d. With a hardware or software environment named as never tried: %d. Warnings: %d." % (counts["withoutTest"], counts["withoutOwner"], counts["needHardware"], counts["warnings"]))
    lines.append("")
    gaps = matrix["numbersNotInUse"]
    lines.append("Numbers not in use: %s." % (", ".join(gaps) if gaps else "none"))
    lines.append("")
    lines.append("| KI | Title | Status | Tests | Hardware | Owner | Evidence |")
    lines.append("| --- | --- | --- | --- | --- | --- | --- |")
    for entry in matrix["issues"]:
        lines.append("| %s | %s | %s | %s | %s | %s | %s |" % (entry["id"], cell(shorten(entry["title"])), STATUS_LABELS[entry["status"]], cell(tests_cell(entry)), cell(hardware_cell(entry)), cell(entry["owner"]) or "", cell(evidence_cell(entry))))
    lines.append("")
    warnings = warning_lines(matrix)
    lines.append("### Warnings")
    lines.append("")
    if warnings:
        for ident, code, text in warnings:
            lines.append("- %s (%s): %s" % (ident, code, cell(text)))
    else:
        lines.append("None.")
    lines.append("")
    lines.append("### Release blockers under the proposed rules")
    lines.append("")
    rules = matrix["releaseRules"]["rules"]
    lines.append("Rules in effect: blocking statuses %s; must be confirmed %s; a failed hardware result blocks: %s; a hardware gate without a passed result blocks: %s." % (
        ", ".join(STATUS_LABELS[item] for item in rules["blockingStatuses"]) or "none",
        ", ".join("KI-%d" % item for item in rules["requireConfirmed"]) or "none",
        "yes" if rules["blockOnFailedHardware"] else "no",
        "yes" if rules["blockOnUnrunHardwareGate"] else "no"))
    lines.append("")
    blockers = matrix["releaseRules"]["blockers"]
    if blockers:
        lines.append("| Rule | Entry | Reason |")
        lines.append("| --- | --- | --- |")
        for item in blockers:
            lines.append("| %s | KI-%d | %s |" % (item["rule"], item["ki"], cell(item["text"])))
    else:
        lines.append("No entry would block a release under these rules today.")
    lines.append("")
    return "\n".join(lines)


def render_json(matrix):
    return json.dumps(matrix, indent=2, ensure_ascii=False) + "\n"


def doc_with_block(existing, block):
    if START not in existing or END not in existing:
        return None
    head, rest = existing.split(START, 1)
    tail = rest.split(END, 1)[1]
    return head + START + "\n" + block + "\n" + END + tail


def normal(text):
    return text.replace("\r\n", "\n")


def stale_problems(root, matrix):
    problems = []
    path = os.path.join(root, OUTPUT_JSON)
    if not os.path.exists(path):
        problems.append("%s does not exist; run python3 scripts/ki_matrix.py --write" % OUTPUT_JSON)
    else:
        with open(path, encoding="utf-8") as handle:
            if normal(handle.read()) != render_json(matrix):
                problems.append("%s is out of date; run python3 scripts/ki_matrix.py --write" % OUTPUT_JSON)
    path = os.path.join(root, OUTPUT_DOC)
    if not os.path.exists(path):
        problems.append("%s does not exist" % OUTPUT_DOC)
    else:
        with open(path, encoding="utf-8") as handle:
            existing = normal(handle.read())
        wanted = doc_with_block(existing, render_block(matrix))
        if wanted is None:
            problems.append("%s has no ki-matrix markers" % OUTPUT_DOC)
        elif wanted != existing:
            problems.append("the table in %s is out of date; run python3 scripts/ki_matrix.py --write" % OUTPUT_DOC)
    return problems


def write_outputs(root, matrix):
    with open(os.path.join(root, OUTPUT_JSON), "w", encoding="utf-8", newline="\n") as handle:
        handle.write(render_json(matrix))
    path = os.path.join(root, OUTPUT_DOC)
    if os.path.exists(path):
        with open(path, encoding="utf-8") as handle:
            existing = normal(handle.read())
        wanted = doc_with_block(existing, render_block(matrix))
        if wanted is not None:
            with open(path, "w", encoding="utf-8", newline="\n") as handle:
                handle.write(wanted)


def summary_line(matrix):
    counts = matrix["counts"]
    parts = ", ".join("%s %d" % (STATUS_LABELS[status], counts["byStatus"][status]) for status in STATUSES)
    return "known issue matrix: %d entries (%s), %d without a test, %d warnings" % (counts["total"], parts, counts["withoutTest"], counts["warnings"])


def annotations(matrix):
    lines = []
    for ident, code, text in warning_lines(matrix):
        lines.append("::warning title=%s %s::%s" % (ident, code, text.replace("\n", " ")))
    return lines


def run(root=ROOT, write=False, check=True):
    matrix, errors = analyze(root)
    if matrix is None:
        return None, errors
    if write and not errors:
        write_outputs(root, matrix)
    if check and not errors:
        errors += stale_problems(root, matrix)
    return matrix, errors


def main(argv=None):
    parser = argparse.ArgumentParser(description="Reads docs/KNOWN_ISSUES.md and writes the matrix of known issues, tests, hardware, owners and evidence")
    parser.add_argument("--root", default=ROOT)
    parser.add_argument("--write", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--annotate", action="store_true")
    parser.add_argument("--blockers", action="store_true")
    args = parser.parse_args(sys.argv[1:] if argv is None else argv)
    matrix, errors = run(args.root, write=args.write, check=args.check or args.write)
    for error in errors:
        print("error: " + error)
    if matrix is None:
        return 1
    print(summary_line(matrix))
    for ident, code, text in warning_lines(matrix):
        print("warning: %s: %s" % (ident, text))
    if args.annotate:
        for line in annotations(matrix):
            print(line)
    if args.blockers:
        for item in matrix["releaseRules"]["blockers"]:
            print("blocker (proposal, %s): %s" % (item["rule"], item["text"]))
        if not matrix["releaseRules"]["blockers"]:
            print("no release blocker under the proposed rules")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
