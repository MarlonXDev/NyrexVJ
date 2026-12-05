import contextlib
import hashlib
import io
import json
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

    def test_a_changelog_line_without_a_kind_is_caught(self):
        found = problems(**{"CHANGELOG.md": FILES["CHANGELOG.md"].replace("\nx\n", "\n- New: x\n- plain line\n"), "CHANGELOG.de.md": FILES["CHANGELOG.de.md"].replace("\nx\n", "\n- Neu: x\n- Neu: y\n")})
        self.assertTrue(any("CHANGELOG.md: line 2 of version 1.2.3 does not start with" in item for item in found))

    def test_a_changelog_whose_kinds_differ_between_languages_is_caught(self):
        found = problems(**{"CHANGELOG.md": FILES["CHANGELOG.md"].replace("\nx\n", "\n- New: x\n- Fix: y\n"), "CHANGELOG.de.md": FILES["CHANGELOG.de.md"].replace("\nx\n", "\n- Neu: x\n- \u00c4nderung: y\n")})
        self.assertTrue(any("version 1.2.3 line 2 has another kind" in item for item in found))
        found = problems(**{"CHANGELOG.md": FILES["CHANGELOG.md"].replace("\nx\n", "\n- New: x\n"), "CHANGELOG.de.md": FILES["CHANGELOG.de.md"].replace("\nx\n", "\n- Neu: x\n- Neu: y\n")})
        self.assertTrue(any("version 1.2.3 has 1 lines in CHANGELOG.md and 2 in CHANGELOG.de.md" in item for item in found))

    def test_labelled_changelog_lines_in_both_languages_pass(self):
        found = problems(**{"CHANGELOG.md": FILES["CHANGELOG.md"].replace("\nx\n", "\n- New: a\n- Change: b\n- Fix: c\n- Removed: d\n- Note: e\n"), "CHANGELOG.de.md": FILES["CHANGELOG.de.md"].replace("\nx\n", "\n- Neu: a\n- \u00c4nderung: b\n- Fix: c\n- Entfernt: d\n- Hinweis: e\n")})
        self.assertEqual(found, [])

    def test_a_changelog_whose_lines_are_not_in_the_order_new_change_fix_removed_note_is_caught(self):
        found = problems(**{"CHANGELOG.md": FILES["CHANGELOG.md"].replace("\nx\n", "\n- New: a\n- Fix: b\n- Change: c\n"), "CHANGELOG.de.md": FILES["CHANGELOG.de.md"].replace("\nx\n", "\n- Neu: a\n- Fix: b\n- \u00c4nderung: c\n")})
        self.assertTrue(any("CHANGELOG.md: version 1.2.3 line 3 comes after a line of a later kind" in item for item in found))
        self.assertTrue(any("CHANGELOG.de.md: version 1.2.3 line 3 comes after a line of a later kind" in item for item in found))
        found = problems(**{"CHANGELOG.md": FILES["CHANGELOG.md"].replace("\nx\n", "\n- Removed: a\n- Fix: b\n"), "CHANGELOG.de.md": FILES["CHANGELOG.de.md"].replace("\nx\n", "\n- Entfernt: a\n- Fix: b\n")})
        self.assertEqual(len([item for item in found if "later kind" in item]), 2)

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


KI_MATRIX_FILES = {
    "tests/hardware/matrix.json": '{"areas": [{"id": "demo", "title": "Demo", "automated": [], "manual": []}]}\n',
    "tests/hardware/results.json": '{"results": []}\n',
    "docs/KNOWN_ISSUES.md": "Checked at version: 1.2.3\n\n## Open\n\n### KI-1 Something\n\n- **Area:** demo\n\n### KI-2 Another\n\n- **Area:** demo\n- **What changed:** code\n",
}


def ki_run(mode, **changes):
    files = dict(KI_MATRIX_FILES)
    files.update(changes)
    notes = []
    with tempfile.TemporaryDirectory() as folder:
        build(folder, **files)
        return c.run(folder, ki_blockers=mode, notes=notes)[0], notes


def run_main(*argv, **changes):
    files = dict(KI_MATRIX_FILES)
    files.update(changes)
    with tempfile.TemporaryDirectory() as folder:
        build(folder, **files)
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = c.main(["--root", folder] + list(argv))
        return code, out.getvalue()


class KnownIssueBlockers(unittest.TestCase):
    def test_the_old_behaviour_is_the_default_of_run_and_checks_nothing(self):
        found, notes = ki_run("off")
        self.assertEqual((found, notes), ([], []))
        self.assertEqual(problems(**KI_MATRIX_FILES), [])

    def test_warn_mode_names_the_blocker_and_blocks_nothing(self):
        found, notes = ki_run("warn")
        self.assertEqual(found, [])
        self.assertTrue(any("not enforced" in item and "KI-2" in item and "release blocker R1" in item for item in notes), notes)

    def test_fail_mode_turns_the_same_blocker_into_a_problem(self):
        found, notes = ki_run("fail")
        self.assertTrue(any("release blocker R1" in item and "KI-2" in item for item in found), found)
        self.assertEqual(notes, [])

    def test_a_tree_without_blockers_passes_in_every_mode(self):
        clean = {"docs/KNOWN_ISSUES.md": "Checked at version: 1.2.3\n\n## Open\n\n### KI-1 Something\n\n- **Area:** demo\n"}
        for mode in c.KI_MODES:
            found, notes = ki_run(mode, **clean)
            self.assertEqual(found, [], mode)
            self.assertFalse(any("blocker" in item for item in notes), mode)

    def test_a_tree_that_cannot_be_read_is_a_note_in_warn_mode_and_a_problem_in_fail_mode(self):
        gone = {"tests/hardware/matrix.json": None}
        found, notes = ki_run("warn", **gone)
        self.assertEqual(found, [])
        self.assertTrue(any("matrix.json does not exist" in item for item in notes), notes)
        found, _ = ki_run("fail", **gone)
        self.assertTrue(any("matrix.json does not exist" in item for item in found), found)

    def test_the_command_line_switch_defaults_to_warn_and_rejects_unknown_values(self):
        code, out = run_main()
        self.assertEqual(code, 0)
        self.assertIn("release blocker R1", out)
        self.assertIn("release consistency ok", out)
        code, out = run_main("--ki-blockers", "fail")
        self.assertEqual(code, 1)
        self.assertNotIn("release consistency ok", out)
        code, out = run_main("--ki-blockers", "off")
        self.assertEqual(code, 0)
        self.assertNotIn("blocker", out)
        for argv in (("--ki-blockers", "loud"), ("--ki-blockers",)):
            code, out = run_main(*argv)
            self.assertEqual(code, 2)
            self.assertIn("must be one of", out)


def stored_baseline(**graphics):
    graphics = dict({"validationClass": "gpu-reported", "renderer": "NVIDIA GeForce RTX 4080"}, **graphics)
    return json.dumps({"schema": "nyrexvj-run-report", "schemaVersion": 1, "finished": True, "conditions": {"graphics": graphics}}) + "\n"


class StoredBaselines(unittest.TestCase):
    def folder_problems(self, **files):
        return problems(**{"tests/hardware/baselines/" + name: text for name, text in files.items()})

    def test_no_folder_and_a_folder_without_json_are_fine(self):
        self.assertEqual(problems(), [])
        self.assertEqual(self.folder_problems(**{"README.md": "x\n"}), [])

    def test_a_baseline_from_a_real_card_passes(self):
        self.assertEqual(self.folder_problems(**{"rtx4080.json": stored_baseline()}), [])

    def test_a_software_baseline_is_a_problem_and_names_the_file(self):
        found = self.folder_problems(**{"soft.json": stored_baseline(validationClass="software-gl", renderer="llvmpipe")})
        self.assertEqual(len(found), 1)
        self.assertIn("soft.json", found[0])
        self.assertIn("gpu-reported", found[0])

    def test_a_baseline_without_a_card_name_and_one_that_is_not_json_are_problems(self):
        found = self.folder_problems(**{"nameless.json": stored_baseline(renderer="  "), "broken.json": "{"})
        self.assertEqual(len(found), 2)
        self.assertTrue(any("nameless.json" in item and "renderer" in item for item in found), found)
        self.assertTrue(any("broken.json" in item and "not a readable JSON" in item for item in found), found)

    def test_an_unfinished_run_is_not_a_baseline(self):
        text = json.dumps({"schema": "nyrexvj-run-report", "finished": False, "conditions": {"graphics": {"validationClass": "gpu-reported", "renderer": "x"}}}) + "\n"
        self.assertTrue(any("cut off" in item for item in self.folder_problems(**{"cut.json": text})))


if __name__ == "__main__":
    unittest.main()
