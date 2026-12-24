import os
import sys
import unittest

try:
    import yaml
except ImportError:
    yaml = None

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORKFLOWS = os.path.join(ROOT, ".github", "workflows")
MEASURED_LONGEST_GREEN_MINUTES = {"windows": 37.1, "linux": 61.0, "linux-scene-variants": 13.4, "publish": 0.4}
TAG = "refs/tags/v"

if yaml is None:
    print("::warning::PyYAML is not installed, the workflow tests are skipped", flush=True)


def load(name):
    with open(os.path.join(WORKFLOWS, name), encoding="utf-8") as handle:
        return yaml.safe_load(handle)


def steps_of(job):
    return job["steps"]


def step_named(job, name):
    found = [step for step in steps_of(job) if step.get("name") == name]
    assert len(found) == 1, "%s: %d steps" % (name, len(found))
    return found[0]


def position(job, name):
    return [step.get("name") for step in steps_of(job)].index(name)


def uploads(document):
    found = []
    for job_name, job in document["jobs"].items():
        for step in steps_of(job):
            if str(step.get("uses", "")).startswith("actions/upload-artifact@"):
                found.append((job_name, step["with"]["name"]))
    return found


@unittest.skipIf(yaml is None, "PyYAML is not installed")
class Parse(unittest.TestCase):
    def test_every_workflow_parses_and_has_jobs_with_steps(self):
        names = sorted(name for name in os.listdir(WORKFLOWS) if name.endswith(".yml"))
        self.assertIn("build.yml", names)
        for name in names:
            document = load(name)
            self.assertIsInstance(document, dict, name)
            self.assertTrue(document.get("jobs"), name)
            for job_name, job in document["jobs"].items():
                self.assertTrue(job.get("steps"), "%s %s" % (name, job_name))

    def test_the_build_still_runs_for_main_tags_and_pull_requests(self):
        trigger = load("build.yml").get("on", load("build.yml").get(True))
        self.assertEqual(trigger["push"]["branches"], ["main"])
        self.assertEqual(trigger["push"]["tags"], ["v*"])
        self.assertIn("pull_request", trigger)
        self.assertIn("workflow_dispatch", trigger)


@unittest.skipIf(yaml is None, "PyYAML is not installed")
class Timeouts(unittest.TestCase):
    def test_every_job_of_the_build_the_soak_and_the_sanitizers_has_a_time_limit(self):
        for name in ("build.yml", "soak.yml", "sanitizers.yml"):
            for job_name, job in load(name)["jobs"].items():
                limit = job.get("timeout-minutes")
                self.assertIsInstance(limit, int, "%s %s has no timeout-minutes" % (name, job_name))
                self.assertTrue(0 < limit <= 360, "%s %s: %s" % (name, job_name, limit))

    def test_no_limit_is_below_the_longest_green_run_that_was_measured(self):
        jobs = load("build.yml")["jobs"]
        for job_name, minutes in MEASURED_LONGEST_GREEN_MINUTES.items():
            self.assertGreater(jobs[job_name]["timeout-minutes"], minutes * 1.25, job_name)

    def test_the_smoke_steps_keep_their_own_limit(self):
        jobs = load("build.yml")["jobs"]
        self.assertEqual(step_named(jobs["linux"], "Smoke run of the program (start, shaders, soak, picture, crash and recovery)")["timeout-minutes"], 10)
        limited = [step for step in steps_of(jobs["windows"]) if "timeout-minutes" in step]
        self.assertEqual(len(limited), 2)
        for step in limited:
            self.assertEqual(step["timeout-minutes"], 10)


@unittest.skipIf(yaml is None, "PyYAML is not installed")
class ReleaseGuards(unittest.TestCase):
    def setUp(self):
        self.document = load("build.yml")
        self.jobs = self.document["jobs"]

    def test_a_tag_is_not_built_without_the_ffmpeg_libraries_and_a_nightly_still_is(self):
        for job_name in ("windows", "linux"):
            job = self.jobs[job_name]
            download = step_named(job, "Get the FFmpeg headers and libraries")
            self.assertTrue(download.get("continue-on-error"), job_name)
            guard = step_named(job, "Require the FFmpeg libraries for a release")
            self.assertIn(TAG, guard["if"])
            self.assertIn("env.FFMPEG_SDK == ''", guard["if"])
            self.assertIn("exit 1", guard["run"])
            self.assertFalse(guard.get("continue-on-error"))
            self.assertEqual(position(job, "Require the FFmpeg libraries for a release"), position(job, "Get the FFmpeg headers and libraries") + 1)
            self.assertLess(position(job, "Require the FFmpeg libraries for a release"), position(job, "Configure"))

    def test_the_scene_variants_decide_a_release_and_not_a_nightly(self):
        publish = self.jobs["publish"]
        self.assertEqual(sorted(publish["needs"]), ["linux", "linux-scene-variants", "linux-selftests", "windows"])
        self.assertIn("always()", publish["if"])
        self.assertIn("needs.windows.result == 'success'", publish["if"])
        self.assertNotIn("linux-scene-variants", publish["if"])
        self.assertNotIn("needs.linux.result", publish["if"])
        guard = step_named(publish, "Require the scene variants for a release")
        self.assertIn(TAG, guard["if"])
        self.assertIn("needs.linux-scene-variants.result != 'success'", guard["if"])
        self.assertIn("exit 1", guard["run"])
        linux = step_named(publish, "Require the Linux build for a release")
        self.assertIn(TAG, linux["if"])

    def test_the_release_does_not_wait_for_a_mac_and_its_files_follow(self):
        publish = self.jobs["publish"]
        for name in ("Keep the tag of this version on this commit", "Publish the version release"):
            condition = step_named(publish, name)["if"]
            for job_name in ("linux", "linux-selftests", "linux-scene-variants"):
                self.assertIn("needs.%s.result == 'success'" % job_name, condition)
        for step in steps_of(publish):
            self.assertNotIn("needs.macos", str(step), step.get("name"))
        text = step_named(publish, "Publish the version release")["run"]
        self.assertIn("scripts/add_macos_files.sh --note >> release_notes.md", text)
        self.assertLess(text.index("add_macos_files.sh --note"), text.index('gh release create "$tag"'))
        self.assertIn('[ "$tagged" != "$GITHUB_SHA" ]', text)
        follow = self.jobs["publish-macos"]
        self.assertEqual(sorted(follow["needs"]), ["macos-package", "publish"])
        self.assertIn("always()", follow["if"])
        self.assertIn("needs.publish.result == 'success'", follow["if"])
        self.assertIn("needs.macos-package.result == 'success'", follow["if"])
        self.assertEqual(follow["permissions"], {"contents": "write"})
        self.assertIn("GH_TOKEN", follow["env"])
        downloads = [step["with"] for step in steps_of(follow) if str(step.get("uses", "")).startswith("actions/download-artifact@")]
        self.assertEqual(downloads, [{"name": "NyrexVJ-macos", "path": "dist"}])
        self.assertIn(("macos-package", "NyrexVJ-macos"), uploads(self.document))
        self.assertIn("scripts/add_macos_files.sh dist", step_named(follow, "Add the macOS files to the releases of this commit")["run"])

    def test_the_shader_check_on_a_mac_has_room_inside_the_limit_of_its_job(self):
        job = self.jobs["macos"]
        check = step_named(job, "Start the program and check the shaders")
        self.assertGreaterEqual(check["timeout-minutes"], 60)
        self.assertGreaterEqual(job["timeout-minutes"], check["timeout-minutes"] + 60)

    def test_the_release_notes_of_a_nightly_and_a_tag_carry_the_evidence_and_the_report_is_kept(self):
        publish = self.jobs["publish"]
        evidence = step_named(publish, "List which release gates have evidence")
        self.assertIn("scripts/release_evidence.py", evidence["run"])
        self.assertIn("--smoke windows=", evidence["run"])
        self.assertIn("--job \"windows=$JOB_WINDOWS\"", evidence["run"])
        self.assertIn("--markdown release-evidence.md", evidence["run"])
        self.assertIn("--json release-evidence.json", evidence["run"])
        self.assertLess(position(publish, "List which release gates have evidence"), position(publish, "Publish nightly"))
        self.assertLess(position(publish, "List which release gates have evidence"), position(publish, "Publish the version release"))
        self.assertLess(position(publish, "Keep the tag of this version on this commit"), position(publish, "Publish the version release"))
        self.assertIn("release-evidence.md", step_named(publish, "Publish nightly")["run"])
        release = step_named(publish, "Publish the version release")
        self.assertIn("release-evidence.md", release["run"])
        self.assertIn("--latest", release["run"])
        self.assertNotIn("--prerelease", release["run"])
        self.assertIn(TAG, release["if"])
        self.assertIn("needs.linux.result == 'success'", release["if"])
        kept = step_named(publish, "Keep the evidence report")
        self.assertEqual(kept["with"]["name"], "release-evidence")
        self.assertEqual(kept["if"], "always()")
        downloads = {step["with"]["name"]: step for step in steps_of(publish) if str(step.get("uses", "")).startswith("actions/download-artifact@")}
        for name in ("smoke-windows", "smoke-linux", "soak-software-gl"):
            self.assertTrue(downloads[name].get("continue-on-error"), name)

    def test_a_failed_evidence_report_stops_a_release_but_not_a_nightly(self):
        text = step_named(self.jobs["publish"], "List which release gates have evidence")["run"]
        self.assertIn("|| failed=1", text)
        self.assertIn("Treat every hardware gate as not run", text)
        self.assertIn(TAG, text)
        self.assertIn("exit 1", text)

    def test_the_self_test_reports_are_kept_even_when_the_long_step_fails(self):
        selftests = self.jobs["linux-selftests"]
        kept = step_named(selftests, "Keep the self test reports (software OpenGL)")
        self.assertEqual(kept["if"], "always()")
        self.assertEqual(kept["with"]["name"], "selftest-reports-linux-${{ matrix.part }}")
        self.assertIn("*.json", kept["with"]["path"])
        self.assertEqual(position(selftests, "Keep the self test reports (software OpenGL)"), position(selftests, "Check the shaders and start the program (part ${{ matrix.part }} of 4)") + 1)

    def test_the_self_tests_run_in_four_parts_after_the_linux_build(self):
        selftests = self.jobs["linux-selftests"]
        self.assertEqual(selftests["needs"], "linux")
        self.assertEqual(selftests["strategy"]["matrix"]["part"], [1, 2, 3, 4])
        self.assertFalse(selftests["strategy"]["fail-fast"])
        run = step_named(selftests, "Check the shaders and start the program (part ${{ matrix.part }} of 4)")["run"]
        self.assertIn("scripts/ci_selftests.sh ${{ matrix.part }}", run)
        linux = self.jobs["linux"]
        self.assertLess(position(linux, "Build"), position(linux, "Keep the program for the self tests"))
        self.assertLess(position(linux, "Keep the program for the self tests"), position(linux, "Test"))
        with open(os.path.join(ROOT, "scripts", "ci_selftests.sh"), encoding="utf-8") as handle:
            script = handle.read()
        for part in ("1", "2", "3", "4"):
            self.assertIn("run_part%s()" % part, script)
            self.assertIn("  %s) run_part%s ;;" % (part, part), script)
        for needed in ("--check-shaders", "--interface-uitest", "--shader-editor-uitest", "test_stream_input.py", "test_restart.sh", "--bench-nodes 5", "--video-selftest"):
            self.assertEqual(script.count(needed), 1, needed)
        self.assertIn("set -Eo pipefail", script)
        self.assertIn("' ERR", script)
        self.assertIn("self tests failed:", script)

    def test_the_windows_smoke_status_is_read_from_its_report_and_the_smoke_steps_stay_informational(self):
        windows = self.jobs["windows"]
        status = step_named(windows, "Read the status of the Windows smoke run from its report")
        self.assertEqual(status["if"], "always()")
        self.assertTrue(status.get("continue-on-error"))
        self.assertIn("release_evidence.py", status["run"])
        self.assertIn("smoke-report.json", status["run"])
        smoke = [step for step in steps_of(windows) if "scripts/smoke_run.py" in step.get("run", "")]
        self.assertEqual(len(smoke), 1)
        self.assertTrue(smoke[0].get("continue-on-error"))
        self.assertLess(steps_of(windows).index(smoke[0]), steps_of(windows).index(status))

    def test_the_run_on_windows_is_informational_and_uses_checked_files(self):
        run = self.jobs["windows-run"]
        self.assertEqual(run["needs"], "windows")
        self.assertTrue(run["continue-on-error"])
        self.assertEqual(run["permissions"], {"contents": "read"})
        self.assertFalse(run["strategy"]["fail-fast"])
        self.assertNotIn("windows-run", self.jobs["publish"]["needs"])
        with open(os.path.join(ROOT, "scripts", "run_selftests.py"), encoding="utf-8") as handle:
            script = handle.read()
        for part in run["strategy"]["matrix"]["part"]:
            self.assertIn("    \"%s\": [" % part, script)
        mesa = step_named(run, "Get the software OpenGL of Mesa, a hosted Windows runner has no graphics card")["run"]
        self.assertIn("Get-FileHash", mesa)
        self.assertRegex(mesa, "'[0-9a-f]{64}'")
        self.assertEqual(step_named(run, "Keep the files of the self tests")["if"], "always()")

    def test_the_function_names_for_crash_reports_are_kept(self):
        for job_name, path in (("windows", "build/Release/NyrexVJ.map"), ("linux", "NyrexVJ-linux-symbols.txt.gz")):
            step = step_named(self.jobs[job_name], "Keep the names of the functions for crash reports")
            self.assertEqual(step["with"]["path"], path)

    def test_the_python_checks_run_in_both_jobs_before_the_build(self):
        for job_name in ("windows", "linux"):
            job = self.jobs[job_name]
            block = next(step for step in steps_of(job) if "check_test_matrix.py" in step.get("run", ""))
            for script in ("check_release.py", "test_check_release.py", "test_check_test_matrix.py", "test_release_evidence.py", "release_evidence.py --check", "test_release_gate.py"):
                self.assertIn(script, block["run"], "%s %s" % (job_name, script))
            self.assertLess(steps_of(job).index(block), position(job, "Configure"))
        self.assertIn("test_workflows.py", next(step for step in steps_of(self.jobs["linux"]) if "check_test_matrix.py" in step.get("run", ""))["run"])

    def test_no_two_uploads_use_the_same_artifact_name(self):
        names = [name for _, name in uploads(self.document)]
        self.assertEqual(len(names), len(set(names)), names)
        for expected in ("smoke-windows", "smoke-linux", "soak-software-gl", "selftest-reports-linux-${{ matrix.part }}", "linux-selftest-build", "release-evidence", "NyrexVJ-windows-x64", "NyrexVJ-linux-x64"):
            self.assertIn(expected, names)

    def test_the_tag_checks_of_the_version_and_the_release_state_are_still_there(self):
        self.assertIn(TAG, step_named(self.jobs["windows"], "Check that the tag matches the version")["if"])
        self.assertIn(TAG, step_named(self.jobs["linux"], "Check that the tag matches the version")["if"])
        state = step_named(self.jobs["linux"], "Check the release state (tags only)")
        self.assertIn(TAG, state["if"])
        self.assertIn("check_release.py --release", state["run"])


@unittest.skipIf(yaml is None, "PyYAML is not installed")
class ArchiveVersions(unittest.TestCase):
    def setUp(self):
        self.document = load("archive-versions.yml")
        self.trigger = self.document.get("on", self.document.get(True))

    def test_it_runs_by_hand_and_after_a_green_build_of_main(self):
        self.assertIn("workflow_dispatch", self.trigger)
        self.assertEqual(self.trigger["workflow_run"]["workflows"], ["build"])
        self.assertEqual(self.trigger["workflow_run"]["branches"], ["main"])
        condition = self.document["jobs"]["archive"]["if"]
        self.assertIn("conclusion == 'success'", condition)
        self.assertIn("event == 'push'", condition)

    def test_it_may_write_releases_but_nothing_else_and_has_a_time_limit(self):
        self.assertEqual(self.document["permissions"], {"contents": "write", "actions": "read"})
        self.assertTrue(0 < self.document["jobs"]["archive"]["timeout-minutes"] <= 360)

    def test_it_reads_the_whole_history_and_never_runs_twice_at_once(self):
        checkout = self.document["jobs"]["archive"]["steps"][0]
        self.assertEqual(checkout["with"]["fetch-depth"], 0)
        self.assertFalse(self.document["concurrency"]["cancel-in-progress"])

    def test_the_build_runs_the_script_tests_in_both_jobs(self):
        document = load("build.yml")
        for job_name in ("windows", "linux"):
            block = next(step for step in steps_of(document["jobs"][job_name]) if "check_test_matrix.py" in step.get("run", ""))
            self.assertIn("test_archive_versions.py", block["run"], job_name)


def trigger_of(document):
    return document.get("on", document.get(True))


def text_of(job):
    return "\n".join(step.get("run", "") for step in steps_of(job))


@unittest.skipIf(yaml is None, "PyYAML is not installed")
class SlowChecks(unittest.TestCase):
    def test_they_only_read_the_repository_and_never_hold_up_a_release(self):
        for name in ("sanitizers.yml", "soak.yml"):
            document = load(name)
            self.assertEqual(document["permissions"], {"contents": "read"}, name)
            for job_name, job in document["jobs"].items():
                self.assertNotIn("permissions", job, "%s %s" % (name, job_name))
        for name in ("build.yml", "archive-versions.yml", "pages.yml"):
            waits = (trigger_of(load(name)) or {}).get("workflow_run") or {}
            self.assertFalse({"sanitizers", "soak"} & set(waits.get("workflows", [])), name)

    def test_no_two_uploads_of_a_workflow_use_the_same_artifact_name(self):
        for name in ("sanitizers.yml", "soak.yml"):
            names = []
            document = load(name)
            for job_name, upload in uploads(document):
                parts = document["jobs"][job_name].get("strategy", {}).get("matrix", {}).get("part", [""])
                names += [upload.replace("${{ matrix.part }}", part) for part in parts] if "${{ matrix.part }}" in upload else [upload]
            self.assertEqual(len(names), len(set(names)), names)
            self.assertGreater(len(names), 1)

    def test_the_sanitizers_run_by_hand_and_after_a_change_of_the_program_on_main(self):
        document = load("sanitizers.yml")
        trigger = trigger_of(document)
        self.assertIn("workflow_dispatch", trigger)
        self.assertNotIn("pull_request", trigger)
        self.assertEqual(trigger["push"], {"branches": ["main"], "paths": ["src/**", "tests/**", "CMakeLists.txt"]})
        self.assertFalse(document["concurrency"]["cancel-in-progress"])

    def test_both_kinds_build_with_their_option_and_keep_their_reports(self):
        jobs = load("sanitizers.yml")["jobs"]
        with open(os.path.join(ROOT, "CMakeLists.txt"), encoding="utf-8") as handle:
            build = handle.read()
        for job_name, kind in (("address", "address"), ("thread", "thread")):
            job = jobs[job_name]
            self.assertIn("-DNYREXVJ_SANITIZE=%s " % kind, step_named(job, "Configure")["run"])
            self.assertIn('NYREXVJ_SANITIZE STREQUAL "%s"' % kind, build)
        self.assertIn("nvj_thread_tests", step_named(jobs["thread"], "Build")["run"])
        self.assertIn("add_custom_target(nvj_thread_tests ", build)
        for job_name, job in jobs.items():
            self.assertIn("scripts/run_sanitizers.py", text_of(job), job_name)
            self.assertIn('"$GITHUB_STEP_SUMMARY"', text_of(job), job_name)
            kept = step_named(job, "Keep the reports")
            self.assertEqual(kept["if"], "always()", job_name)
            self.assertLess(job["timeout-minutes"], 360, job_name)

    def test_the_parts_of_the_program_run_are_known_to_the_script(self):
        job = load("sanitizers.yml")["jobs"]["address-program"]
        with open(os.path.join(ROOT, "scripts", "run_sanitizers.py"), encoding="utf-8") as handle:
            script = handle.read()
        self.assertEqual(sorted(job["strategy"]["matrix"]["part"]), ["interface", "media", "network", "stress"])
        for part in job["strategy"]["matrix"]["part"]:
            self.assertIn('    "%s": [' % part, script)
        self.assertFalse(job["strategy"]["fail-fast"])
        self.assertEqual(job["needs"], "address")
        self.assertIn("needs.address.outputs.built == 'yes'", job["if"])
        self.assertIn("--kind thread --part tests --part stress --part network ", text_of(load("sanitizers.yml")["jobs"]["thread"]))

    def test_the_slow_runs_do_not_depend_on_the_one_ffmpeg_file_that_is_replaced_every_day(self):
        downloads = [("sanitizers.yml", job, name, needed) for job, name, needed in (
            ("address", "Get the FFmpeg headers and libraries", ["include/libavcodec/avcodec.h"]),
            ("address-program", "Get the FFmpeg program and libraries", ["bin/ffmpeg"]),
            ("thread", "Get the FFmpeg headers and libraries", ["include/libavcodec/avcodec.h"]),
        )] + [("soak.yml", "long-run", "Get the FFmpeg headers, libraries and program", ["include/libavcodec/avcodec.h", "bin/ffmpeg"])]
        for name, job_name, title, needed in downloads:
            job = load(name)["jobs"][job_name]
            step = step_named(job, title)
            self.assertIn("scripts/get_ffmpeg.py", step["run"], job_name)
            self.assertIn('--env-file "$GITHUB_ENV"', step["run"], job_name)
            self.assertEqual([word for word in step["run"].split() if "/" in word and not word.startswith("scripts/")], needed, job_name)
            self.assertEqual(step["env"], {"GITHUB_TOKEN": "${{ github.token }}"}, job_name)
            self.assertNotIn("FFmpeg-Builds", text_of(job), job_name)
        for job_name in ("address", "thread"):
            self.assertIn("video was not tested", step_named(load("sanitizers.yml")["jobs"][job_name], "Configure")["run"])

    def test_the_soak_and_the_long_run_are_two_ways_of_one_workflow(self):
        document = load("soak.yml")
        inputs = trigger_of(document)["workflow_dispatch"]["inputs"]
        self.assertEqual(list(trigger_of(document)), ["workflow_dispatch"])
        self.assertEqual(inputs["way"]["options"], ["soak", "long run"])
        self.assertEqual(inputs["way"]["default"], "soak")
        self.assertTrue(30 <= int(inputs["minutes"]["default"]) <= 330)
        jobs = document["jobs"]
        self.assertEqual(jobs["soak"]["if"], "inputs.way != 'long run'")
        self.assertEqual(jobs["long-run"]["if"], "inputs.way == 'long run'")
        self.assertIn("--soak-media", text_of(jobs["soak"]))
        text = text_of(jobs["long-run"])
        self.assertIn('-lt 30 ] || [ "$MINUTES_INPUT" -gt 330 ]', text)
        self.assertIn("scripts/long_run.py build/NyrexVJ --minutes \"$MINUTES_INPUT\" --make-media", text)
        self.assertIn("NYREXVJ_FFMPEG_ROOT=$FFMPEG_SDK", text)
        self.assertNotIn("continue-on-error", step_named(jobs["long-run"], "Get the FFmpeg headers, libraries and program"))
        self.assertGreaterEqual(jobs["long-run"]["timeout-minutes"], 350)

    def test_the_build_checks_the_scripts_of_the_slow_runs(self):
        block = next(step for step in steps_of(load("build.yml")["jobs"]["linux"]) if "check_test_matrix.py" in step.get("run", ""))
        for script in ("test_long_run.py", "test_run_sanitizers.py", "test_get_ffmpeg.py"):
            self.assertIn(script, block["run"])


if __name__ == "__main__":
    unittest.main()
