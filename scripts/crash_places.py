import argparse
import bisect
import gzip
import os
import re
import shutil
import subprocess
import sys

FRAME = re.compile(r"^frame: (?:(?P<module>[^+\r\n]+)\+)?0x(?P<place>[0-9a-fA-F]+)\s*$")
MAP_BASE = re.compile(r"^\s*Preferred load address is ([0-9a-fA-F]+)\s*$")
MAP_SYMBOL = re.compile(r"^\s*[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8,16})\s")
NM_SYMBOL = re.compile(r"^([0-9a-fA-F]+)\s+[tTwWiuV]\s+(.+?)\s*$")


def read_text(path):
    opener = gzip.open if path.endswith(".gz") else open
    with opener(path, "rb") as handle:
        return handle.read().decode("utf-8", "replace")


def read_symbols(text):
    places = {}
    base = 0
    for line in text.splitlines():
        found = MAP_BASE.match(line)
        if found:
            base = int(found.group(1), 16)
            continue
        found = MAP_SYMBOL.match(line)
        if found:
            address = int(found.group(2), 16)
            if address >= base:
                places.setdefault(address - base, found.group(1))
            continue
        found = NM_SYMBOL.match(line)
        if found:
            places.setdefault(int(found.group(1), 16), found.group(2))
    return sorted(places.items())


def plain_names(names):
    for tool, wanted in (("llvm-undname", "?"), ("c++filt", "_Z")):
        chosen = [name for name in names if name.startswith(wanted)]
        program = shutil.which(tool)
        if not chosen or program is None:
            continue
        run = subprocess.run([program], input="\n".join(chosen) + "\n", capture_output=True, text=True, check=False)
        lines = [line for line in run.stdout.splitlines() if line.strip()]
        if tool == "llvm-undname":
            lines = [line for line in lines if line not in chosen]
        if len(lines) == len(chosen):
            return {**{name: name for name in names}, **dict(zip(chosen, lines))}
    return {name: name for name in names}


def name_at(symbols, starts, place):
    index = bisect.bisect_right(starts, place) - 1
    if index < 0:
        return None
    start, name = symbols[index]
    return name, place - start


def translate(report, symbols, program):
    starts = [start for start, _ in symbols]
    rows = []
    for line in report.splitlines():
        found = FRAME.match(line)
        module = found.group("module") if found else None
        known = None
        if module is not None and module.lower() == program.lower():
            known = name_at(symbols, starts, int(found.group("place"), 16))
        rows.append((line, known))
    names = plain_names(sorted({known[0] for _, known in rows if known is not None}))
    return "\n".join(line if known is None else "%s  %s + %d" % (line, names[known[0]], known[1]) for line, known in rows)


def program_of(report):
    counts = {}
    for line in report.splitlines():
        found = FRAME.match(line)
        if found and found.group("module") and found.group("module").lower().startswith("nyrexvj"):
            counts[found.group("module")] = counts.get(found.group("module"), 0) + 1
    return max(counts, key=counts.get) if counts else ""


def symbols_of(binary):
    program = shutil.which("nm")
    if program is None or not os.path.isfile(binary):
        return []
    run = subprocess.run([program, "--defined-only", binary], capture_output=True, text=True, errors="replace", check=False)
    return read_symbols(run.stdout)


def reports_in(folder):
    return sorted(os.path.join(place, "crash-report.txt") for place, _, names in os.walk(folder) if os.path.basename(place) == "recovery" and "crash-report.txt" in names)


def explain_failure(folder, binary, log_lines=15, symbols=None):
    for path in reports_in(folder):
        report = read_text(path).rstrip()
        known = symbols_of(binary) if symbols is None else symbols
        print("--- " + path)
        print(translate(report, known, program_of(report)) if known else report)
    for name in sorted(os.listdir(folder)):
        if name.endswith(".log"):
            print("--- the end of " + name)
            print("\n".join(read_text(os.path.join(folder, name)).splitlines()[-log_lines:]))
    sys.stdout.flush()


def main(argv=None):
    parser = argparse.ArgumentParser(description="Writes the function names into a crash report of NyrexVJ. The symbol file comes from the build of the same version, from the artifact NyrexVJ-symbols-windows or NyrexVJ-symbols-linux.")
    parser.add_argument("report", help="crash-report.txt or a problem report that contains one")
    parser.add_argument("symbols", help="NyrexVJ.map of the Windows build or the nm list of the Linux build, .gz is fine")
    parser.add_argument("--program", default="", help="name of the program file in the report, found by itself when it starts with NyrexVJ")
    args = parser.parse_args(argv)
    report = read_text(args.report)
    program = args.program or program_of(report)
    if not program:
        print("the report has no places in NyrexVJ, so there is nothing to look up")
        return 1
    symbols = read_symbols(read_text(args.symbols))
    if not symbols:
        print("the symbol file has no functions")
        return 1
    print(translate(report, symbols, program))
    return 0


if __name__ == "__main__":
    sys.exit(main())
