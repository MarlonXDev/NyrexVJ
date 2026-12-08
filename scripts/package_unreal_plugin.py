#!/usr/bin/env python3
import argparse
import datetime
import getpass
import json
import os
import platform
import re
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLUGIN = os.path.join(ROOT, "integrations", "unreal", "NyrexVJ")
PLATFORMS = ("Win64", "Linux", "Mac")
SOURCE_ENDINGS = (".h", ".cpp", ".cs")
ZIP_TIME = (2026, 1, 1, 0, 0, 0)
ERROR_LINE = re.compile(r"(^|[\s:(])(fatal )?error( [A-Z]+\d+)?\s*:", re.IGNORECASE)
WARNING_LINE = re.compile(r"(^|[\s:(])warning( [A-Z]+\d+)?\s*:", re.IGNORECASE)


class PackageError(Exception):
    pass


def plugin_files(source):
    files = []
    for name in ("NyrexVJ.uplugin", "README.md", "LICENSE"):
        if not os.path.isfile(os.path.join(source, name)):
            raise PackageError("the plugin folder has no " + name)
        files.append(name)
    for folder, endings in (("Config", (".ini",)), ("Source", SOURCE_ENDINGS), ("Resources", (".png",))):
        base = os.path.join(source, folder)
        if not os.path.isdir(base):
            if folder == "Resources":
                continue
            raise PackageError("the plugin folder has no " + folder + " folder")
        for path, dirs, names in os.walk(base):
            dirs[:] = sorted(d for d in dirs if not d.startswith(".") and d != "__pycache__")
            for name in sorted(names):
                if name.startswith(".") or not name.endswith(endings):
                    continue
                files.append(os.path.relpath(os.path.join(path, name), source).replace(os.sep, "/"))
    return files


def engine_version_entry(text):
    match = re.fullmatch(r"(\d+)\.(\d+)(?:\.(\d+))?", text or "")
    if match is None:
        raise PackageError("the engine version must look like 5.5 or 5.5.0, not " + repr(text))
    major, minor = int(match.group(1)), int(match.group(2))
    if major != 5:
        raise PackageError("the plugin is written for Unreal Engine 5; " + text + " is not a target")
    return "%d.%d.0" % (major, minor)


def read_uplugin(path):
    with open(path, encoding="utf-8") as handle:
        return json.load(handle)


def stage(out, engine_version=None, source=PLUGIN, force=False):
    out = os.path.abspath(out)
    files = plugin_files(source)
    target = os.path.join(out, "NyrexVJ")
    if os.path.exists(target):
        if not force:
            raise PackageError(target + " exists already; use --force to replace it")
        shutil.rmtree(target)
    os.makedirs(target)
    for name in files:
        destination = os.path.join(target, name)
        os.makedirs(os.path.dirname(destination), exist_ok=True)
        shutil.copyfile(os.path.join(source, name), destination)
    description = read_uplugin(os.path.join(target, "NyrexVJ.uplugin"))
    stamped = None
    if engine_version is not None:
        stamped = engine_version_entry(engine_version)
        description["EngineVersion"] = stamped
        with open(os.path.join(target, "NyrexVJ.uplugin"), "w", encoding="utf-8", newline="\n") as handle:
            handle.write(json.dumps(description, indent="\t") + "\n")
    version = description.get("VersionName", "unknown")
    archive = os.path.join(out, "NyrexVJ-UnrealPlugin-" + version + ("-UE" + stamped.rsplit(".", 1)[0] if stamped else "") + "-source.zip")
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as bundle:
        for name in files:
            info = zipfile.ZipInfo("NyrexVJ/" + name, ZIP_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            with open(os.path.join(target, name), "rb") as handle:
                bundle.writestr(info, handle.read())
    return {"folder": target, "archive": archive, "files": files, "version": version, "engineVersion": stamped}


def read_engine(ue_root):
    version_file = os.path.join(ue_root, "Engine", "Build", "Build.version")
    if not os.path.isfile(version_file):
        raise PackageError(ue_root + " is not an Unreal Engine folder: Engine/Build/Build.version is missing")
    with open(version_file, encoding="utf-8") as handle:
        data = json.load(handle)
    try:
        major, minor, patch = int(data["MajorVersion"]), int(data["MinorVersion"]), int(data.get("PatchVersion", 0))
    except (KeyError, TypeError, ValueError):
        raise PackageError(version_file + " has no readable MajorVersion and MinorVersion")
    return {"version": "%d.%d.%d" % (major, minor, patch), "changelist": data.get("Changelist"), "branch": data.get("BranchName")}


def run_uat_path(ue_root, windows=None):
    windows = os.name == "nt" if windows is None else windows
    path = os.path.join(ue_root, "Engine", "Build", "BatchFiles", "RunUAT.bat" if windows else "RunUAT.sh")
    if not os.path.isfile(path):
        raise PackageError("the engine tool " + path + " is missing")
    return path


def count_lines(lines):
    errors = [line for line in lines if ERROR_LINE.search(line)]
    warnings = [line for line in lines if WARNING_LINE.search(line) and not ERROR_LINE.search(line)]
    return errors, warnings


def build(ue_root, out, platforms, tester=None, force=False, extra=None):
    out = os.path.abspath(out)
    ue_root = os.path.abspath(ue_root)
    for name in platforms:
        if name not in PLATFORMS:
            raise PackageError("unknown platform " + name + "; the plugin is meant for " + ", ".join(PLATFORMS))
    engine = read_engine(ue_root)
    if not engine["version"].startswith("5."):
        raise PackageError("Unreal Engine " + engine["version"] + " is not a target; the plugin needs Unreal Engine 5")
    tool = run_uat_path(ue_root)
    staged = stage(os.path.join(out, "stage"), engine["version"].rsplit(".", 1)[0], force=force)
    package = os.path.join(out, "package", "NyrexVJ")
    if os.path.exists(package):
        if not force:
            raise PackageError(package + " exists already; use --force to replace it")
        shutil.rmtree(package)
    command = [tool, "BuildPlugin", "-Plugin=" + os.path.join(staged["folder"], "NyrexVJ.uplugin"), "-Package=" + package, "-TargetPlatforms=" + "+".join(platforms)] + list(extra or [])
    stamp = datetime.datetime.now(datetime.timezone.utc)
    log_path = os.path.join(out, "build-" + stamp.strftime("%Y%m%d-%H%M%S") + ".log")
    lines = []
    with open(log_path, "w", encoding="utf-8") as log:
        process = subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
        for line in process.stdout:
            log.write(line)
            sys.stdout.write(line)
            lines.append(line.rstrip("\n"))
        code = process.wait()
    errors, warnings = count_lines(lines)
    record = {
        "test": "M-UNREAL-1",
        "pluginVersion": staged["version"],
        "engine": engine,
        "platforms": list(platforms),
        "os": platform.platform(),
        "command": command,
        "date": stamp.isoformat(),
        "tester": tester or getpass.getuser(),
        "exitCode": code,
        "errors": len(errors),
        "warnings": len(warnings),
        "errorLines": errors[:50],
        "log": log_path,
        "package": package if code == 0 and os.path.isdir(package) else None,
        "result": "built" if code == 0 and not errors else "failed",
    }
    record_path = os.path.join(out, "build-record.json")
    with open(record_path, "w", encoding="utf-8") as handle:
        json.dump(record, handle, indent=2)
        handle.write("\n")
    record["recordPath"] = record_path
    return record


def main(argv=None):
    parser = argparse.ArgumentParser(description="Stage, zip or build the NyrexVJ Unreal Engine plugin. The plugin folder of the repository is never changed.")
    commands = parser.add_subparsers(dest="command", required=True)
    stage_parser = commands.add_parser("stage", help="copy the files the plugin needs into OUT/NyrexVJ and write a source zip")
    stage_parser.add_argument("--out", required=True)
    stage_parser.add_argument("--engine-version", help="write EngineVersion (for example 5.5) into the copied NyrexVJ.uplugin")
    stage_parser.add_argument("--force", action="store_true")
    build_parser = commands.add_parser("build", help="stage the plugin and run the engine's BuildPlugin step on the copy")
    build_parser.add_argument("--ue-root", required=True, help="the folder that holds Engine/")
    build_parser.add_argument("--out", required=True)
    build_parser.add_argument("--platforms", default="Win64", help="Win64, Linux or Mac, several joined by +")
    build_parser.add_argument("--tester")
    build_parser.add_argument("--force", action="store_true")
    build_parser.add_argument("extra", nargs="*", help="more arguments for RunUAT after --")
    args = parser.parse_args(argv)
    try:
        if args.command == "stage":
            result = stage(args.out, args.engine_version, force=args.force)
            print("staged %d files of plugin %s into %s" % (len(result["files"]), result["version"], result["folder"]))
            print("archive: " + result["archive"])
            if result["engineVersion"]:
                print("EngineVersion in the copy: " + result["engineVersion"])
            return 0
        record = build(args.ue_root, args.out, [p for p in args.platforms.split("+") if p], args.tester, args.force, args.extra)
        print("%s with Unreal Engine %s: exit code %d, %d errors, %d warnings" % (record["result"], record["engine"]["version"], record["exitCode"], record["errors"], record["warnings"]))
        print("record: " + record["recordPath"])
        return 0 if record["result"] == "built" else 1
    except PackageError as error:
        print("package_unreal_plugin: " + str(error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
