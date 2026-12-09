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
            self.assertTrue(notes.read_text().startswith("NyrexVJ v0.28.0"))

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


class ReleaseNotesTests(unittest.TestCase):
    changelog = "# Changelog\n\n## 0.121.0 - 2026-12-08\n- New: a\n\n## 0.120.0 - 2026-12-08\n- New: b\n"

    def test_previous_version_takes_the_next_lower_tag(self):
        tags = {"v0.119.4", "v0.120.0", "v0.121.0", "v0.122.0", "nightly", "v1.2"}
        self.assertEqual(a.previous_version("0.121.0", tags), "0.120.0")
        self.assertEqual(a.previous_version("0.10.0", {"v0.9.0", "v0.10.0"}), "0.9.0")
        self.assertIsNone(a.previous_version("0.1.0", {"v0.1.0", "nightly"}))

    def test_notes_have_the_section_the_compare_link_and_folded_evidence(self):
        evidence = "### Test evidence of this build\n\n| Check | Result |\n| --- | --- |\n| Job linux | success |\n"
        text = a.release_notes("0.121.0", self.changelog, "o/r", {"v0.120.0"}, evidence)
        self.assertTrue(text.startswith("- New: a\n"))
        self.assertNotIn("- New: b", text)
        self.assertIn("**Full Changelog**: https://github.com/o/r/compare/v0.120.0...v0.121.0", text)
        self.assertIn("<details>\n<summary>Test evidence of this build</summary>", text)
        self.assertIn("| Job linux | success |", text)
        self.assertNotIn("### Test evidence", text)
        self.assertTrue(text.rstrip().endswith("</details>"))

    def test_notes_without_section_tags_or_evidence(self):
        self.assertEqual(a.release_notes("0.5.0", "", "o/r", set()), "NyrexVJ v0.5.0\n")
        text = a.release_notes("0.121.0", self.changelog, "o/r", {"v0.120.0"}, footer="Archived build")
        self.assertIn("compare/v0.120.0...v0.121.0\n\nArchived build", text)
        self.assertNotIn("<details>", text)

    def test_tidy_plan_names_and_unmarks_version_releases_only(self):
        releases = [
            {"id": 1, "tag_name": "v0.119.4", "name": "NyrexVJ 0.119.4", "prerelease": True},
            {"id": 2, "tag_name": "v0.120.0", "name": "NyrexVJ v0.120.0", "prerelease": False},
            {"id": 3, "tag_name": "nightly", "name": "Nightly build 291", "prerelease": True},
            {"id": 4, "tag_name": "v0.118.0", "name": "NyrexVJ v0.118.0", "prerelease": True},
            {"id": 5, "tag_name": "v0.117.0", "name": "NyrexVJ 0.117.0", "prerelease": False, "draft": True},
        ]
        self.assertEqual(a.tidy_plan(releases), [(1, "v0.119.4", "NyrexVJ v0.119.4"), (4, "v0.118.0", "NyrexVJ v0.118.0")])

    def test_notes_mode_writes_the_file(self):
        with tempfile.TemporaryDirectory() as folder:
            Path(folder, "CHANGELOG.md").write_text(self.changelog)
            Path(folder, "evidence.md").write_text("### Test evidence of this build\n\nok\n")
            here = os.getcwd()
            os.chdir(folder)
            try:
                with mock.patch.object(a, "list_git_tags", return_value={"v0.120.0", "v0.121.0"}):
                    self.assertEqual(a.main(["--repo", "o/r", "--notes", "0.121.0", "--evidence", "evidence.md", "--out", "notes.md"]), 0)
                text = Path(folder, "notes.md").read_text()
            finally:
                os.chdir(here)
        self.assertIn("compare/v0.120.0...v0.121.0", text)
        self.assertIn("ok", text)


if __name__ == "__main__":
    unittest.main()
