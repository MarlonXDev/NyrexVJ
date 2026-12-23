import argparse
import json
import os
import re
import shutil
import subprocess
import sys
import time
import urllib.error
import urllib.request

REPOSITORY = "BtbN/FFmpeg-Builds"
LATEST = "https://github.com/%s/releases/download/latest/" % REPOSITORY
RELEASES = "https://api.github.com/repos/%s/releases?per_page=10" % REPOSITORY
NAME = "ffmpeg-n8.1-latest-linux64-lgpl-shared-8.1.tar.xz"
PAUSES = (0, 20, 60, 120, 240, 300)
TIMEOUT = 60


def request_for(address, token):
    request = urllib.request.Request(address)
    if token and address.startswith("https://api.github.com/"):
        request.add_header("Authorization", "Bearer " + token)
    return request


def dated_addresses(name, releases):
    head, _, tail = name.partition("-latest-")
    wanted = re.compile("%s(?:[.-][0-9A-Za-z.-]+)?-%s" % (re.escape(head), re.escape(tail)))
    found = []
    for release in releases:
        if release.get("tag_name") != "latest":
            found += [asset["browser_download_url"] for asset in release.get("assets", []) if wanted.fullmatch(asset.get("name", ""))]
    return found


def download(address, target, token, open_address):
    try:
        with open_address(request_for(address, token), timeout=TIMEOUT) as answer, open(target, "wb") as handle:
            shutil.copyfileobj(answer, handle)
        return ""
    except (OSError, urllib.error.URLError, ValueError) as error:
        return str(error) or type(error).__name__


def addresses(name, token, open_address):
    yield LATEST + name
    try:
        with open_address(request_for(RELEASES, token), timeout=TIMEOUT) as answer:
            releases = json.loads(answer.read().decode("utf-8"))
        yield from dated_addresses(name, releases if isinstance(releases, list) else [])
    except (OSError, urllib.error.URLError, ValueError) as error:
        print("the list of releases cannot be read: %s" % error, flush=True)


def fetch(name, target, token="", open_address=urllib.request.urlopen, pause=time.sleep, pauses=PAUSES):
    for seconds in pauses:
        if seconds:
            print("next attempt in %d s" % seconds, flush=True)
            pause(seconds)
        for address in addresses(name, token, open_address):
            problem = download(address, target, token, open_address)
            if not problem:
                return address
            print("%s: %s" % (address, problem), flush=True)
    return ""


def unpack(archive, folder):
    os.makedirs(folder, exist_ok=True)
    subprocess.run(["tar", "-xJf", archive, "-C", folder], check=True)
    roots = sorted(entry.path for entry in os.scandir(folder) if entry.is_dir())
    return os.path.abspath(roots[0]) if roots else ""


def main(argv=None, **parts):
    parser = argparse.ArgumentParser(description="Downloads the FFmpeg libraries for a build on GitHub. The files of the newest build are replaced once a day and are missing for some minutes then, so it tries again and also takes the dated builds.")
    parser.add_argument("--name", default=NAME)
    parser.add_argument("--folder", default="ffmpeg-sdk")
    parser.add_argument("--need", action="append", default=[], help="a file that has to be in the archive")
    parser.add_argument("--env-file", default="", help="FFMPEG_SDK=<folder> is added to this file, for $GITHUB_ENV")
    args = parser.parse_args(argv)
    archive = os.path.abspath(args.folder) + ".tar.xz"
    address = fetch(args.name, archive, os.environ.get("GITHUB_TOKEN", ""), **parts)
    if not address:
        print("FFmpeg could not be downloaded")
        return 1
    print("downloaded %s, %.1f MB" % (address, os.path.getsize(archive) / 1e6), flush=True)
    root = unpack(archive, args.folder)
    os.remove(archive)
    missing = [need for need in args.need if not os.path.isfile(os.path.join(root, need))]
    if not root or missing:
        print("the archive has no %s" % ", ".join(missing or ["folder"]))
        return 1
    if args.env_file:
        with open(args.env_file, "a", encoding="utf-8", newline="\n") as handle:
            handle.write("FFMPEG_SDK=%s\n" % root)
    print("FFmpeg is in %s" % root)
    return 0


if __name__ == "__main__":
    sys.exit(main())
