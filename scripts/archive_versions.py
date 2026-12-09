#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

WINDOWS_ARTIFACT = "NyrexVJ-windows-x64"
LINUX_ARTIFACT = "NyrexVJ-linux-x64"
WINDOWS_ASSET = "NyrexVJ.exe"
LINUX_ASSET = "NyrexVJ-linux-x64"
SUMS_ASSET = "SHA256SUMS.txt"
MIN_PROGRAM_SIZE = 512 * 1024


def version_from_cmake(text):
    match = re.search(r"project\(\s*NyrexVJ\s+VERSION\s+(\d+\.\d+\.\d+)", text)
    return match.group(1) if match else None


def version_key(version):
    return tuple(int(part) for part in version.split("."))


def changelog_section(text, version):
    lines = []
    found = False
    for line in text.splitlines():
        if line.startswith("## "):
            if found:
                break
            heading = line[3:].strip()
            if heading == version or heading.startswith(version + " ") or heading.startswith("[" + version + "]"):
                found = True
            continue
        if found:
            lines.append(line)
    while lines and not lines[0].strip():
        lines.pop(0)
    while lines and not lines[-1].strip():
        lines.pop()
    return "\n".join(lines)


def previous_version(version, tags):
    older = [tag[1:] for tag in tags if re.fullmatch(r"v\d+\.\d+\.\d+", tag) and version_key(tag[1:]) < version_key(version)]
    return max(older, key=version_key) if older else None


def evidence_body(text):
    lines = text.strip().splitlines()
    if lines and lines[0].startswith("#"):
        lines = lines[1:]
    return "\n".join(lines).strip()


def release_notes(version, changelog, repo, tags, evidence="", footer=""):
    section = changelog_section(changelog, version)
    parts = [section if section else "NyrexVJ v" + version]
    previous = previous_version(version, tags)
    if previous:
        parts.append("**Full Changelog**: https://github.com/%s/compare/v%s...v%s" % (repo, previous, version))
    if footer:
        parts.append(footer)
    body = evidence_body(evidence) if evidence else ""
    if body:
        parts.append("<details>\n<summary>Test evidence of this build</summary>\n\n" + body + "\n\n</details>")
    return "\n\n".join(parts) + "\n"


def release_title(version):
    return "NyrexVJ v" + version


def tidy_plan(releases):
    edits = []
    for item in releases:
        tag = item.get("tag_name", "")
        if not re.fullmatch(r"v\d+\.\d+\.\d+", tag) or item.get("draft"):
            continue
        title = release_title(tag[1:])
        if item.get("prerelease") or item.get("name") != title:
            edits.append((item["id"], tag, title))
    return edits


def parse_sums(text):
    sums = {}
    for line in text.splitlines():
        line = line.strip()
        match = re.match(r"^([0-9a-fA-F]{64})\s+\*?(.+)$", line)
        if match:
            sums[match.group(2).strip()] = match.group(1).lower()
    return sums


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for block in iter(lambda: handle.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def looks_like_program(path, windows):
    with open(path, "rb") as handle:
        head = handle.read(4)
    if os.path.getsize(path) < MIN_PROGRAM_SIZE:
        return False
    return head[:2] == b"MZ" if windows else head == b"\x7fELF"


def combined_sums(files, listed):
    lines = []
    for name, path in files:
        actual = sha256_of(path)
        for table in listed:
            if name in table and table[name] != actual:
                raise ValueError("The checksum of %s does not match the checksum file of its build" % name)
        lines.append("%s  %s" % (actual, name))
    return "\n".join(lines) + "\n"


def group_candidates(runs, version_of_sha):
    groups = {}
    for run in runs:
        version = version_of_sha(run["sha"])
        if version is None:
            continue
        groups.setdefault(version, []).append(run)
    for candidates in groups.values():
        candidates.sort(key=lambda item: item["created_at"], reverse=True)
    return groups


def plan_versions(groups, existing_tags, current_version, only=None, include_current=False):
    planned = []
    for version in sorted(groups, key=version_key):
        if "v" + version in existing_tags:
            continue
        if only and version not in only:
            continue
        if version == current_version and not include_current:
            continue
        planned.append(version)
    return planned


def gh(args, repo, check=True):
    command = ["gh"] + args
    result = subprocess.run(command, capture_output=True, text=True)
    if check and result.returncode != 0:
        raise RuntimeError("gh %s failed: %s" % (" ".join(args[:3]), result.stderr.strip()))
    return result


def gh_api(path, repo):
    result = gh(["api", path], repo)
    return json.loads(result.stdout)


def list_artifact_runs(repo, branch):
    runs = {}
    for name, key in ((WINDOWS_ARTIFACT, "windows"), (LINUX_ARTIFACT, "linux")):
        page = 1
        while True:
            data = gh_api("repos/%s/actions/artifacts?name=%s&per_page=100&page=%d" % (repo, name, page), repo)
            items = data.get("artifacts", [])
            for item in items:
                run = item.get("workflow_run") or {}
                if item.get("expired") or run.get("head_branch") != branch or not run.get("id"):
                    continue
                entry = runs.setdefault(run["id"], {"run_id": run["id"], "sha": run.get("head_sha", ""), "created_at": item.get("created_at", ""), "windows": False, "linux": False})
                entry[key] = True
                if item.get("created_at", "") > entry["created_at"]:
                    entry["created_at"] = item["created_at"]
            if len(items) < 100:
                break
            page += 1
    return [run for run in runs.values() if run["windows"] and run["sha"]]


def list_releases(repo):
    releases = []
    page = 1
    while True:
        items = gh_api("repos/%s/releases?per_page=100&page=%d" % (repo, page), repo)
        releases.extend(items)
        if len(items) < 100:
            break
        page += 1
    return releases


def list_release_tags(repo):
    return set(item.get("tag_name", "") for item in list_releases(repo))


def list_git_tags(repo):
    refs = gh_api("repos/%s/git/matching-refs/tags/v" % repo, repo)
    return set(ref.get("ref", "")[len("refs/tags/"):] for ref in refs)


def tidy_releases(repo, dry_run):
    edits = tidy_plan(list_releases(repo))
    for release_id, tag, title in edits:
        if dry_run:
            print("%s: would become the release %s" % (tag, title))
            continue
        gh(["api", "-X", "PATCH", "repos/%s/releases/%s" % (repo, release_id), "-f", "name=" + title, "-F", "prerelease=false", "-f", "make_latest=false"], repo)
        print("%s: is now the release %s" % (tag, title))
    return len(edits)


def git_show(sha, path):
    result = subprocess.run(["git", "show", "%s:%s" % (sha, path)], capture_output=True, text=True)
    return result.stdout if result.returncode == 0 else None


def run_succeeded(repo, run_id):
    data = gh_api("repos/%s/actions/runs/%s" % (repo, run_id), repo)
    return data.get("conclusion") == "success"


def build_release(repo, version, run, workdir, tags=None):
    folder = Path(workdir) / ("v" + version)
    folder.mkdir(parents=True, exist_ok=True)
    windows_dir = folder / "windows"
    linux_dir = folder / "linux"
    gh(["run", "download", str(run["run_id"]), "-R", repo, "-n", WINDOWS_ARTIFACT, "-D", str(windows_dir)], repo)
    if run["linux"]:
        gh(["run", "download", str(run["run_id"]), "-R", repo, "-n", LINUX_ARTIFACT, "-D", str(linux_dir)], repo)
    exe = windows_dir / WINDOWS_ASSET
    if not exe.is_file() or not looks_like_program(exe, True):
        raise ValueError("The Windows build of %s is missing or not a program" % version)
    files = [(WINDOWS_ASSET, exe)]
    listed = []
    sums_path = windows_dir / SUMS_ASSET
    if sums_path.is_file():
        listed.append(parse_sums(sums_path.read_text(errors="replace")))
    linux = linux_dir / LINUX_ASSET
    if run["linux"] and linux.is_file():
        if not looks_like_program(linux, False):
            raise ValueError("The Linux build of %s is not a program" % version)
        files.append((LINUX_ASSET, linux))
        for candidate in linux_dir.glob("SHA256SUMS*.txt"):
            listed.append(parse_sums(candidate.read_text(errors="replace")))
    sums_text = combined_sums(files, listed)
    out_sums = folder / SUMS_ASSET
    out_sums.write_text(sums_text)
    changelog = git_show(run["sha"], "CHANGELOG.md") or ""
    notes = folder / "notes.md"
    footer = "Archived build of version %s (commit %s). In the program you can switch to it under Updates, Versions." % (version, run["sha"][:7])
    notes.write_text(release_notes(version, changelog, repo, tags or set(), footer=footer))
    assets = [str(path) for _, path in files] + [str(out_sums)]
    return assets, notes


def main(argv=None):
    parser = argparse.ArgumentParser(description="Create one release per finished version from the CI builds and keep the version releases as normal releases")
    parser.add_argument("--repo", default=os.environ.get("GITHUB_REPOSITORY", "MarlonXDev/NyrexVJ"))
    parser.add_argument("--branch", default="main")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--only", action="append", default=[])
    parser.add_argument("--include-current", action="store_true")
    parser.add_argument("--limit", type=int, default=0)
    parser.add_argument("--notes", metavar="VERSION", help="Only write the release notes of this version and create nothing")
    parser.add_argument("--evidence", default="")
    parser.add_argument("--out", default="release_notes.md")
    args = parser.parse_args(argv)

    if args.notes:
        evidence = Path(args.evidence).read_text(encoding="utf-8") if args.evidence and Path(args.evidence).is_file() else ""
        changelog = Path("CHANGELOG.md").read_text(encoding="utf-8")
        Path(args.out).write_text(release_notes(args.notes, changelog, args.repo, list_git_tags(args.repo), evidence), encoding="utf-8")
        return 0

    cmake = Path("CMakeLists.txt").read_text()
    current = version_from_cmake(cmake)
    if current is None:
        print("CMakeLists.txt has no project version", file=sys.stderr)
        return 1

    runs = list_artifact_runs(args.repo, args.branch)
    cache = {}

    def version_of_sha(sha):
        if sha not in cache:
            text = git_show(sha, "CMakeLists.txt")
            cache[sha] = version_from_cmake(text) if text else None
        return cache[sha]

    groups = group_candidates(runs, version_of_sha)
    tidied = tidy_releases(args.repo, args.dry_run)
    print("%d version releases %s normal releases" % (tidied, "would become" if args.dry_run else "became"))
    tags = list_release_tags(args.repo)
    git_tags = list_git_tags(args.repo)
    planned = plan_versions(groups, tags, current, args.only, args.include_current)
    print("Current version %s, %d versions with builds, %d releases exist, %d to create" % (current, len(groups), len([t for t in tags if t.startswith("v")]), len(planned)))

    created = 0
    failed = 0
    with tempfile.TemporaryDirectory() as workdir:
        for version in planned:
            if args.limit and created >= args.limit:
                print("Limit of %d reached" % args.limit)
                break
            chosen = None
            for run in groups[version]:
                if run_succeeded(args.repo, run["run_id"]):
                    chosen = run
                    break
            if chosen is None:
                print("v%s: no successful build with a kept artifact" % version)
                failed += 1
                continue
            label = "windows+linux" if chosen["linux"] else "windows"
            if args.dry_run:
                print("v%s: would use run %s, commit %s (%s)" % (version, chosen["run_id"], chosen["sha"][:7], label))
                continue
            try:
                assets, notes = build_release(args.repo, version, chosen, workdir, git_tags)
                where = ["--verify-tag"] if ("v" + version) in git_tags else ["--target", chosen["sha"]]
                gh(["release", "create", "v" + version, "-R", args.repo] + where + ["--title", release_title(version), "--notes-file", str(notes), "--latest=false"] + assets, args.repo)
                print("v%s: created from run %s, commit %s (%s)" % (version, chosen["run_id"], chosen["sha"][:7], label))
                created += 1
            except (RuntimeError, ValueError) as error:
                hint = ""
                if "Resource not accessible by integration" in str(error):
                    hint = " (GitHub refuses a new tag on this commit for the workflow token: push the tag v%s with git, then run this again)" % version
                print("v%s: %s%s" % (version, error, hint))
                failed += 1
    print("Created %d, failed %d" % (created, failed))
    return 1 if failed and not args.dry_run else 0


if __name__ == "__main__":
    sys.exit(main())
