import contextlib
import io
import os
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import check_unreal_plugin as c

PLUGIN = "integrations/unreal/NyrexVJ"
SRC = PLUGIN + "/Source/NyrexVJ"
COPIED_FILES = ["docs/UNREAL.md", "docs/INTERFACES.md", "src/core/settings.hpp", "CMakeLists.txt"]


def make_copy(folder):
    shutil.copytree(os.path.join(c.ROOT, PLUGIN), os.path.join(folder, PLUGIN))
    for path in COPIED_FILES:
        target = os.path.join(folder, path)
        os.makedirs(os.path.dirname(target), exist_ok=True)
        shutil.copy(os.path.join(c.ROOT, path), target)


def edit(folder, path, old, new, count=1):
    full = os.path.join(folder, path)
    with open(full, encoding="utf-8") as handle:
        text = handle.read()
    assert old in text, "pattern not found in " + path + ": " + old
    with open(full, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text.replace(old, new, count))


def append(folder, path, extra):
    with open(os.path.join(folder, path), "a", encoding="utf-8", newline="\n") as handle:
        handle.write(extra)


def write(folder, path, text):
    full = os.path.join(folder, path)
    os.makedirs(os.path.dirname(full), exist_ok=True)
    with open(full, "w", encoding="utf-8", newline="\n") as handle:
        handle.write(text)


class Case(unittest.TestCase):
    def setUp(self):
        self.directory = tempfile.TemporaryDirectory()
        self.folder = self.directory.name
        make_copy(self.folder)

    def tearDown(self):
        self.directory.cleanup()

    def run_check(self):
        return c.run(self.folder)

    def problems(self):
        return self.run_check().problems

    def assertProblem(self, fragment):
        found = self.problems()
        self.assertTrue(any(fragment in item for item in found), "no problem mentions %r in %r" % (fragment, found))

    def assertClean(self):
        self.assertEqual(self.problems(), [])


class RealTree(Case):
    def test_the_repository_has_no_problems(self):
        report = c.run(c.ROOT)
        self.assertEqual(report.problems, [])
        self.assertGreater(report.checks, 150)

    def test_an_unchanged_copy_has_no_problems(self):
        self.assertClean()

    def test_the_command_line_reports_and_returns_a_code(self):
        buffer = io.StringIO()
        with contextlib.redirect_stdout(buffer):
            self.assertEqual(c.main(["--root", self.folder]), 0)
        self.assertIn("unreal plugin check:", buffer.getvalue())
        self.assertIn("nothing was compiled", buffer.getvalue())
        edit(self.folder, SRC + "/" + "NyrexVJ.Build.cs", "class NyrexVJ", "class Wrong")
        buffer = io.StringIO()
        with contextlib.redirect_stdout(buffer):
            self.assertEqual(c.main(["--root", self.folder]), 1)
        self.assertIn("FAIL ", buffer.getvalue())

    def test_a_missing_plugin_gives_problems_and_no_crash(self):
        with tempfile.TemporaryDirectory() as empty:
            report = c.run(empty)
            self.assertTrue(report.problems)
            self.assertTrue(any("NyrexVJ.uplugin" in item for item in report.problems))


class Uplugin(Case):
    def test_invalid_json(self):
        write(self.folder, PLUGIN + "/NyrexVJ.uplugin", "{ not json")
        self.assertProblem("not valid JSON")

    def test_no_modules(self):
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"Modules": [', '"Modulez": [')
        self.assertProblem("Modules must be a list")

    def test_a_module_that_has_no_folder(self):
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"Name": "NyrexVJ",', '"Name": "NyrexVJX",')
        self.assertProblem("module folder named in the .uplugin does not exist")

    def test_an_unknown_module_type_and_loading_phase(self):
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"Type": "Runtime"', '"Type": "Runtym"')
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"LoadingPhase": "Default"', '"LoadingPhase": "Sometime"')
        self.assertProblem("unknown Type Runtym")
        self.assertProblem("unknown LoadingPhase Sometime")

    def test_the_experimental_mark_may_not_vanish(self):
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"IsExperimentalVersion": true', '"IsExperimentalVersion": false')
        self.assertProblem("beta and experimental")

    def test_a_bad_version_name(self):
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"VersionName": "0.3.0"', '"VersionName": "two"')
        self.assertProblem("VersionName must look like")

    def test_an_engine_version_is_only_a_note(self):
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"CanContainContent"', '"EngineVersion": "5.8.0",\n\t"CanContainContent"')
        report = self.run_check()
        self.assertEqual(report.problems, [])
        self.assertTrue(any("EngineVersion 5.8.0" in item for item in report.notes))


class ModuleNames(Case):
    def test_build_class_name(self):
        edit(self.folder, SRC + "/NyrexVJ.Build.cs", "public class NyrexVJ : ModuleRules", "public class NyrexVJPlugin : ModuleRules")
        self.assertProblem("the class must be named NyrexVJ")

    def test_build_constructor(self):
        edit(self.folder, SRC + "/NyrexVJ.Build.cs", "public NyrexVJ(ReadOnlyTargetRules Target)", "public NyrexVJ(TargetRules Target)")
        self.assertProblem("the constructor must be NyrexVJ")

    def test_build_file_missing(self):
        os.remove(os.path.join(self.folder, SRC, "NyrexVJ.Build.cs"))
        self.assertProblem("NyrexVJ.Build.cs: file is missing")

    def test_implement_module_with_another_name(self):
        edit(self.folder, SRC + "/Private/NyrexVJModule.cpp", "FDefaultModuleImpl, NyrexVJ)", "FDefaultModuleImpl, NyrexVJModule)")
        self.assertProblem("IMPLEMENT_MODULE names NyrexVJModule")

    def test_implement_module_missing_and_twice(self):
        edit(self.folder, SRC + "/Private/NyrexVJModule.cpp", "IMPLEMENT_MODULE(FDefaultModuleImpl, NyrexVJ)", "")
        self.assertProblem("expected exactly one IMPLEMENT_MODULE, found 0")
        append(self.folder, SRC + "/Private/NyrexVJLog.h", "IMPLEMENT_MODULE(FDefaultModuleImpl, NyrexVJ)\nIMPLEMENT_MODULE(FDefaultModuleImpl, NyrexVJ)\n")
        self.assertProblem("expected exactly one IMPLEMENT_MODULE, found 2")

    def test_a_commented_out_implement_module_does_not_count(self):
        edit(self.folder, SRC + "/Private/NyrexVJModule.cpp", "IMPLEMENT_MODULE(", "// IMPLEMENT_MODULE(")
        self.assertProblem("found 0")

    def test_api_macro_of_another_module(self):
        edit(self.folder, SRC + "/Public/NyrexVJBlueprintLibrary.h", "NYREXVJ_API", "OTHERMODULE_API")
        self.assertProblem("uses OTHERMODULE_API but the module macro is NYREXVJ_API")

    def test_a_public_class_without_the_macro(self):
        edit(self.folder, SRC + "/Public/NyrexVJSettings.h", "class NYREXVJ_API UNyrexVJSettings", "class UNyrexVJSettings")
        self.assertProblem("a public UCLASS must be declared with NYREXVJ_API")

    def test_a_log_category_that_is_never_defined(self):
        edit(self.folder, SRC + "/Private/NyrexVJModule.cpp", "DEFINE_LOG_CATEGORY(LogNyrexVJ);", "")
        self.assertProblem("log category declared but never defined: LogNyrexVJ")


class ReflectionRules(Case):
    def test_the_generated_include_must_be_last(self):
        edit(self.folder, SRC + "/Public/NyrexVJSubsystem.h", '#include "NyrexVJSubsystem.generated.h"', '#include "NyrexVJSubsystem.generated.h"\n#include <string>')
        self.assertProblem("NyrexVJSubsystem.generated.h must be the last include")

    def test_the_generated_include_must_exist(self):
        edit(self.folder, SRC + "/Public/NyrexVJSettings.h", '#include "NyrexVJSettings.generated.h"', "")
        self.assertProblem("must include NyrexVJSettings.generated.h")

    def test_a_generated_include_without_reflection(self):
        write(self.folder, SRC + "/Private/NyrexVJLog.h", '#pragma once\n#include "CoreMinimal.h"\n#include "NyrexVJLog.generated.h"\n')
        self.assertProblem("declares nothing UHT reads")

    def test_a_blueprint_enum_must_be_uint8(self):
        edit(self.folder, SRC + "/Public/NyrexVJSubsystem.h", "enum class ENyrexLinkState : uint8", "enum class ENyrexLinkState : int32")
        self.assertProblem("BlueprintType enum must be")

    def test_a_struct_without_generated_body(self):
        edit(self.folder, SRC + "/Public/NyrexVJSubsystem.h", "\tGENERATED_BODY()\n\n\tUPROPERTY(BlueprintReadOnly, Category = \"NyrexVJ|Link\")\n\tENyrexLinkState State", "\tUPROPERTY(BlueprintReadOnly, Category = \"NyrexVJ|Link\")\n\tENyrexLinkState State")
        self.assertProblem("a UCLASS or USTRUCT without GENERATED_BODY")


class Dependencies(Case):
    def test_a_missing_module_is_found_for_every_module_the_includes_need(self):
        for module in ("Sockets", "Networking", "DeveloperSettings", "Engine", "CoreUObject", "Core"):
            with self.subTest(module=module):
                with tempfile.TemporaryDirectory() as folder:
                    make_copy(folder)
                    edit(folder, SRC + "/NyrexVJ.Build.cs", '"' + module + '"', '"Other' + module + '"')
                    found = c.run(folder).problems
                    self.assertTrue(any("does not list module " + module in item for item in found), found)

    def test_an_include_that_is_not_in_the_table(self):
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", '#include "Sockets.h"', '#include "Sockets.h"\n#include "Foo/Bar.h"')
        self.assertProblem('"Foo/Bar.h" is neither a file of the plugin nor in the include to module table')

    def test_a_module_nothing_asks_for_is_left_out_without_a_problem(self):
        edit(self.folder, SRC + "/NyrexVJ.Build.cs", '"Sockets",', "")
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", '#include "Sockets.h"', "")
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", '#include "SocketSubsystem.h"', "")
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", '#include "NyrexVJLog.h"', '#include "NyrexVJLog.h"\n#include "Common/TcpSocketBuilder.h"')
        self.assertClean()

    def test_a_commented_out_include_is_ignored(self):
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", '#include "Sockets.h"', '#include "Sockets.h"\n// #include "Foo/Bar.h"\n/* #include "Foo/Baz.h" */')
        self.assertClean()

    def test_an_angle_include_that_is_not_standard(self):
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", '#include "Sockets.h"', '#include "Sockets.h"\n#include <windows.h>')
        self.assertProblem("<windows.h> is not a standard library header")

    def test_a_standard_include_is_fine_in_the_glue(self):
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", '#include "Sockets.h"', '#include "Sockets.h"\n#include <mutex>')
        self.assertClean()

    def test_the_private_dependency_of_a_public_header_is_a_note_not_a_failure(self):
        build = SRC + "/NyrexVJ.Build.cs"
        edit(self.folder, build, '"Engine",\n\t\t\t"DeveloperSettings"', '"Engine"')
        edit(self.folder, build, '"Networking"\n', '"Networking",\n\t\t\t"DeveloperSettings"\n')
        report = self.run_check()
        self.assertEqual(report.problems, [])
        self.assertTrue(any("DeveloperSettings" in item and "private dependency" in item for item in report.notes))

    def test_the_public_dependency_of_the_settings_gives_no_note(self):
        report = self.run_check()
        self.assertFalse(any("private dependency" in item for item in report.notes))


class CorePurity(Case):
    CORE = SRC + "/Private/Core/"

    def test_an_unreal_include_in_the_core(self):
        edit(self.folder, self.CORE + "NyrexLink.h", "#include \"NyrexOsc.h\"", "#include \"NyrexOsc.h\"\n#include \"CoreMinimal.h\"")
        self.assertProblem('includes "CoreMinimal.h" which is not a file of Private/Core')

    def test_a_platform_include_in_the_core(self):
        edit(self.folder, self.CORE + "NyrexLink.h", "#include <cstddef>", "#include <cstddef>\n#include <windows.h>")
        self.assertProblem("<windows.h> is not a standard library header")

    def test_unreal_types_in_the_core(self):
        for word in ("FString", "TArray<int>", "UE_LOG(", "uint32", "int32", "TEXT(\"x\")", "UCLASS()", "check(true)"):
            with self.subTest(word=word):
                with tempfile.TemporaryDirectory() as folder:
                    make_copy(folder)
                    append(folder, self.CORE + "NyrexSession.cpp", "\nnamespace NyrexCore {\nvoid probe() { " + word + "; }\n}\n")
                    found = c.run(folder).problems
                    self.assertTrue(any("which belongs to Unreal Engine" in item for item in found), found)

    def test_standard_types_in_the_core_are_fine(self):
        append(self.folder, self.CORE + "NyrexSession.cpp", "\nnamespace NyrexCore {\nstd::int32_t probe(std::uint8_t a, std::size_t b) { return static_cast<std::int32_t>(a + b); }\n}\n")
        self.assertClean()

    def test_a_core_header_without_pragma_once(self):
        edit(self.folder, self.CORE + "NyrexSession.h", "#pragma once\n", "")
        self.assertProblem("no #pragma once")

    def test_two_files_that_define_the_same_helper_in_an_anonymous_namespace(self):
        edit(self.folder, self.CORE + "NyrexSession.cpp", "namespace NyrexCore {\n", "namespace NyrexCore {\n\nnamespace {\nbool usable(double now) {\n    return now > 0.0;\n}\n}\n", 1)
        self.assertProblem("both define usable in an anonymous namespace")

    def test_a_helper_with_a_new_name_is_fine(self):
        edit(self.folder, self.CORE + "NyrexSession.cpp", "namespace NyrexCore {\n", "namespace NyrexCore {\n\nnamespace {\nbool sessionOnly(double now) {\n    return now > 0.0;\n}\n}\n", 1)
        self.assertClean()

    def test_a_core_source_that_is_not_in_the_host_test_library(self):
        write(self.folder, self.CORE + "NyrexExtra.cpp", '#include "NyrexLink.h"\n')
        self.assertProblem("nvj_unreal_core lists")

    def test_the_session_missing_from_the_host_test_library(self):
        edit(self.folder, "CMakeLists.txt", " ${NYREXVJ_UNREAL_CORE_DIR}/Core/NyrexSession.cpp)", ")")
        self.assertProblem("nvj_unreal_core lists")


class LinkStates(Case):
    def test_the_unreal_enum_in_another_order(self):
        edit(self.folder, SRC + "/Public/NyrexVJSubsystem.h", "\tWaiting,\n\tConnected,", "\tConnected,\n\tWaiting,")
        self.assertProblem("differ in names or order")

    def test_the_core_enum_in_another_order(self):
        edit(self.folder, SRC + "/Private/Core/NyrexLink.h", "Lost, Ended", "Ended, Lost")
        self.assertProblem("differ in names or order")

    def test_a_state_missing_in_one_enum(self):
        edit(self.folder, SRC + "/Public/NyrexVJSubsystem.h", "\tIncompatible\n};", "\tIncompatible,\n\tExtra\n};")
        self.assertProblem("differ in names or order")

    def test_a_state_name_that_is_wrong(self):
        edit(self.folder, SRC + "/Private/Core/NyrexLink.cpp", 'return "Lost";', 'return "Gone";')
        self.assertProblem('linkStateName must return "Lost"')

    def test_a_static_assert_that_is_gone(self):
        edit(self.folder, SRC + "/Private/NyrexVJSubsystem.cpp", 'static_assert(static_cast<uint8>(NyrexCore::LinkState::Ended) == static_cast<uint8>(ENyrexLinkState::Ended), "link state order");\n', "")
        self.assertProblem("no static_assert ties LinkState::Ended")

    def test_the_states_sentence_of_the_readme(self):
        edit(self.folder, PLUGIN + "/README.md", "(Stopped, Waiting, Connected, Lost, Ended, Incompatible)", "(Stopped, Connected, Waiting, Lost, Ended, Incompatible)")
        self.assertProblem("the sentence listing the link states")

    def test_the_state_table_of_the_guide(self):
        edit(self.folder, "docs/UNREAL.md", "| Lost |", "| Dropped |")
        self.assertProblem("the table of link states must list")

    def test_the_event_order_sentence(self):
        edit(self.folder, PLUGIN + "/README.md", "in the order Connected, Beat, Onset, Disconnected", "in the order Beat, Onset, Connected, Disconnected")
        self.assertProblem("the sentence about the event order")

    def test_the_event_enum_in_another_order(self):
        edit(self.folder, SRC + "/Private/Core/NyrexSession.h", "{ Connected, Beat, Onset, Disconnected }", "{ Beat, Connected, Onset, Disconnected }")
        self.assertProblem("the sentence about the event order")


class Nodes(Case):
    def test_a_node_missing_in_the_readme(self):
        edit(self.folder, PLUGIN + "/README.md", "`Get Bass`, ", "")
        self.assertProblem("the node for GetBass is not in the node table")

    def test_a_node_in_the_readme_that_does_not_exist(self):
        edit(self.folder, PLUGIN + "/README.md", "`Get Bass`", "`Get Bass`, `Get Treble`")
        self.assertProblem("lists `Get Treble` but the subsystem header has no such function")

    def test_a_new_function_without_documentation(self):
        edit(self.folder, SRC + "/Public/NyrexVJSubsystem.h", "\tUFUNCTION(BlueprintPure, Category = \"NyrexVJ|Audio\")\n\tfloat GetBass() const;", "\tUFUNCTION(BlueprintPure, Category = \"NyrexVJ|Audio\")\n\tfloat GetBass() const;\n\n\tUFUNCTION(BlueprintPure, Category = \"NyrexVJ|Audio\")\n\tfloat GetTreble() const;")
        self.assertProblem("the node for GetTreble is not in the node table")

    def test_a_node_in_the_wrong_group(self):
        edit(self.folder, PLUGIN + "/README.md", "`Tap` |", "|")
        edit(self.folder, PLUGIN + "/README.md", "`Get Bpm`,", "`Tap`, `Get Bpm`,")
        self.assertProblem("Tap is listed under Tempo but its Category in the header is Control")

    def test_a_removed_event(self):
        edit(self.folder, PLUGIN + "/README.md", "`On Beat` (beat number, beat in bar), ", "")
        self.assertProblem("the node for OnBeat is not in the node table")

    def test_the_blueprint_library_node_must_be_mentioned(self):
        edit(self.folder, PLUGIN + "/README.md", "Use **Get NyrexVJ** (needs", "Use the library function (needs")
        self.assertProblem("Blueprint library node GetNyrexVJ is not mentioned")

    def test_a_function_with_nested_parentheses_in_its_macro_is_read(self):
        report = self.run_check()
        self.assertEqual(report.problems, [])
        edit(self.folder, PLUGIN + "/README.md", "Use **Get NyrexVJ**", "Use the function")
        self.assertProblem("GetNyrexVJ")


class Settings(Case):
    def test_a_changed_default_port(self):
        edit(self.folder, SRC + "/Public/NyrexVJSettings.h", "int32 ListenPort = 9011;", "int32 ListenPort = 9012;")
        self.assertProblem("the line for Listen Port must contain (default 9012)")
        self.assertProblem("the plugin listens on 9012 but NyrexVJ sends OSC to 9011")

    def test_a_changed_default_in_the_readme(self):
        edit(self.folder, PLUGIN + "/README.md", "(default 9011)", "(default 9000)")
        self.assertProblem("the line for Listen Port must contain (default 9011)")

    def test_a_changed_control_target(self):
        edit(self.folder, SRC + "/Public/NyrexVJSettings.h", "int32 ControlPort = 9010;", "int32 ControlPort = 9020;")
        self.assertProblem("the line for Control Host must contain")
        self.assertProblem("NyrexVJ's OSC input is 9010")

    def test_nyrexvj_changes_its_own_default(self):
        edit(self.folder, "src/core/settings.hpp", "int oscOutPort = 9011;", "int oscOutPort = 9111;")
        self.assertProblem("NyrexVJ sends OSC to 9111")

    def test_a_flag_that_changes(self):
        edit(self.folder, SRC + "/Public/NyrexVJSettings.h", "bool bAutoStart = true;", "bool bAutoStart = false;")
        self.assertProblem("the line for Auto Start must contain (default off)")

    def test_a_clamp_that_changes(self):
        edit(self.folder, SRC + "/Public/NyrexVJSettings.h", 'ClampMin = "0.2", ClampMax = "10.0"', 'ClampMin = "0.1", ClampMax = "10.0"')
        self.assertProblem("the line for Ping Interval Seconds must contain (default 1, 0.1 to 10)")

    def test_a_new_setting_has_to_be_documented(self):
        edit(self.folder, SRC + "/Public/NyrexVJSettings.h", "\tUPROPERTY(Config, EditAnywhere, Category = \"Link\")\n\tbool bMeasureLatency = true;", "\tUPROPERTY(Config, EditAnywhere, Category = \"Link\")\n\tbool bMeasureLatency = true;\n\n\tUPROPERTY(Config, EditAnywhere, Category = \"Link\")\n\tbool bVerbose = false;")
        self.assertProblem("this check documents")

    def test_the_guide_names_the_ports(self):
        edit(self.folder, "docs/UNREAL.md", "(port 9010)", "(port 9999)")
        self.assertProblem("the OSC input port (port 9010) is not named")

    def test_missing_nyrexvj_settings_are_only_a_note(self):
        os.remove(os.path.join(self.folder, "src/core/settings.hpp"))
        report = self.run_check()
        self.assertEqual(report.problems, [])
        self.assertTrue(any("defaults were not compared" in item for item in report.notes))


class Numbers(Case):
    def test_the_event_limit(self):
        edit(self.folder, SRC + "/Private/Core/NyrexSession.h", "kMaxPendingEvents = 512", "kMaxPendingEvents = 256")
        self.assertProblem("says 512 for kMaxPendingEvents but the code has 256")

    def test_the_latency_window(self):
        edit(self.folder, SRC + "/Private/Core/NyrexLink.h", "kLatencyWindow = 64", "kLatencyWindow = 128")
        self.assertProblem("says 64 for kLatencyWindow but the code has 128")

    def test_the_timeout_in_words(self):
        edit(self.folder, SRC + "/Private/Core/NyrexLink.h", "kConnectionTimeoutSeconds = 5.0", "kConnectionTimeoutSeconds = 8.0")
        self.assertProblem("says five for kConnectionTimeoutSeconds but the code has 8")

    def test_the_spectrum_bands(self):
        edit(self.folder, SRC + "/Private/Core/NyrexState.h", "kSpectrumBands = 32", "kSpectrumBands = 64")
        self.assertProblem("says 32 for kSpectrumBands but the code has 64")

    def test_a_rewritten_sentence_is_reported(self):
        edit(self.folder, PLUGIN + "/README.md", "At most 512 events are kept", "Some events are kept")
        self.assertProblem("the sentence for kMaxPendingEvents was not found")

    def test_the_ping_timeout_in_the_guide(self):
        edit(self.folder, SRC + "/Private/Core/NyrexLink.h", "kPingTimeoutSeconds = 2.0", "kPingTimeoutSeconds = 3.0")
        self.assertProblem("docs/UNREAL.md: says 2 for kPingTimeoutSeconds but the code has 3")


class Versions(Case):
    def test_the_plugin_version_in_the_readme_and_the_interfaces(self):
        edit(self.folder, PLUGIN + "/NyrexVJ.uplugin", '"VersionName": "0.3.0"', '"VersionName": "0.4.0"')
        self.assertProblem("README.md: says version 0.3.0 but the .uplugin has 0.4.0")
        self.assertProblem("INTERFACES.md: the Unreal plugin row names 0.3.0 but the .uplugin has 0.4.0")


if __name__ == "__main__":
    unittest.main()
