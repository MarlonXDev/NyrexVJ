import argparse
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GATES = os.path.join(ROOT, "tests", "hardware", "gates.json")
SCHEMA = "nyrexvj-run-report"
SCHEMA_VERSION = 1
CLASSES = {"software-gl": "software", "virtual-gpu": "software", "gpu-reported": "gpu"}
GROWTH_KEYS = ["rss", "gpuEstimate", "threads", "handles"]
PICTURE = {
    "enabled": "picture.enabled",
    "collected": "picture.probe.collected",
    "samples": "picture.samples",
    "blackAlarms": "picture.blackAlarms",
    "freezeAlarms": "picture.freezeAlarms",
    "watchdogAlarms": "picture.watchdogAlarms",
    "longestBlack": "picture.longestBlackSeconds",
    "longestFreeze": "picture.longestFreezeSeconds",
    "recoveryMax": "picture.recoverySecondsMax",
    "costP99": "picture.probe.costMs.p99",
    "injected": "picture.injected",
    "events": "picture.events",
    "ok": "pictureOk",
}
PICTURE_LIMITS = [
    ("blackAlarms", "maxBlackAlarms", "alarms for an unexplained black picture"),
    ("freezeAlarms", "maxFreezeAlarms", "alarms for a frozen picture"),
    ("watchdogAlarms", "maxWatchdogAlarms", "alarms of the watchdog during a stall"),
    ("longestBlack", "maxLongestBlackSeconds", "longest unexplained black phase"),
    ("longestFreeze", "maxLongestFreezeSeconds", "longest frozen phase"),
    ("recoveryMax", "maxRecoverySeconds", "longest time until the picture came back"),
    ("costP99", "maxProbeCostP99Ms", "cost of the picture watch, P99"),
]
LIMITS_UNSTATED = "The gates file does not say whether its limits are proposals or decided."
COMPARE_KEYS = [
    ("class", "the renderer class", lambda r: dig(r, "conditions.graphics.validationClass")),
    ("renderer", "the renderer (graphics card name)", lambda r: renderer_name(r)),
    ("resolution", "the resolution", lambda r: (dig(r, "conditions.resolution.width"), dig(r, "conditions.resolution.height"))),
    ("targetFps", "the target frame rate", lambda r: first_number(dig(r, "conditions.targetFps"), r.get("targetFps"))),
    ("scenario", "the scenario", lambda r: dig(r, "conditions.scenario")),
    ("clips", "the clips", lambda r: sorted(str(item) for item in dig(r, "conditions.clips")) if isinstance(dig(r, "conditions.clips"), list) else None),
    ("effects", "the effects", lambda r: sorted(str(item) for item in dig(r, "conditions.effects")) if isinstance(dig(r, "conditions.effects"), list) else None),
]
MACHINE_KEYS = [
    ("build", "build", "conditions.build.version"),
    ("renderer", "renderer", "conditions.graphics.renderer"),
    ("driver", "driver", "conditions.graphics.driver"),
    ("os", "operating system", "conditions.system.os"),
    ("cpu", "processor", "conditions.system.cpu"),
]
BASELINE_METRICS = [
    ("workP50", "work time P50", "ms", lambda r: dig(r, "workMs.p50"), "lower", "workP50IncreaseFraction", "relative"),
    ("workP95", "work time P95", "ms", lambda r: dig(r, "workMs.p95"), "lower", "workP95IncreaseFraction", "relative"),
    ("workP99", "work time P99", "ms", lambda r: dig(r, "workMs.p99"), "lower", "workP99IncreaseFraction", "relative"),
    ("workMax", "longest work time", "ms", lambda r: dig(r, "workMs.max"), "lower", None, None),
    ("achievedFps", "achieved frame rate", "fps", lambda r: r.get("achievedFps"), "higher", "achievedFpsDecreaseFraction", "relative"),
    ("overBudgetFraction", "share of frames over one period", "", lambda r: r.get("overBudgetFraction"), "lower", "overBudgetFractionIncrease", "absolute"),
    ("missedFraction", "share of missed frames", "", lambda r: missed_fraction(r), "lower", "missedFractionIncrease", "absolute"),
    ("worstIntervalMs", "longest gap between frames", "ms", lambda r: r.get("worstIntervalMs"), "lower", None, None),
    ("blackAlarms", "alarms for an unexplained black picture", "", lambda r: dig(r, PICTURE["blackAlarms"]), "lower", None, None),
    ("freezeAlarms", "alarms for a frozen picture", "", lambda r: dig(r, PICTURE["freezeAlarms"]), "lower", None, None),
    ("longestBlack", "longest unexplained black phase", "s", lambda r: dig(r, PICTURE["longestBlack"]), "lower", None, None),
    ("longestFreeze", "longest frozen phase", "s", lambda r: dig(r, PICTURE["longestFreeze"]), "lower", None, None),
    ("recoveryMax", "longest time until the picture came back", "s", lambda r: dig(r, PICTURE["recoveryMax"]), "lower", None, None),
    ("probeCostP99", "cost of the picture watch on the render thread, P99", "ms", lambda r: dig(r, PICTURE["costP99"]), "lower", None, None),
]
REQUIRED = [
    ("conditions.system.os", str),
    ("conditions.system.logicalCores", int),
    ("conditions.system.memoryBytes", int),
    ("conditions.build.version", str),
    ("conditions.build.configuration", str),
    ("conditions.graphics.renderer", str),
    ("conditions.graphics.driver", str),
    ("conditions.graphics.validationClass", str),
    ("conditions.resolution.width", int),
    ("conditions.resolution.height", int),
    ("conditions.durationSeconds", (int, float)),
    ("conditions.scenario", str),
    ("conditions.clips", list),
    ("conditions.effects", list),
]


def load_json(path):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


def dig(item, path):
    node = item
    for part in path.split("."):
        if not isinstance(node, dict) or part not in node:
            return None
        node = node[part]
    return node


def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def first_number(*values):
    for value in values:
        if is_number(value):
            return value
    return None


def missed_fraction(report):
    frames = report.get("frames")
    missed = report.get("missedFrames")
    if is_number(frames) and frames > 0 and is_number(missed):
        return missed / frames
    return None


def renderer_name(report):
    name = dig(report, "conditions.graphics.renderer")
    return name.strip() if isinstance(name, str) and name.strip() else None


def limits_text(gates):
    status = gates.get("status") if isinstance(gates, dict) else None
    return status if isinstance(status, str) and status.strip() else LIMITS_UNSTATED


class Result:
    def __init__(self, gate, status, text, value=None, limit=None):
        self.gate = gate
        self.status = status
        self.text = text
        self.value = value
        self.limit = limit

    def as_dict(self):
        return {"gate": self.gate, "status": self.status, "text": self.text, "value": self.value, "limit": self.limit}


def passed(gate, text, value=None, limit=None):
    return Result(gate, "pass", text, value, limit)


def failed(gate, text, value=None, limit=None):
    return Result(gate, "fail", text, value, limit)


def skipped(gate, text):
    return Result(gate, "skipped", text)


def check_format(report):
    problems = []
    if report.get("schema") != SCHEMA:
        problems.append("schema is not %s" % SCHEMA)
    if report.get("schemaVersion") != SCHEMA_VERSION:
        problems.append("schemaVersion is not %d" % SCHEMA_VERSION)
    for path, kind in REQUIRED:
        value = dig(report, path)
        if value is None:
            problems.append("%s is missing" % path)
        elif not isinstance(value, kind) or isinstance(value, bool):
            problems.append("%s has the wrong type" % path)
        elif isinstance(value, str) and not value.strip():
            problems.append("%s is empty" % path)
        elif isinstance(value, (int, float)) and path.endswith(("width", "height", "durationSeconds", "memoryBytes", "logicalCores")) and value <= 0:
            problems.append("%s must be above zero" % path)
    cls = dig(report, "conditions.graphics.validationClass")
    if isinstance(cls, str) and cls not in CLASSES:
        problems.append("validationClass %r is not one of %s" % (cls, ", ".join(sorted(CLASSES))))
    clips = dig(report, "conditions.clips")
    if isinstance(clips, list) and not clips:
        problems.append("conditions.clips is empty")
    if problems:
        return failed("G-FORMAT", "the report does not name its conditions: " + "; ".join(problems))
    return passed("G-FORMAT", "the report names system, build, graphics driver, resolution, clips, effects and duration")


def evaluate(report, gates, profile_name, exit_code=None):
    results = []
    profile = gates["profiles"][profile_name]
    results.append(check_format(report))
    cls = dig(report, "conditions.graphics.validationClass")
    if exit_code is not None:
        if exit_code == 0:
            results.append(passed("G-EXIT", "the program ended with exit code 0", exit_code, 0))
        else:
            results.append(failed("G-EXIT", "the program ended with exit code %d (a crash or a failed check)" % exit_code, exit_code, 0))
    else:
        results.append(skipped("G-EXIT", "no exit code was given (--exit-code)"))
    if report.get("finished") is True:
        results.append(passed("G-FINISHED", "the run reached its end and wrote the final report"))
    else:
        results.append(failed("G-FINISHED", "the report is not final: the run was cut off or crashed"))
    required = profile.get("requireClass")
    if required is None:
        results.append(passed("G-CLASS", "evidence class %s (%s)" % (cls, "automated, not hardware" if CLASSES.get(cls) == "software" else "real renderer reported, a person must still confirm the machine")))
    elif cls == required:
        results.append(passed("G-CLASS", "the renderer is %s, as the profile requires" % cls))
    else:
        results.append(failed("G-CLASS", "the profile %s needs a %s run, this one is %s: software OpenGL or a virtual GPU is never hardware evidence" % (profile_name, required, cls), cls, required))
    seconds = report.get("wallSeconds", dig(report, "conditions.durationSeconds"))
    minimum = profile["minSeconds"]
    if isinstance(seconds, (int, float)) and seconds >= minimum * 0.98:
        results.append(passed("G-DURATION", "the run lasted %.0f s" % seconds, seconds, minimum))
    else:
        results.append(failed("G-DURATION", "the run lasted %s s, the profile needs %d s" % (seconds, minimum), seconds, minimum))
    frames = report.get("frames", 0)
    results.append(passed("G-FRAMES", "%d frames were rendered" % frames, frames, 1) if isinstance(frames, int) and frames > 0 else failed("G-FRAMES", "no frame was rendered", frames, 1))
    errors = report.get("glErrors")
    results.append(passed("G-GLERROR", "no OpenGL error", errors, 0) if errors == 0 else failed("G-GLERROR", "OpenGL errors: %s" % errors, errors, 0))
    faults = report.get("playingFaultsMax", 0)
    results.append(passed("G-FAULTS", "no playing clip failed", faults, 0) if faults == 0 else failed("G-FAULTS", "%s playing clips failed at the same time" % faults, faults, 0))
    growth = report.get("growth") or {}
    if profile["judgeGrowth"]:
        judged = report.get("judged") is True
        if not judged:
            results.append(failed("G-GROWTH", "growth was not judged: the run is too short or a series is missing"))
        else:
            leaking = [key for key in GROWTH_KEYS if (growth.get(key) or {}).get("leak")]
            if leaking:
                details = ", ".join("%s +%.1f (limit %.1f)" % (key, growth[key]["growth"], growth[key]["limit"]) for key in leaking)
                results.append(failed("G-GROWTH", "growth above the limit: " + details, leaking))
            else:
                results.append(passed("G-GROWTH", "memory, graphics estimate, threads and handles stay within the limits"))
    else:
        results.append(skipped("G-GROWTH", "the profile %s does not judge growth (too short); the long profiles do" % profile_name))
    work = report.get("workMs") or {}
    interval = report.get("worstIntervalMs")
    fps = report.get("achievedFps")
    p50 = work.get("p50")
    p99 = work.get("p99")
    if profile["frameTimes"] == "sanity":
        limits = gates["sanity"]
        ok = isinstance(interval, (int, float)) and interval <= limits["maxWorstIntervalMs"]
        results.append(passed("G-STALL", "the longest gap between frames was %.0f ms" % interval, interval, limits["maxWorstIntervalMs"]) if ok else failed("G-STALL", "the longest gap between frames was %s ms" % interval, interval, limits["maxWorstIntervalMs"]))
        ratio = (p99 / p50) if isinstance(p50, (int, float)) and p50 > 0 and isinstance(p99, (int, float)) else None
        if ratio is not None and ratio <= limits["maxP99ToP50"]:
            results.append(passed("G-SPREAD", "P99 is %.1f times the median frame time" % ratio, ratio, limits["maxP99ToP50"]))
        else:
            results.append(failed("G-SPREAD", "P99 is %s times the median frame time" % ("%.1f" % ratio if ratio is not None else "unknown"), ratio, limits["maxP99ToP50"]))
        results.append(passed("G-PROGRESS", "%.2f frames a second were achieved" % fps, fps, limits["minAchievedFps"]) if isinstance(fps, (int, float)) and fps >= limits["minAchievedFps"] else failed("G-PROGRESS", "only %s frames a second were achieved" % fps, fps, limits["minAchievedFps"]))
        results.append(skipped("G-FRAMETIME", "performance limits are not applied to %s runs: a software renderer says nothing about a graphics card" % ("software" if CLASSES.get(cls) == "software" else "this class of")))
    else:
        limits = gates["performance"]
        target = report.get("targetFps")
        if not isinstance(target, (int, float)) or target <= 0:
            results.append(failed("G-FRAMETIME", "the target frame rate is unknown"))
        else:
            period = 1000.0 / target
            checks = [
                ("P95 work time", work.get("p95"), period * limits["p95PeriodFactor"], "max"),
                ("P99 work time", work.get("p99"), period * limits["p99PeriodFactor"], "max"),
                ("longest work time", work.get("max"), limits["maxWorkMs"], "max"),
                ("share of frames over one period", report.get("overBudgetFraction"), limits["maxOverBudgetFraction"], "max"),
                ("share of missed frames", (report.get("missedFrames", 0) / frames) if isinstance(frames, int) and frames > 0 else None, limits["maxMissedFraction"], "max"),
                ("achieved frame rate", fps, target * limits["minFpsFactor"], "min"),
            ]
            bad = []
            for name, value, limit, kind in checks:
                if not isinstance(value, (int, float)):
                    bad.append("%s is unknown" % name)
                elif kind == "max" and value > limit:
                    bad.append("%s %.3f above %.3f" % (name, value, limit))
                elif kind == "min" and value < limit:
                    bad.append("%s %.2f below %.2f" % (name, value, limit))
            results.append(failed("G-FRAMETIME", "frame times miss the limits: " + "; ".join(bad)) if bad else passed("G-FRAMETIME", "P95, P99, longest frame, frames over a period, missed frames and frame rate are inside the limits"))
        results.append(skipped("G-STALL", "covered by the performance limits"))
    results.append(evaluate_picture(report, gates, profile_name))
    return results


def picture_config(gates):
    config = gates.get("picture") if isinstance(gates, dict) else None
    return config if isinstance(config, dict) else {}


def picture_facts(report):
    parts = []
    for key, label, unit in (("blackAlarms", "black alarms", ""), ("freezeAlarms", "freeze alarms", ""), ("longestBlack", "longest black phase", " s"), ("longestFreeze", "longest freeze", " s"), ("recoveryMax", "longest recovery", " s"), ("costP99", "watch cost P99", " ms")):
        value = dig(report, PICTURE[key])
        parts.append("%s %s" % (label, ("%g%s" % (value, unit)) if is_number(value) else "unknown"))
    return ", ".join(parts)


def picture_problems(report, block, config):
    problems = []
    injected = dig(report, PICTURE["injected"])
    if isinstance(injected, list) and injected:
        problems.append("faults were injected into the run (%d), so it tests the watch and says nothing about the program" % len(injected))
    for key, limit_key, label in PICTURE_LIMITS:
        value = dig(report, PICTURE[key])
        limit = config.get(limit_key, 0 if key in ("blackAlarms", "freezeAlarms", "watchdogAlarms") else None)
        if not is_number(limit):
            continue
        if not is_number(value):
            problems.append("%s is missing" % label)
        elif value > limit:
            problems.append("%s %g above %g" % (label, value, limit))
    events = dig(report, PICTURE["events"])
    if isinstance(events, list):
        still_open = [item for item in events if isinstance(item, dict) and item.get("ended") == "open"]
        if still_open:
            problems.append("%d phase%s still open at the end of the run: the picture did not come back" % (len(still_open), "" if len(still_open) == 1 else "s"))
    if report.get("pictureOk") is False and not problems:
        problems.append("the program reports pictureOk false")
    return problems


def evaluate_picture(report, gates, profile_name):
    config = picture_config(gates)
    judge = profile_name in (config.get("judgeIn") or [])
    require = profile_name in (config.get("requireIn") or [])
    block = report.get("picture")
    if not isinstance(block, dict):
        text = "the report has no picture watch data (a program before the watch): a black or frozen picture would not have been noticed"
        return failed("G-PICTURE", text) if require else skipped("G-PICTURE", text)
    if block.get("enabled") is False:
        text = "the picture watch was switched off for this run (--soak-watch off): a black or frozen picture would not have been noticed"
        return failed("G-PICTURE", text) if require else skipped("G-PICTURE", text)
    minimum = config.get("minCollectedProbes", 1)
    collected = dig(report, PICTURE["collected"])
    if is_number(minimum) and (not is_number(collected) or collected < minimum):
        text = "the picture watch took %s samples, at least %g are needed for a judgement" % (("%g" % collected) if is_number(collected) else "no", minimum)
        return failed("G-PICTURE", text, collected, minimum) if (require or judge) else skipped("G-PICTURE", text)
    problems = picture_problems(report, block, config)
    facts = picture_facts(report)
    if not judge:
        suffix = "; it would fail: " + "; ".join(problems) if problems else ""
        return skipped("G-PICTURE", "shown, not judged in the profile %s: %s%s" % (profile_name, facts, suffix))
    if problems:
        return failed("G-PICTURE", "the picture was not as expected: " + "; ".join(problems) + " (" + facts + ")")
    return passed("G-PICTURE", "no unexplained black picture and no freeze: " + facts)


def evaluate_live(report, gates, profile_name):
    results = []
    profile = gates["profiles"][profile_name]
    if report.get("schema") != "nyrexvj-live-report":
        return [failed("L-FORMAT", "the live report has no schema nyrexvj-live-report")]
    conditions = report.get("conditions") or {}
    missing = [key for key in gates["live"]["requiredConditions"] if not str(conditions.get(key, "")).strip()]
    for key in ("system", "durationSeconds"):
        if not conditions.get(key):
            missing.append(key)
    results.append(failed("L-CONDITIONS", "the live report does not name: " + ", ".join(missing)) if missing else passed("L-CONDITIONS", "the live report names system, build, resolution, clips, effects and duration"))
    seconds = report.get("seconds", 0)
    results.append(passed("L-DURATION", "sampled for %.0f s" % seconds, seconds, profile["minSeconds"]) if seconds >= profile["minSeconds"] * 0.98 else failed("L-DURATION", "sampled for %s s, the profile needs %d s" % (seconds, profile["minSeconds"]), seconds, profile["minSeconds"]))
    for name, item in sorted(report.get("summary", {}).items()):
        if isinstance(item, dict) and "seen_running" in item:
            if not item["seen_running"]:
                results.append(failed("L-RUNNING-" + name, "%s was never seen running" % name))
                continue
            growth = item.get("rss_growth") or {}
            if growth.get("judged") and growth.get("leak"):
                results.append(failed("L-RSS-" + name, "%s memory grew by %.1f MiB (limit %.1f)" % (name, growth["growth"], growth["limit"])))
            elif growth.get("judged"):
                results.append(passed("L-RSS-" + name, "%s memory stays within its limit" % name))
            else:
                results.append(skipped("L-RSS-" + name, "%s memory growth was not judged (too short)" % name))
    cards = report.get("summary", {}).get("gpu_cards", {})
    for index, card in sorted(cards.items()):
        growth = card.get("vram_growth") or {}
        if growth.get("judged") and growth.get("leak"):
            results.append(failed("L-VRAM-" + index, "graphics memory of card %s grew by %.1f MiB (limit %.1f)" % (index, growth["growth"], growth["limit"])))
        elif growth.get("judged"):
            results.append(passed("L-VRAM-" + index, "graphics memory of card %s stays within its limit" % index))
    if report.get("gpu_mode") == "none":
        results.append(skipped("L-GPU", "no graphics card data was available from this system"))
    return results


def baseline_label(report):
    cls = dig(report, "conditions.graphics.validationClass") or "unknown"
    width = dig(report, "conditions.resolution.width")
    height = dig(report, "conditions.resolution.height")
    target = first_number(dig(report, "conditions.targetFps"), report.get("targetFps"))
    return "build %s, class %s, %sx%s, %s fps, scenario %s" % (dig(report, "conditions.build.version") or "unknown", cls, width, height, ("%g" % target) if target is not None else "unknown", dig(report, "conditions.scenario") or "unknown")


def comparability_reasons(report, baseline, any_renderer=False):
    reasons = []
    if not isinstance(baseline, dict) or baseline.get("schema") != SCHEMA:
        reasons.append("the baseline is not a run report (schema is not %s)" % SCHEMA)
    elif baseline.get("finished") is not True:
        reasons.append("the baseline run was cut off (the report is not final)")
    else:
        for key, label, getter in COMPARE_KEYS:
            if any_renderer and key == "renderer":
                continue
            mine = getter(report)
            theirs = getter(baseline)
            if mine is None or theirs is None or mine == (None, None) or theirs == (None, None):
                reasons.append("%s is missing in %s" % (label, "this run" if mine is None or mine == (None, None) else "the baseline"))
            elif mine != theirs:
                reasons.append("%s differs: baseline %s, this run %s" % (label, theirs, mine))
    return reasons


def build_key(report):
    version = dig(report, "conditions.build.version")
    parts = re.findall(r"\d+", version) if isinstance(version, str) else []
    return tuple(int(part) for part in parts) or (0,)


def baseline_problem(report):
    if not isinstance(report, dict) or report.get("schema") != SCHEMA:
        return "it is not a run report (schema is not %s)" % SCHEMA
    if report.get("finished") is not True:
        return "the run was cut off (the report is not final)"
    if dig(report, "conditions.graphics.validationClass") != "gpu-reported":
        return "the renderer class is not gpu-reported: a stored baseline must come from a real graphics card, software OpenGL is not a baseline (KI-61)"
    if renderer_name(report) is None:
        return "conditions.graphics.renderer is missing, so the card cannot be matched"
    return None


def find_baseline(directory, report, any_renderer=False):
    candidates = []
    notes = []
    for name in sorted(os.listdir(directory)):
        if not name.lower().endswith(".json"):
            continue
        path = os.path.join(directory, name)
        try:
            baseline = load_json(path)
        except (OSError, ValueError):
            notes.append("%s: not valid JSON" % name)
            continue
        reasons = comparability_reasons(report, baseline, any_renderer)
        if reasons:
            notes.append("%s: %s" % (name, reasons[0]))
            continue
        candidates.append((build_key(baseline), name, path))
    if not candidates:
        return None, notes
    candidates.sort()
    return candidates[-1][2], notes


def compare_baseline(report, baseline, gates, profile_name, any_renderer=False):
    reasons = comparability_reasons(report, baseline, any_renderer)
    comparison = {"comparable": not reasons, "reasons": reasons, "baseline": baseline_label(baseline) if isinstance(baseline, dict) else "unknown", "metrics": [], "machine": [], "judged": False, "limitsSet": False}
    if reasons:
        return comparison, [Result("B-COMPARE", "skipped", "not comparable: " + "; ".join(reasons))]
    for key, label, getter in MACHINE_KEYS:
        mine = dig(report, getter)
        theirs = dig(baseline, getter)
        if mine != theirs:
            comparison["machine"].append({"key": key, "label": label, "baseline": theirs, "current": mine})
    limits = gates.get("regression") if isinstance(gates, dict) and isinstance(gates.get("regression"), dict) else {}
    performance = (gates.get("profiles", {}).get(profile_name) or {}).get("frameTimes") == "performance"
    results = [Result("B-COMPARE", "pass", "the baseline is comparable (%s)" % comparison["baseline"])]
    for key, label, unit, getter, direction, limit_key, kind in BASELINE_METRICS:
        now = getter(report)
        before = getter(baseline)
        entry = {"key": key, "label": label, "unit": unit, "baseline": before, "current": now, "delta": None, "deltaFraction": None, "direction": "unknown"}
        if is_number(now) and is_number(before):
            entry["delta"] = now - before
            entry["deltaFraction"] = (now - before) / before if before else None
            if now == before:
                entry["direction"] = "same"
            elif (now < before) == (direction == "lower"):
                entry["direction"] = "better"
            else:
                entry["direction"] = "worse"
        comparison["metrics"].append(entry)
        if limit_key is None:
            continue
        limit = limits.get(limit_key)
        gate = "B-" + key.upper()
        if not is_number(limit):
            results.append(Result(gate, "skipped", "%s: no regression limit is set in gates.json (regression.%s is null), the difference is shown and not judged" % (label, limit_key)))
            continue
        comparison["limitsSet"] = True
        if not performance:
            results.append(Result(gate, "skipped", "%s: the profile %s does not judge frame times" % (label, profile_name)))
            continue
        comparison["judged"] = True
        if entry["delta"] is None:
            results.append(Result(gate, "fail", "%s: a value is missing in this run or in the baseline" % label, None, limit))
            continue
        if kind == "relative":
            if before == 0:
                results.append(Result(gate, "fail", "%s: the baseline value is zero, a relative change cannot be judged" % label, None, limit))
                continue
            change = entry["delta"] / before if direction == "lower" else -entry["delta"] / before
            text = "%s changed by %+.1f percent against the baseline (limit %.1f percent)" % (label, change * 100.0, limit * 100.0)
        else:
            change = entry["delta"]
            text = "%s changed by %+.4f against the baseline (limit %.4f)" % (label, change, limit)
        results.append(Result(gate, "pass" if change <= limit else "fail", text, change, limit))
    return comparison, results


def format_value(value, unit):
    if not is_number(value):
        return "unknown"
    text = ("%.4f" % value) if abs(value) < 1.0 and value != 0 else ("%.2f" % value)
    return text + (" " + unit if unit else "")


def comparison_lines(comparison):
    if comparison.get("notRun"):
        return ["Baseline: none found. The comparison was not run: %s" % "; ".join(comparison["reasons"])]
    lines = ["Baseline: %s" % comparison["baseline"]]
    if not comparison["comparable"]:
        lines.append("  NOT COMPARABLE: " + "; ".join(comparison["reasons"]))
        return lines
    for entry in comparison["metrics"]:
        change = "" if entry["delta"] is None else " (%+.2f%s)" % (entry["delta"], "" if entry["deltaFraction"] is None else ", %+.1f percent" % (entry["deltaFraction"] * 100.0))
        lines.append("  %-34s %s -> %s%s, %s" % (entry["label"], format_value(entry["baseline"], entry["unit"]), format_value(entry["current"], entry["unit"]), change, entry["direction"]))
    for item in comparison["machine"]:
        lines.append("  not checked for comparability, differs: %s: baseline %s, this run %s" % (item["label"], item["baseline"], item["current"]))
    if not comparison["limitsSet"]:
        lines.append("  Not judged: gates.json sets no regression limit (every value under regression is null). The differences are shown only.")
    return lines


def render(results, report, profile_name, gates=None, comparison=None):
    cls = dig(report, "conditions.graphics.validationClass") or "unknown"
    lines = []
    if CLASSES.get(cls) == "software":
        lines.append("Evidence class: %s. Automated evidence only. This is NOT a validation on a real graphics card or a projector." % cls)
    elif cls == "gpu-reported":
        lines.append("Evidence class: gpu-reported. The program saw a renderer that is not a software rasteriser. Hardware evidence also needs a named tester, the driver and the machine, recorded in tests/hardware/results.json.")
    else:
        lines.append("Evidence class: unknown. The report does not say which renderer produced it.")
    lines.append("Profile: %s" % profile_name)
    lines.append("Limits: %s" % limits_text(gates))
    if comparison is not None:
        lines += comparison_lines(comparison)
    for item in results:
        lines.append("%-8s %-14s %s" % (item.status.upper(), item.gate, item.text))
    failures = [item for item in results if item.status == "fail"]
    lines.append("Result: %s (%d passed, %d failed, %d skipped)" % ("PASSED" if not failures else "FAILED", sum(1 for i in results if i.status == "pass"), len(failures), sum(1 for i in results if i.status == "skipped")))
    return "\n".join(lines)


def markdown(results, report, profile_name, gates=None, comparison=None):
    cls = dig(report, "conditions.graphics.validationClass") or "unknown"
    renderer = dig(report, "conditions.graphics.renderer") or "unknown"
    version = dig(report, "conditions.build.version") or "unknown"
    banner = {"software": "Software OpenGL only. Automated evidence, **not** a validation on a real graphics card or projector.", "gpu": "A real renderer was reported. Hardware evidence still needs a recorded manual test."}.get(CLASSES.get(cls), "Unknown renderer.")
    lines = ["### Run gates: %s" % profile_name, "", "> %s" % banner, "", "Build `%s`, renderer `%s`, class `%s`" % (version, renderer, cls), "", "Limits: %s" % limits_text(gates), ""]
    if comparison is not None and comparison.get("notRun"):
        lines += ["Baseline: none found. The comparison was not run: %s" % "; ".join(comparison["reasons"]).replace("|", "/"), ""]
    elif comparison is not None:
        lines += ["Baseline: %s" % comparison["baseline"], ""]
        if not comparison["comparable"]:
            lines += ["Not comparable: %s" % "; ".join(comparison["reasons"]).replace("|", "/"), ""]
        else:
            lines += ["| Measure | Baseline | This run | Change | |", "| --- | --- | --- | --- | --- |"]
            for entry in comparison["metrics"]:
                change = "" if entry["delta"] is None else "%+.2f%s" % (entry["delta"], "" if entry["deltaFraction"] is None else " (%+.1f percent)" % (entry["deltaFraction"] * 100.0))
                lines.append("| %s | %s | %s | %s | %s |" % (entry["label"], format_value(entry["baseline"], entry["unit"]), format_value(entry["current"], entry["unit"]), change, entry["direction"]))
            lines.append("")
            for item in comparison["machine"]:
                lines.append("Not checked for comparability, differs: %s, baseline `%s`, this run `%s`" % (item["label"], str(item["baseline"]).replace("|", "/"), str(item["current"]).replace("|", "/")))
            if comparison["machine"]:
                lines.append("")
            if not comparison["limitsSet"]:
                lines += ["Not judged: gates.json sets no regression limit. The differences are shown only.", ""]
    lines += ["| Gate | Status | Detail |", "| --- | --- | --- |"]
    for item in results:
        lines.append("| %s | %s | %s |" % (item.gate, item.status, item.text.replace("|", "/")))
    return "\n".join(lines) + "\n"


def main(argv=None):
    parser = argparse.ArgumentParser(description="Evaluates a NyrexVJ run report against the release gates")
    parser.add_argument("report")
    parser.add_argument("--profile", choices=["smoke", "soak", "hardware-release"], default="smoke")
    parser.add_argument("--gates", default=GATES)
    parser.add_argument("--exit-code", type=int, default=None)
    parser.add_argument("--live", default="")
    parser.add_argument("--baseline", default="")
    parser.add_argument("--baseline-dir", default="")
    parser.add_argument("--any-renderer", action="store_true")
    parser.add_argument("--json", default="")
    parser.add_argument("--summary", default="")
    args = parser.parse_args(argv)
    try:
        gates = load_json(args.gates)
        report = load_json(args.report)
    except (OSError, ValueError) as error:
        print("cannot read the input: %s" % error)
        return 2
    results = evaluate(report, gates, args.profile, args.exit_code)
    if args.live:
        try:
            results += evaluate_live(load_json(args.live), gates, args.profile)
        except (OSError, ValueError) as error:
            print("cannot read the live report: %s" % error)
            return 2
    comparison = None
    baseline_path = args.baseline
    if args.baseline_dir and not baseline_path:
        if not os.path.isdir(args.baseline_dir):
            print("cannot read the baseline folder: %s is not a folder" % args.baseline_dir)
            return 2
        baseline_path, notes = find_baseline(args.baseline_dir, report, args.any_renderer)
        if baseline_path is None:
            name = renderer_name(report) or "unknown"
            reasons = ["no run in %s has the renderer %s, the resolution, the target frame rate, the scenario and the clips of this run" % (args.baseline_dir, name)] + notes
            comparison = {"comparable": False, "notRun": True, "reasons": reasons, "baseline": "none", "metrics": [], "machine": [], "judged": False, "limitsSet": False}
            results.append(Result("B-COMPARE", "skipped", "not run: " + reasons[0]))
    if baseline_path:
        try:
            baseline = load_json(baseline_path)
        except (OSError, ValueError) as error:
            print("cannot read the baseline: %s" % error)
            return 2
        comparison, extra = compare_baseline(report, baseline, gates, args.profile, args.any_renderer)
        results += extra
    print(render(results, report, args.profile, gates, comparison))
    if args.json:
        with open(args.json, "w", encoding="utf-8", newline="\n") as handle:
            document = {"profile": args.profile, "class": dig(report, "conditions.graphics.validationClass"), "limits": limits_text(gates), "results": [item.as_dict() for item in results]}
            if comparison is not None:
                document["baseline"] = comparison
            json.dump(document, handle, indent=2)
            handle.write("\n")
    if args.summary:
        with open(args.summary, "a", encoding="utf-8", newline="\n") as handle:
            handle.write(markdown(results, report, args.profile, gates, comparison))
    return 1 if any(item.status == "fail" for item in results) else 0


if __name__ == "__main__":
    sys.exit(main())
