import contextlib
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
import urllib.error

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import get_ffmpeg

DATED = "https://example.org/dated.tar.xz"
OTHER = "https://example.org/other.tar.xz"


def release(tag, *names):
    return {"tag_name": tag, "assets": [{"name": name, "browser_download_url": address} for name, address in names]}


RELEASES = [
    release("latest", ("ffmpeg-n8.1-latest-linux64-lgpl-shared-8.1.tar.xz", OTHER)),
    release("autobuild-2026-12-23-12-58", ("ffmpeg-n8.1-21-gabcdef0123-linux64-gpl-shared-8.1.tar.xz", OTHER), ("ffmpeg-n8.1-21-gabcdef0123-linux64-lgpl-shared-8.1.tar.xz", DATED), ("ffmpeg-n8.1-21-gabcdef0123-win64-lgpl-shared-8.1.zip", OTHER)),
]


class Network:
    def __init__(self, answers):
        self.answers = answers
        self.asked = []

    def __call__(self, request, timeout):
        self.asked.append((request.full_url, request.get_header("Authorization")))
        answers = self.answers.get(request.full_url, [404])
        answer = answers.pop(0) if len(answers) > 1 else answers[0]
        if isinstance(answer, int):
            raise urllib.error.HTTPError(request.full_url, answer, "refused", None, None)
        return io.BytesIO(answer)


class GetFfmpeg(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name
        self.waited = []

    def archive(self, *files):
        root = os.path.join(self.folder, "made", "ffmpeg-n8.1")
        for name in files:
            os.makedirs(os.path.dirname(os.path.join(root, name)), exist_ok=True)
            with open(os.path.join(root, name), "w", encoding="utf-8") as handle:
                handle.write("x")
        path = os.path.join(self.folder, "made.tar.xz")
        subprocess.run(["tar", "-cJf", path, "-C", os.path.join(self.folder, "made"), "ffmpeg-n8.1"], check=True)
        with open(path, "rb") as handle:
            return handle.read()

    def fetch(self, network, **more):
        target = os.path.join(self.folder, "target")
        shown = io.StringIO()
        with contextlib.redirect_stdout(shown):
            address = get_ffmpeg.fetch(get_ffmpeg.NAME, target, open_address=network, pause=self.waited.append, **more)
        return address, shown.getvalue()

    def test_the_newest_build_is_taken_when_it_is_there(self):
        network = Network({get_ffmpeg.LATEST + get_ffmpeg.NAME: [b"archive"]})
        self.assertEqual(self.fetch(network)[0], get_ffmpeg.LATEST + get_ffmpeg.NAME)
        self.assertEqual((len(network.asked), self.waited), (1, []))

    def test_a_missing_file_is_taken_from_the_dated_build_of_the_same_kind(self):
        network = Network({get_ffmpeg.RELEASES: [json.dumps(RELEASES).encode()], DATED: [b"archive"]})
        address, shown = self.fetch(network, token="secret")
        self.assertEqual(address, DATED)
        self.assertIn("404", shown)
        self.assertEqual([key for _, key in network.asked], [None, "Bearer secret", None])

    def test_it_waits_and_tries_again(self):
        network = Network({get_ffmpeg.LATEST + get_ffmpeg.NAME: [404, 404, b"archive"]})
        self.assertTrue(self.fetch(network)[0])
        self.assertEqual(self.waited, [20, 60])

    def test_it_gives_up_in_the_end(self):
        self.assertEqual(self.fetch(Network({get_ffmpeg.RELEASES: [b"no list"]}))[0], "")
        self.assertEqual(self.waited, list(get_ffmpeg.PAUSES[1:]))

    def run_main(self, content, *arguments):
        network = Network({get_ffmpeg.LATEST + get_ffmpeg.NAME: [content]})
        environment = os.path.join(self.folder, "environment")
        shown = io.StringIO()
        with contextlib.redirect_stdout(shown):
            code = get_ffmpeg.main(["--folder", os.path.join(self.folder, "sdk"), "--env-file", environment] + list(arguments), open_address=network, pause=self.waited.append)
        text = ""
        if os.path.isfile(environment):
            with open(environment, encoding="utf-8") as handle:
                text = handle.read()
        return code, text, shown.getvalue()

    @unittest.skipIf(os.name == "nt", "the archives are for Linux")
    def test_the_folder_is_handed_to_the_next_steps(self):
        code, text, _ = self.run_main(self.archive("include/libavcodec/avcodec.h"), "--need", "include/libavcodec/avcodec.h")
        self.assertEqual(code, 0)
        self.assertEqual(text, "FFMPEG_SDK=%s\n" % os.path.join(self.folder, "sdk", "ffmpeg-n8.1"))

    @unittest.skipIf(os.name == "nt", "the archives are for Linux")
    def test_an_archive_without_a_needed_file_or_no_archive_fails(self):
        self.assertEqual(self.run_main(self.archive("bin/ffprobe"), "--need", "bin/ffmpeg")[:2], (1, ""))
        self.assertEqual(self.run_main(404)[:2], (1, ""))


if __name__ == "__main__":
    unittest.main()
