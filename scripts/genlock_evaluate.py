import argparse
import bisect
import csv
import json
import sys

BAR_BITS = 12
MIN_SAMPLES = 20
IN_STEP_SHARE = 0.999
STEADY_PPM = 5.0
STEADY_DRIFT_MS_PER_HOUR = 1.0


def wrap(value, modulus):
    half = modulus // 2
    return (value + half) % modulus - half


def read_bars(path):
    with open(path, newline="", encoding="utf-8") as handle:
        rows = list(csv.reader(handle))
    if len(rows) < 2 or len(rows[0]) < 3:
        raise ValueError("the file needs a header line and at least three columns: time_s and two screens")
    header = [name.strip() for name in rows[0]]
    if header[0] != "time_s":
        raise ValueError("the first column must be named time_s")
    times = []
    columns = [[] for _ in header[1:]]
    for number, row in enumerate(rows[1:], start=2):
        if len(row) != len(header):
            raise ValueError("line %d has %d values, expected %d" % (number, len(row), len(header)))
        times.append(float(row[0]))
        for index, text in enumerate(row[1:]):
            columns[index].append(int(text))
    return header[1:], times, columns


def evaluate_bars(names, times, columns, bits=BAR_BITS):
    modulus = 1 << bits
    if len(times) < MIN_SAMPLES:
        raise ValueError("at least %d readings are needed, the file has %d" % (MIN_SAMPLES, len(times)))
    if any(b <= a for a, b in zip(times, times[1:])):
        raise ValueError("time_s must grow from line to line")
    for column in columns:
        if any(value < 0 or value >= modulus for value in column):
            raise ValueError("a counter value lies outside 0 to %d" % (modulus - 1))
    duration = times[-1] - times[0]
    pairs = []
    for index in range(1, len(columns)):
        differences = [wrap(columns[index][i] - columns[0][i], modulus) for i in range(len(times))]
        steady = max(set(differences), key=differences.count)
        slips = sum(1 for a, b in zip(differences, differences[1:]) if a != b)
        longest = 0
        run = 0
        for value in differences:
            if value != steady:
                run += 1
                longest = max(longest, run)
            else:
                run = 0
        equal = sum(1 for value in differences if value == 0) / len(differences)
        at_steady = sum(1 for value in differences if value == steady) / len(differences)
        if equal >= IN_STEP_SHARE and slips <= 1:
            verdict = "in step"
        elif at_steady >= IN_STEP_SHARE and slips <= 1:
            verdict = "constant offset of %d frames" % steady
        else:
            verdict = "not in step"
        pairs.append({
            "reference": names[0],
            "screen": names[index],
            "readings": len(differences),
            "durationSeconds": duration,
            "shareEqual": equal,
            "mostCommonDifference": steady,
            "shareAtMostCommon": at_steady,
            "largestAbsoluteDifference": max(abs(value) for value in differences),
            "changesOfTheDifference": slips,
            "slipsPerMinute": slips / duration * 60.0 if duration > 0 else 0.0,
            "longestRunAwayFromMostCommon": longest,
            "verdict": verdict,
        })
    return {"kind": "bars", "bits": bits, "pairs": pairs}


def read_samples(path):
    with open(path, encoding="utf-8") as handle:
        report = json.load(handle)
    samples = report.get("samples")
    if not isinstance(samples, list) or not samples:
        raise ValueError(path + " has no samples; start NyrexVJ with --netsync-report")
    return samples


def interpolate(samples, times, wall):
    index = bisect.bisect_left(times, wall)
    if index <= 0 or index >= len(samples):
        return None
    a = samples[index - 1]
    b = samples[index]
    if b[0] - a[0] > 0.5 or a[3] != 0 or b[3] != 0:
        return None
    span = b[0] - a[0]
    if span <= 0.0:
        return None
    return a[1] + (b[1] - a[1]) * (wall - a[0]) / span


def beat_error_rows(follower, master, clock_offset_ms=0.0, start=None, end=None):
    times = [row[0] for row in master]
    rows = []
    for row in follower:
        if row[3] != 0:
            continue
        if start is not None and row[0] < start:
            continue
        if end is not None and row[0] > end:
            continue
        expected = interpolate(master, times, row[0] - clock_offset_ms / 1000.0)
        if expected is None:
            continue
        rows.append((row[0], (row[1] - expected) * 60000.0 / max(row[2], 1.0)))
    return rows


def fit_slope_ppm(rows):
    n = len(rows)
    mean_t = sum(t for t, _ in rows) / n
    mean_e = sum(e for _, e in rows) / n
    denominator = sum((t - mean_t) ** 2 for t, _ in rows)
    if denominator <= 0.0:
        return 0.0
    return sum((t - mean_t) * (e - mean_e) for t, e in rows) / denominator * 1000.0


def evaluate_netsync(follower, master, clock_offset_ms=0.0, window_minutes=60.0):
    rows = beat_error_rows(follower, master, clock_offset_ms)
    if len(rows) < MIN_SAMPLES:
        raise ValueError("only %d frames overlap in time; run both programs at the same time and check that the two clocks agree" % len(rows))
    errors = [e for _, e in rows]
    absolute = sorted(abs(e) for e in errors)
    start = rows[0][0]
    span = rows[-1][0] - start
    width = window_minutes * 60.0
    windows = []
    cursor = start
    while cursor < rows[-1][0]:
        chunk = [e for t, e in rows if cursor <= t < cursor + width]
        if len(chunk) >= MIN_SAMPLES:
            windows.append({
                "fromSeconds": cursor - start,
                "frames": len(chunk),
                "meanSignedMs": sum(chunk) / len(chunk),
                "meanAbsoluteMs": sum(abs(e) for e in chunk) / len(chunk),
                "worstMs": max(abs(e) for e in chunk),
            })
        cursor += width
    slope = fit_slope_ppm(rows)
    creep = None
    if len(windows) >= 2:
        creep = (windows[-1]["meanSignedMs"] - windows[0]["meanSignedMs"]) / ((windows[-1]["fromSeconds"] - windows[0]["fromSeconds"]) / 3600.0)
    steady = abs(slope) <= STEADY_PPM and (creep is None or abs(creep) <= STEADY_DRIFT_MS_PER_HOUR)
    return {
        "kind": "netsync",
        "frames": len(rows),
        "durationSeconds": span,
        "clockOffsetMs": clock_offset_ms,
        "meanAbsoluteMs": sum(absolute) / len(absolute),
        "p99Ms": absolute[int((len(absolute) - 1) * 0.99)],
        "worstMs": absolute[-1],
        "meanSignedMs": sum(errors) / len(errors),
        "slopePpm": slope,
        "creepMsPerHour": creep,
        "windows": windows,
        "verdict": "steady" if steady else "the error moves over time",
    }


def describe(result):
    lines = []
    if result["kind"] == "bars":
        for pair in result["pairs"]:
            lines.append("%s against %s: %s | %d readings over %.0f s | equal %.2f %% | most common difference %d frames (%.2f %%) | largest %d | %d changes (%.2f per minute) | longest run away %d" % (
                pair["screen"], pair["reference"], pair["verdict"], pair["readings"], pair["durationSeconds"], pair["shareEqual"] * 100.0,
                pair["mostCommonDifference"], pair["shareAtMostCommon"] * 100.0, pair["largestAbsoluteDifference"], pair["changesOfTheDifference"], pair["slipsPerMinute"], pair["longestRunAwayFromMostCommon"]))
    else:
        lines.append("beat of the follower against the master: %s | %d frames over %.0f s | mean %.2f ms, p99 %.2f ms, worst %.2f ms, mean signed %+.2f ms | slope %+.2f ppm | creep %s" % (
            result["verdict"], result["frames"], result["durationSeconds"], result["meanAbsoluteMs"], result["p99Ms"], result["worstMs"], result["meanSignedMs"], result["slopePpm"],
            "n/a" if result["creepMsPerHour"] is None else "%+.2f ms per hour" % result["creepMsPerHour"]))
        for window in result["windows"]:
            lines.append("  from %7.0f s: %6d frames, mean %.2f ms, signed %+.2f ms, worst %.2f ms" % (window["fromSeconds"], window["frames"], window["meanAbsoluteMs"], window["meanSignedMs"], window["worstMs"]))
    return "\n".join(lines)


def main(argv=None):
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="command", required=True)
    bars = commands.add_parser("bars")
    bars.add_argument("file")
    bars.add_argument("--bits", type=int, default=BAR_BITS)
    netsync = commands.add_parser("netsync")
    netsync.add_argument("master")
    netsync.add_argument("follower")
    netsync.add_argument("--clock-offset-ms", type=float, default=0.0)
    netsync.add_argument("--window-minutes", type=float, default=60.0)
    for command in (bars, netsync):
        command.add_argument("--json")
        command.add_argument("--strict", action="store_true")
    args = parser.parse_args(argv)
    try:
        if args.command == "bars":
            names, times, columns = read_bars(args.file)
            result = evaluate_bars(names, times, columns, args.bits)
            failed = any(pair["verdict"] == "not in step" for pair in result["pairs"])
        else:
            result = evaluate_netsync(read_samples(args.follower), read_samples(args.master), args.clock_offset_ms, args.window_minutes)
            failed = result["verdict"] != "steady"
    except (OSError, ValueError, KeyError, IndexError) as error:
        print("cannot evaluate: %s" % error, file=sys.stderr)
        return 2
    print(describe(result))
    if args.json:
        with open(args.json, "w", encoding="utf-8") as handle:
            json.dump(result, handle, indent=1)
            handle.write("\n")
    return 1 if failed and args.strict else 0


if __name__ == "__main__":
    sys.exit(main())
