import hashlib
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_release as c

def header(major, minor, extra="int value;\n"):
    return "#define NYREXVJ_PLUGIN_API_MAJOR %du\n#define NYREXVJ_PLUGIN_API_MINOR %du\n%s" % (major, minor, extra)


def frozen_line(text, folder):
    return "%s  %s/nyrexvj_plugin.h\n" % (hashlib.sha256(text.replace("\r\n", "\n").encode("utf-8")).hexdigest(), folder)


FILES = {
    "CMakeLists.txt": "project(NyrexVJ VERSION 1.2.3 LANGUAGES C CXX)\n",
    "CHANGELOG.md": "# Changelog\n\n## 1.2.3 - 2026-01-02\n\nx\n\n## 1.2.2 - 2026-01-01\n\ny\n",
    "CHANGELOG.de.md": "# Changelog\n\n## 1.2.3 - 2026-01-02\n\nx\n\n## 1.2.2 - 2026-01-01\n\ny\n",
    "README.md": "# NyrexVJ\n\n> Status: v1.2.3. Text\n\n| `--soak N` | run |\n",
    "README.de.md": "# NyrexVJ\n\n> Stand: v1.2.3. Text\n\n| `--soak N` | Lauf |\n",
    "CONTRIBUTING.md": "x\n",
    "AGENTS.md": "x\n",
    "src/main.cpp": 'if (arg == "--soak") {}\n',
    "docs/DECISIONS.md": "| [0001](adr/0001-first.md) | First | ok |\n",
    "docs/adr/0001-first.md": "# first\n",
    "docs/RELEASE.md": "x\n",
    "docs/COMPATIBILITY.md": "x\n",
    "docs/KNOWN_ISSUES.md": "Checked at version: 1.2.3\n",
    "docs/templates/measurement-report.json": "{}\n",
    "docs/templates/test-log.md": "x\n",
    "tests/hardware/gates.json": "{}\n",
    "scripts/release_gate.py": "x\n",
    "scripts/release_evidence.py": "x\n",
    "tests/plugins/abi/FROZEN.sha256": frozen_line(header(1, 0), "v1_0") + frozen_line(header(1, 1), "v1_1"),
    "tests/plugins/abi/v1_0/nyrexvj_plugin.h": header(1, 0),
    "tests/plugins/abi/v1_1/nyrexvj_plugin.h": header(1, 1),
    "tests/plugins/abi_layout_v1_0.c": "x\n",
    "tests/plugins/abi_layout_v1_1.c": "x\n",
    "plugins/include/nyrexvj_plugin.h": header(1, 2, "int value;\nint more;\n"),
    ".github/workflows/build.yml": "run: python3 scripts/release_gate.py\n  gates: tests/hardware/gates.json\n",
}


def build(folder, **changes):
    files = dict(FILES)
    files.update(changes)
    for path, text in files.items():
        if text is None:
            continue
        full = os.path.join(folder, path)
        os.makedirs(os.path.dirname(full), exist_ok=True)
        with open(full, "w", encoding="utf-8", newline="\n") as handle:
            handle.write(text)


def problems(**changes):
    with tempfile.TemporaryDirectory() as folder:
        build(folder, **changes)
        return c.run(folder)[0]


def release_problems(**changes):
    with tempfile.TemporaryDirectory() as folder:
        build(folder, **changes)
        return c.run(folder, release=True)[0]


class Consistency(unittest.TestCase):
    def test_a_consistent_tree_has_no_problems(self):
        self.assertEqual(problems(), [])

    def test_the_real_repository_is_consistent(self):
        found, version = c.run(c.ROOT)
        self.assertEqual(found, [])
        self.assertRegex(version, r"^\d+\.\d+\.\d+$")

    def test_a_build_file_that_lags_behind_the_changelog_is_caught(self):
        found = problems(**{"CMakeLists.txt": "project(NyrexVJ VERSION 1.2.2 LANGUAGES C CXX)\n"})
        self.assertTrue(any("CHANGELOG.md: newest entry is 1.2.3 but CMakeLists.txt says 1.2.2" in item for item in found))
        self.assertTrue(any("README.md says status 1.2.3" in item for item in found))

    def test_a_readme_status_that_lags_is_caught_in_both_languages(self):
        found = problems(**{"README.md": FILES["README.md"].replace("v1.2.3", "v1.2.2"), "README.de.md": FILES["README.de.md"].replace("v1.2.3", "v1.2.0")})
        self.assertEqual(len([item for item in found if "README" in item]), 2)

    def test_a_missing_german_changelog_entry_is_caught(self):
        found = problems(**{"CHANGELOG.de.md": "# Changelog\n\n## 1.2.3 - 2026-01-02\n\nx\n"})
        self.assertTrue(any("list different versions: 1.2.2" in item for item in found))

    def test_a_bad_date_and_a_wrong_order_are_caught(self):
        found = problems(**{"CHANGELOG.md": "## 1.2.3 - 2026-13-45\n\n## 1.2.2 - 2026-01-01\n\n## 1.2.4 - 2026-01-03\n"})
        self.assertTrue(any("not a date" in item for item in found))
        self.assertTrue(any("descending" in item for item in found))

    def test_an_adr_without_a_row_and_a_row_without_a_file_are_caught(self):
        found = problems(**{"docs/adr/0002-second.md": "# second\n"})
        self.assertTrue(any("no row for docs/adr/0002-second.md" in item for item in found))
        found = problems(**{"docs/DECISIONS.md": FILES["docs/DECISIONS.md"] + "| [0003](adr/0003-gone.md) | Gone | ok |\n"})
        self.assertTrue(any("missing file: docs/adr/0003-gone.md" in item for item in found))

    def test_a_row_that_links_the_wrong_number_is_caught(self):
        found = problems(**{"docs/DECISIONS.md": "| [0002](adr/0001-first.md) | First | ok |\n"})
        self.assertTrue(any("row 0002 links to 0001-first.md" in item for item in found))

    def test_an_undocumented_option_is_caught(self):
        found = problems(**{"src/main.cpp": 'if (arg == "--soak") {}\nif (arg == "--new-thing") {}\n'})
        self.assertTrue(any("--new-thing" in item for item in found))

    def test_an_option_in_only_one_readme_is_caught(self):
        found = problems(**{"README.de.md": "> Stand: v1.2.3.\n"})
        self.assertTrue(any("only one language" in item for item in found))

    def test_a_workflow_that_names_a_missing_script_is_caught(self):
        found = problems(**{".github/workflows/build.yml": "run: python3 scripts/not_there.py\n"})
        self.assertTrue(any("scripts/not_there.py" in item for item in found))

    def test_a_missing_release_document_is_caught(self):
        found = problems(**{"docs/RELEASE.md": None})
        self.assertTrue(any("docs/RELEASE.md" in item for item in found))

    def test_known_issues_must_name_a_version_and_not_a_future_one(self):
        self.assertTrue(any("no line" in item for item in problems(**{"docs/KNOWN_ISSUES.md": "x\n"})))
        self.assertTrue(any("newer version" in item for item in problems(**{"docs/KNOWN_ISSUES.md": "Checked at version: 9.0.0\n"})))


class FrozenHeaders(unittest.TestCase):
    def abi(self, **changes):
        return [item for item in problems(**changes)]

    def test_the_consistent_tree_passes_with_a_live_header_that_is_newer_than_every_frozen_one(self):
        self.assertEqual(self.abi(), [])

    def test_a_changed_frozen_header_is_caught_and_named(self):
        found = self.abi(**{"tests/plugins/abi/v1_1/nyrexvj_plugin.h": header(1, 1, "int value;\nint added;\n")})
        self.assertEqual(len(found), 1)
        self.assertIn("tests/plugins/abi/v1_1/nyrexvj_plugin.h changed", found[0])
        self.assertIn("never edited", found[0])

    def test_even_a_blank_line_changes_the_hash(self):
        found = self.abi(**{"tests/plugins/abi/v1_0/nyrexvj_plugin.h": header(1, 0) + "\n"})
        self.assertTrue(any("v1_0/nyrexvj_plugin.h changed" in item for item in found))

    def test_windows_line_endings_of_an_unchanged_header_are_not_a_change(self):
        crlf = header(1, 1).replace("\n", "\r\n")
        self.assertEqual(self.abi(**{"tests/plugins/abi/v1_1/nyrexvj_plugin.h": crlf}), [])
        crlf_list = (frozen_line(header(1, 0), "v1_0") + frozen_line(header(1, 1), "v1_1")).replace("\n", "\r\n")
        self.assertEqual(self.abi(**{"tests/plugins/abi/FROZEN.sha256": crlf_list}), [])

    def test_a_header_folder_without_a_hash_is_caught(self):
        found = self.abi(**{"tests/plugins/abi/v1_2/nyrexvj_plugin.h": header(1, 2), "tests/plugins/abi_layout_v1_2.c": "x\n"})
        self.assertTrue(any("v1_2/nyrexvj_plugin.h has no hash" in item for item in found))

    def test_a_hash_without_a_file_and_a_missing_hash_file_are_caught(self):
        found = self.abi(**{"tests/plugins/abi/v1_1/nyrexvj_plugin.h": None})
        self.assertTrue(any("names tests/plugins/abi/v1_1/nyrexvj_plugin.h, which does not exist" in item for item in found))
        found = self.abi(**{"tests/plugins/abi/FROZEN.sha256": None})
        self.assertTrue(any("no hash file" in item for item in found))

    def test_a_malformed_or_repeated_line_is_caught(self):
        good = FILES["tests/plugins/abi/FROZEN.sha256"]
        self.assertTrue(any("is not '<sha256>" in item for item in self.abi(**{"tests/plugins/abi/FROZEN.sha256": good + "not a hash line\n"})))
        self.assertTrue(any("names v1_0/nyrexvj_plugin.h twice" in item for item in self.abi(**{"tests/plugins/abi/FROZEN.sha256": good + good.splitlines()[0] + "\n"})))
        self.assertTrue(any("is not '<sha256>" in item for item in self.abi(**{"tests/plugins/abi/FROZEN.sha256": good.replace("v1_0/", "../v1_0/")})))

    def test_a_header_that_declares_another_api_than_its_folder_is_caught(self):
        text = header(1, 2)
        found = self.abi(**{"tests/plugins/abi/v1_1/nyrexvj_plugin.h": text, "tests/plugins/abi/FROZEN.sha256": frozen_line(header(1, 0), "v1_0") + frozen_line(text, "v1_1")})
        self.assertTrue(any("declares API 1.2, the folder says 1.1" in item for item in found))

    def test_a_frozen_header_needs_its_layout_test(self):
        found = self.abi(**{"tests/plugins/abi_layout_v1_1.c": None})
        self.assertTrue(any("no layout test tests/plugins/abi_layout_v1_1.c" in item for item in found))

    def test_the_live_header_may_not_change_after_its_version_is_frozen(self):
        found = self.abi(**{"plugins/include/nyrexvj_plugin.h": header(1, 1, "int value;\nint changed;\n")})
        self.assertTrue(any("differs from the frozen header of its own API version 1.1" in item for item in found))
        self.assertEqual(self.abi(**{"plugins/include/nyrexvj_plugin.h": header(1, 1)}), [])

    def test_a_live_header_that_is_older_than_a_frozen_one_is_caught(self):
        found = self.abi(**{"plugins/include/nyrexvj_plugin.h": header(1, 0)})
        self.assertTrue(any("older than the frozen 1.1" in item for item in found))

    def test_a_live_header_without_a_version_is_caught(self):
        self.assertTrue(any("declares no API version" in item for item in self.abi(**{"plugins/include/nyrexvj_plugin.h": "int x;\n"})))

    def test_the_real_frozen_headers_match_their_hashes_and_cover_every_folder(self):
        self.assertEqual(c.check_abi(c.ROOT), [])
        frozen, found = c.read_frozen(c.ROOT)
        self.assertEqual(found, [])
        folders = sorted(name for name in os.listdir(os.path.join(c.ROOT, c.ABI_FOLDER)) if os.path.isdir(os.path.join(c.ROOT, c.ABI_FOLDER, name)))
        self.assertEqual(sorted(path.split("/")[0] for path in frozen), folders)
        for name in ("v1_0", "v1_1", "v1_2"):
            self.assertIn(name + "/nyrexvj_plugin.h", frozen)


class ReleaseMode(unittest.TestCase):
    def test_release_mode_needs_the_known_issues_checked_at_this_version(self):
        self.assertEqual(release_problems(), [])
        found = release_problems(**{"docs/KNOWN_ISSUES.md": "Checked at version: 1.2.2\n"})
        self.assertTrue(any("release check" in item for item in found))

    def test_release_mode_refuses_a_future_date(self):
        text = "## 1.2.3 - 2999-01-01\n"
        found = release_problems(**{"CHANGELOG.md": text, "CHANGELOG.de.md": text})
        self.assertTrue(any("future" in item for item in found))


if __name__ == "__main__":
    unittest.main()
