import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
IGNORED = {"HTTP "}


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as handle:
        return handle.read()


def unescape(text):
    return text.replace('\\"', '"').replace("\\\\", "\\")


ENTRY = re.compile(r'\{"((?:[^"\\]|\\.)*)",\s*"((?:[^"\\]|\\.)*)"\}')
LANGUAGE_FILES = {"de": "src/core/i18n_de.cpp", "es": "src/core/i18n_es.cpp", "fr": "src/core/i18n_fr.cpp", "it": "src/core/i18n_it.cpp", "pt": "src/core/i18n_pt.cpp", "nl": "src/core/i18n_nl.cpp", "ja": "src/core/i18n_ja.cpp", "pl": "src/core/i18n_pl.cpp", "ru": "src/core/i18n_ru.cpp", "tr": "src/core/i18n_tr.cpp", "sv": "src/core/i18n_sv.cpp", "cs": "src/core/i18n_cs.cpp", "da": "src/core/i18n_da.cpp", "ko": "src/core/i18n_ko.cpp", "zh": "src/core/i18n_zh.cpp"}
LATIN1_ONLY = ("es", "fr", "it", "pt", "nl", "sv", "da")
SPECIFIER = re.compile(r"%[-+ #0]*\d*(?:\.\d+)?[a-zA-Z]")


def table(path):
    text = read(path)
    return [(unescape(m.group(1)), unescape(m.group(2))) for m in ENTRY.finditer(text)]


def german_keys():
    return {key for key, _ in table(LANGUAGE_FILES["de"])}


def check_languages():
    problems = []
    reference = table(LANGUAGE_FILES["de"])
    reference_keys = [key for key, _ in reference]
    for code, path in LANGUAGE_FILES.items():
        entries = table(path)
        keys = [key for key, _ in entries]
        if len(set(keys)) != len(keys):
            problems.append("%s: duplicate keys" % code)
        if set(keys) != set(reference_keys):
            for key in sorted(set(reference_keys) - set(keys)):
                problems.append("%s: missing key %r" % (code, key))
            for key in sorted(set(keys) - set(reference_keys)):
                problems.append("%s: extra key %r" % (code, key))
        for key, value in entries:
            if not value.strip():
                problems.append("%s: empty text for %r" % (code, key))
            if key.endswith(" ") != value.endswith(" ") or key.startswith(" ") != value.startswith(" "):
                problems.append("%s: edge spaces differ for %r" % (code, key))
            if code in LATIN1_ONLY and any(ord(ch) > 255 for ch in value):
                problems.append("%s: character outside Latin-1 in %r" % (code, key))
            if sorted(SPECIFIER.findall(key)) != sorted(SPECIFIER.findall(value)) and key != "Slowest 5%":
                problems.append("%s: format specifiers differ for %r" % (code, key))
    return problems


def check_extra_languages():
    problems = []
    reference_keys = german_keys()
    info_text = read("src/core/i18n_extra.cpp")
    text = info_text
    for path in sorted(glob.glob(os.path.join(ROOT, "src", "core", "i18n_x_*.cpp"))):
        with open(path, encoding="utf-8") as handle:
            text += "\n" + handle.read()
    blocks = re.findall(r"const Translation (k\w+)\[\] = \{(.*?)\n\};", text, re.S)
    declared = re.findall(r'FontScript::\w+, (k\w+),', info_text)
    if sorted(declared) != sorted(name for name, _ in blocks):
        problems.append("extra languages: the tables and the language list do not match")
    if not blocks:
        problems.append("extra languages: no tables found")
    for name, body in blocks:
        entries = [(unescape(m.group(1)), unescape(m.group(2))) for m in ENTRY.finditer(body)]
        keys = [key for key, _ in entries]
        if len(set(keys)) != len(keys):
            problems.append("%s: duplicate keys" % name)
        for key in sorted(reference_keys - set(keys)):
            problems.append("%s: missing key %r" % (name, key))
        for key, value in entries:
            if key not in reference_keys:
                problems.append("%s: key %r is not in the German table" % (name, key))
            if not value.strip():
                problems.append("%s: empty text for %r" % (name, key))
            if key.endswith(" ") != value.endswith(" ") or key.startswith(" ") != value.startswith(" "):
                problems.append("%s: edge spaces differ for %r" % (name, key))
            if sorted(SPECIFIER.findall(key)) != sorted(SPECIFIER.findall(value)):
                problems.append("%s: format specifiers differ for %r" % (name, key))
    latin_tables = re.findall(r'\{"[^"]+", "[^"]+", (?:nullptr|"[^"]+"), "[^"]+", FontScript::Latin1, (k\w+),', info_text)
    for name, body in blocks:
        if name in latin_tables:
            for m in ENTRY.finditer(body):
                if any(ord(ch) > 255 for ch in unescape(m.group(2))):
                    problems.append("%s: character outside Latin-1 in %r" % (name, unescape(m.group(1))))
    return problems


def literal_keys():
    keys = set()
    pattern = re.compile(r'(?<![A-Za-z_])tr(?:Id)?\(\s*"((?:[^"\\]|\\.)*)"')
    for path in glob.glob(os.path.join(ROOT, "src", "**", "*.cpp"), recursive=True) + glob.glob(os.path.join(ROOT, "src", "**", "*.hpp"), recursive=True):
        if path.endswith("i18n_de.cpp"):
            continue
        with open(path, encoding="utf-8") as handle:
            for match in pattern.finditer(handle.read()):
                keys.add(unescape(match.group(1)))
    return keys


def table_keys():
    text = read("src/core/composition.cpp")
    keys = set()
    for name in ("kBlendNames", "kBandNames", "kTargetNames", "kTransitionNames", "kReactModeNames"):
        match = re.search(name + r"\[[A-Za-z]+\]\s*=\s*\{([^}]*)\}", text)
        if match:
            keys.update(re.findall(r'"([^"]+)"', match.group(1)))
    return keys


def parameter_keys():
    keys = set()
    paths = ["src/render/effect_library.cpp"] + sorted(os.path.relpath(path, ROOT) for path in glob.glob(os.path.join(ROOT, "src", "render", "effects_*.cpp")))
    for path in paths:
        for match in re.finditer(r'fx\.push_back\((?:\{|wide\()"[^"]+", \{([^}]*)\}', read(path)):
            keys.update(re.findall(r'"([^"]+)"', match.group(1)))
    return keys


def message_keys():
    keys = set()
    pattern = re.compile(r'(?:error|message|fail|reason|problem|set\(UpdateState::[A-Za-z]+,)\s*(?:=|\()?\s*"((?:[^"\\]|\\.)*)"')
    for path in ("src/core/preset.cpp", "src/audio/audio_input_win.cpp", "src/audio/audio_input_other.cpp", "src/update/updater.cpp", "src/update/update_logic.cpp", "src/platform/platform_win.cpp", "src/platform/platform_other.cpp", "src/platform/platform_linux_update.cpp", "src/media/ffmpeg_setup.cpp", "src/media/hap_convert.cpp", "src/media/video_recorder.cpp", "src/core/record_plan.cpp", "src/media/convert_manager.cpp", "src/core/archive.cpp", "src/core/edit_clipboard.cpp", "src/core/mask_images.cpp", "src/render/output_window.cpp", "src/control/control_system.cpp", "src/control/udp_socket_posix.cpp", "src/control/udp_socket_win.cpp", "src/control/midi_input_win.cpp", "src/control/midi_input_other.cpp", "src/control/midi_mac.cpp", "src/audio/audio_input_ma.cpp", "src/audio/clip_audio_output_ma.cpp", "src/control/midi_output_win.cpp", "src/control/midi_output_other.cpp", "src/control/midi_map.cpp", "src/core/show_package.cpp", "src/core/show_workflow.cpp", "src/core/pack_workflow.cpp", "src/core/workspace.cpp", "src/core/stream_url.cpp", "src/core/stream_output.cpp", "src/media/stream_capture.cpp", "src/app/collab_system.cpp", "src/core/collab_host.cpp", "src/control/collab_net.cpp", "src/core/official_plugins.cpp", "src/app/ui_plugins.cpp", "src/audio/vst3_host.cpp", "src/audio/audio_plugin_host.cpp", "src/render/asset_import.cpp", "src/render/node_binding.cpp", "src/media/svg_decode.cpp", "src/media/tiff_decode.cpp", "src/media/video_decoder.cpp", "src/control/tcp_socket_posix.cpp", "src/control/tcp_socket_win.cpp", "src/control/link_bridge_setup.cpp", "src/control/midi_input_linux.cpp", "src/control/tunnel_logic.cpp", "src/control/tunnel_system.cpp", "src/audio/clip_audio_output_linux.cpp", "src/audio/pulse_api_linux.cpp", "src/audio/clip_audio_source.cpp", "src/core/clip_list.cpp", "src/core/media_manager.cpp", "src/core/qr_code.cpp", "src/core/node_edit.cpp", "src/core/node_files.cpp", "src/core/node_passes.cpp", "src/core/node_transition.cpp"):
        for match in pattern.finditer(read(path)):
            key = unescape(match.group(1))
            if re.match(r"^[A-Z][A-Za-z ,.'()-]+[A-Za-z.: )]$", key) and key not in IGNORED:
                keys.add(key)
    return keys


def snippet_keys():
    text = read("src/core/shader_editor.cpp")
    start = text.find("const std::vector<Snippet>& snippets()")
    keys = set()
    if start >= 0:
        for match in re.finditer(r'\{"([^"]+)", "([^"]+)", "', text[start:]):
            keys.add(match.group(1))
            keys.add(match.group(2))
    return keys


def main():
    have = german_keys()
    missing = []
    for source in (literal_keys(), table_keys(), parameter_keys(), message_keys(), snippet_keys()):
        for key in sorted(source):
            if key not in have:
                missing.append(key)
    if missing:
        print("Missing German translations:")
        for key in missing:
            print("  " + key)
        return 1
    problems = check_languages() + check_extra_languages()
    if problems:
        print("Language table problems:")
        for problem in problems:
            print("  " + problem)
        return 1
    print("All %d translation keys are covered" % len(have))
    return 0


if __name__ == "__main__":
    sys.exit(main())
