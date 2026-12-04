import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import check_test_matrix as matrix_check

SCHEMA = "nyrexvj-release-evidence"
SCHEMA_VERSION = 1
PASSED = "passed"
FAILED = "failed"
NOT_RUN = "not run"
SOFTWARE_CLASSES = ("software-gl",)
VIRTUAL_CLASSES = ("virtual-gpu",)
PROGRAM_RUN_STATUSES = ("passed", "failed", "no-context")
RUN_LABELS = {"windows": "Program started on Windows (smoke run of NyrexVJ.exe)", "linux": "Program started on Linux (smoke run)"}
NO_CONTEXT_TEXT = "no OpenGL 3.3 core context could be created on the runner, so nothing was judged. This is not a pass."
BANNERS = {
    "software": "Software OpenGL only. These are automated runs on a software renderer. They are **not** a validation on a real graphics card, a projector, a driver or VRChat running next to the program.",
    "virtual": "A virtual GPU only. These are automated runs. They are **not** a validation on a real graphics card, a projector, a driver or VRChat running next to the program.",
    "reported": "An automated run reported a renderer that is not a known software or virtual one. That is still not hardware evidence: a hardware gate counts only with a recorded test and a named tester in tests/hardware/results.json.",
    "unknown": "No run report was given, so the renderer class of the automated runs is unknown. Nothing here is hardware evidence.",
}


def load_json(path):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


def read_version(root):
    try:
        with open(os.path.join(root, "CMakeLists.txt"), encoding="utf-8") as handle:
            found = re.search(r"project\(NyrexVJ VERSION (\d+\.\d+\.\d+)", handle.read())
    except OSError:
        return "unknown"
    return found.group(1) if found else "unknown"


def evidence_list(value):
    items = matrix_check.evidence_items(value)
    return items if items else []


def hardware_gate_problems(gates, matrix):
    listed = gates.get("hardwareGates") if isinstance(gates, dict) else None
    if not isinstance(listed, list) or not listed:
        return ["gates.json has no list hardwareGates"]
    problems = []
    manual = {test_id for test_id, (_, kind) in matrix_check.tests_of(matrix).items() if kind == "manual"}
    seen = set()
    for item in listed:
        if not isinstance(item, str) or not item.strip():
            problems.append("hardwareGates holds an entry that is not a test id: %r" % (item,))
            continue
        if item in seen:
            problems.append("hardwareGates names %s twice" % item)
        seen.add(item)
        if item not in manual:
            problems.append("hardwareGates names %s, which is not a manual test in matrix.json" % item)
    return problems


def invalid_results(matrix, results, root):
    found = {}
    for text in matrix_check.check_results(matrix, results, root):
        match = re.match(r"result (\d+): (.*)$", text)
        if match:
            found.setdefault(int(match.group(1)) - 1, []).append(match.group(2))
        else:
            found.setdefault(-1, []).append(text)
    return found


def title_of(matrix, test_id):
    for area in matrix.get("areas", []):
        for test in area.get("manual", []):
            if test.get("id") == test_id:
                return area.get("id", ""), test.get("title", "")
    return "", ""


def newest_first(entries):
    return sorted(entries, key=lambda entry: (str(entry["item"].get("date", "")), 1 if entry["item"].get("outcome") == "failed" else 0, entry["index"]), reverse=True)


def describe(item, version):
    build = str(item.get("build", "")).strip()
    return {
        "date": item.get("date"),
        "build": build,
        "currentBuild": bool(build) and build.split()[0] == version,
        "tester": item.get("tester"),
        "platform": item.get("platform"),
        "gpu": item.get("gpu"),
        "evidence": evidence_list(item.get("evidence")),
        "notes": item.get("notes"),
    }


def evaluate_gates(matrix, results, gates, root, version):
    problems = hardware_gate_problems(gates, matrix)
    rejected = invalid_results(matrix, results, root)
    for index, texts in sorted(rejected.items()):
        for text in texts:
            problems.append(("result %d: %s" % (index + 1, text)) if index >= 0 else text)
    recorded = results.get("results", []) if isinstance(results, dict) else []
    listed = [item for item in (gates.get("hardwareGates") if isinstance(gates, dict) else []) or [] if isinstance(item, str)]
    records = []
    for test_id in listed:
        area, title = title_of(matrix, test_id)
        valid = [{"index": index, "item": item} for index, item in enumerate(recorded) if isinstance(item, dict) and item.get("test") == test_id and item.get("state") == "hardware" and index not in rejected]
        refused = [{"index": index + 1, "problems": rejected[index]} for index, item in enumerate(recorded) if isinstance(item, dict) and item.get("test") == test_id and index in rejected]
        ordered = newest_first(valid)
        failures = [describe(entry["item"], version) for entry in ordered if entry["item"].get("outcome") == "failed"]
        passes = [entry for entry in ordered if entry["item"].get("outcome") == "passed"]
        if not ordered:
            status = NOT_RUN
            latest = None
        elif ordered[0]["item"].get("outcome") == "failed":
            status = FAILED
            latest = describe(ordered[0]["item"], version)
        else:
            status = PASSED
            latest = describe(ordered[0]["item"], version)
        records.append({"id": test_id, "area": area, "title": title, "status": status, "latest": latest, "passedResults": len(passes), "failedResults": len(failures), "failures": failures, "rejected": refused})
    return records, problems


def read_run(path, kind):
    if not path or not os.path.isfile(path):
        return {"status": NOT_RUN, "reason": "no report was found", "class": None, "path": path or None}
    try:
        report = load_json(path)
    except (OSError, ValueError):
        return {"status": "unreadable", "reason": "the report is cut off or not valid JSON", "class": None, "path": path}
    if not isinstance(report, dict):
        return {"status": "unreadable", "reason": "the report is not a JSON object", "class": None, "path": path}
    if kind == "smoke":
        if report.get("schema") != "nyrexvj-smoke-report":
            return {"status": "unreadable", "reason": "the file is not a smoke report", "class": None, "path": path}
        status = report.get("status")
        finished = report.get("finished") is True
        if not finished or status not in PROGRAM_RUN_STATUSES:
            return {"status": "incomplete", "reason": "the run did not finish its report", "class": report.get("renderer_class"), "path": path}
        return {"status": status, "reason": NO_CONTEXT_TEXT if status == "no-context" else "", "class": report.get("renderer_class"), "renderer": report.get("renderer"), "path": path}
    results = report.get("results")
    if not isinstance(results, list) or "class" not in report:
        return {"status": "unreadable", "reason": "the file is not a gate result", "class": None, "path": path}
    failing = [item.get("gate") for item in results if isinstance(item, dict) and item.get("status") == "fail"]
    return {"status": FAILED if failing else PASSED, "reason": ("gates failed: " + ", ".join(str(item) for item in failing)) if failing else "", "class": report.get("class"), "profile": report.get("profile"), "path": path}


def class_summary(classes):
    present = sorted({item for item in classes if isinstance(item, str) and item})
    if not present:
        return "unknown", "unknown"
    names = ", ".join(present)
    if any(item not in SOFTWARE_CLASSES + VIRTUAL_CLASSES for item in present):
        return names, "reported"
    if all(item in VIRTUAL_CLASSES for item in present):
        return names, "virtual"
    return names, "software"


def build_evidence(root, jobs, smoke, gate_reports, version=None, commit=""):
    matrix = matrix_check.load(os.path.join(root, "tests", "hardware", "matrix.json"))
    results = matrix_check.load(os.path.join(root, "tests", "hardware", "results.json"))
    gates = matrix_check.load(os.path.join(root, "tests", "hardware", "gates.json"))
    version = version or read_version(root)
    records, problems = evaluate_gates(matrix, results, gates, root, version)
    runs = {label: read_run(path, "smoke") for label, path in smoke}
    soaks = {label: read_run(path, "gate") for label, path in gate_reports}
    names, key = class_summary([item.get("class") for item in list(runs.values()) + list(soaks.values()) if item["status"] not in (NOT_RUN, "unreadable", "no-context") and item.get("class") != "unknown"])
    totals = {PASSED: 0, FAILED: 0, NOT_RUN: 0}
    for record in records:
        totals[record["status"]] += 1
    return {
        "schema": SCHEMA,
        "schemaVersion": SCHEMA_VERSION,
        "build": {"version": version, "commit": commit},
        "class": names,
        "banner": BANNERS[key],
        "limits": gates.get("status") if isinstance(gates.get("status"), str) else "",
        "jobs": dict(jobs),
        "programRuns": runs,
        "gateRuns": soaks,
        "hardwareGates": records,
        "totals": {"passed": totals[PASSED], "failed": totals[FAILED], "notRun": totals[NOT_RUN], "gates": len(records)},
        "problems": problems,
    }


def gate_detail(record):
    latest = record["latest"]
    if latest is None:
        refused = ", %d recorded result%s refused" % (len(record["rejected"]), "" if len(record["rejected"]) == 1 else "s") if record["rejected"] else ""
        return "no hardware run is recorded" + refused
    parts = [str(latest["date"]), "build " + (latest["build"] or "unknown")]
    if not latest["currentBuild"]:
        parts[-1] += " (not this build)"
    parts.append("tester %s" % latest["tester"])
    parts.append("%s, %s" % (latest["gpu"], latest["platform"]))
    parts.append("evidence: " + ", ".join(latest["evidence"]))
    text = "; ".join(parts)
    if record["status"] == PASSED and record["failedResults"]:
        text += "; %d earlier failure%s recorded" % (record["failedResults"], "" if record["failedResults"] == 1 else "s")
    if record["status"] == FAILED and record["passedResults"]:
        text += "; %d earlier pass%s recorded" % (record["passedResults"], "" if record["passedResults"] == 1 else "es")
    if record["rejected"]:
        text += "; %d result%s refused" % (len(record["rejected"]), "" if len(record["rejected"]) == 1 else "s")
    return text


def run_text(run):
    text = run["status"]
    if run.get("class"):
        text += " (" + run["class"] + ")"
    if run.get("reason"):
        text += ": " + run["reason"]
    return text


def render_text(evidence):
    totals = evidence["totals"]
    lines = ["Release evidence for build %s%s" % (evidence["build"]["version"], (", commit " + evidence["build"]["commit"][:12]) if evidence["build"]["commit"] else "")]
    lines.append("Evidence class of the automated runs: %s. %s" % (evidence["class"], evidence["banner"].replace("**", "")))
    if evidence["limits"]:
        lines.append("Limits: %s" % evidence["limits"])
    if evidence["jobs"]:
        lines.append("Jobs: " + ", ".join("%s %s" % (name, result or "not run") for name, result in sorted(evidence["jobs"].items())))
    for label, run in sorted(evidence["programRuns"].items()):
        lines.append("%s: %s" % (RUN_LABELS.get(label, label), run_text(run)))
    for label, run in sorted(evidence["gateRuns"].items()):
        lines.append("Soak run %s through the release gate: %s" % (label, run_text(run)))
    lines.append("Hardware gates: %d passed, %d failed, %d not run (of %d)" % (totals["passed"], totals["failed"], totals["notRun"], totals["gates"]))
    for record in evidence["hardwareGates"]:
        lines.append("  %-9s %-8s %s | %s" % (record["id"], record["status"].upper() if record["status"] != NOT_RUN else NOT_RUN, record["title"], gate_detail(record)))
    for problem in evidence["problems"]:
        lines.append("PROBLEM: %s" % problem)
    return "\n".join(lines)


def cell(text):
    return str(text).replace("|", "/").replace("\n", " ")


def render_markdown(evidence, brief=False):
    totals = evidence["totals"]
    lines = ["### Test evidence of this build", "", "> %s" % evidence["banner"], ""]
    lines.append("Build `%s`%s, renderer class of the automated runs `%s`" % (evidence["build"]["version"], (", commit `" + evidence["build"]["commit"][:12] + "`") if evidence["build"]["commit"] else "", evidence["class"]))
    lines.append("")
    rows = []
    for name, result in sorted(evidence["jobs"].items()):
        rows.append(("Job %s" % name, result or "not run"))
    for label, run in sorted(evidence["programRuns"].items()):
        rows.append((RUN_LABELS.get(label, label), run_text(run)))
    for label, run in sorted(evidence["gateRuns"].items()):
        rows.append(("Soak run %s through the release gate" % label, run_text(run)))
    if not brief:
        rows.append(("Hardware gates", "%d passed, %d failed, %d not run (of %d)" % (totals["passed"], totals["failed"], totals["notRun"], totals["gates"])))
    if rows:
        lines += ["| Check | Result |", "| --- | --- |"]
        lines += ["| %s | %s |" % (cell(name), cell(result)) for name, result in rows]
        lines.append("")
    if not brief:
        lines += ["| Hardware gate | Result | Detail |", "| --- | --- | --- |"]
        for record in evidence["hardwareGates"]:
            lines.append("| %s %s | %s | %s |" % (record["id"], cell(record["title"]), record["status"], cell(gate_detail(record))))
        lines.append("")
        if evidence["limits"]:
            lines += ["Limits: %s" % evidence["limits"], ""]
    if evidence["problems"]:
        lines.append("Problems in the evidence files:")
        lines += ["- %s" % cell(problem) for problem in evidence["problems"]]
        lines.append("")
    return "\n".join(lines)


def annotations(evidence):
    lines = []
    for label, run in sorted(evidence["programRuns"].items()):
        if run["status"] != PASSED:
            lines.append("::warning title=%s::%s" % (RUN_LABELS.get(label, label), run_text(run).replace("\n", " ")))
    for label, run in sorted(evidence["gateRuns"].items()):
        if run["status"] not in (PASSED,):
            lines.append("::warning title=Soak run %s::%s" % (label, run_text(run).replace("\n", " ")))
    return lines


def split_pair(text, parser, name):
    if "=" not in text:
        parser.error("%s needs NAME=VALUE" % name)
    label, value = text.split("=", 1)
    if not label.strip():
        parser.error("%s needs a name before the =" % name)
    return label.strip(), value.strip()


def main(argv=None):
    parser = argparse.ArgumentParser(description="Lists which release gates have evidence, which failed and which were not run")
    parser.add_argument("--root", default=ROOT)
    parser.add_argument("--version", default="")
    parser.add_argument("--commit", default=os.environ.get("GITHUB_SHA", ""))
    parser.add_argument("--job", action="append", default=[])
    parser.add_argument("--smoke", action="append", default=[])
    parser.add_argument("--gate-report", action="append", default=[])
    parser.add_argument("--json", default="")
    parser.add_argument("--markdown", default="")
    parser.add_argument("--summary", default="")
    parser.add_argument("--brief", action="store_true")
    parser.add_argument("--annotate", action="store_true")
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--fail-on-failed", action="store_true")
    args = parser.parse_args(sys.argv[1:] if argv is None else argv)
    jobs = [split_pair(item, parser, "--job") for item in args.job]
    smoke = [split_pair(item, parser, "--smoke") for item in args.smoke]
    reports = [split_pair(item, parser, "--gate-report") for item in args.gate_report]
    try:
        evidence = build_evidence(args.root, jobs, smoke, reports, args.version or None, args.commit)
    except (OSError, ValueError, KeyError, TypeError) as error:
        print("cannot read the evidence files: %s" % error)
        return 2
    if args.check:
        for problem in evidence["problems"]:
            print(problem)
        if evidence["problems"]:
            return 1
        totals = evidence["totals"]
        print("release evidence inputs ok: %d hardware gates (%d passed, %d failed, %d not run)" % (totals["gates"], totals["passed"], totals["failed"], totals["notRun"]))
        return 0
    print(render_text(evidence))
    if args.annotate:
        for line in annotations(evidence):
            print(line)
    if args.json:
        with open(args.json, "w", encoding="utf-8", newline="\n") as handle:
            json.dump(evidence, handle, indent=2)
            handle.write("\n")
    markdown = render_markdown(evidence, args.brief)
    for path, mode in ((args.markdown, "w"), (args.summary, "a")):
        if path:
            with open(path, mode, encoding="utf-8", newline="\n") as handle:
                handle.write(markdown)
    if evidence["problems"]:
        return 1
    if args.fail_on_failed and evidence["totals"]["failed"]:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
