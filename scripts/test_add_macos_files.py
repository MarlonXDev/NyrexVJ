import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SCRIPT = os.path.join(ROOT, "scripts", "add_macos_files.sh")
COMMIT = "a" * 40
OTHER = "b" * 40

FAKE = r'''#!/usr/bin/env python3
import json
import os
import shutil
import sys

state = os.environ["FAKE_GH_STATE"]
args = sys.argv[1:]
with open(os.path.join(state, "calls.txt"), "a", encoding="utf-8") as handle:
    handle.write(json.dumps(args) + "\n")
if args[0] == "api":
    path = os.path.join(state, "tags", args[1].rsplit("/", 1)[1])
    if not os.path.exists(path):
        sys.exit(1)
    print(open(path, encoding="utf-8").read())
    sys.exit(0)
assert args[0] == "release", args
action, tag = args[1], args[2]
release = os.path.join(state, "releases", tag)
if not os.path.isdir(release):
    sys.exit(1)
if action == "view":
    if "--json" in args:
        assert args[args.index("--json") + 1] == "body", args
        sys.stdout.write(open(os.path.join(release, "body"), encoding="utf-8").read() + "\n")
elif action == "download":
    name = args[args.index("--pattern") + 1]
    shutil.copy(os.path.join(release, "assets", name), args[args.index("--dir") + 1])
elif action == "upload":
    assert "--clobber" in args, args
    for item in args[3:]:
        if not item.startswith("--"):
            shutil.copy(item, os.path.join(release, "assets"))
elif action == "edit":
    shutil.copy(args[args.index("--notes-file") + 1], os.path.join(release, "body"))
else:
    raise SystemExit("unexpected call: %r" % args)
'''


def usable():
    return os.name == "posix" and shutil.which("bash") and shutil.which("sha256sum")


@unittest.skipUnless(usable(), "needs bash and sha256sum")
class AddMacosFiles(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.mkdtemp(prefix="nvj-mac-")
        self.addCleanup(shutil.rmtree, self.folder, True)
        self.state = os.path.join(self.folder, "state")
        self.dist = os.path.join(self.folder, "dist")
        self.tree = os.path.join(self.folder, "tree")
        self.bin = os.path.join(self.folder, "bin")
        for path in (os.path.join(self.state, "tags"), os.path.join(self.state, "releases"), self.dist, self.tree, self.bin):
            os.makedirs(path)
        tool = os.path.join(self.bin, "gh")
        self.write(tool, FAKE)
        os.chmod(tool, 0o755)
        self.write(os.path.join(self.tree, "CMakeLists.txt"), "cmake_minimum_required(VERSION 3.20)\nproject(NyrexVJ VERSION 1.2.3 LANGUAGES C CXX)\n")
        self.archive = b"the universal app"
        with open(os.path.join(self.dist, "NyrexVJ-macos.zip"), "wb") as handle:
            handle.write(self.archive)
        self.line = hashlib.sha256(self.archive).hexdigest() + "  NyrexVJ-macos.zip\n"
        self.write(os.path.join(self.dist, "SHA256SUMS-macos.txt"), self.line)
        self.note = subprocess.run(["bash", SCRIPT, "--note"], check=True, capture_output=True, text=True).stdout

    def write(self, path, text):
        with open(path, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text)

    def read(self, *parts):
        with open(os.path.join(self.state, *parts), encoding="utf-8") as handle:
            return handle.read()

    def release(self, tag, commit, body="", sums="1  NyrexVJ.exe\n2  NyrexVJ-linux-x64\n"):
        os.makedirs(os.path.join(self.state, "releases", tag, "assets"))
        self.write(os.path.join(self.state, "releases", tag, "body"), body)
        self.write(os.path.join(self.state, "releases", tag, "assets", "SHA256SUMS.txt"), sums)
        self.write(os.path.join(self.state, "tags", tag), commit)

    def run_script(self, ref="refs/heads/main", expected=0):
        env = dict(os.environ, PATH=self.bin + os.pathsep + os.environ["PATH"], FAKE_GH_STATE=self.state, GITHUB_REF=ref, GITHUB_REF_NAME=ref.rsplit("/", 1)[1], GITHUB_SHA=COMMIT, GITHUB_REPOSITORY="owner/name")
        done = subprocess.run(["bash", SCRIPT, self.dist], cwd=self.tree, env=env, capture_output=True, text=True)
        self.assertEqual(done.returncode, expected, done.stdout + done.stderr)
        return done.stdout

    def assets(self, tag):
        return sorted(os.listdir(os.path.join(self.state, "releases", tag, "assets")))

    def test_both_releases_of_the_commit_get_the_files_the_sum_and_lose_the_note(self):
        self.release("nightly", COMMIT, "Automatic build\n")
        self.release("v1.2.3", COMMIT, "- New: one\n- Fix: two\n" + self.note)
        self.run_script()
        for tag in ("nightly", "v1.2.3"):
            self.assertEqual(self.assets(tag), ["NyrexVJ-macos.zip", "SHA256SUMS.txt"])
            self.assertEqual(self.read("releases", tag, "assets", "SHA256SUMS.txt"), "1  NyrexVJ.exe\n2  NyrexVJ-linux-x64\n" + self.line)
        self.assertEqual(self.read("releases", "nightly", "body"), "Automatic build\n")
        body = self.read("releases", "v1.2.3", "body")
        self.assertIn("- New: one\n- Fix: two\n", body)
        self.assertNotIn("macOS files", body)

    def test_a_release_of_another_commit_is_left_alone(self):
        self.release("nightly", OTHER)
        self.release("v1.2.3", OTHER, "old" + self.note)
        out = self.run_script()
        self.assertIn("does not belong to this commit", out)
        for tag in ("nightly", "v1.2.3"):
            self.assertEqual(self.assets(tag), ["SHA256SUMS.txt"])
        self.assertIn(self.note.strip(), self.read("releases", "v1.2.3", "body"))

    def test_a_second_run_does_not_write_the_sum_twice(self):
        self.release("v1.2.3", COMMIT, "text" + self.note)
        self.run_script()
        self.run_script()
        self.assertEqual(self.read("releases", "v1.2.3", "assets", "SHA256SUMS.txt").count("NyrexVJ-macos.zip"), 1)

    def test_a_missing_release_is_no_error(self):
        self.release("nightly", COMMIT)
        self.write(os.path.join(self.state, "tags", "v1.2.3"), COMMIT)
        self.assertIn("There is no release v1.2.3", self.run_script())
        self.assertEqual(self.assets("nightly"), ["NyrexVJ-macos.zip", "SHA256SUMS.txt"])

    def test_a_pushed_tag_changes_only_its_own_release(self):
        self.release("nightly", COMMIT)
        self.release("v1.2.3", OTHER, "text" + self.note)
        self.run_script("refs/tags/v1.2.3")
        self.assertEqual(self.assets("v1.2.3"), ["NyrexVJ-macos.zip", "SHA256SUMS.txt"])
        self.assertEqual(self.assets("nightly"), ["SHA256SUMS.txt"])

    def test_a_wrong_sum_or_a_missing_file_changes_nothing(self):
        self.release("v1.2.3", COMMIT)
        self.write(os.path.join(self.dist, "SHA256SUMS-macos.txt"), "0" * 64 + "  NyrexVJ-macos.zip\n")
        self.run_script(expected=1)
        os.remove(os.path.join(self.dist, "NyrexVJ-macos.zip"))
        self.run_script(expected=1)
        self.assertEqual(self.assets("v1.2.3"), ["SHA256SUMS.txt"])
        self.assertFalse(os.path.exists(os.path.join(self.state, "calls.txt")))

    def test_every_call_names_the_release_and_none_deletes(self):
        self.release("nightly", COMMIT)
        self.release("v1.2.3", COMMIT, self.note)
        self.run_script()
        calls = [json.loads(line) for line in self.read("calls.txt").splitlines()]
        self.assertTrue(calls)
        for call in calls:
            self.assertNotIn("delete", call)
            self.assertNotIn("--draft", call)
            self.assertNotIn("--prerelease", call)


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]], verbosity=1)
