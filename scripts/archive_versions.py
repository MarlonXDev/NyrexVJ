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


def list_release_tags(repo):
    tags = set()
    page = 1
    while True:
        items = gh_api("repos/%s/releases?per_page=100&page=%d" % (repo, page), repo)
        for item in items:
            tags.add(item.get("tag_name", ""))
        if len(items) < 100:
            break
        page += 1
    return tags


def git_show(sha, path):
    result = subprocess.run(["git", "show", "%s:%s" % (sha, path)], capture_output=True, text=True)
    return result.stdout if result.returncode == 0 else None


def run_succeeded(repo, run_id):
    data = gh_api("repos/%s/actions/runs/%s" % (repo, run_id), repo)
    return data.get("conclusion") == "success"


def build_release(repo, version, run, workdir):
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
    section = changelog_section(changelog, version)
    notes = folder / "notes.md"
    notes.write_text((section if section else "NyrexVJ " + version) + "\n\nArchived build of version %s (commit %s). In the program you can switch to it under Updates, Versions.\n" % (version, run["sha"][:7]))
    assets = [str(path) for _, path in files] + [str(out_sums)]
    return assets, notes


def release_command(repo, version, notes, assets, target=None):
    command = ["release", "create", "v" + version, "-R", repo]
    if target:
        command += ["--target", target]
    command += ["--title", "NyrexVJ " + version, "--notes-file", str(notes), "--prerelease"]
    return command + list(assets)


def ref_command(method, repo, ref, sha=None):
    if method == "DELETE":
        return ["api", "-X", "DELETE", "repos/%s/git/%s" % (repo, ref)]
    return ["api", "-X", "POST", "repos/%s/git/refs" % repo, "-f", "ref=refs/" + ref, "-f", "sha=" + sha]


def tree_of(repo, sha):
    result = gh(["api", "repos/%s/git/commits/%s" % (repo, sha), "--jq", ".tree.sha"], repo, check=False)
    return result.stdout.strip() if result.returncode == 0 else ""


def make_archive_commit(repo, version, sha, tree):
    message = "NyrexVJ %s (archive of commit %s)" % (version, sha[:7])
    result = gh(["api", "-X", "POST", "repos/%s/git/commits" % repo, "-f", "message=" + message, "-f", "tree=" + tree, "-f", "parents[]=" + sha, "--jq", ".sha"], repo, check=False)
    if result.returncode != 0:
        return "", result.stderr.strip()
    return result.stdout.strip(), ""


def release_on_new_tag(repo, version, sha, notes, assets, problems, label):
    tag = "tags/v" + version
    made_tag = gh(ref_command("POST", repo, tag, sha), repo, check=False)
    if made_tag.returncode != 0:
        problems.append("%s: %s" % (label, made_tag.stderr.strip()))
        return False
    with_tag = gh(release_command(repo, version, notes, assets), repo, check=False)
    if with_tag.returncode == 0:
        return True
    problems.append("%s: %s" % (label, with_tag.stderr.strip()))
    gh(ref_command("DELETE", repo, tag), repo, check=False)
    return False


def publish_release(repo, version, sha, notes, assets):
    problems = []
    direct = gh(release_command(repo, version, notes, assets, sha), repo, check=False)
    if direct.returncode == 0:
        return "commit as target"
    problems.append("commit as target: " + direct.stderr.strip())
    if release_on_new_tag(repo, version, sha, notes, assets, problems, "tag on the commit"):
        return "tag on the commit"
    tree = tree_of(repo, sha)
    if tree:
        archive_commit, error = make_archive_commit(repo, version, sha, tree)
        if archive_commit:
            if release_on_new_tag(repo, version, archive_commit, notes, assets, problems, "tag on an archive commit"):
                return "tag on an archive commit"
        else:
            problems.append("archive commit: " + error)
    else:
        problems.append("archive commit: the tree of the commit is not readable")
    raise RuntimeError("gh release create v%s failed: %s" % (version, " | ".join(problems)))


def main(argv=None):
    parser = argparse.ArgumentParser(description="Create one prerelease per finished version from the CI builds")
    parser.add_argument("--repo", default=os.environ.get("GITHUB_REPOSITORY", "MarlonXDev/NyrexVJ"))
    parser.add_argument("--branch", default="main")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--only", action="append", default=[])
    parser.add_argument("--include-current", action="store_true")
    parser.add_argument("--limit", type=int, default=0)
    args = parser.parse_args(argv)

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
    tags = list_release_tags(args.repo)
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
                assets, notes = build_release(args.repo, version, chosen, workdir)
                how = publish_release(args.repo, version, chosen["sha"], notes, assets)
                print("v%s: created from run %s, commit %s (%s, %s)" % (version, chosen["run_id"], chosen["sha"][:7], label, how))
                created += 1
            except (RuntimeError, ValueError) as error:
                print("v%s: %s" % (version, error))
                failed += 1
    print("Created %d, failed %d" % (created, failed))
    return 1 if failed and not args.dry_run else 0


if __name__ == "__main__":
    sys.exit(main())
