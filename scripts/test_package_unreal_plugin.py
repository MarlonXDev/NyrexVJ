#!/usr/bin/env python3
import json
import os
import stat
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import package_unreal_plugin as tool


def fake_engine(root, major=5, minor=5, code=0, output=""):
    build = os.path.join(root, "Engine", "Build")
    os.makedirs(os.path.join(build, "BatchFiles"))
    with open(os.path.join(build, "Build.version"), "w", encoding="utf-8") as handle:
        json.dump({"MajorVersion": major, "MinorVersion": minor, "PatchVersion": 1, "Changelist": 12345, "BranchName": "++UE5+Release"}, handle)
    script = os.path.join(build, "BatchFiles", "RunUAT.sh")
    with open(script, "w", encoding="utf-8") as handle:
        handle.write("#!/bin/sh\n")
        handle.write('for a in "$@"; do echo "arg $a"; case "$a" in -Package=*) mkdir -p "${a#-Package=}";; esac; done\n')
        handle.write("printf '%b' '" + output + "'\n")
        handle.write("exit " + str(code) + "\n")
    os.chmod(script, os.stat(script).st_mode | stat.S_IEXEC)
    return root


class Stage(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.out = self.temp.name

    def tearDown(self):
        self.temp.cleanup()

    def test_the_copy_holds_only_plugin_files(self):
        result = tool.stage(self.out)
        names = result["files"]
        self.assertIn("NyrexVJ.uplugin", names)
        self.assertIn("LICENSE", names)
        self.assertIn("README.md", names)
        self.assertIn("Config/FilterPlugin.ini", names)
        self.assertIn("Source/NyrexVJ/NyrexVJ.Build.cs", names)
        self.assertIn("Source/NyrexVJ/Private/Core/NyrexContract.cpp", names)
        self.assertFalse(any(name.endswith(".py") or "__pycache__" in name for name in names))
        self.assertFalse(any(name.startswith("../") for name in names))
        for name in names:
            self.assertTrue(os.path.isfile(os.path.join(result["folder"], name)), name)

    def test_the_zip_has_one_top_folder_and_fixed_times(self):
        result = tool.stage(self.out)
        with zipfile.ZipFile(result["archive"]) as bundle:
            infos = bundle.infolist()
        self.assertEqual(sorted(info.filename for info in infos), sorted("NyrexVJ/" + name for name in result["files"]))
        self.assertTrue(all(info.date_time == tool.ZIP_TIME for info in infos))
        self.assertTrue(os.path.basename(result["archive"]).startswith("NyrexVJ-UnrealPlugin-" + result["version"]))

    def test_two_stages_give_the_same_zip(self):
        first = tool.stage(os.path.join(self.out, "a"))
        second = tool.stage(os.path.join(self.out, "b"))
        with open(first["archive"], "rb") as a, open(second["archive"], "rb") as b:
            self.assertEqual(a.read(), b.read())

    def test_the_engine_version_is_written_into_the_copy_only(self):
        with open(os.path.join(tool.PLUGIN, "NyrexVJ.uplugin"), encoding="utf-8") as handle:
            before = handle.read()
        result = tool.stage(self.out, "5.5")
        description = tool.read_uplugin(os.path.join(result["folder"], "NyrexVJ.uplugin"))
        self.assertEqual(description["EngineVersion"], "5.5.0")
        self.assertIn("-UE5.5-", os.path.basename(result["archive"]))
        with open(os.path.join(tool.PLUGIN, "NyrexVJ.uplugin"), encoding="utf-8") as handle:
            self.assertEqual(handle.read(), before)
        self.assertNotIn("EngineVersion", json.loads(before))

    def test_bad_engine_versions(self):
        for text in ("4.27", "6.0", "five", "5", "5.x", ""):
            with self.assertRaises(tool.PackageError):
                tool.stage(os.path.join(self.out, "x" + str(len(text))), text, force=True)
        self.assertEqual(tool.engine_version_entry("5.4.2"), "5.4.0")

    def test_an_existing_folder_needs_force(self):
        tool.stage(self.out)
        with self.assertRaises(tool.PackageError):
            tool.stage(self.out)
        tool.stage(self.out, force=True)

    def test_a_plugin_folder_without_licence_is_refused(self):
        source = os.path.join(self.out, "src")
        os.makedirs(os.path.join(source, "Source"))
        os.makedirs(os.path.join(source, "Config"))
        for name in ("NyrexVJ.uplugin", "README.md"):
            with open(os.path.join(source, name), "w") as handle:
                handle.write("{}")
        with self.assertRaises(tool.PackageError):
            tool.stage(os.path.join(self.out, "o"), source=source)

    def test_the_filter_file_keeps_readme_and_licence(self):
        with open(os.path.join(tool.PLUGIN, "Config", "FilterPlugin.ini"), encoding="utf-8") as handle:
            lines = handle.read().split()
        self.assertEqual(lines[0], "[FilterPlugin]")
        self.assertIn("/README.md", lines)
        self.assertIn("/LICENSE", lines)

    def test_the_uplugin_names_the_desktop_platforms(self):
        description = tool.read_uplugin(os.path.join(tool.PLUGIN, "NyrexVJ.uplugin"))
        self.assertEqual(description["Modules"][0]["PlatformAllowList"], ["Win64", "Linux", "Mac"])
        self.assertNotIn("EngineVersion", description)


@unittest.skipIf(os.name == "nt", "the fake engine is a shell script")
class Build(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = os.path.join(self.temp.name, "UE")
        self.out = os.path.join(self.temp.name, "out")

    def tearDown(self):
        self.temp.cleanup()

    def test_a_clean_build_is_recorded(self):
        fake_engine(self.root)
        record = tool.build(self.root, self.out, ["Win64", "Linux"], tester="someone")
        self.assertEqual(record["result"], "built")
        self.assertEqual(record["exitCode"], 0)
        self.assertEqual(record["engine"], {"version": "5.5.1", "changelist": 12345, "branch": "++UE5+Release"})
        self.assertEqual(record["tester"], "someone")
        self.assertEqual(record["test"], "M-UNREAL-1")
        self.assertIn("BuildPlugin", record["command"])
        self.assertIn("-TargetPlatforms=Win64+Linux", record["command"])
        self.assertTrue(any(part.startswith("-Plugin=") and part.endswith(os.path.join("stage", "NyrexVJ", "NyrexVJ.uplugin")) for part in record["command"]))
        self.assertTrue(os.path.isdir(record["package"]))
        self.assertTrue(os.path.isfile(record["log"]))
        staged = tool.read_uplugin(os.path.join(self.out, "stage", "NyrexVJ", "NyrexVJ.uplugin"))
        self.assertEqual(staged["EngineVersion"], "5.5.0")
        with open(record["recordPath"], encoding="utf-8") as handle:
            self.assertEqual(json.load(handle)["result"], "built")

    def test_errors_and_warnings_are_counted(self):
        output = "Module.NyrexVJ.cpp(12): error C2065: x undeclared\\nfoo.cpp:3:1: warning: unused\\nNyrexVJ.cpp:4:2: fatal error: CoreMinimal.h not found\\nno errors here\\n"
        fake_engine(self.root, code=6, output=output)
        record = tool.build(self.root, self.out, ["Win64"])
        self.assertEqual(record["result"], "failed")
        self.assertEqual(record["exitCode"], 6)
        self.assertEqual(record["errors"], 2)
        self.assertEqual(record["warnings"], 1)
        self.assertIsNone(record["package"])

    def test_a_zero_exit_code_with_an_error_line_is_failed(self):
        fake_engine(self.root, output="x.cpp(1): error C1: y\\n")
        self.assertEqual(tool.build(self.root, self.out, ["Win64"])["result"], "failed")

    def test_unreal_engine_4_is_refused(self):
        fake_engine(self.root, major=4, minor=27)
        with self.assertRaises(tool.PackageError):
            tool.build(self.root, self.out, ["Win64"])

    def test_a_folder_that_is_no_engine(self):
        os.makedirs(self.root)
        with self.assertRaises(tool.PackageError):
            tool.build(self.root, self.out, ["Win64"])

    def test_an_unknown_platform(self):
        fake_engine(self.root)
        with self.assertRaises(tool.PackageError):
            tool.build(self.root, self.out, ["Android"])

    def test_the_command_line_returns_codes(self):
        fake_engine(self.root)
        self.assertEqual(tool.main(["build", "--ue-root", self.root, "--out", self.out, "--platforms", "Win64"]), 0)
        self.assertEqual(tool.main(["build", "--ue-root", self.root, "--out", self.out]), 2)
        self.assertEqual(tool.main(["build", "--ue-root", self.root, "--out", self.out, "--force"]), 0)
        self.assertEqual(tool.main(["build", "--ue-root", os.path.join(self.temp.name, "none"), "--out", self.out]), 2)
        self.assertEqual(tool.main(["stage", "--out", os.path.join(self.temp.name, "s")]), 0)


if __name__ == "__main__":
    unittest.main()
