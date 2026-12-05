import hashlib
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import archive_versions as a


def fake_program(path, windows, size=700 * 1024, fill=b"x"):
    head = b"MZ" if windows else b"\x7fELF"
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(head + fill * (size - len(head)))


class VersionTextTests(unittest.TestCase):
    def test_version_from_cmake(self):
        self.assertEqual(a.version_from_cmake("project(NyrexVJ VERSION 0.114.0 LANGUAGES C CXX)"), "0.114.0")
        self.assertEqual(a.version_from_cmake("project( NyrexVJ  VERSION 1.2.3)"), "1.2.3")
        self.assertIsNone(a.version_from_cmake("project(Other VERSION 1.2.3)"))
        self.assertIsNone(a.version_from_cmake(""))

    def test_version_key_orders_numbers_not_text(self):
        names = ["0.9.0", "0.87.0", "0.114.0", "0.28.0"]
        self.assertEqual(sorted(names, key=a.version_key), ["0.9.0", "0.28.0", "0.87.0", "0.114.0"])

    def test_changelog_section(self):
        text = "# Changelog\n\nintro\n\n## 0.114.0 - 2026-12-05\n- New: a\n- Fix: b\n\n## 0.113.0 - 2026-12-05\n- New: c\n"
        self.assertEqual(a.changelog_section(text, "0.114.0"), "- New: a\n- Fix: b")
        self.assertEqual(a.changelog_section(text, "0.113.0"), "- New: c")
        self.assertEqual(a.changelog_section(text, "0.1.0"), "")
        self.assertEqual(a.changelog_section("## [1.0.0] - x\n- New: z\n", "1.0.0"), "- New: z")
        self.assertEqual(a.changelog_section("## 0.11.0 - x\n- New: z\n", "0.1.0"), "")

    def test_parse_sums(self):
        h1 = "a" * 64
        h2 = "B" * 64
        sums = a.parse_sums("%s  NyrexVJ.exe\n%s *NyrexVJ-linux-x64\r\nnot a line\n" % (h1, h2))
        self.assertEqual(sums, {"NyrexVJ.exe": h1, "NyrexVJ-linux-x64": h2.lower()})


class ProgramFileTests(unittest.TestCase):
    def test_looks_like_program(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fake_program(root / "w.exe", True)
            fake_program(root / "l", False)
            fake_program(root / "small", True, size=1000)
            self.assertTrue(a.looks_like_program(root / "w.exe", True))
            self.assertFalse(a.looks_like_program(root / "w.exe", False))
            self.assertTrue(a.looks_like_program(root / "l", False))
            self.assertFalse(a.looks_like_program(root / "small", True))

    def test_combined_sums_checks_listed_hashes(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            fake_program(root / "w.exe", True)
            actual = hashlib.sha256((root / "w.exe").read_bytes()).hexdigest()
            text = a.combined_sums([("NyrexVJ.exe", root / "w.exe")], [{"NyrexVJ.exe": actual}])
            self.assertEqual(text, "%s  NyrexVJ.exe\n" % actual)
            self.assertEqual(a.combined_sums([("NyrexVJ.exe", root / "w.exe")], [{}]), text)
            with self.assertRaises(ValueError):
                a.combined_sums([("NyrexVJ.exe", root / "w.exe")], [{"NyrexVJ.exe": "0" * 64}])


class PlanTests(unittest.TestCase):
    def runs(self):
        return [
            {"run_id": 1, "sha": "aaa", "created_at": "2026-01-01T00:00:00Z", "windows": True, "linux": True},
            {"run_id": 2, "sha": "bbb", "created_at": "2026-01-02T00:00:00Z", "windows": True, "linux": False},
            {"run_id": 3, "sha": "ccc", "created_at": "2026-01-03T00:00:00Z", "windows": True, "linux": True},
            {"run_id": 4, "sha": "ddd", "created_at": "2026-01-04T00:00:00Z", "windows": True, "linux": True},
            {"run_id": 5, "sha": "eee", "created_at": "2026-01-05T00:00:00Z", "windows": True, "linux": True},
        ]

    def versions(self):
        return {"aaa": "0.87.0", "bbb": "0.87.0", "ccc": "0.9.0", "ddd": "0.114.0", "eee": None}

    def test_group_takes_newest_first_and_skips_unknown(self):
        groups = a.group_candidates(self.runs(), lambda sha: self.versions()[sha])
        self.assertEqual(sorted(groups, key=a.version_key), ["0.9.0", "0.87.0", "0.114.0"])
        self.assertEqual([run["run_id"] for run in groups["0.87.0"]], [2, 1])

    def test_plan_skips_existing_current_and_filters(self):
        groups = a.group_candidates(self.runs(), lambda sha: self.versions()[sha])
        self.assertEqual(a.plan_versions(groups, set(), "0.115.0"), ["0.9.0", "0.87.0", "0.114.0"])
        self.assertEqual(a.plan_versions(groups, {"v0.87.0"}, "0.115.0"), ["0.9.0", "0.114.0"])
        self.assertEqual(a.plan_versions(groups, set(), "0.114.0"), ["0.9.0", "0.87.0"])
        self.assertEqual(a.plan_versions(groups, set(), "0.114.0", include_current=True), ["0.9.0", "0.87.0", "0.114.0"])
        self.assertEqual(a.plan_versions(groups, set(), "0.115.0", only=["0.87.0"]), ["0.87.0"])
        self.assertEqual(a.plan_versions(groups, {"v0.87.0", "v0.9.0", "v0.114.0"}, "0.115.0"), [])


class FakeGitHub:
    def __init__(self, target_refused=False, tag_refused=False, plain_refused_on=(), archive_refused=False, tree=True):
        self.target_refused = target_refused
        self.tag_refused = tag_refused
        self.plain_refused_on = set(plain_refused_on)
        self.archive_refused = archive_refused
        self.tree = tree
        self.refs = {}
        self.calls = []

    def refuse(self, text):
        return mock.Mock(returncode=1, stdout="", stderr="HTTP 403: " + text)

    def done(self, text=""):
        return mock.Mock(returncode=0, stdout=text, stderr="")

    def __call__(self, args, repo, check=True):
        self.calls.append(list(args))
        if args[0] == "release":
            if "--target" in args:
                return self.refuse("target") if self.target_refused else self.done()
            tag = args[2]
            if "tags/" + tag not in self.refs or self.refs["tags/" + tag] in self.plain_refused_on:
                return self.refuse("plain")
            return self.done()
        if "DELETE" in args:
            self.refs.pop(args[-1].split("/git/", 1)[1], None)
            return self.done()
        if args[1] == "-X" and args[3].endswith("/git/commits"):
            return self.refuse("commit") if self.archive_refused else self.done("def456\n")
        if "--jq" in args and ".tree.sha" in args:
            return self.done("tree999\n") if self.tree else self.refuse("tree")
        ref = [item for item in args if item.startswith("ref=refs/")][0][len("ref=refs/"):]
        sha = [item for item in args if item.startswith("sha=")][0][len("sha="):]
        if sha == "abc123" and self.tag_refused:
            return self.refuse("tag")
        if sha == "def456" and self.archive_refused:
            return self.refuse("archive tag")
        self.refs[ref] = sha
        return self.done()


class PublishReleaseTests(unittest.TestCase):
    def publish(self, fake):
        with mock.patch.object(a, "gh", fake):
            return a.publish_release("o/r", "0.105.0", "abc123", Path("notes.md"), ["a.exe", "SHA256SUMS.txt"])

    def test_commit_as_target_is_tried_first(self):
        fake = FakeGitHub()
        self.assertEqual(self.publish(fake), "commit as target")
        self.assertEqual(len(fake.calls), 1)
        call = fake.calls[0]
        self.assertEqual(call[:3], ["release", "create", "v0.105.0"])
        self.assertEqual(call[call.index("--target") + 1], "abc123")
        self.assertIn("--prerelease", call)
        self.assertEqual(call[-2:], ["a.exe", "SHA256SUMS.txt"])

    def test_tag_on_the_commit_when_the_commit_is_refused_as_target(self):
        fake = FakeGitHub(target_refused=True)
        self.assertEqual(self.publish(fake), "tag on the commit")
        self.assertEqual(len(fake.calls), 3)
        self.assertIn("ref=refs/tags/v0.105.0", fake.calls[1])
        self.assertIn("sha=abc123", fake.calls[1])
        self.assertNotIn("--target", fake.calls[2])
        self.assertEqual(fake.refs, {"tags/v0.105.0": "abc123"})

    def test_archive_commit_with_the_same_tree_when_the_commit_gets_no_tag(self):
        fake = FakeGitHub(target_refused=True, tag_refused=True)
        self.assertEqual(self.publish(fake), "tag on an archive commit")
        self.assertEqual(fake.refs, {"tags/v0.105.0": "def456"})
        commit_call = [call for call in fake.calls if call[:2] == ["api", "-X"] and call[3].endswith("/git/commits")][0]
        self.assertIn("tree=tree999", commit_call)
        self.assertIn("parents[]=abc123", commit_call)

    def test_tag_is_removed_again_when_the_release_still_fails(self):
        fake = FakeGitHub(target_refused=True, plain_refused_on={"abc123"})
        self.assertEqual(self.publish(fake), "tag on an archive commit")
        self.assertIn(["api", "-X", "DELETE", "repos/o/r/git/tags/v0.105.0"], fake.calls)
        self.assertEqual(fake.refs, {"tags/v0.105.0": "def456"})

    def test_every_refusal_is_reported_and_nothing_is_left_behind(self):
        fake = FakeGitHub(target_refused=True, tag_refused=True, archive_refused=True)
        with self.assertRaises(RuntimeError) as caught:
            self.publish(fake)
        message = str(caught.exception)
        for part in ("commit as target", "tag on the commit", "archive commit", "HTTP 403"):
            self.assertIn(part, message)
        self.assertEqual(fake.refs, {})

    def test_unreadable_tree_is_reported(self):
        fake = FakeGitHub(target_refused=True, tag_refused=True, tree=False)
        with self.assertRaises(RuntimeError) as caught:
            self.publish(fake)
        self.assertIn("tree of the commit is not readable", str(caught.exception))


class BuildReleaseTests(unittest.TestCase):
    def download(self, root, windows_sums=None, linux_wrong=False):
        def fake_gh(args, repo, check=True):
            name = args[args.index("-n") + 1]
            target = Path(args[args.index("-D") + 1])
            if name == a.WINDOWS_ARTIFACT:
                fake_program(target / a.WINDOWS_ASSET, True)
                exe_hash = hashlib.sha256((target / a.WINDOWS_ASSET).read_bytes()).hexdigest()
                (target / a.SUMS_ASSET).write_text("%s  %s\n" % (windows_sums or exe_hash, a.WINDOWS_ASSET))
            else:
                fake_program(target / a.LINUX_ASSET, linux_wrong)
                linux_hash = hashlib.sha256((target / a.LINUX_ASSET).read_bytes()).hexdigest()
                (target / "SHA256SUMS-linux.txt").write_text("%s  %s\n" % (linux_hash, a.LINUX_ASSET))
            return mock.Mock(returncode=0, stdout="", stderr="")
        return fake_gh

    def test_builds_assets_notes_and_combined_sums(self):
        changelog = "# Changelog\n\n## 0.87.0 - 2026-01-01\n- New: a\n\n## 0.86.0 - 2025-12-31\n- New: b\n"
        run = {"run_id": 7, "sha": "1234567890abcdef", "created_at": "x", "windows": True, "linux": True}
        with tempfile.TemporaryDirectory() as folder:
            with mock.patch.object(a, "gh", self.download(folder)), mock.patch.object(a, "git_show", return_value=changelog):
                assets, notes = a.build_release("o/r", "0.87.0", run, folder)
            names = sorted(Path(item).name for item in assets)
            self.assertEqual(names, sorted([a.WINDOWS_ASSET, a.LINUX_ASSET, a.SUMS_ASSET]))
            sums = a.parse_sums((Path(folder) / "v0.87.0" / a.SUMS_ASSET).read_text())
            self.assertEqual(set(sums), {a.WINDOWS_ASSET, a.LINUX_ASSET})
            text = notes.read_text()
            self.assertTrue(text.startswith("- New: a\n"))
            self.assertNotIn("- New: b", text)
            self.assertIn("1234567", text)

    def test_windows_only_build(self):
        run = {"run_id": 7, "sha": "1234567890abcdef", "created_at": "x", "windows": True, "linux": False}
        with tempfile.TemporaryDirectory() as folder:
            with mock.patch.object(a, "gh", self.download(folder)), mock.patch.object(a, "git_show", return_value=None):
                assets, notes = a.build_release("o/r", "0.28.0", run, folder)
            self.assertEqual(sorted(Path(item).name for item in assets), sorted([a.WINDOWS_ASSET, a.SUMS_ASSET]))
            self.assertTrue(notes.read_text().startswith("NyrexVJ 0.28.0"))

    def test_wrong_checksum_is_refused(self):
        run = {"run_id": 7, "sha": "1234567890abcdef", "created_at": "x", "windows": True, "linux": False}
        with tempfile.TemporaryDirectory() as folder:
            with mock.patch.object(a, "gh", self.download(folder, windows_sums="0" * 64)), mock.patch.object(a, "git_show", return_value=""):
                with self.assertRaises(ValueError):
                    a.build_release("o/r", "0.28.0", run, folder)

    def test_not_a_program_is_refused(self):
        run = {"run_id": 7, "sha": "1234567890abcdef", "created_at": "x", "windows": True, "linux": True}
        with tempfile.TemporaryDirectory() as folder:
            with mock.patch.object(a, "gh", self.download(folder, linux_wrong=True)), mock.patch.object(a, "git_show", return_value=""):
                with self.assertRaises(ValueError):
                    a.build_release("o/r", "0.28.0", run, folder)


if __name__ == "__main__":
    unittest.main()
