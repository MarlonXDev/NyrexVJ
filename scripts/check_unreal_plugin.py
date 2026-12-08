import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PLUGIN = "integrations/unreal/NyrexVJ"
UPLUGIN = PLUGIN + "/NyrexVJ.uplugin"
README = PLUGIN + "/README.md"
GUIDE = "docs/UNREAL.md"
INTERFACES = "docs/INTERFACES.md"
NYREX_SETTINGS = "src/core/settings.hpp"
CMAKE = "CMakeLists.txt"

MODULE_TYPES = {"Runtime", "RuntimeNoCommandlet", "RuntimeAndProgram", "CookedOnly", "UncookedOnly", "Developer", "DeveloperTool", "Editor", "EditorNoCommandlet", "EditorAndProgram", "Program", "ServerOnly", "ClientOnly", "ClientOnlyNoCommandlet"}
LOADING_PHASES = {"Default", "PreDefault", "PostDefault", "PostEngineInit", "PostConfigInit", "PreLoadingScreen", "EarlyLoadingScreen", "None"}

STD_HEADERS = set("""algorithm any array atomic barrier bit bitset charconv chrono codecvt compare complex concepts condition_variable coroutine
deque exception execution expected filesystem format forward_list fstream functional future initializer_list iomanip ios iosfwd iostream istream
iterator latch limits list locale map mdspan memory memory_resource mutex new numbers numeric optional ostream queue random ranges ratio regex
scoped_allocator semaphore set shared_mutex source_location span spanstream sstream stack stacktrace stdexcept stop_token streambuf string
string_view strstream syncstream system_error thread tuple type_traits typeindex typeinfo unordered_map unordered_set utility valarray variant
vector version cassert cctype cerrno cfenv cfloat cinttypes climits clocale cmath csetjmp csignal cstdarg cstddef cstdint cstdio cstdlib cstring
ctime cuchar cwchar cwctype""".split())

INCLUDE_MODULES = {
    "CoreMinimal.h": "Core",
    "Containers/Ticker.h": "Core",
    "HAL/CriticalSection.h": "Core",
    "HAL/PlatformTime.h": "Core",
    "HAL/PlatformProcess.h": "Core",
    "HAL/PlatformMisc.h": "Core",
    "HAL/Runnable.h": "Core",
    "HAL/RunnableThread.h": "Core",
    "Misc/ScopeLock.h": "Core",
    "Misc/DateTime.h": "Core",
    "Misc/Timespan.h": "Core",
    "Misc/CoreDelegates.h": "Core",
    "Misc/ConfigCacheIni.h": "Core",
    "Misc/Paths.h": "Core",
    "Serialization/ArrayReader.h": "Core",
    "Templates/SharedPointer.h": "Core",
    "Modules/ModuleManager.h": "Core",
    "Modules/ModuleInterface.h": "Core",
    "Async/Async.h": "Core",
    "UObject/Object.h": "CoreUObject",
    "UObject/ObjectMacros.h": "CoreUObject",
    "UObject/NoExportTypes.h": "CoreUObject",
    "Subsystems/Subsystem.h": "Engine",
    "Subsystems/GameInstanceSubsystem.h": "Engine",
    "Engine/Engine.h": "Engine",
    "Engine/GameInstance.h": "Engine",
    "Engine/World.h": "Engine",
    "Engine/EngineBaseTypes.h": "Engine",
    "Kismet/BlueprintFunctionLibrary.h": "Engine",
    "Kismet/GameplayStatics.h": "Engine",
    "GameFramework/Actor.h": "Engine",
    "Engine/DeveloperSettings.h": "DeveloperSettings",
    "Common/UdpSocketBuilder.h": "Networking",
    "Common/UdpSocketReceiver.h": "Networking",
    "Common/TcpSocketBuilder.h": "Networking",
    "Interfaces/IPv4/IPv4Address.h": "Networking",
    "Interfaces/IPv4/IPv4Endpoint.h": "Networking",
    "Sockets.h": "Sockets",
    "CoreGlobals.h": "Core",
    "SocketSubsystem.h": "Sockets",
    "IPAddress.h": "Sockets",
}

CORE_FORBIDDEN = re.compile(r"\b(FString|FName|FText|TArray|TMap|TSet|TSharedPtr|TSharedRef|TUniquePtr|TPair|TOptional|UObject|UE_LOG|GEngine|FPlatformTime|FScopeLock|FCriticalSection|TCHAR|TEXT|U?CLASS|USTRUCT|UENUM|UFUNCTION|UPROPERTY|GENERATED_BODY|u?int(?:8|16|32|64)|check|ensure|verify)\b")
INCLUDE_PATTERN = re.compile(r'^[ \t]*#[ \t]*include[ \t]*([<"])([^>"\n]+)[>"]', re.M)
WORD_NUMBERS = {"one": 1, "two": 2, "three": 3, "four": 4, "five": 5, "six": 6, "seven": 7, "eight": 8, "nine": 9, "ten": 10}
KEYWORDS = {"if", "for", "while", "switch", "return", "sizeof", "catch"}


class Report:
    def __init__(self):
        self.problems = []
        self.notes = []
        self.checks = 0

    def check(self, ok, message):
        self.checks += 1
        if not ok:
            self.problems.append(message)
        return bool(ok)

    def note(self, message):
        self.notes.append(message)


def read(root, path):
    full = os.path.join(root, path)
    if not os.path.isfile(full):
        return None
    with open(full, encoding="utf-8") as handle:
        return handle.read()


def strip_comments(text):
    return re.sub(r'("(?:\\.|[^"\\\n])*")|//[^\n]*|/\*.*?\*/', lambda match: match.group(1) or " ", text, flags=re.S)


def walk(root, folder, suffixes):
    found = []
    base = os.path.join(root, folder)
    for current, _, names in os.walk(base):
        for name in sorted(names):
            if name.endswith(suffixes):
                found.append(os.path.relpath(os.path.join(current, name), root).replace(os.sep, "/"))
    return sorted(found)


def balanced(text, start):
    depth = 0
    for index in range(start, len(text)):
        if text[index] == "(":
            depth += 1
        elif text[index] == ")":
            depth -= 1
            if depth == 0:
                return index
    return -1


def macro_uses(text, macro):
    uses = []
    for match in re.finditer(r"\b" + macro + r"\s*\(", text):
        open_at = match.end() - 1
        close_at = balanced(text, open_at)
        if close_at >= 0:
            uses.append((text[open_at + 1:close_at], text[close_at + 1:]))
    return uses


def category_of(spec):
    match = re.search(r'Category\s*=\s*"([^"]*)"', spec)
    return match.group(1) if match else ""


def blueprint_functions(text):
    found = []
    for spec, rest in macro_uses(text, "UFUNCTION"):
        match = re.match(r"\s*([^;{]*?)\b(\w+)\s*\(", rest)
        if match:
            found.append((match.group(2), category_of(spec)))
    return found


def blueprint_events(text):
    found = []
    for spec, rest in macro_uses(text, "UPROPERTY"):
        if "BlueprintAssignable" in spec:
            match = re.match(r"\s*\w+\s+(\w+)\s*;", rest)
            if match:
                found.append((match.group(1), category_of(spec)))
    return found


def enum_names(text, name):
    match = re.search(r"enum\s+class\s+" + name + r"\b[^{]*\{([^}]*)\}", text)
    if not match:
        return None
    return [part.split("=")[0].strip() for part in match.group(1).split(",") if part.strip()]


def includes(text):
    return [(match.group(1), match.group(2)) for match in INCLUDE_PATTERN.finditer(strip_comments(text))]


def normalized(text):
    return re.sub(r"[^A-Za-z0-9]", "", text).lower()


def number(value):
    value = float(value)
    return str(int(value)) if value == int(value) else repr(value)


def anonymous_names(text):
    code = strip_comments(text)
    names = set()
    for match in re.finditer(r"\bnamespace\s*\{", code):
        depth = 1
        index = match.end()
        flat = []
        while index < len(code) and depth > 0:
            char = code[index]
            if char == "{":
                depth += 1
                if depth == 2:
                    flat.append(";")
            elif char == "}":
                depth -= 1
            elif depth == 1:
                flat.append(char)
            index += 1
        for chunk in "".join(flat).split(";"):
            head = re.split(r"[(=]", chunk.strip(), maxsplit=1)[0]
            words = [word for word in re.findall(r"[A-Za-z_]\w*", head) if word not in KEYWORDS]
            if words:
                names.add(words[-1])
    return names


def dependency_lists(text):
    lists = {"public": set(), "private": set()}
    code = strip_comments(text)
    pattern = re.compile(r"\b(Public|Private)(?:DependencyModuleNames|IncludePathModuleNames)\s*\.\s*(?:AddRange\s*\(\s*new\s+string\s*\[\s*\]\s*\{(.*?)\}\s*\)|Add\s*\(\s*\"(\w+)\"\s*\))", re.S)
    for match in pattern.finditer(code):
        names = re.findall(r'"(\w+)"', match.group(2)) if match.group(2) is not None else [match.group(3)]
        lists[match.group(1).lower()].update(names)
    return lists


def check_uplugin(report, root):
    text = read(root, UPLUGIN)
    if not report.check(text is not None, UPLUGIN + ": file is missing"):
        return None
    try:
        data = json.loads(text)
    except ValueError as error:
        report.check(False, UPLUGIN + ": not valid JSON (" + str(error) + ")")
        return None
    if not report.check(isinstance(data, dict), UPLUGIN + ": top level is not an object"):
        return None
    report.check(isinstance(data.get("FileVersion"), int), UPLUGIN + ": FileVersion must be an integer")
    report.check(isinstance(data.get("Version"), int), UPLUGIN + ": Version must be an integer")
    report.check(bool(re.fullmatch(r"\d+\.\d+\.\d+", str(data.get("VersionName", "")))), UPLUGIN + ": VersionName must look like 0.2.0")
    report.check(bool(str(data.get("FriendlyName", "")).strip()), UPLUGIN + ": FriendlyName is empty")
    report.check(data.get("IsBetaVersion") is True and data.get("IsExperimentalVersion") is True, UPLUGIN + ": the plugin must stay marked beta and experimental while no engine build exists")
    report.check(isinstance(data.get("CanContainContent"), bool), UPLUGIN + ": CanContainContent must be true or false")
    if "EngineVersion" in data:
        report.note(UPLUGIN + ": sets EngineVersion " + str(data["EngineVersion"]) + ", docs/UNREAL.md must then say who built it and when")
    modules = data.get("Modules")
    if not report.check(isinstance(modules, list) and len(modules) > 0, UPLUGIN + ": Modules must be a list with at least one module"):
        return data
    for module in modules:
        label = UPLUGIN + ": module " + str(module.get("Name") if isinstance(module, dict) else module)
        if not report.check(isinstance(module, dict) and bool(module.get("Name")), UPLUGIN + ": a module entry has no Name"):
            continue
        report.check(module.get("Type") in MODULE_TYPES, label + ": unknown Type " + str(module.get("Type")))
        report.check(module.get("LoadingPhase") in LOADING_PHASES, label + ": unknown LoadingPhase " + str(module.get("LoadingPhase")))
    return data


def check_module(report, root, name):
    folder = PLUGIN + "/Source/" + name
    build_path = folder + "/" + name + ".Build.cs"
    files = walk(root, folder, (".h", ".cpp"))
    report.check(os.path.isdir(os.path.join(root, folder)), folder + ": the module folder named in the .uplugin does not exist")
    build = read(root, build_path)
    if report.check(build is not None, build_path + ": file is missing (the file name must be <Module>.Build.cs)"):
        code = strip_comments(build)
        report.check(bool(re.search(r"\bclass\s+" + re.escape(name) + r"\s*:\s*ModuleRules\b", code)), build_path + ": the class must be named " + name + " and derive from ModuleRules")
        report.check(bool(re.search(r"\bpublic\s+" + re.escape(name) + r"\s*\(\s*ReadOnlyTargetRules\s+\w+\s*\)\s*:\s*base\s*\(", code)), build_path + ": the constructor must be " + name + "(ReadOnlyTargetRules Target) : base(Target)")
        others = re.findall(r"\bclass\s+(\w+)\s*:\s*ModuleRules\b", code)
        report.check(others == [name], build_path + ": expected exactly one ModuleRules class named " + name + ", found " + ", ".join(others))

    texts = {path: read(root, path) for path in files}
    implemented = []
    for path, text in texts.items():
        for match in re.finditer(r"\bIMPLEMENT_(?:PRIMARY_GAME_)?MODULE\s*\(\s*([\w:]+)\s*,\s*(\w+)\s*\)", strip_comments(text)):
            implemented.append((path, match.group(2)))
    report.check(len(implemented) == 1, folder + ": expected exactly one IMPLEMENT_MODULE, found %d" % len(implemented))
    for path, module in implemented:
        report.check(module == name, path + ": IMPLEMENT_MODULE names " + module + " but the module is " + name)

    macro = name.upper() + "_API"
    used = set()
    for path, text in texts.items():
        for match in re.finditer(r"\b([A-Z][A-Z0-9_]*)_API\b", strip_comments(text)):
            used.add(match.group(0))
            report.check(match.group(0) == macro, path + ": uses " + match.group(0) + " but the module macro is " + macro)
    report.check(len(used) > 0, folder + ": no class uses " + macro)
    for path, text in texts.items():
        if "/Public/" not in path or not path.endswith(".h"):
            continue
        code = strip_comments(text)
        for spec, rest in macro_uses(code, "UCLASS"):
            declared = re.match(r"\s*class\s+(\w+)\s+(\w+)", rest)
            report.check(bool(declared) and declared.group(1) == macro, path + ": a public UCLASS must be declared with " + macro)

    declared_logs = set()
    defined_logs = set()
    for text in texts.values():
        code = strip_comments(text)
        declared_logs.update(re.findall(r"DECLARE_LOG_CATEGORY_EXTERN\s*\(\s*(\w+)", code))
        defined_logs.update(re.findall(r"DEFINE_LOG_CATEGORY\s*\(\s*(\w+)\s*\)", code))
    report.check(declared_logs <= defined_logs, folder + ": log category declared but never defined: " + ", ".join(sorted(declared_logs - defined_logs)))
    return texts, build


def check_headers(report, texts):
    for path, text in texts.items():
        if not path.endswith(".h"):
            continue
        code = strip_comments(text)
        reflected = bool(re.search(r"\b(UCLASS|USTRUCT|UENUM)\s*\(", code))
        listed = includes(text)
        generated = [name for kind, name in listed if name.endswith(".generated.h")]
        stem = os.path.basename(path)[:-2]
        if reflected:
            report.check(generated == [stem + ".generated.h"], path + ": a header with UCLASS, USTRUCT or UENUM must include " + stem + ".generated.h")
            report.check(bool(listed) and listed[-1][1] == stem + ".generated.h", path + ": " + stem + ".generated.h must be the last include")
            report.check(code.count("GENERATED_BODY") >= len(re.findall(r"\b(?:UCLASS|USTRUCT)\s*\(", code)), path + ": a UCLASS or USTRUCT without GENERATED_BODY")
        else:
            report.check(not generated, path + ": includes a .generated.h file but declares nothing UHT reads")
        for spec, rest in macro_uses(code, "UENUM"):
            if "BlueprintType" in spec:
                report.check(bool(re.match(r"\s*enum\s+class\s+\w+\s*:\s*uint8\b", rest)), path + ": a BlueprintType enum must be 'enum class Name : uint8'")


def check_includes(report, root, name, texts, build):
    folder = PLUGIN + "/Source/" + name
    lists = dependency_lists(build or "")
    available = lists["public"] | lists["private"]
    needed = {}
    public_only = {}
    for path, text in texts.items():
        public_header = "/Public/" in path and path.endswith(".h")
        for kind, header in includes(text):
            if kind == "<":
                report.check(header in STD_HEADERS, path + ": <" + header + "> is not a standard library header")
                continue
            if header.endswith(".generated.h"):
                continue
            local = [os.path.join(os.path.dirname(path), header), folder + "/Private/" + header, folder + "/Public/" + header, folder + "/" + header]
            if any(os.path.isfile(os.path.join(root, candidate)) for candidate in local):
                continue
            module = INCLUDE_MODULES.get(header)
            if not report.check(module is not None, path + ": \"" + header + "\" is neither a file of the plugin nor in the include to module table of scripts/check_unreal_plugin.py"):
                continue
            needed.setdefault(module, []).append(path + " (" + header + ")")
            if public_header:
                public_only.setdefault(module, []).append(path + " (" + header + ")")
    if any(re.search(r"\b(UCLASS|USTRUCT|UENUM)\s*\(", strip_comments(text)) for text in texts.values()):
        needed.setdefault("CoreUObject", []).append("reflection macros")
    needed.setdefault("Core", []).append("every module")
    for module in sorted(needed):
        report.check(module == name or module in available, folder + ": Build.cs does not list module " + module + ", needed by " + needed[module][0])
    for module in sorted(public_only):
        if module in available and module not in lists["public"] and module != name:
            report.note(folder + ": " + public_only[module][0] + " is a public header of a module that Build.cs lists only as private dependency (" + module + "); another module that includes it needs " + module + " as well")
    for module in sorted(available - set(needed)):
        report.note(folder + ": Build.cs lists " + module + ", no include of the plugin needs it")


def check_core(report, root, name):
    folder = PLUGIN + "/Source/" + name + "/Private/Core"
    files = walk(root, folder, (".h", ".cpp"))
    report.check(len(files) > 0, folder + ": no files found")
    anonymous = {}
    for path in files:
        text = read(root, path)
        code = strip_comments(text)
        for kind, header in includes(text):
            if kind == "<":
                continue
            report.check(os.path.isfile(os.path.join(root, os.path.dirname(path), header)), path + ": includes \"" + header + "\" which is not a file of Private/Core (the core may use only the standard library)")
        for match in CORE_FORBIDDEN.finditer(re.sub(r'#\s*include[^\n]*|"(?:\\.|[^"\\\n])*"', " ", code)):
            report.check(False, path + ": uses " + match.group(0) + ", which belongs to Unreal Engine; the core must stay plain C++")
        if path.endswith(".h"):
            report.check("#pragma once" in code, path + ": no #pragma once")
        else:
            anonymous[path] = anonymous_names(text)
    paths = sorted(anonymous)
    for index, first in enumerate(paths):
        for second in paths[index + 1:]:
            both = anonymous[first] & anonymous[second]
            report.check(not both, first + " and " + second + " both define " + ", ".join(sorted(both)) + " in an anonymous namespace; a unity build of the module would fail")
    return files


def check_cmake(report, root, core_files):
    text = read(root, CMAKE)
    if text is None:
        report.note(CMAKE + " not found, the host test library was not compared with Private/Core")
        return
    match = re.search(r"add_library\(nvj_unreal_core[^\n]*", text)
    if not report.check(match is not None, CMAKE + ": no add_library(nvj_unreal_core"):
        return
    listed = set(re.findall(r"Core/(\w+\.cpp)", match.group(0)))
    present = {os.path.basename(path) for path in core_files if path.endswith(".cpp")}
    report.check(listed == present, CMAKE + ": nvj_unreal_core lists " + ", ".join(sorted(listed)) + " but Private/Core has " + ", ".join(sorted(present)))


def check_link_states(report, root, name, texts):
    folder = PLUGIN + "/Source/" + name
    glue = read(root, folder + "/Public/NyrexVJSubsystem.h")
    core = read(root, folder + "/Private/Core/NyrexLink.h")
    impl = read(root, folder + "/Private/Core/NyrexLink.cpp")
    subsystem = read(root, folder + "/Private/NyrexVJSubsystem.cpp")
    if not report.check(glue is not None and core is not None, "the link state enums cannot be compared: NyrexVJSubsystem.h or NyrexLink.h is missing"):
        return None
    unreal = enum_names(strip_comments(glue), "ENyrexLinkState")
    plain = enum_names(strip_comments(core), "LinkState")
    if not report.check(unreal is not None and plain is not None, "enum ENyrexLinkState or enum class LinkState was not found"):
        return None
    report.check(unreal == plain, "ENyrexLinkState (" + ", ".join(unreal) + ") and NyrexCore::LinkState (" + ", ".join(plain) + ") differ in names or order")
    if impl is not None:
        names = dict(re.findall(r"case\s+LinkState::(\w+)\s*:\s*return\s+\"(\w+)\"", strip_comments(impl)))
        for state in plain:
            report.check(names.get(state) == state, folder + "/Private/Core/NyrexLink.cpp: linkStateName must return \"" + state + "\" for LinkState::" + state)
    if subsystem is not None:
        asserts = re.findall(r"static_assert\s*\(([^;]*?)\)\s*;", strip_comments(subsystem), re.S)
        for state in plain:
            covered = any("LinkState::" + state + ")" in item and "ENyrexLinkState::" + state + ")" in item for item in asserts)
            report.check(covered, folder + "/Private/NyrexVJSubsystem.cpp: no static_assert ties LinkState::" + state + " to ENyrexLinkState::" + state)
    return plain


def check_readme_nodes(report, root, name, readme):
    folder = PLUGIN + "/Source/" + name + "/Public"
    subsystem = read(root, folder + "/NyrexVJSubsystem.h")
    library = read(root, folder + "/NyrexVJBlueprintLibrary.h")
    if not report.check(subsystem is not None, folder + "/NyrexVJSubsystem.h is missing"):
        return
    code = strip_comments(subsystem)
    code_nodes = {}
    for function, category in blueprint_functions(code) + blueprint_events(code):
        group = category.split("|")[1] if category.count("|") >= 1 else ""
        code_nodes[normalized(function)] = (function, group)
    table = re.search(r"\|\s*Group\s*\|\s*Nodes\s*\|\n\|[^\n]*\n((?:\|[^\n]*\n?)+)", readme)
    if not report.check(table is not None, README + ": the table with the columns Group and Nodes was not found"):
        return
    documented = {}
    for row in table.group(1).strip().splitlines():
        cells = [cell.strip() for cell in row.strip().strip("|").split("|")]
        if len(cells) < 2:
            continue
        for node in re.findall(r"`([^`]+)`", cells[1]):
            documented[normalized(node)] = (node, cells[0])
    for key, (function, group) in sorted(code_nodes.items()):
        if not report.check(key in documented, README + ": the node for " + function + " is not in the node table"):
            continue
        report.check(documented[key][1] == group, README + ": " + function + " is listed under " + documented[key][1] + " but its Category in the header is " + group)
    for key, (node, group) in sorted(documented.items()):
        report.check(key in code_nodes, README + ": the node table lists `" + node + "` but the subsystem header has no such function or event")
    if library is not None:
        mentioned = {normalized(bold or code) for bold, code in re.findall(r"\*\*([^*]+)\*\*|`([^`]+)`", readme)}
        for function, _ in blueprint_functions(strip_comments(library)):
            report.check(normalized(function) in mentioned, README + ": the Blueprint library node " + function + " is not mentioned")


def check_settings(report, root, name, readme, guide):
    text = read(root, PLUGIN + "/Source/" + name + "/Public/NyrexVJSettings.h")
    if not report.check(text is not None, "NyrexVJSettings.h is missing"):
        return
    properties = {}
    for spec, rest in macro_uses(strip_comments(text), "UPROPERTY"):
        match = re.match(r"\s*(bool|int32|float|FString)\s+(\w+)\s*=\s*([^;]+);", rest)
        if not match:
            continue
        raw = match.group(3).strip()
        quoted = re.fullmatch(r'TEXT\("([^"]*)"\)', raw)
        value = quoted.group(1) if quoted else raw.rstrip("f")
        low = re.search(r'ClampMin\s*=\s*"([^"]+)"', spec)
        high = re.search(r'ClampMax\s*=\s*"([^"]+)"', spec)
        properties[match.group(2)] = (value, low.group(1) if low else None, high.group(1) if high else None)
    lines = readme.splitlines()

    def line_of(label):
        return next((line for line in lines if "**" + label + "**" in line), "")

    def expect(label, phrase):
        report.check(phrase in line_of(label), README + ": the line for " + label + " must contain " + phrase)

    expected = {"bAutoStart", "bRunOnDedicatedServer", "ListenPort", "ControlHost", "ControlPort", "bMeasureLatency", "PingIntervalSeconds", "ListenRetrySeconds"}
    report.check(set(properties) == expected, "NyrexVJSettings.h: the settings are " + ", ".join(sorted(properties)) + " but this check documents " + ", ".join(sorted(expected)))
    if not expected <= set(properties):
        return
    expect("Auto Start", "(default " + ("on" if properties["bAutoStart"][0] == "true" else "off") + ")")
    expect("Run On Dedicated Server", "(default " + ("on" if properties["bRunOnDedicatedServer"][0] == "true" else "off") + ")")
    expect("Listen Port", "(default " + properties["ListenPort"][0] + ")")
    expect("Control Host", "(default `" + properties["ControlHost"][0] + "` and `" + properties["ControlPort"][0] + "`")
    expect("Measure Latency", "(default " + ("on" if properties["bMeasureLatency"][0] == "true" else "off") + ")")
    ping = properties["PingIntervalSeconds"]
    expect("Ping Interval Seconds", "(default " + number(ping[0]) + ", " + number(ping[1]) + " to " + number(ping[2]) + ")")
    expect("Listen Retry Seconds", "(default " + number(properties["ListenRetrySeconds"][0]) + ")")
    if guide is not None:
        report.check("port `" + properties["ListenPort"][0] + "`" in guide, GUIDE + ": the OSC output port `" + properties["ListenPort"][0] + "` is not named")
        report.check("(port " + properties["ControlPort"][0] + ")" in guide, GUIDE + ": the OSC input port (port " + properties["ControlPort"][0] + ") is not named")
    settings = read(root, NYREX_SETTINGS)
    if settings is None:
        report.note(NYREX_SETTINGS + " not found, the defaults were not compared with NyrexVJ's own")
        return
    out_port = re.search(r"\bint\s+oscOutPort\s*=\s*(\d+)", settings)
    in_port = re.search(r"\bint\s+oscPort\s*=\s*(\d+)", settings)
    out_host = re.search(r'\bstd::string\s+oscOutHost\s*=\s*"([^"]*)"', settings)
    report.check(out_port is not None and out_port.group(1) == properties["ListenPort"][0], "the plugin listens on " + properties["ListenPort"][0] + " but NyrexVJ sends OSC to " + (out_port.group(1) if out_port else "?") + " by default")
    report.check(in_port is not None and in_port.group(1) == properties["ControlPort"][0], "the plugin sends controls to " + properties["ControlPort"][0] + " but NyrexVJ's OSC input is " + (in_port.group(1) if in_port else "?") + " by default")
    report.check(out_host is not None and out_host.group(1) == properties["ControlHost"][0], "the plugin sends controls to " + properties["ControlHost"][0] + " but NyrexVJ's OSC output address is " + (out_host.group(1) if out_host else "?") + " by default")


def constants(root, name):
    found = {}
    for path in walk(root, PLUGIN + "/Source/" + name + "/Private/Core", (".h",)):
        for match in re.finditer(r"\bconstexpr\s+[\w:]+\s+(k\w+)\s*=\s*([0-9.]+)\s*;", strip_comments(read(root, path))):
            found[match.group(1)] = float(match.group(2))
    return found


def check_documented_numbers(report, root, name, readme, guide):
    values = constants(root, name)
    needed = ["kMaxPendingEvents", "kLatencyWindow", "kMaxParameters", "kMaxParameterNameLength", "kSpectrumBands", "kConnectionTimeoutSeconds", "kPingTimeoutSeconds"]
    if not report.check(all(item in values for item in needed), "constants not found in Private/Core: " + ", ".join(item for item in needed if item not in values)):
        return

    def number_in(text, label, pattern, constant):
        match = re.search(pattern, text)
        if not report.check(match is not None, label + ": the sentence for " + constant + " was not found (pattern " + pattern + ")"):
            return
        raw = match.group(1)
        shown = float(WORD_NUMBERS[raw.lower()]) if raw.lower() in WORD_NUMBERS else float(raw)
        report.check(shown == values[constant], label + ": says " + raw + " for " + constant + " but the code has " + number(values[constant]))

    number_in(readme, README, r"At most (\d+) events are kept", "kMaxPendingEvents")
    number_in(readme, README, r"of the last (\d+) round trips", "kLatencyWindow")
    number_in(readme, README, r"At most (\d+) parameters are kept", "kMaxParameters")
    number_in(readme, README, r"names up to (\d+) characters", "kMaxParameterNameLength")
    number_in(readme, README, r"`Get Spectrum` \((\d+) values\)", "kSpectrumBands")
    number_in(readme, README, r"silence for (\w+) seconds", "kConnectionTimeoutSeconds")
    if guide is not None:
        number_in(guide, GUIDE, r"keeps the last (\d+) round trips", "kLatencyWindow")
        number_in(guide, GUIDE, r"no answer within (\d+) seconds", "kPingTimeoutSeconds")


def check_documents(report, root, name, uplugin, plain_states, readme, guide):
    version = (uplugin or {}).get("VersionName")
    if version:
        match = re.search(r"Version (\d+\.\d+\.\d+)\.", readme)
        report.check(match is not None and match.group(1) == version, README + ": says " + (("version " + match.group(1)) if match else "no version") + " but the .uplugin has " + version)
        interfaces = read(root, INTERFACES)
        if interfaces is not None:
            row = re.search(r"Unreal Engine plugin[^\n]*plugin version (\d+\.\d+\.\d+)", interfaces)
            report.check(row is not None and row.group(1) == version, INTERFACES + ": the Unreal plugin row names " + (row.group(1) if row else "no plugin version") + " but the .uplugin has " + version)
    if plain_states:
        report.check("(" + ", ".join(plain_states) + ")" in readme, README + ": the sentence listing the link states must read (" + ", ".join(plain_states) + ")")
        if guide is not None:
            positions = [guide.find("| " + state + " |") for state in plain_states]
            report.check(all(position >= 0 for position in positions) and positions == sorted(positions), GUIDE + ": the table of link states must list " + ", ".join(plain_states) + " in this order")
    session = read(root, PLUGIN + "/Source/" + name + "/Private/Core/NyrexSession.h")
    if session is not None:
        kinds = enum_names(strip_comments(session), "SessionEventKind")
        if report.check(kinds is not None, "enum class SessionEventKind was not found in NyrexSession.h"):
            report.check("in the order " + ", ".join(kinds) in readme, README + ": the sentence about the event order must read 'in the order " + ", ".join(kinds) + "'")


def run(root):
    report = Report()
    uplugin = check_uplugin(report, root)
    readme = read(root, README)
    guide = read(root, GUIDE)
    report.check(readme is not None, README + ": file is missing")
    if guide is None:
        report.note(GUIDE + " not found, the documentation checks against it were skipped")
    names = [module.get("Name") for module in (uplugin or {}).get("Modules", []) if isinstance(module, dict) and module.get("Name")]
    for name in names:
        texts, build = check_module(report, root, name)
        check_headers(report, texts)
        check_includes(report, root, name, texts, build)
        core_files = check_core(report, root, name)
        check_cmake(report, root, core_files)
        states = check_link_states(report, root, name, texts)
        if readme is not None:
            check_readme_nodes(report, root, name, readme)
            check_settings(report, root, name, readme, guide)
            check_documented_numbers(report, root, name, readme, guide)
            check_documents(report, root, name, uplugin, states, readme, guide)
    return report


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    root = ROOT
    if "--root" in argv:
        root = argv[argv.index("--root") + 1]
    report = run(root)
    for problem in report.problems:
        print("FAIL " + problem)
    for note in report.notes:
        print("note " + note)
    print("unreal plugin check: %d checks, %d problems, %d notes. Read from the files only, nothing was compiled against Unreal Engine headers and the include to module table is not checked against an engine." % (report.checks, len(report.problems), len(report.notes)))
    return 1 if report.problems else 0


if __name__ == "__main__":
    sys.exit(main())
