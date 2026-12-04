import argparse
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VECTOR = re.compile(r"ImVec2\(\s*(-?[0-9.]+)f?\s*,\s*(-?[0-9.]+)f?\s*\)")
SKIPPED = re.compile(r"setNextWindowSize|setNextWindowSizeConstraints|SetNextWindowSize|AddImage|ImGui::Image\(|SetNextWindowPos")
OTHER = re.compile(r"WidthFixed,\s*-?[0-9.]+f?\)|SameLine\(-?[0-9.]+f?\)|SetNextItemWidth\(-?[0-9.]+f?\)|SameLine\(-?[0-9.]+f?,\s*-?[0-9.]+f?\)")


def count(text):
    sizes = 0
    others = 0
    for line in text.splitlines():
        if not SKIPPED.search(line):
            for match in VECTOR.finditer(line):
                if max(abs(float(match.group(1))), abs(float(match.group(2)))) >= 2.0:
                    sizes += 1
        others += len(OTHER.findall(line))
    return sizes, others


def tree_files(revision):
    if revision:
        names = subprocess.run(["git", "ls-tree", "-r", "--name-only", revision, "src/app"], cwd=ROOT, capture_output=True, text=True).stdout.split()
        return [n for n in names if n.endswith((".cpp", ".hpp"))]
    found = []
    for folder, _, files in os.walk(os.path.join(ROOT, "src", "app")):
        for name in files:
            if name.endswith((".cpp", ".hpp")):
                found.append(os.path.relpath(os.path.join(folder, name), ROOT).replace(os.sep, "/"))
    return found


def read(path, revision):
    if revision:
        return subprocess.run(["git", "show", revision + ":" + path], cwd=ROOT, capture_output=True, text=True, errors="replace").stdout
    with open(os.path.join(ROOT, path), encoding="utf-8", errors="replace") as handle:
        return handle.read()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--revision", default="")
    args = parser.parse_args()
    total_sizes = 0
    total_others = 0
    rows = []
    for path in tree_files(args.revision):
        sizes, others = count(read(path, args.revision))
        total_sizes += sizes
        total_others += others
        if sizes or others:
            rows.append((path, sizes, others))
    for path, sizes, others in sorted(rows, key=lambda row: (-(row[1] + row[2]), row[0])):
        print("%-34s ImVec2 %3d   widths and offsets %3d" % (path, sizes, others))
    print("total: ImVec2 %d, widths and offsets %d" % (total_sizes, total_others))
    return 0


if __name__ == "__main__":
    sys.exit(main())
