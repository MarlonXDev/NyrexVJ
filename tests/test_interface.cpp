#include "check.hpp"
#include "core/contrast.hpp"
#include "core/settings.hpp"
#include "core/shortcuts.hpp"
#include "core/workspace.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace ws = nvj::workspace;
namespace sc = nvj::shortcuts;

const char* kLayout =
    "[Window][deck]\n"
    "Pos=0,23\n"
    "Size=1600,466\n"
    "Collapsed=0\n"
    "DockId=0x00000001,0\n"
    "\n"
    "[Window][output]\n"
    "Pos=0,491\n"
    "Size=399,211\n"
    "Collapsed=0\n"
    "DockId=0x00000005,0\n"
    "\n"
    "[Docking][Data]\n"
    "DockSpace   ID=0x7C6B3D9B Window=0xA87D555D Pos=0,23 Size=1600,848 Split=Y\n"
    "  DockNode  ID=0x00000001 Parent=0x7C6B3D9B SizeRef=1600,466 Selected=0x1\n"
    "  DockNode  ID=0x00000002 Parent=0x7C6B3D9B SizeRef=1600,380 Split=X\n";

fs::path scratch(const std::string& name) {
    const fs::path path = fs::temp_directory_path() / ("nvj-interface-" + name);
    std::error_code ec;
    fs::remove_all(path, ec);
    fs::create_directories(path, ec);
    return path;
}

std::string readAll(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
}

void writeAll(const fs::path& path, const std::string& text) {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << text;
}

bool validUtf8(const std::string& text) {
    size_t i = 0;
    while (i < text.size()) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        size_t extra = 0;
        if (c < 0x80) {
            extra = 0;
        } else if ((c & 0xE0) == 0xC0) {
            extra = 1;
        } else if ((c & 0xF0) == 0xE0) {
            extra = 2;
        } else if ((c & 0xF8) == 0xF0) {
            extra = 3;
        } else {
            return false;
        }
        for (size_t k = 1; k <= extra; ++k) {
            if (i + k >= text.size() || (static_cast<unsigned char>(text[i + k]) & 0xC0) != 0x80) {
                return false;
            }
        }
        i += extra + 1;
    }
    return true;
}

void testNames() {
    CHECK(ws::cleanName("Show 4K") == "Show 4K");
    CHECK(ws::cleanName("  Show   4K  ") == "Show 4K");
    CHECK(ws::cleanName("a/b\\c:d") == "a b c d");
    CHECK(ws::cleanName("what?*|<>\"") == "what");
    CHECK(ws::cleanName("...") == "");
    CHECK(ws::cleanName("name.") == "name");
    CHECK(ws::cleanName("tab\tand\nline") == "tabandline");
    CHECK(ws::cleanName("") == "");
    CHECK(ws::cleanName("Gr\xC3\xB6\xC3\x9F" "e") == "Gr\xC3\xB6\xC3\x9F" "e");
    std::string longName;
    for (int i = 0; i < 30; ++i) {
        longName += "\xC3\xA4";
    }
    const std::string cut = ws::cleanName(longName);
    CHECK(cut.size() <= ws::kMaxNameBytes);
    CHECK(!cut.empty());
    CHECK(validUtf8(cut));
    CHECK(cut.size() % 2 == 0);
    CHECK(ws::cleanName(std::string(100, 'x')).size() == ws::kMaxNameBytes);
}

void testReservedAndKeys() {
    CHECK(ws::reservedName("CON"));
    CHECK(ws::reservedName("con"));
    CHECK(ws::reservedName("nul"));
    CHECK(ws::reservedName("COM1"));
    CHECK(ws::reservedName("lpt9"));
    CHECK(ws::reservedName("aux.txt"));
    CHECK(!ws::reservedName("COM10"));
    CHECK(!ws::reservedName("Console"));
    CHECK(!ws::reservedName("Show"));
    CHECK(ws::nameKey("Show") == ws::nameKey("sHOW"));
    CHECK(ws::nameKey("Show") != ws::nameKey("Shows"));
}

void testLayoutCheck() {
    const ws::Check good = ws::inspectLayout(kLayout);
    CHECK(good.ok);
    CHECK(good.windows == 2);
    CHECK(good.dockNodes == 3);
    CHECK(!ws::inspectLayout("").ok);
    std::string withNul = "[Window][a]\nPos=0,0\n";
    withNul += '\0';
    withNul += "Size=1,1\n";
    CHECK(!ws::inspectLayout(withNul).ok);
    CHECK(!ws::inspectLayout("[Window][a]\nPos=0,0\x01\n").ok);
    CHECK(!ws::inspectLayout("; only a comment\n").ok);
    CHECK(!ws::inspectLayout("[Docking][Data]\nDockSpace ID=0x1 Pos=0,0 Size=10,10\n").ok);
    CHECK(!ws::inspectLayout("Pos=0,0\n[Window][a]\n").ok);
    CHECK(!ws::inspectLayout("[Window]a\nPos=0,0\n").ok);
    CHECK(!ws::inspectLayout("[Window][]\nPos=0,0\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nPos 0,0\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nPos=99999,0\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nPos=abc,0\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nPos=1\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nSize=-5,10\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nSize=40000,10\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nViewportPos=1000000,0\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nSize=10,10\n[Docking][Data]\nGarbage here\n").ok);
    CHECK(!ws::inspectLayout("[Window][a]\nSize=10,10\n[Docking][Data]\nDockNode ID=0x1 Size=99999,5\n").ok);
    CHECK(ws::inspectLayout("[Window][a]\nSize=0,0\n").ok);
    CHECK(ws::inspectLayout("; comment\n\n[Window][a]\r\nPos=-20,5\r\nSize=10,10\r\n").ok);
    std::string big = "[Window][a]\n";
    while (big.size() <= ws::kMaxFileBytes) {
        big += "Pos=0,0\n";
    }
    CHECK(!ws::inspectLayout(big).ok);
    std::string many = "[Window][a]\n";
    for (int i = 0; i < ws::kMaxLines; ++i) {
        many += "A=1\n";
    }
    CHECK(!ws::inspectLayout(many).ok);
    std::string windows;
    for (int i = 0; i < 401; ++i) {
        windows += "[Window][w" + std::to_string(i) + "]\nPos=0,0\n";
    }
    CHECK(!ws::inspectLayout(windows).ok);
    CHECK(ws::inspectLayout("[Window][a]\nPos=0,0\n").reason.empty());
    CHECK(!ws::inspectLayout("garbage").reason.empty());
}

void testFileHeader() {
    const std::string file = ws::compose(kLayout, 1600, 900, "0.51.0");
    ws::Header header;
    const ws::Check check = ws::inspectFile(file, &header);
    CHECK(check.ok);
    CHECK(header.format == ws::kFormat);
    CHECK(header.width == 1600);
    CHECK(header.height == 900);
    CHECK(header.app == "0.51.0");
    CHECK(file.rfind("; NyrexVJ workspace\n", 0) == 0);
    CHECK(file.back() == '\n');
    CHECK(!ws::inspectFile(kLayout).ok);
    CHECK(!ws::inspectFile("").ok);
    std::string newer = file;
    newer.replace(newer.find("format=1"), 8, "format=9");
    const ws::Check refused = ws::inspectFile(newer);
    CHECK(!refused.ok);
    CHECK(refused.reason.find("newer version") != std::string::npos);
    std::string noFormat = file;
    noFormat.erase(noFormat.find("; format=1\n"), 11);
    CHECK(!ws::inspectFile(noFormat).ok);
    CHECK(!ws::inspectFile("; NyrexVJ workspace\n; format=1\n; display=10x10\n").ok);
    CHECK(ws::inspectFile(ws::compose("[Window][a]\nPos=0,0", 10, 20, "x")).ok);
}

void testStore() {
    const fs::path dir = scratch("store");
    CHECK(ws::list(dir).empty());
    CHECK(ws::save(dir, "Show 4K", kLayout, 3840, 2160, "0.51.0").ok);
    CHECK(ws::save(dir, "Club", kLayout, 1920, 1080, "0.51.0").ok);
    CHECK(ws::save(dir, "Gr\xC3\xB6\xC3\x9F" "e", kLayout, 1280, 720, "0.51.0").ok);
    std::vector<ws::Entry> entries = ws::list(dir);
    CHECK(entries.size() == 3);
    if (entries.size() == 3) {
        CHECK(entries[0].name == "Club");
        CHECK(entries[1].name == "Gr\xC3\xB6\xC3\x9F" "e");
        CHECK(entries[2].name == "Show 4K");
        CHECK(entries[2].width == 3840);
        CHECK(entries[2].height == 2160);
        CHECK(entries[2].valid);
    }
    std::string layout;
    ws::Header header;
    CHECK(ws::load(dir, "Show 4K", layout, &header).ok);
    CHECK(header.width == 3840);
    CHECK(ws::inspectLayout(layout).ok);
    CHECK(layout.find("[Window][deck]") != std::string::npos);
    CHECK(ws::load(dir, "show 4k", layout).ok);
    CHECK(!ws::load(dir, "missing", layout).ok);
    CHECK(ws::save(dir, "SHOW 4K", kLayout, 1000, 700, "0.51.0").ok);
    CHECK(ws::list(dir).size() == 3);
    CHECK(ws::load(dir, "Show 4K", layout, &header).ok);
    CHECK(header.width == 1000);
    CHECK(!ws::save(dir, "", kLayout, 1, 1, "x").ok);
    CHECK(!ws::save(dir, "///", kLayout, 1, 1, "x").ok);
    CHECK(!ws::save(dir, "CON", kLayout, 1, 1, "x").ok);
    CHECK(!ws::save(dir, "Bad", "nothing useful", 1, 1, "x").ok);
    CHECK(!ws::save(dir, "Bad", "", 1, 1, "x").ok);
    CHECK(ws::list(dir).size() == 3);
    CHECK(ws::remove(dir, "club").ok);
    CHECK(ws::list(dir).size() == 2);
    CHECK(!ws::remove(dir, "club").ok);
    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testShare() {
    const fs::path dir = scratch("share");
    const fs::path out = scratch("share-out");
    CHECK(ws::save(dir, "Projector night", kLayout, 1920, 1080, "0.62.0").ok);
    CHECK(ws::save(dir, "Gr\xC3\xB6\xC3\x9F" "e", kLayout, 1280, 720, "0.62.0").ok);

    fs::path written;
    CHECK(ws::exportTo(dir, "projector NIGHT", out, &written).ok);
    CHECK(written == out / "Projector night.nyxlayout");
    CHECK(fs::is_regular_file(written));
    CHECK(ws::inspectFile(readAll(written)).ok);
    CHECK(readAll(written) == readAll(ws::folder(dir) / "Projector night.ini"));
    CHECK(ws::exportTo(dir, "Gr\xC3\xB6\xC3\x9F" "e", out, &written).ok);
    CHECK(fs::is_regular_file(out / fs::path(std::u8string(u8"Gr\u00F6\u00DFe.nyxlayout"))));
    CHECK(ws::exportTo(dir, "Projector night", out).ok);

    const fs::path fallback = ws::exportFolder(dir);
    CHECK(ws::exportTo(dir, "Projector night", fs::path(), &written).ok);
    CHECK(written == fallback / "Projector night.nyxlayout");

    const ws::Result missing = ws::exportTo(dir, "nothing", out);
    CHECK(!missing.ok);
    CHECK(!missing.error.empty());
    writeAll(ws::folder(dir) / "Broken.ini", "[Window][broken\nPos=");
    CHECK(!ws::exportTo(dir, "Broken", out).ok);
    CHECK(!fs::exists(out / "Broken.nyxlayout"));
    writeAll(out / "blocker", "a file where a folder should be");
    CHECK(!ws::exportTo(dir, "Projector night", out / "blocker").ok);

    const fs::path other = scratch("share-other");
    std::string name;
    CHECK(ws::importFile(other, out / "Projector night.nyxlayout", &name).ok);
    CHECK(name == "Projector night");
    std::string layout;
    ws::Header header;
    CHECK(ws::load(other, "Projector night", layout, &header).ok);
    CHECK(header.width == 1920);
    CHECK(header.height == 1080);
    CHECK(header.app == "0.62.0");
    CHECK(layout == readAll(out / "Projector night.nyxlayout"));

    CHECK(ws::importFile(other, out / "Projector night.nyxlayout", &name).ok);
    CHECK(name == "Projector night 2");
    CHECK(ws::importFile(other, out / "Projector night.nyxlayout", &name).ok);
    CHECK(name == "Projector night 3");
    CHECK(ws::list(other).size() == 3);
    CHECK(ws::load(other, "projector night", layout).ok);
    CHECK(ws::importFile(other, out / fs::path(std::u8string(u8"Gr\u00F6\u00DFe.nyxlayout")), &name).ok);
    CHECK(name == "Gr\xC3\xB6\xC3\x9F" "e");

    const std::string longName(60, 'A');
    const fs::path longFile = out / (longName + ".nyxlayout");
    writeAll(longFile, readAll(out / "Projector night.nyxlayout"));
    CHECK(ws::importFile(other, longFile, &name).ok);
    CHECK(name.size() == ws::kMaxNameBytes);
    CHECK(ws::importFile(other, longFile, &name).ok);
    CHECK(name.size() <= ws::kMaxNameBytes);
    CHECK(name.size() >= 2 && name.substr(name.size() - 2) == " 2");
    CHECK(ws::list(other).size() == 6);

    const std::string umlauts = "\xC3\xA4\xC3\xB6\xC3\xBC\xC3\xA4\xC3\xB6\xC3\xBC\xC3\xA4\xC3\xB6\xC3\xBC\xC3\xA4\xC3\xB6\xC3\xBC\xC3\xA4\xC3\xB6\xC3\xBC\xC3\xA4\xC3\xB6\xC3\xBC\xC3\xA4\xC3\xB6\xC3\xBC\xC3\xA4\xC3\xB6\xC3\xBC";
    const fs::path umlautFile = out / fs::path(std::u8string(umlauts.begin(), umlauts.end()) + u8".nyxlayout");
    writeAll(umlautFile, readAll(out / "Projector night.nyxlayout"));
    CHECK(ws::importFile(other, umlautFile, &name).ok);
    CHECK(ws::importFile(other, umlautFile, &name).ok);
    CHECK(validUtf8(name));
    CHECK(name.size() <= ws::kMaxNameBytes);
    CHECK(name.substr(name.size() - 2) == " 2");

    const size_t before = ws::list(other).size();
    CHECK(!ws::importFile(other, out / "nothing.nyxlayout").ok);
    CHECK(!ws::importFile(other, out).ok);
    writeAll(out / "garbage.nyxlayout", "not a layout at all");
    const ws::Result garbage = ws::importFile(other, out / "garbage.nyxlayout");
    CHECK(!garbage.ok);
    CHECK(!garbage.error.empty());
    writeAll(out / "plain.nyxlayout", kLayout);
    CHECK(!ws::importFile(other, out / "plain.nyxlayout").ok);
    std::string newer = readAll(out / "Projector night.nyxlayout");
    newer.replace(newer.find("format=1"), 8, "format=9");
    writeAll(out / "newer.nyxlayout", newer);
    const ws::Result tooNew = ws::importFile(other, out / "newer.nyxlayout");
    CHECK(!tooNew.ok);
    CHECK(tooNew.error.find("newer version") != std::string::npos);
    std::string huge = readAll(out / "Projector night.nyxlayout");
    huge += std::string(ws::kMaxFileBytes + 2048, ' ');
    writeAll(out / "huge.nyxlayout", huge);
    CHECK(!ws::importFile(other, out / "huge.nyxlayout").ok);
    writeAll(out / "CON.nyxlayout", readAll(out / "Projector night.nyxlayout"));
    CHECK(ws::importFile(other, out / "CON.nyxlayout", &name).ok);
    CHECK(name == "Imported layout");
    CHECK(ws::list(other).size() == before + 1);
    for (const ws::Entry& entry : ws::list(other)) {
        CHECK(entry.valid);
    }

    const fs::path crowded = scratch("share-crowded");
    for (size_t i = 0; i < ws::kMaxWorkspaces; ++i) {
        CHECK(ws::save(crowded, "Layout " + std::to_string(i), kLayout, 100, 100, "x").ok);
    }
    const ws::Result full = ws::importFile(crowded, out / "Projector night.nyxlayout");
    CHECK(!full.ok);
    CHECK(ws::list(crowded).size() == ws::kMaxWorkspaces);

    std::string crlf = readAll(out / "Projector night.nyxlayout");
    std::string windows;
    for (const char c : crlf) {
        if (c == '\n') {
            windows += '\r';
        }
        windows += c;
    }
    writeAll(out / "Windows lines.nyxlayout", windows);
    CHECK(ws::importFile(other, out / "Windows lines.nyxlayout", &name).ok);
    CHECK(name == "Windows lines");
    CHECK(ws::load(other, "Windows lines", layout).ok);

    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::remove_all(out, ec);
    fs::remove_all(other, ec);
    fs::remove_all(crowded, ec);
}

void testStoreLimitsAndDamage() {
    const fs::path dir = scratch("limits");
    for (size_t i = 0; i < ws::kMaxWorkspaces; ++i) {
        CHECK(ws::save(dir, "Layout " + std::to_string(i), kLayout, 100, 100, "x").ok);
    }
    const ws::Result tooMany = ws::save(dir, "One more", kLayout, 100, 100, "x");
    CHECK(!tooMany.ok);
    CHECK(!tooMany.error.empty());
    CHECK(ws::save(dir, "layout 3", kLayout, 100, 100, "x").ok);
    CHECK(ws::list(dir).size() == ws::kMaxWorkspaces);
    writeAll(ws::folder(dir) / "Layout 5.ini", "[Window][broken\nPos=");
    writeAll(ws::folder(dir) / "notes.txt", "not a workspace");
    writeAll(ws::folder(dir) / "Layout 6.ini.tmp", "left over");
    int damaged = 0;
    for (const ws::Entry& entry : ws::list(dir)) {
        if (!entry.valid) {
            ++damaged;
            CHECK(entry.name == "Layout 5");
            CHECK(!entry.problem.empty());
        }
    }
    CHECK(damaged == 1);
    std::string layout;
    CHECK(!ws::load(dir, "Layout 5", layout).ok);
    CHECK(layout.empty());
    CHECK(ws::remove(dir, "Layout 5").ok);
    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testQuarantine() {
    const fs::path dir = scratch("quarantine");
    const fs::path file = dir / "layout.ini";
    CHECK(ws::quarantine(file));
    writeAll(file, "first");
    CHECK(ws::quarantine(file));
    CHECK(!fs::exists(file));
    CHECK(readAll(dir / "layout.ini.bad") == "first");
    writeAll(file, "second");
    CHECK(ws::quarantine(file));
    CHECK(!fs::exists(file));
    CHECK(readAll(dir / "layout.ini.bad") == "second");
    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testDefaultShortcuts() {
    sc::Table table;
    CHECK(table.isDefault());
    CHECK(sc::format(table.get(sc::Action::Tap)) == "Space");
    CHECK(sc::format(table.get(sc::Action::Blackout)) == "B");
    CHECK(sc::format(table.get(sc::Action::Fullscreen)) == "F11");
    CHECK(sc::format(table.get(sc::Action::Undo)) == "Ctrl+Z");
    CHECK(sc::format(table.get(sc::Action::Redo)) == "Ctrl+Y");
    CHECK(sc::format(table.get(sc::Action::Copy)) == "Ctrl+C");
    CHECK(sc::format(table.get(sc::Action::Paste)) == "Ctrl+V");
    CHECK(sc::format(table.get(sc::Action::Settings)) == "Ctrl+,");
    CHECK(sc::format(table.get(sc::Action::Record)) == "Ctrl+Shift+R");
    CHECK(sc::format(table.get(sc::Action::Manual)) == "F1");
    CHECK(sc::format(table.get(sc::Action::NextDeck)) == "PageDown");
    CHECK(sc::format(table.get(sc::Action::PreviousDeck)) == "PageUp");
    CHECK(sc::format(table.get(sc::Action::InterfaceLarger)) == "Ctrl+=");
    CHECK(sc::format(table.get(sc::Action::InterfaceSmaller)) == "Ctrl+-");
    CHECK(sc::format(table.get(sc::Action::InterfaceReset)) == "Ctrl+0");
    for (int i = 0; i < sc::kActionCount; ++i) {
        const sc::Action action = static_cast<sc::Action>(i);
        CHECK(!table.get(action).empty());
        CHECK(sc::reservedReason(table.get(action), sc::scopeOf(action)).empty());
        CHECK(table.conflict(action, table.get(action)) == -1);
        CHECK(sc::actionIndex(sc::info(action).id) == i);
        CHECK(std::string(sc::info(action).label).size() > 2);
        sc::Binding again;
        std::string error;
        CHECK(sc::parse(sc::format(table.get(action)), again, error));
        CHECK(again == table.get(action));
    }
    CHECK(sc::actionIndex("nothing") == -1);
    CHECK(sc::actionIndex("") == -1);
}

void testParse() {
    sc::Binding b;
    std::string error;
    CHECK(sc::parse("ctrl+shift+r", b, error));
    CHECK(b.key == "R" && b.ctrl && b.shift && !b.alt);
    CHECK(sc::parse("Ctrl+,", b, error));
    CHECK(b.key == "Comma" && b.ctrl);
    CHECK(sc::parse("Ctrl+Comma", b, error));
    CHECK(b.key == "Comma");
    CHECK(sc::parse("  alt + f11  ", b, error));
    CHECK(b.key == "F11" && b.alt && !b.ctrl);
    CHECK(sc::parse("Control+=", b, error));
    CHECK(b.key == "Equal" && b.ctrl);
    CHECK(sc::parse("pagedown", b, error));
    CHECK(b.key == "PageDown");
    CHECK(sc::parse("", b, error));
    CHECK(b.empty());
    CHECK(sc::parse("   ", b, error));
    CHECK(b.empty());
    CHECK(!sc::parse("Ctrl+", b, error));
    CHECK(error == "A shortcut needs a key");
    CHECK(!sc::parse("Foo+R", b, error));
    CHECK(error.find("Foo") != std::string::npos);
    CHECK(!sc::parse("Ctrl+Ctrl+R", b, error));
    CHECK(!sc::parse("Ctrl+Escape", b, error));
    CHECK(!sc::parse("Ctrl+F13", b, error));
    CHECK(!sc::parse("++", b, error));
    CHECK(b.empty());
}

void testKeys() {
    CHECK(sc::keyNames().size() == 68);
    CHECK(sc::knownKey("A"));
    CHECK(sc::knownKey("F12"));
    CHECK(sc::knownKey("Space"));
    CHECK(sc::knownKey("PageUp"));
    CHECK(!sc::knownKey("F13"));
    CHECK(!sc::knownKey("a"));
    CHECK(!sc::knownKey("Escape"));
    CHECK(sc::knownKey("Tab"));
    CHECK(sc::knownKey("Enter"));
    CHECK(sc::knownKey("Delete"));
    CHECK(sc::knownKey("Backspace"));
    CHECK(sc::knownKey("Left"));
    CHECK(sc::knownKey("Right"));
    CHECK(sc::knownKey("Up"));
    CHECK(sc::knownKey("Down"));
    CHECK(!sc::knownKey("LeftArrow"));
    CHECK(!sc::knownKey("delete"));
    CHECK(!sc::knownKey("Return"));
    CHECK(sc::keyLabel("Comma") == ",");
    CHECK(sc::keyLabel("Equal") == "=");
    CHECK(sc::keyLabel("R") == "R");
}

void testSet() {
    sc::Table table;
    sc::SetResult r = table.set(sc::Action::Blackout, sc::Binding{"Space", false, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::Tap));
    CHECK(sc::format(table.get(sc::Action::Blackout)) == "B");
    CHECK(table.set(sc::Action::Blackout, sc::Binding{"K", false, false, false}).ok);
    CHECK(sc::format(table.get(sc::Action::Blackout)) == "K");
    CHECK(!table.isDefault());
    CHECK(!table.isDefault(sc::Action::Blackout));
    CHECK(table.isDefault(sc::Action::Tap));
    CHECK(table.set(sc::Action::Tap, sc::Binding{"B", false, false, false}).ok);
    CHECK(table.set(sc::Action::Tap, table.get(sc::Action::Tap)).ok);
    CHECK(!table.set(sc::Action::Redo, sc::Binding{"1", false, false, false}).ok);
    CHECK(!table.set(sc::Action::Redo, sc::Binding{"3", true, false, false}).ok);
    CHECK(!table.set(sc::Action::Redo, sc::Binding{"8", true, true, false}).ok);
    CHECK(table.set(sc::Action::Redo, sc::Binding{"1", false, false, true}).ok);
    CHECK(table.set(sc::Action::Redo, sc::Binding{"9", false, false, false}).ok);
    CHECK(table.set(sc::Action::Redo, sc::Binding{"1", false, true, false}).ok);
    CHECK(!table.set(sc::Action::Redo, sc::Binding{"Z", true, true, false}).ok);
    CHECK(!table.set(sc::Action::Redo, sc::Binding{"F4", false, false, true}).ok);
    CHECK(!table.set(sc::Action::Redo, sc::Binding{"Escape", false, false, false}).ok);
    CHECK(table.set(sc::Action::Redo, sc::Binding{}).ok);
    CHECK(table.get(sc::Action::Redo).empty());
    CHECK(sc::format(table.get(sc::Action::Redo)).empty());
    CHECK(table.find(sc::Binding{}) == -1);
    table.reset(sc::Action::Redo);
    CHECK(sc::format(table.get(sc::Action::Redo)) == "Ctrl+Y");
    table.resetAll();
    CHECK(table.isDefault());
}

void testMatches() {
    sc::Table table;
    CHECK(table.matches(sc::Action::Blackout, "B", false, false, false));
    CHECK(!table.matches(sc::Action::Blackout, "B", true, false, false));
    CHECK(!table.matches(sc::Action::Blackout, "B", false, true, false));
    CHECK(!table.matches(sc::Action::Blackout, "C", false, false, false));
    CHECK(table.matches(sc::Action::Record, "R", true, true, false));
    CHECK(!table.matches(sc::Action::Record, "R", true, false, false));
    table.set(sc::Action::Blackout, sc::Binding{});
    CHECK(!table.matches(sc::Action::Blackout, "", false, false, false));
}

void testJson() {
    sc::Table table;
    table.set(sc::Action::Blackout, sc::Binding{"K", true, true, false});
    table.set(sc::Action::Manual, sc::Binding{});
    const std::string text = table.toJson();
    sc::Table back;
    const sc::LoadResult result = back.fromJson(text);
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(result.notes.empty());
    for (int i = 0; i < sc::kActionCount; ++i) {
        CHECK(back.get(static_cast<sc::Action>(i)) == table.get(static_cast<sc::Action>(i)));
    }
    CHECK(text.find("\"version\": 1") != std::string::npos);
    CHECK(text.find("\"blackout\": \"Ctrl+Shift+K\"") != std::string::npos);
    CHECK(text.find("\"manual\": \"\"") != std::string::npos);

    sc::Table mixed;
    const sc::LoadResult partial = mixed.fromJson("{\"version\":1,\"bindings\":{\"blackout\":\"Ctrl+Q\",\"tap\":\"Ctrl+Bogus\",\"nothing\":\"X\",\"undo\":5}}");
    CHECK(partial.state == sc::LoadState::Loaded);
    CHECK(partial.notes.size() == 2);
    CHECK(sc::format(mixed.get(sc::Action::Blackout)) == "Ctrl+Q");
    CHECK(sc::format(mixed.get(sc::Action::Tap)) == "Space");
    CHECK(sc::format(mixed.get(sc::Action::Undo)) == "Ctrl+Z");
    CHECK(sc::format(mixed.get(sc::Action::Fullscreen)) == "F11");

    sc::Table clash;
    const sc::LoadResult clashed = clash.fromJson("{\"version\":1,\"bindings\":{\"tap\":\"B\",\"blackout\":\"B\"}}");
    CHECK(clashed.state == sc::LoadState::Loaded);
    CHECK(sc::format(clash.get(sc::Action::Tap)) == "B");
    CHECK(clash.get(sc::Action::Blackout).empty());
    CHECK(clashed.notes.size() >= 1);
    for (int i = 0; i < sc::kActionCount; ++i) {
        const sc::Action action = static_cast<sc::Action>(i);
        const sc::Binding& binding = clash.get(action);
        CHECK(binding.empty() || clash.conflict(action, binding) == -1);
    }

    sc::Table reservedFile;
    const sc::LoadResult reserved = reservedFile.fromJson("{\"version\":1,\"bindings\":{\"redo\":\"Ctrl+1\"}}");
    CHECK(reserved.state == sc::LoadState::Loaded);
    CHECK(sc::format(reservedFile.get(sc::Action::Redo)) == "Ctrl+1");
    CHECK(reservedFile.get(sc::deckAction(0)).empty());
    CHECK(!reserved.notes.empty());

    sc::Table keep;
    keep.set(sc::Action::Tap, sc::Binding{"T", false, false, false});
    const sc::LoadResult newer = keep.fromJson("{\"version\":2,\"bindings\":{}}");
    CHECK(newer.state == sc::LoadState::Newer);
    CHECK(sc::format(keep.get(sc::Action::Tap)) == "T");
    CHECK(keep.fromJson("not json").state == sc::LoadState::Damaged);
    CHECK(keep.fromJson("[]").state == sc::LoadState::Damaged);
    CHECK(keep.fromJson("{\"bindings\":{}}").state == sc::LoadState::Damaged);
    CHECK(keep.fromJson("{\"version\":1}").state == sc::LoadState::Damaged);
    CHECK(keep.fromJson("{\"version\":\"1\",\"bindings\":{}}").state == sc::LoadState::Damaged);
    CHECK(sc::format(keep.get(sc::Action::Tap)) == "T");
    sc::Table empty;
    CHECK(empty.fromJson("{\"version\":1,\"bindings\":{}}").state == sc::LoadState::Loaded);
    CHECK(empty.isDefault());
}

void testShortcutFiles() {
    const fs::path dir = scratch("shortcuts");
    const fs::path file = dir / "shortcuts.json";
    sc::Table table;
    sc::LoadResult missing = sc::loadFile(file, table);
    CHECK(missing.state == sc::LoadState::Missing);
    CHECK(table.isDefault());
    table.set(sc::Action::Fullscreen, sc::Binding{"F10", false, false, false});
    CHECK(sc::saveFile(file, table));
    CHECK(!fs::exists(dir / "shortcuts.json.tmp"));
    sc::Table back;
    CHECK(sc::loadFile(file, back).state == sc::LoadState::Loaded);
    CHECK(sc::format(back.get(sc::Action::Fullscreen)) == "F10");
    writeAll(file, "{ broken");
    sc::Table untouched;
    untouched.set(sc::Action::Tap, sc::Binding{"T", false, false, false});
    CHECK(sc::loadFile(file, untouched).state == sc::LoadState::Damaged);
    CHECK(sc::format(untouched.get(sc::Action::Tap)) == "T");
    writeAll(file, std::string(70 * 1024, 'x'));
    CHECK(sc::loadFile(file, untouched).state == sc::LoadState::Damaged);
    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testShortcutFocus() {
    sc::Focus main;
    for (int i = 0; i < sc::kActionCount; ++i) {
        CHECK(sc::available(static_cast<sc::Action>(i), main));
    }
    sc::Focus typing;
    typing.textInput = true;
    sc::Focus capturing;
    capturing.capturing = true;
    for (int i = 0; i < sc::kActionCount; ++i) {
        CHECK(!sc::available(static_cast<sc::Action>(i), typing));
        CHECK(!sc::available(static_cast<sc::Action>(i), capturing));
    }
    const sc::Action project[] = {sc::Action::Undo, sc::Action::Redo, sc::Action::Copy, sc::Action::Paste, sc::Action::Cut, sc::Action::ClearCells};
    for (sc::Action action : project) {
        CHECK(sc::actsOnProject(action));
        sc::Focus creator;
        creator.creator = true;
        sc::Focus nodes;
        nodes.nodes = true;
        sc::Focus timeline;
        timeline.timeline = true;
        CHECK(!sc::available(action, creator));
        CHECK(!sc::available(action, nodes));
        CHECK(!sc::available(action, timeline));
    }
    sc::Focus timeline;
    timeline.timeline = true;
    CHECK(!sc::available(sc::Action::Tap, timeline));
    sc::Focus sceneEditor;
    sceneEditor.creator = true;
    sc::Focus nodeEditor;
    nodeEditor.nodes = true;
    CHECK(!sc::available(sc::Action::SaveShow, sceneEditor) && !sc::available(sc::Action::SaveShow, nodeEditor) && sc::available(sc::Action::SaveShow, timeline));
    CHECK(sc::available(sc::Action::Blackout, timeline));
    CHECK(sc::available(sc::Action::NextDeck, timeline));
    CHECK(!sc::actsOnProject(sc::Action::Tap));
    CHECK(!sc::actsOnProject(sc::Action::Blackout));
    CHECK(!sc::actsOnProject(sc::Action::Fullscreen));
}

void testSingleKeysStayOutOfEditors() {
    const auto focusOf = [](int which) {
        sc::Focus focus;
        focus.creator = which == 0;
        focus.nodes = which == 1;
        focus.timeline = which == 2;
        focus.shader = which == 3;
        focus.pixelmap = which == 4;
        return focus;
    };
    const sc::Table table;
    const sc::Focus main;
    const sc::Action blocked[] = {sc::Action::Blackout, sc::Action::Tap, sc::Action::NextDeck, sc::Action::PreviousDeck, sc::columnAction(0), sc::columnAction(7)};
    const sc::Action open[] = {sc::Action::BlackoutAnywhere, sc::Action::EmergencyAnywhere, sc::Action::StillPicture, sc::Action::NextDj, sc::Action::TakeDeck, sc::Action::Fullscreen, sc::Action::ToggleTimeline, sc::Action::Settings, sc::Action::Record, sc::Action::NextColumn, sc::deckAction(0), sc::deckAction(15)};
    for (const sc::Action action : blocked) {
        CHECK(sc::isSingleKey(table.get(action)));
        CHECK(sc::available(action, table.get(action), main));
        for (int which = 0; which < 5; ++which) {
            CHECK(!sc::available(action, table.get(action), focusOf(which)));
        }
    }
    for (const sc::Action action : open) {
        CHECK(!sc::isSingleKey(table.get(action)));
        for (int which = 0; which < 5; ++which) {
            CHECK(sc::available(action, table.get(action), focusOf(which)));
        }
    }
    CHECK(sc::isSingleKey(sc::Binding{"F", false, false, false}));
    CHECK(sc::isSingleKey(sc::Binding{"B", false, true, false}));
    CHECK(!sc::isSingleKey(sc::Binding{"F1", false, false, false}));
    CHECK(!sc::isSingleKey(sc::Binding{}));
    CHECK(sc::available(sc::Action::NodeDelete, table.get(sc::Action::NodeDelete), focusOf(1)));
    sc::Focus typing;
    typing.textInput = true;
    CHECK(sc::available(sc::Action::BlackoutAnywhere, table.get(sc::Action::BlackoutAnywhere), typing));
    CHECK(sc::available(sc::Action::EmergencyAnywhere, table.get(sc::Action::EmergencyAnywhere), typing));
    CHECK(!sc::available(sc::Action::StillPicture, table.get(sc::Action::StillPicture), typing) && !sc::available(sc::Action::NextDj, table.get(sc::Action::NextDj), typing));
    CHECK(!sc::available(sc::Action::Blackout, sc::Binding{"K", true, false, false}, typing));
    sc::Focus capturing;
    capturing.capturing = true;
    CHECK(!sc::available(sc::Action::BlackoutAnywhere, table.get(sc::Action::BlackoutAnywhere), capturing));
    CHECK(!sc::available(sc::Action::EmergencyAnywhere, table.get(sc::Action::EmergencyAnywhere), capturing));
}

void testColumnAndDeckKeys() {
    sc::Table table;
    for (int i = 0; i < sc::kColumnKeyCount; ++i) {
        CHECK(sc::columnOf(sc::columnAction(i)) == i);
        CHECK(sc::deckOf(sc::columnAction(i)) == -1);
        CHECK(sc::format(table.get(sc::columnAction(i))) == std::to_string(i + 1));
    }
    for (int i = 0; i < sc::kDeckKeyCount; ++i) {
        CHECK(sc::deckOf(sc::deckAction(i)) == i);
        CHECK(sc::columnOf(sc::deckAction(i)) == -1);
    }
    CHECK(sc::format(table.get(sc::deckAction(7))) == "Ctrl+8");
    CHECK(sc::format(table.get(sc::deckAction(8))) == "Ctrl+Shift+1");
    CHECK(sc::columnOf(sc::Action::Tap) == -1 && sc::deckOf(sc::Action::Tap) == -1);
    CHECK(table.set(sc::columnAction(0), sc::Binding{}).ok);
    CHECK(table.get(sc::columnAction(0)).empty());
    CHECK(table.set(sc::Action::Tap, sc::Binding{"1", false, false, false}).ok);
    CHECK(table.set(sc::columnAction(1), sc::Binding{"W", false, false, false}).ok);
    sc::Table back;
    CHECK(back.fromJson(table.toJson()).state == sc::LoadState::Loaded);
    CHECK(back.get(sc::columnAction(0)).empty());
    CHECK(sc::format(back.get(sc::Action::Tap)) == "1");
    CHECK(sc::format(back.get(sc::columnAction(1))) == "W");
    CHECK(!table.set(sc::Action::BlackoutAnywhere, sc::Binding{"K", false, false, false}).ok);
    CHECK(!table.set(sc::Action::BlackoutAnywhere, sc::Binding{"K", false, true, false}).ok);
    CHECK(!table.set(sc::Action::EmergencyAnywhere, sc::Binding{"K", false, false, false}).ok);
    CHECK(table.set(sc::Action::EmergencyAnywhere, sc::Binding{"K", true, false, true}).ok);
    CHECK(table.set(sc::Action::BlackoutAnywhere, sc::Binding{"F12", false, false, false}).ok);
    CHECK(table.set(sc::Action::BlackoutAnywhere, sc::Binding{"K", true, true, false}).ok);
}

void testBuiltinPresets() {
    CHECK(sc::builtinPresets().size() == 2);
    sc::Table table;
    table.set(sc::Action::Tap, sc::Binding{"T", false, false, false});
    CHECK(sc::builtinPreset("default", table));
    CHECK(table.isDefault());
    CHECK(sc::builtinPreset("left-hand", table));
    CHECK(!table.isDefault());
    CHECK(sc::format(table.get(sc::Action::Redo)) == "Ctrl+R");
    CHECK(sc::format(table.get(sc::Action::NextDeck)) == "E");
    CHECK(sc::format(table.get(sc::Action::Undo)) == "Ctrl+Z");
    CHECK(sc::format(table.get(sc::Action::Copy)) == "Ctrl+C");
    for (int i = 0; i < sc::kActionCount; ++i) {
        const sc::Action action = static_cast<sc::Action>(i);
        const sc::Binding& binding = table.get(action);
        CHECK(!binding.empty());
        CHECK(sc::reservedReason(binding, sc::scopeOf(action)).empty());
        CHECK(table.conflict(action, binding) == -1);
    }
    sc::Table untouched;
    untouched.set(sc::Action::Tap, sc::Binding{"T", false, false, false});
    CHECK(!sc::builtinPreset("nothing", untouched));
    CHECK(!sc::builtinPreset("", untouched));
    CHECK(sc::format(untouched.get(sc::Action::Tap)) == "T");
}

void testPresetNames() {
    std::string error;
    CHECK(sc::validPresetName("Club night", error));
    CHECK(sc::validPresetName("Mix 2", error));
    CHECK(!sc::validPresetName("", error));
    CHECK(!sc::validPresetName(" lead", error));
    CHECK(!sc::validPresetName("trail ", error));
    CHECK(!sc::validPresetName("a/b", error));
    CHECK(!sc::validPresetName("a\\b", error));
    CHECK(!sc::validPresetName("..", error));
    CHECK(!sc::validPresetName(".hidden", error));
    CHECK(!sc::validPresetName("dot.", error));
    CHECK(!sc::validPresetName("a:b", error));
    CHECK(!sc::validPresetName("a*b", error));
    CHECK(!sc::validPresetName("a?b", error));
    CHECK(!sc::validPresetName("a\"b", error));
    CHECK(!sc::validPresetName("a<b>", error));
    CHECK(!sc::validPresetName("a|b", error));
    CHECK(!sc::validPresetName(std::string("a\nb"), error));
    CHECK(!sc::validPresetName("CON", error));
    CHECK(!sc::validPresetName("nul", error));
    CHECK(!sc::validPresetName("Com1", error));
    CHECK(!sc::validPresetName("Default", error));
    CHECK(!sc::validPresetName("left hand", error));
    CHECK(!sc::validPresetName("Left-Hand", error));
    CHECK(!sc::validPresetName(std::string(sc::kMaxPresetName + 1, 'x'), error));
    CHECK(sc::validPresetName(std::string(sc::kMaxPresetName, 'x'), error));
}

void testUserPresets() {
    const fs::path dir = scratch("shortcutPresets") / "presets";
    CHECK(sc::userPresets(dir).empty());
    sc::Table table;
    CHECK(table.set(sc::Action::Blackout, sc::Binding{"K", true, true, false}).ok);
    std::string error;
    CHECK(sc::savePreset(dir, "Zeta", table, error));
    CHECK(sc::savePreset(dir, "alpha", table, error));
    CHECK(sc::savePreset(dir, "Beta", table, error));
    CHECK(!sc::savePreset(dir, "../escape", table, error));
    CHECK(!sc::savePreset(dir, "Default", table, error));
    CHECK(!fs::exists(dir.parent_path() / "escape.json"));
    const std::vector<std::string> names = sc::userPresets(dir);
    CHECK(names.size() == 3 && names[0] == "alpha" && names[1] == "Beta" && names[2] == "Zeta");
    sc::Table back;
    CHECK(sc::loadPreset(dir, "Beta", back).state == sc::LoadState::Loaded);
    CHECK(sc::format(back.get(sc::Action::Blackout)) == "Ctrl+Shift+K");
    CHECK(sc::loadPreset(dir, "Missing", back).state == sc::LoadState::Missing);
    CHECK(sc::loadPreset(dir, "../x", back).state == sc::LoadState::Damaged);
    writeAll(dir / "Broken.json", "{ nope");
    writeAll(dir / "notes.txt", "x");
    writeAll(dir / ".hidden.json", "{}");
    CHECK(sc::userPresets(dir).size() == 4);
    sc::Table keep;
    keep.set(sc::Action::Tap, sc::Binding{"T", false, false, false});
    CHECK(sc::loadPreset(dir, "Broken", keep).state == sc::LoadState::Damaged);
    CHECK(sc::format(keep.get(sc::Action::Tap)) == "T");
    CHECK(sc::removePreset(dir, "Zeta"));
    CHECK(!sc::removePreset(dir, "Zeta"));
    CHECK(!sc::removePreset(dir, "../presets"));
    CHECK(fs::exists(dir / "notes.txt"));
    CHECK(sc::userPresets(dir).size() == 3);
    for (size_t i = 0; i < sc::kMaxUserPresets + 5; ++i) {
        sc::savePreset(dir, "bulk " + std::to_string(i), table, error);
    }
    CHECK(sc::userPresets(dir).size() <= sc::kMaxUserPresets);
    CHECK(!sc::savePreset(dir, "one more", table, error));
    CHECK(sc::savePreset(dir, "Beta", table, error));
    std::error_code ec;
    fs::remove_all(dir.parent_path(), ec);
}

void testOldShortcutFileKeepsWorking() {
    sc::Table table;
    const sc::LoadResult result = table.fromJson("{\"version\":1,\"bindings\":{\"tap\":\"Space\",\"undo\":\"Ctrl+Z\",\"redo\":\"Ctrl+Y\",\"blackout\":\"B\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(sc::format(table.get(sc::Action::Copy)) == "Ctrl+C");
    CHECK(sc::format(table.get(sc::Action::Paste)) == "Ctrl+V");
    sc::Table taken;
    const sc::LoadResult clash = taken.fromJson("{\"version\":1,\"bindings\":{\"blackout\":\"Ctrl+C\"}}");
    CHECK(clash.state == sc::LoadState::Loaded);
    CHECK(sc::format(taken.get(sc::Action::Blackout)) == "Ctrl+C");
    CHECK(taken.get(sc::Action::Copy).empty());
    CHECK(!clash.notes.empty());
    CHECK(sc::format(taken.get(sc::Action::Paste)) == "Ctrl+V");
}

void checkInvariant(const sc::Table& table) {
    bool reservedOk = true;
    bool conflictFree = true;
    for (int i = 0; i < sc::kActionCount; ++i) {
        const sc::Action first = static_cast<sc::Action>(i);
        const sc::Binding& a = table.get(first);
        if (a.empty()) {
            continue;
        }
        reservedOk = reservedOk && sc::reservedReason(a, sc::scopeOf(first)).empty();
        for (int j = i + 1; j < sc::kActionCount; ++j) {
            const sc::Action second = static_cast<sc::Action>(j);
            if (sc::conflictsWith(first, second, a) && a == table.get(second)) {
                conflictFree = false;
            }
        }
    }
    CHECK(reservedOk);
    CHECK(conflictFree);
}

std::string oldProgramFile(const std::string& blackout = "B") {
    return "{\"version\":1,\"bindings\":{\"tap\":\"Space\",\"blackout\":\"" + blackout + "\",\"fullscreen\":\"F11\",\"undo\":\"Ctrl+Z\",\"redo\":\"Ctrl+Y\",\"copy\":\"Ctrl+C\",\"paste\":\"Ctrl+V\","
           "\"settings\":\"Ctrl+,\",\"record\":\"Ctrl+Shift+R\",\"manual\":\"F1\",\"deck.next\":\"PageDown\",\"deck.previous\":\"PageUp\","
           "\"interface.larger\":\"Ctrl+=\",\"interface.smaller\":\"Ctrl+-\",\"interface.reset\":\"Ctrl+0\"}}";
}

void testScopes() {
    CHECK(sc::kGlobalActionCount == 18);
    CHECK(sc::kScopeCount == 7);
    CHECK(sc::kActionCount == 177);
    const char* expected[] = {"tap", "blackout", "fullscreen", "undo", "redo", "copy", "paste", "cut", "cells.clear", "show.save", "settings", "record", "manual", "deck.next", "deck.previous", "interface.larger", "interface.smaller", "interface.reset"};
    CHECK(std::size(expected) == static_cast<size_t>(sc::kGlobalActionCount));
    for (size_t i = 0; i < std::size(expected) && i < static_cast<size_t>(sc::kGlobalActionCount); ++i) {
        CHECK(std::string(sc::info(static_cast<sc::Action>(i)).id) == expected[i]);
        CHECK(sc::scopeOf(static_cast<sc::Action>(i)) == sc::Scope::Global);
    }
    std::set<std::string> ids;
    for (int i = 0; i < sc::kActionCount; ++i) {
        const sc::Action action = static_cast<sc::Action>(i);
        const std::string id = sc::info(action).id;
        CHECK(ids.insert(id).second);
        CHECK(sc::info(action).action == action);
        CHECK(sc::actionIndex(id) == i);
        CHECK(std::string(sc::info(action).label).size() > 2);
        const sc::Scope scope = sc::scopeOf(action);
        const std::string prefix = std::string(sc::scopeInfo(scope).id) + ".";
        if (scope == sc::Scope::Global) {
            for (int k = 1; k < sc::kScopeCount; ++k) {
                CHECK(id.rfind(std::string(sc::scopeInfo(static_cast<sc::Scope>(k)).id) + ".", 0) != 0);
            }
        } else {
            CHECK(id.rfind(prefix, 0) == 0);
        }
    }
    std::set<std::string> scopeIds;
    size_t total = 0;
    for (int i = 0; i < sc::kScopeCount; ++i) {
        const sc::Scope scope = static_cast<sc::Scope>(i);
        CHECK(sc::scopeInfo(scope).scope == scope);
        CHECK(scopeIds.insert(sc::scopeInfo(scope).id).second);
        CHECK(std::string(sc::scopeInfo(scope).label).size() > 2);
        const std::vector<sc::Action> list = sc::actionsIn(scope);
        CHECK(!list.empty());
        total += list.size();
        for (sc::Action action : list) {
            CHECK(sc::scopeOf(action) == scope);
        }
    }
    CHECK(total == static_cast<size_t>(sc::kActionCount));
    CHECK(sc::actionsIn(sc::Scope::Global).size() == 68);
    CHECK(sc::actionsIn(sc::Scope::Timeline).size() == 26);
    CHECK(sc::actionsIn(sc::Scope::Node).size() == 24);
    CHECK(sc::actionsIn(sc::Scope::Graph).size() == 13);
    CHECK(sc::actionsIn(sc::Scope::Creator).size() == 37);
    CHECK(sc::actionsIn(sc::Scope::Shader).size() == 3);
    CHECK(sc::actionsIn(sc::Scope::Pixelmap).size() == 6);
}

void testEditorDefaults() {
    struct Expect {
        const char* id;
        const char* text;
    };
    const Expect expected[] = {
        {"timeline.undo", "Ctrl+Z"}, {"timeline.redo", "Ctrl+Y"}, {"timeline.play", "Space"}, {"timeline.stop", "Home"}, {"timeline.delete", "Delete"}, {"timeline.delete2", "Backspace"},
        {"node.undo", "Ctrl+Z"}, {"node.redo", "Ctrl+Y"}, {"node.copy", "Ctrl+C"}, {"node.cut", "Ctrl+X"}, {"node.paste", "Ctrl+V"}, {"node.duplicate", "Ctrl+D"}, {"node.group", "Ctrl+G"},
        {"node.selectall", "Ctrl+A"}, {"node.delete", "Delete"}, {"node.delete2", "Backspace"}, {"node.zoomin", "="}, {"node.zoomout", "-"}, {"node.zoomreset", "0"}, {"node.add", "Shift+A"},
        {"graph.undo", "Ctrl+Z"}, {"graph.redo", "Ctrl+Y"}, {"graph.copy", "Ctrl+C"}, {"graph.cut", "Ctrl+X"}, {"graph.paste", "Ctrl+V"}, {"graph.duplicate", "Ctrl+D"},
        {"graph.selectall", "Ctrl+A"}, {"graph.delete", "Delete"}, {"graph.delete2", "Backspace"}, {"graph.zoomin", "="}, {"graph.zoomout", "-"}, {"graph.zoomreset", "0"}, {"graph.fit", "F"},
        {"creator.undo", "Ctrl+Z"}, {"creator.redo", "Ctrl+Y"}, {"creator.save", "Ctrl+S"},
        {"creator.tool.select", "Q"}, {"creator.tool.move", "G"}, {"creator.tool.rotate", "R"}, {"creator.tool.scale", "S"}, {"creator.delete", "X"}, {"creator.duplicate", "Shift+D"},
        {"creator.add", "Shift+A"}, {"creator.view.reset", "Home"}, {"creator.copy", "Ctrl+C"}, {"creator.paste", "Ctrl+V"}, {"creator.duplicate2", "Ctrl+D"},
        {"creator.select.all", "A"}, {"creator.select.none", "Alt+A"}, {"creator.hide", "H"}, {"creator.unhide", "Alt+H"}, {"creator.parent", "Ctrl+P"}, {"creator.parent.clear", "Alt+P"}, {"creator.rename", "Ctrl+R"},
        {"column.next", "Ctrl+Right"}, {"column.previous", "Ctrl+Left"}, {"layer.clear", "Ctrl+Delete"}, {"layers.clear", "Ctrl+Shift+Delete"}, {"crossfader.a", "Ctrl+Shift+Left"}, {"crossfader.b", "Ctrl+Shift+Right"}, {"crossfader.center", "Ctrl+Shift+Down"}, {"beat.resync", "Ctrl+B"}, {"open.creator", "F2"}, {"open.shader", "F3"}, {"window.timeline", "F4"}, {"open.media", "F6"}, {"outputs.close", "Ctrl+Shift+D"}, {"outputs.identify", "Ctrl+Shift+I"},
        {"shader.save", "Ctrl+S"}, {"shader.compile", "F5"}, {"shader.compile2", "Ctrl+Enter"},
        {"pixelmap.left", "Left"}, {"pixelmap.right", "Right"}, {"pixelmap.up", "Up"}, {"pixelmap.down", "Down"}, {"pixelmap.delete", "Delete"}, {"pixelmap.selectall", "Ctrl+A"},
        {"timeline.split", "Ctrl+K"}, {"timeline.selectall", "Ctrl+A"}, {"timeline.copy", "Ctrl+C"}, {"timeline.cut", "Ctrl+X"}, {"timeline.paste", "Ctrl+V"}, {"timeline.duplicate", "Ctrl+D"}, {"timeline.zoomin", "="}, {"timeline.zoomout", "-"}, {"timeline.fit", "F"}, {"timeline.stepback", "Left"}, {"timeline.stepforward", "Right"}, {"timeline.jumpback", "Shift+Left"}, {"timeline.jumpforward", "Shift+Right"}, {"timeline.end", "End"}, {"timeline.addcue", "M"}, {"timeline.snap", "N"}, {"timeline.nudgeleft", ","}, {"timeline.nudgeright", "."}, {"timeline.nextblock", "Down"}, {"timeline.previousblock", "Up"}, {"node.selectunused", "Ctrl+Shift+A"}, {"node.comment", "Ctrl+M"}, {"node.pack", "Ctrl+P"}, {"node.arrange", "Ctrl+L"}, {"node.rename", "Alt+R"}, {"node.frame", "F"}, {"node.bypass", "Alt+B"}, {"node.find", "Ctrl+F"}, {"node.insertlink", "I"}, {"node.disconnect", "Ctrl+K"}, {"creator.view.selected", "."}, {"creator.view.front", "Alt+1"}, {"creator.view.side", "Alt+3"}, {"creator.view.top", "Alt+7"}, {"creator.view.camera", "Alt+0"}, {"creator.wire", "Shift+Z"}, {"creator.grid", "Shift+G"}, {"creator.snap", "Ctrl+Shift+S"}, {"creator.mirror", "Ctrl+M"}, {"creator.floor", "Shift+F"}, {"creator.center", "Shift+C"}, {"creator.array", "Alt+D"}, {"creator.isolate", "/"}, {"creator.add.cube", "Shift+Alt+1"}, {"creator.add.sphere", "Shift+Alt+2"}, {"creator.add.light", "Shift+Alt+L"}, {"window.nodes", "F7"}, {"window.outputs", "F8"}, {"window.multiview", "F9"}, {"audio.mute", "Ctrl+Shift+M"},
        {"blackout.anywhere", "Ctrl+Shift+B"}, {"emergency.anywhere", "Ctrl+Shift+E"}, {"still", "Ctrl+Shift+F"}, {"dj.next", "Ctrl+PageDown"}, {"dj.previous", "Ctrl+PageUp"}, {"window.lineup", "Ctrl+Shift+L"}, {"deck.prepare", "Ctrl+E"}, {"deck.take", "Ctrl+Shift+T"},
        {"column.1", "1"}, {"column.2", "2"}, {"column.3", "3"}, {"column.4", "4"}, {"column.5", "5"}, {"column.6", "6"}, {"column.7", "7"}, {"column.8", "8"}, {"deck.1", "Ctrl+1"}, {"deck.2", "Ctrl+2"}, {"deck.3", "Ctrl+3"}, {"deck.4", "Ctrl+4"}, {"deck.5", "Ctrl+5"}, {"deck.6", "Ctrl+6"}, {"deck.7", "Ctrl+7"}, {"deck.8", "Ctrl+8"}, {"deck.9", "Ctrl+Shift+1"}, {"deck.10", "Ctrl+Shift+2"}, {"deck.11", "Ctrl+Shift+3"}, {"deck.12", "Ctrl+Shift+4"}, {"deck.13", "Ctrl+Shift+5"}, {"deck.14", "Ctrl+Shift+6"}, {"deck.15", "Ctrl+Shift+7"}, {"deck.16", "Ctrl+Shift+8"},
    };
    CHECK(sizeof(expected) / sizeof(expected[0]) == static_cast<size_t>(sc::kActionCount - sc::kGlobalActionCount));
    sc::Table table;
    for (const Expect& entry : expected) {
        const int index = sc::actionIndex(entry.id);
        CHECK(index >= sc::kGlobalActionCount);
        if (index >= 0) {
            CHECK(sc::format(table.get(static_cast<sc::Action>(index))) == entry.text);
        }
    }
    checkInvariant(table);
    CHECK(table.get(sc::Action::TimelineDelete) == table.get(sc::Action::NodeDelete));
    CHECK(table.get(sc::Action::NodeDelete) == table.get(sc::Action::PixelmapDelete));
    CHECK(table.get(sc::Action::TimelinePlay) == table.get(sc::Action::Tap));
    CHECK(table.get(sc::Action::NodeUndo) == table.get(sc::Action::Undo));
    CHECK(table.get(sc::Action::CreatorSave) == table.get(sc::Action::ShaderSave));
}

void testConflictRules() {
    sc::Table table;
    sc::SetResult r = table.set(sc::Action::NodeCopy, sc::Binding{"X", true, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::NodeCut));
    CHECK(sc::format(table.get(sc::Action::NodeCopy)) == "Ctrl+C");
    CHECK(table.set(sc::Action::NodeZoomReset, sc::Binding{"Home", false, false, false}).ok);
    CHECK(table.set(sc::Action::TimelinePlay, sc::Binding{"Space", false, false, false}).ok);

    r = table.set(sc::Action::Blackout, sc::Binding{"Delete", false, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::ClearCells));
    CHECK(table.set(sc::Action::ClearCells, sc::Binding{}).ok);
    r = table.set(sc::Action::Blackout, sc::Binding{"Delete", false, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::GraphDelete));
    CHECK(sc::scopeOf(static_cast<sc::Action>(r.conflict)) == sc::Scope::Graph);
    CHECK(sc::conflictsWith(sc::Action::Blackout, sc::Action::TimelineDelete));
    CHECK(!sc::conflictsWith(sc::Action::Blackout, sc::Action::TimelineDelete, sc::Binding{"Delete", false, false, false}));
    CHECK(sc::conflictsWith(sc::Action::Blackout, sc::Action::TimelineDelete, sc::Binding{"Delete", true, false, false}));
    CHECK(sc::conflictsWith(sc::Action::Blackout, sc::Action::TimelineDelete, sc::Binding{"F10", false, false, false}));
    CHECK(sc::conflictsWith(sc::Action::Blackout, sc::Action::Tap, sc::Binding{"Delete", false, false, false}));
    r = table.set(sc::Action::Blackout, sc::Binding{"Backspace", false, false, false});
    CHECK(!r.ok);
    r = table.set(sc::Action::GraphCopy, sc::Binding{"B", false, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::Blackout));
    r = table.set(sc::Action::GraphZoomIn, sc::Binding{"Space", false, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::Tap));
    CHECK(table.set(sc::Action::NodeZoomIn, sc::Binding{"Space", false, false, false}).ok);
    table.reset(sc::Action::NodeZoomIn);
    r = table.set(sc::Action::PixelmapSelectAll, sc::Binding{"C", true, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::Copy));
    r = table.set(sc::Action::CreatorSave, sc::Binding{"D", true, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::CreatorDuplicateLinked));
    r = table.set(sc::Action::CreatorSave, sc::Binding{"F", false, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::GraphFit));
    r = table.set(sc::Action::GraphUndo, sc::Binding{"S", true, false, false});
    CHECK(!r.ok);
    CHECK(r.conflict == static_cast<int>(sc::Action::SaveShow));
    CHECK(table.set(sc::Action::SaveShow, sc::Binding{"S", true, true, true}).ok);
    CHECK(table.set(sc::Action::GraphUndo, sc::Binding{"S", true, false, false}).ok);
    CHECK(table.set(sc::Action::CreatorSave, sc::Binding{"S", true, false, false}).ok);
    CHECK(table.set(sc::Action::ShaderSave, sc::Binding{"S", true, false, false}).ok);
    CHECK(table.set(sc::Action::NodeUndo, sc::Binding{"Z", true, false, false}).ok);
    CHECK(table.set(sc::Action::TimelineUndo, sc::Binding{"Z", true, false, false}).ok);

    sc::Table moved;
    CHECK(moved.set(sc::Action::NodeCut, sc::Binding{}).ok);
    CHECK(moved.get(sc::Action::NodeCut).empty());
    CHECK(moved.set(sc::Action::NodeCopy, sc::Binding{"X", true, false, false}).ok);
    CHECK(moved.conflict(sc::Action::GraphCopy, sc::Binding{"X", true, false, false}) == static_cast<int>(sc::Action::GraphCut));
    CHECK(moved.conflict(sc::Action::NodeCut, sc::Binding{"X", true, false, false}) == static_cast<int>(sc::Action::NodeCopy));
    CHECK(moved.conflict(sc::Action::NodeCut, sc::Binding{}) == -1);
    CHECK(moved.conflict(sc::Action::NodeCopy, sc::Binding{"X", true, false, false}) == -1);

    bool irreflexive = true;
    bool symmetric = true;
    bool sameScope = true;
    bool otherEditors = true;
    for (int i = 0; i < sc::kActionCount; ++i) {
        const sc::Action first = static_cast<sc::Action>(i);
        irreflexive = irreflexive && !sc::conflictsWith(first, first);
        for (int j = 0; j < sc::kActionCount; ++j) {
            const sc::Action second = static_cast<sc::Action>(j);
            const sc::Scope a = sc::scopeOf(first);
            const sc::Scope b = sc::scopeOf(second);
            symmetric = symmetric && sc::conflictsWith(first, second) == sc::conflictsWith(second, first);
            if (i != j && a == b) {
                sameScope = sameScope && sc::conflictsWith(first, second);
            }
            const bool creatorGraph = (a == sc::Scope::Creator && b == sc::Scope::Graph) || (a == sc::Scope::Graph && b == sc::Scope::Creator);
            if (a != b && a != sc::Scope::Global && b != sc::Scope::Global && !creatorGraph) {
                otherEditors = otherEditors && !sc::conflictsWith(first, second);
            }
        }
    }
    CHECK(irreflexive);
    CHECK(symmetric);
    CHECK(sameScope);
    CHECK(otherEditors);
    for (sc::Action project : {sc::Action::Undo, sc::Action::Redo, sc::Action::Copy, sc::Action::Paste}) {
        CHECK(!sc::conflictsWith(project, sc::Action::NodeCopy));
        CHECK(!sc::conflictsWith(project, sc::Action::TimelineUndo));
        CHECK(!sc::conflictsWith(project, sc::Action::GraphPaste));
        CHECK(!sc::conflictsWith(project, sc::Action::CreatorSave));
        CHECK(!sc::conflictsWith(project, sc::Action::ShaderSave));
        CHECK(sc::conflictsWith(project, sc::Action::PixelmapDelete));
    }
    CHECK(!sc::conflictsWith(sc::Action::Tap, sc::Action::TimelinePlay));
    CHECK(sc::conflictsWith(sc::Action::Tap, sc::Action::NodeZoomIn));
    CHECK(sc::conflictsWith(sc::Action::Blackout, sc::Action::TimelineStop));
    CHECK(sc::conflictsWith(sc::Action::Fullscreen, sc::Action::GraphFit));
    CHECK(!sc::conflictsWith(sc::Action::CreatorUndo, sc::Action::GraphUndo));
    CHECK(!sc::conflictsWith(sc::Action::CreatorRedo, sc::Action::GraphRedo));
    CHECK(!sc::conflictsWith(sc::Action::CreatorCopy, sc::Action::GraphCopy));
    CHECK(sc::conflictsWith(sc::Action::CreatorSave, sc::Action::GraphFit));
}

void testEditorReserved() {
    sc::Table table;
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"S", false, false, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"S", false, true, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"S", true, false, true}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"S", false, false, true}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"A", true, false, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"L", true, true, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"Slash", true, false, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"Backspace", true, false, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"Left", true, true, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"PageDown", true, false, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"Enter", false, false, false}).ok);
    CHECK(!table.set(sc::Action::ShaderSave, sc::Binding{"Tab", false, false, false}).ok);
    CHECK(sc::format(table.get(sc::Action::ShaderSave)) == "Ctrl+S");
    CHECK(table.set(sc::Action::ShaderSave, sc::Binding{"K", true, false, false}).ok);
    CHECK(table.set(sc::Action::ShaderSave, sc::Binding{"K", true, true, false}).ok);
    CHECK(!table.set(sc::Action::ShaderCompile, sc::Binding{"F7", false, false, false}).ok);
    CHECK(table.set(sc::Action::ShaderCompile, sc::Binding{"F10", false, false, false}).ok);
    CHECK(table.set(sc::Action::ShaderCompile, sc::Binding{"F10", false, false, true}).ok);
    CHECK(table.set(sc::Action::ShaderCompileAlt, sc::Binding{"Enter", true, true, false}).ok);
    CHECK(table.set(sc::Action::ShaderCompileAlt, sc::Binding{"Tab", true, false, false}).ok);
    CHECK(table.set(sc::Action::NodeGroup, sc::Binding{"G", false, false, false}).ok);
    CHECK(table.set(sc::Action::TimelineStop, sc::Binding{"Enter", false, false, false}).ok);
    CHECK(table.set(sc::Action::PixelmapLeft, sc::Binding{"A", false, false, false}).ok);

    CHECK(table.set(sc::Action::NodeZoomIn, sc::Binding{"4", false, false, false}).ok);
    CHECK(!table.set(sc::Action::GraphZoomIn, sc::Binding{"4", false, false, false}).ok);
    CHECK(!table.set(sc::Action::PixelmapUp, sc::Binding{"1", true, false, false}).ok);
    CHECK(!table.set(sc::Action::TimelineRedo, sc::Binding{"Z", true, true, false}).ok);
    CHECK(!table.set(sc::Action::GraphFit, sc::Binding{"F4", false, false, true}).ok);
    CHECK(table.set(sc::Action::NodeZoomIn, sc::Binding{"9", false, false, false}).ok);

    CHECK(sc::reservedReason(sc::Binding{"S", false, false, false}).empty());
    CHECK(sc::reservedReason(sc::Binding{"S", false, false, false}, sc::Scope::Node).empty());
    CHECK(sc::reservedReason(sc::Binding{"S", false, false, false}, sc::Scope::Shader) == "In the shader editor a shortcut needs Ctrl or a function key, other keys type text");
    CHECK(sc::reservedReason(sc::Binding{"A", true, false, false}, sc::Scope::Shader) == "That key combination edits the text in the shader editor");
    CHECK(sc::reservedReason(sc::Binding{"A", true, false, false}, sc::Scope::Node).empty());
    CHECK(sc::reservedReason(sc::Binding{"Escape", false, false, false}, sc::Scope::Node) == "That key cannot be used for a shortcut");

    sc::Table global;
    CHECK(global.set(sc::Action::Manual, sc::Binding{"Insert", true, true, false}).ok);
    CHECK(!global.set(sc::Action::Manual, sc::Binding{"Delete", false, false, false}).ok);
    CHECK(global.set(sc::Action::Manual, sc::Binding{"Tab", false, false, false}).ok);
}

void testNewKeyNames() {
    sc::Binding b;
    std::string error;
    CHECK(sc::parse("Ctrl+Delete", b, error));
    CHECK(b.key == "Delete" && b.ctrl && !b.shift && !b.alt);
    CHECK(sc::parse("backspace", b, error));
    CHECK(b.key == "Backspace");
    CHECK(sc::parse("ENTER", b, error));
    CHECK(b.key == "Enter");
    CHECK(sc::parse("Shift+Tab", b, error));
    CHECK(b.key == "Tab" && b.shift);
    CHECK(sc::parse("ctrl+left", b, error));
    CHECK(b.key == "Left" && b.ctrl);
    CHECK(sc::parse("Up", b, error) && b.key == "Up");
    CHECK(sc::parse("Down", b, error) && b.key == "Down");
    CHECK(sc::parse("Right", b, error) && b.key == "Right");
    CHECK(!sc::parse("Escape", b, error));
    CHECK(!sc::parse("LeftArrow", b, error));
    CHECK(!sc::parse("Del", b, error));
    CHECK(!sc::parse("Return", b, error));
    CHECK(sc::format(sc::Binding{"Left", true, true, false}) == "Ctrl+Shift+Left");
    CHECK(sc::format(sc::Binding{"Enter", true, false, false}) == "Ctrl+Enter");
    for (const std::string& name : sc::keyNames()) {
        for (int mask = 0; mask < 8; ++mask) {
            sc::Binding wanted;
            wanted.key = name;
            wanted.ctrl = (mask & 1) != 0;
            wanted.shift = (mask & 2) != 0;
            wanted.alt = (mask & 4) != 0;
            sc::Binding again;
            CHECK(sc::parse(sc::format(wanted), again, error));
            CHECK(again == wanted);
        }
    }
}

void testEditorFiles() {
    sc::Table plain;
    sc::LoadResult result = plain.fromJson(oldProgramFile());
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(result.notes.empty());
    CHECK(plain.isDefault());
    CHECK(sc::format(plain.get(sc::Action::NodeCopy)) == "Ctrl+C");
    CHECK(sc::format(plain.get(sc::Action::ShaderCompile)) == "F5");

    sc::Table custom;
    result = custom.fromJson("{\"version\":1,\"bindings\":{\"blackout\":\"K\",\"undo\":\"Ctrl+Q\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(result.notes.empty());
    CHECK(sc::format(custom.get(sc::Action::Blackout)) == "K");
    CHECK(sc::format(custom.get(sc::Action::TimelineUndo)) == "Ctrl+Z");
    CHECK(sc::format(custom.get(sc::Action::NodeUndo)) == "Ctrl+Z");

    sc::Table edited;
    CHECK(edited.set(sc::Action::NodeCopy, sc::Binding{"C", true, true, false}).ok);
    CHECK(edited.set(sc::Action::ShaderCompile, sc::Binding{"F10", false, false, false}).ok);
    CHECK(edited.set(sc::Action::PixelmapDelete, sc::Binding{}).ok);
    CHECK(edited.set(sc::Action::Blackout, sc::Binding{"K", false, false, false}).ok);
    const std::string text = edited.toJson();
    CHECK(text.find("\"version\": 1") != std::string::npos);
    CHECK(text.find("\"node.copy\": \"Ctrl+Shift+C\"") != std::string::npos);
    CHECK(text.find("\"shader.compile\": \"F10\"") != std::string::npos);
    CHECK(text.find("\"pixelmap.delete\": \"\"") != std::string::npos);
    const char* legacy[] = {"tap", "blackout", "fullscreen", "undo", "redo", "copy", "paste", "settings", "record", "manual", "deck.next", "deck.previous", "interface.larger", "interface.smaller", "interface.reset"};
    for (const char* id : legacy) {
        CHECK(text.find(std::string("\"") + id + "\": \"") != std::string::npos);
    }
    CHECK(text.size() < 8 * 1024);
    sc::Table back;
    result = back.fromJson(text);
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(result.notes.empty());
    for (int i = 0; i < sc::kActionCount; ++i) {
        CHECK(back.get(static_cast<sc::Action>(i)) == edited.get(static_cast<sc::Action>(i)));
    }

    sc::Table future;
    result = future.fromJson("{\"version\":1,\"bindings\":{\"node.future\":\"Ctrl+Q\",\"graph.unknown2\":\"F9\",\"node.copy\":\"Ctrl+Shift+C\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(result.notes.empty());
    CHECK(sc::format(future.get(sc::Action::NodeCopy)) == "Ctrl+Shift+C");
    CHECK(sc::format(future.get(sc::Action::GraphCopy)) == "Ctrl+C");

    sc::Table odd;
    result = odd.fromJson("{\"version\":1,\"bindings\":{\"node.copy\":7,\"node.cut\":\"Ctrl+Bogus\",\"shader.save\":\"S\",\"graph.zoomin\":\"Ctrl+3\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(result.notes.size() == 4);
    CHECK(sc::format(odd.get(sc::Action::NodeCopy)) == "Ctrl+C");
    CHECK(sc::format(odd.get(sc::Action::NodeCut)) == "Ctrl+X");
    CHECK(sc::format(odd.get(sc::Action::ShaderSave)) == "Ctrl+S");
    CHECK(sc::format(odd.get(sc::Action::GraphZoomIn)) == "Ctrl+3");
    CHECK(odd.get(sc::deckAction(2)).empty());

    sc::Table inScope;
    result = inScope.fromJson("{\"version\":1,\"bindings\":{\"node.copy\":\"Ctrl+X\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(sc::format(inScope.get(sc::Action::NodeCopy)) == "Ctrl+X");
    CHECK(inScope.get(sc::Action::NodeCut).empty());
    CHECK(result.notes.size() == 1);
    CHECK(sc::format(inScope.get(sc::Action::GraphCut)) == "Ctrl+X");
    checkInvariant(inScope);

    sc::Table leftHandFile;
    result = leftHandFile.fromJson("{\"version\":1,\"bindings\":{\"fullscreen\":\"F\",\"redo\":\"Ctrl+R\",\"deck.next\":\"E\",\"deck.previous\":\"Q\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(sc::format(leftHandFile.get(sc::Action::Fullscreen)) == "F");
    CHECK(leftHandFile.get(sc::Action::GraphFit).empty());
    CHECK(sc::format(leftHandFile.get(sc::Action::CreatorToolSelect)) == "Q");
    CHECK(result.notes.size() == 1 && result.notes[0].find("graph.fit") == 0);
    CHECK(sc::format(leftHandFile.get(sc::Action::TimelineFit)) == "F" && sc::format(leftHandFile.get(sc::Action::NodeFrame)) == "F");
    CHECK(sc::format(leftHandFile.get(sc::Action::GraphZoomIn)) == "=");
    checkInvariant(leftHandFile);

    sc::Table takenGlobal;
    result = takenGlobal.fromJson("{\"version\":1,\"bindings\":{\"blackout\":\"Ctrl+D\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(sc::format(takenGlobal.get(sc::Action::Blackout)) == "Ctrl+D");
    CHECK(takenGlobal.get(sc::Action::NodeDuplicate).empty());
    CHECK(takenGlobal.get(sc::Action::GraphDuplicate).empty());
    CHECK(takenGlobal.get(sc::Action::CreatorDuplicateLinked).empty());
    CHECK(takenGlobal.get(sc::Action::TimelineDuplicate).empty());
    CHECK(result.notes.size() == 4);
    checkInvariant(takenGlobal);

    sc::Table both;
    result = both.fromJson("{\"version\":1,\"bindings\":{\"fullscreen\":\"F\",\"graph.fit\":\"Q\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(result.notes.size() == 1 && result.notes[0].find("creator.") == 0);
    CHECK(both.get(sc::Action::CreatorToolSelect).empty());
    CHECK(sc::format(both.get(sc::Action::GraphFit)) == "Q");

    sc::Table newer;
    CHECK(newer.set(sc::Action::NodeCopy, sc::Binding{"J", true, true, false}).ok);
    CHECK(newer.fromJson("{\"version\":2,\"bindings\":{\"node.copy\":\"Ctrl+J\"}}").state == sc::LoadState::Newer);
    CHECK(sc::format(newer.get(sc::Action::NodeCopy)) == "Ctrl+Shift+J");

    const fs::path dir = scratch("editorShortcutFile");
    const fs::path file = dir / "shortcuts.json";
    writeAll(file, oldProgramFile());
    sc::Table fromDisk;
    CHECK(sc::loadFile(file, fromDisk).state == sc::LoadState::Loaded);
    CHECK(fromDisk.isDefault());
    fromDisk.set(sc::Action::TimelinePlay, sc::Binding{"P", false, false, false});
    CHECK(sc::saveFile(file, fromDisk));
    sc::Table again;
    CHECK(sc::loadFile(file, again).state == sc::LoadState::Loaded);
    CHECK(sc::format(again.get(sc::Action::TimelinePlay)) == "P");
    std::error_code ec;
    fs::remove_all(dir, ec);
}

void testEditorPresets() {
    sc::Table table;
    table.set(sc::Action::NodeCopy, sc::Binding{"C", true, true, false});
    table.set(sc::Action::ShaderCompile, sc::Binding{"F6", false, false, false});
    CHECK(sc::builtinPreset("default", table));
    CHECK(table.isDefault());
    CHECK(table.isDefault(sc::Scope::Node));
    CHECK(sc::builtinPreset("left-hand", table));
    for (sc::Action redo : {sc::Action::Redo, sc::Action::TimelineRedo, sc::Action::NodeRedo, sc::Action::GraphRedo, sc::Action::CreatorRedo}) {
        CHECK(sc::format(table.get(redo)) == "Ctrl+R");
    }
    CHECK(sc::format(table.get(sc::Action::GraphFit)) == "G");
    CHECK(sc::format(table.get(sc::Action::Fullscreen)) == "F");
    CHECK(sc::format(table.get(sc::Action::NodeCopy)) == "Ctrl+C");
    CHECK(sc::format(table.get(sc::Action::ShaderCompile)) == "F5");
    CHECK(sc::format(table.get(sc::Action::TimelineDelete)) == "Delete");
    CHECK(!table.isDefault(sc::Scope::Graph));
    CHECK(!table.isDefault(sc::Scope::Timeline));
    CHECK(table.isDefault(sc::Scope::Pixelmap));
    CHECK(table.isDefault(sc::Scope::Shader));
    checkInvariant(table);

    const fs::path dir = scratch("editorPresets") / "presets";
    sc::Table mine;
    mine.set(sc::Action::NodeZoomIn, sc::Binding{"Equal", false, true, false});
    CHECK(mine.set(sc::Action::TimelineStop, sc::Binding{"S", false, false, false}).ok);
    std::string error;
    CHECK(sc::savePreset(dir, "Editors", mine, error));
    sc::Table loaded;
    CHECK(sc::loadPreset(dir, "Editors", loaded).state == sc::LoadState::Loaded);
    CHECK(sc::format(loaded.get(sc::Action::NodeZoomIn)) == "Shift+=");
    CHECK(sc::format(loaded.get(sc::Action::TimelineStop)) == "S");
    CHECK(loaded.get(sc::Action::GraphZoomIn) == sc::defaultBinding(sc::Action::GraphZoomIn));

    writeAll(dir / "Old.json", oldProgramFile("K"));
    sc::Table old;
    old.set(sc::Action::NodeCopy, sc::Binding{"C", true, true, false});
    const sc::LoadResult oldResult = sc::loadPreset(dir, "Old", old);
    CHECK(oldResult.state == sc::LoadState::Loaded);
    CHECK(sc::format(old.get(sc::Action::Blackout)) == "K");
    CHECK(sc::format(old.get(sc::Action::NodeCopy)) == "Ctrl+C");
    checkInvariant(old);
    std::error_code ec;
    fs::remove_all(dir.parent_path(), ec);

    sc::Table scoped;
    CHECK(scoped.isDefault(sc::Scope::Node));
    scoped.set(sc::Action::NodeZoomIn, sc::Binding{"Equal", false, true, false});
    CHECK(!scoped.isDefault(sc::Scope::Node));
    CHECK(scoped.isDefault(sc::Scope::Graph));
    CHECK(scoped.isDefault(sc::Scope::Global));
    CHECK(!scoped.isDefault());
    scoped.reset(sc::Action::NodeZoomIn);
    CHECK(scoped.isDefault(sc::Scope::Node));
    CHECK(scoped.isDefault());
}

void testEditorFocus() {
    sc::Focus main;
    sc::Focus nodes;
    nodes.nodes = true;
    sc::Focus timeline;
    timeline.timeline = true;
    sc::Focus typing;
    typing.textInput = true;
    sc::Focus capturing;
    capturing.capturing = true;
    for (int i = sc::kGlobalActionCount; i < sc::kActionCount; ++i) {
        const sc::Action action = static_cast<sc::Action>(i);
        CHECK(!sc::actsOnProject(action));
        CHECK(sc::available(action, main));
        CHECK(sc::available(action, nodes));
        CHECK(sc::available(action, timeline));
        CHECK(!sc::available(action, typing));
        CHECK(!sc::available(action, capturing));
    }
}

void testRandomEdits() {
    sc::Table table;
    unsigned state = 12345u;
    const auto next = [&state]() {
        state = state * 1664525u + 1013904223u;
        return state >> 8;
    };
    const std::vector<std::string>& names = sc::keyNames();
    int accepted = 0;
    int refused = 0;
    bool consistent = true;
    for (int step = 0; step < 30000; ++step) {
        const sc::Action action = static_cast<sc::Action>(next() % static_cast<unsigned>(sc::kActionCount));
        sc::Binding wanted;
        if (next() % 12 != 0) {
            wanted.key = names[next() % names.size()];
            wanted.ctrl = (next() % 2) != 0;
            wanted.shift = (next() % 4) == 0;
            wanted.alt = (next() % 6) == 0;
        }
        const sc::Binding before = table.get(action);
        const sc::SetResult result = table.set(action, wanted);
        if (result.ok) {
            ++accepted;
            consistent = consistent && table.get(action) == wanted;
        } else {
            ++refused;
            consistent = consistent && table.get(action) == before && !result.error.empty();
        }
        if (step % 1500 == 0) {
            checkInvariant(table);
        }
        if (step % 5000 == 4999) {
            sc::Table loaded;
            CHECK(loaded.fromJson(table.toJson()).state == sc::LoadState::Loaded);
            for (int i = 0; i < sc::kActionCount; ++i) {
                CHECK(loaded.get(static_cast<sc::Action>(i)) == table.get(static_cast<sc::Action>(i)));
            }
        }
    }
    checkInvariant(table);
    CHECK(consistent);
    CHECK(accepted > 3000);
    CHECK(refused > 3000);

    for (int round = 0; round < 300; ++round) {
        std::string text = "{\"version\":1,\"bindings\":{";
        bool first = true;
        for (int i = 0; i < sc::kActionCount; ++i) {
            if (next() % 2 == 0) {
                continue;
            }
            sc::Binding wanted;
            wanted.key = names[next() % names.size()];
            wanted.ctrl = (next() % 2) != 0;
            wanted.shift = (next() % 4) == 0;
            wanted.alt = (next() % 6) == 0;
            std::string value = "\"" + sc::format(wanted) + "\"";
            if (next() % 9 == 0) {
                value = next() % 2 == 0 ? "7" : "\"Ctrl+Bogus\"";
            }
            text += std::string(first ? "" : ",") + "\"" + sc::info(static_cast<sc::Action>(i)).id + "\":" + value;
            first = false;
        }
        text += "}}";
        sc::Table loaded;
        CHECK(loaded.fromJson(text).state == sc::LoadState::Loaded);
        checkInvariant(loaded);
    }
}

void testContrast() {
    using nvj::contrast::Rgb;
    const Rgb black{0.0f, 0.0f, 0.0f};
    const Rgb white{1.0f, 1.0f, 1.0f};
    CHECK(std::fabs(nvj::contrast::ratio(black, white) - 21.0) < 0.001);
    CHECK(std::fabs(nvj::contrast::ratio(white, black) - 21.0) < 0.001);
    CHECK(std::fabs(nvj::contrast::ratio(white, white) - 1.0) < 0.001);
    CHECK(std::fabs(nvj::contrast::luminance(Rgb{0.5f, 0.5f, 0.5f}) - 0.2140) < 0.001);
    CHECK(std::fabs(nvj::contrast::luminance(Rgb{1.0f, 0.0f, 0.0f}) - 0.2126) < 0.0001);
    CHECK(std::fabs(nvj::contrast::ratio(Rgb{0.467f, 0.467f, 0.467f}, white) - 4.48) < 0.05);
    CHECK(nvj::contrast::ratio(Rgb{0.4f, 0.4f, 0.4f}, white) > nvj::contrast::kNormalText);
    CHECK(nvj::contrast::ratio(Rgb{0.5f, 0.5f, 0.5f}, white) < nvj::contrast::kNormalText);
    const Rgb half = nvj::contrast::blend(white, 0.5f, black);
    CHECK(std::fabs(half.r - 0.5f) < 0.0001f);
    const Rgb same = nvj::contrast::blend(white, 0.0f, black);
    CHECK(same.r == 0.0f);
    const Rgb clamped = nvj::contrast::blend(white, 2.0f, black);
    CHECK(clamped.r == 1.0f);
    CHECK(nvj::contrast::luminance(Rgb{2.0f, 2.0f, 2.0f}) <= 1.0001);
}

}

void useDataDir(const fs::path& path) {
#ifdef _WIN32
    _putenv_s("NYREXVJ_DATA_DIR", path.string().c_str());
#else
    setenv("NYREXVJ_DATA_DIR", path.string().c_str(), 1);
#endif
}

void testInterfaceSettings() {
    const fs::path dir = scratch("settings");
    useDataDir(dir);

    nvj::Settings defaults;
    CHECK(defaults.uiAutoScale);
    CHECK(defaults.uiContrast == "standard");
    CHECK(!defaults.uiKeyboardNav);
    CHECK(defaults.uiScale == 1.0f);

    CHECK(nvj::saveSettings(defaults));
    const std::string plain = readAll(dir / "settings.json");
    CHECK(plain.find("uiAutoScale") == std::string::npos);
    CHECK(plain.find("uiContrast") == std::string::npos);
    CHECK(plain.find("uiKeyboardNav") == std::string::npos);

    nvj::Settings custom;
    custom.uiScale = 2.25f;
    custom.uiAutoScale = false;
    custom.uiContrast = "high";
    custom.uiKeyboardNav = true;
    CHECK(nvj::saveSettings(custom));
    nvj::Settings back;
    CHECK(nvj::loadSettings(back));
    CHECK(back.uiScale == 2.25f);
    CHECK(!back.uiAutoScale);
    CHECK(back.uiContrast == "high");
    CHECK(back.uiKeyboardNav);

    custom.uiScale = 9.0f;
    custom.uiContrast = "neon";
    CHECK(nvj::saveSettings(custom));
    CHECK(nvj::loadSettings(back));
    CHECK(back.uiScale == 2.5f);
    CHECK(back.uiContrast == "standard");

    writeAll(dir / "settings.json", "{\"uiScale\": 0.1, \"uiContrast\": 7, \"uiAutoScale\": \"yes\", \"uiKeyboardNav\": 1}");
    nvj::Settings odd;
    CHECK(nvj::loadSettings(odd));
    CHECK(odd.uiScale == 0.7f);
    CHECK(odd.uiContrast == "standard");
    CHECK(odd.uiAutoScale);
    CHECK(!odd.uiKeyboardNav);

    writeAll(dir / "settings.json", "{\"uiScale\": 1.5}");
    nvj::Settings older;
    CHECK(nvj::loadSettings(older));
    CHECK(older.uiScale == 1.5f);
    CHECK(older.uiAutoScale);
    CHECK(older.uiContrast == "standard");
    CHECK(!older.uiKeyboardNav);
}

const char* kOldLayout =
    "[Window][deck]\n"
    "Pos=0,23\n"
    "Size=1600,466\n"
    "Collapsed=0\n"
    "DockId=0x00000001,0\n"
    "\n"
    "[Window][Netzwerk###stripNetwork]\n"
    "Pos=1200,600\n"
    "Size=400,300\n"
    "Collapsed=0\n"
    "DockId=0x00000004,3\n"
    "\n"
    "[Window][Master level###stripMaster]\r\n"
    "Pos=1200,600\r\n"
    "Size=400,300\r\n"
    "Collapsed=0\r\n"
    "DockId=0x00000004,1\r\n"
    "\n"
    "[Docking][Data]\n"
    "DockSpace ID=0x00000009 Window=0x1BBC0F80 Pos=0,23 Size=1600,877 Split=Y\n"
    "  DockNode ID=0x00000001 Parent=0x00000009 SizeRef=1600,466\n"
    "  DockNode ID=0x00000004 Parent=0x00000009 SizeRef=1600,409 Selected=0x12345678\n";

void testLayoutMigration() {
    const ws::Migration migrated = ws::migrateLayout(kOldLayout);
    CHECK(migrated.changes == 1);
    CHECK(migrated.statusFrom == "stripMaster");
    CHECK(migrated.layout.find("[Window][Status###status]\nPos=1200,600\nSize=400,300\nCollapsed=0\nDockId=0x00000004,1\n") != std::string::npos);
    CHECK(migrated.layout.find("###stripMaster]") != std::string::npos);
    CHECK(migrated.layout.find('\r') == std::string::npos);
    CHECK(ws::inspectLayout(migrated.layout).ok);
    CHECK(ws::inspectLayout(migrated.layout).windows == ws::inspectLayout(kOldLayout).windows + 1);
    const ws::Migration again = ws::migrateLayout(migrated.layout);
    CHECK(again.changes == 0 && again.layout == migrated.layout);
    const ws::Migration current = ws::migrateLayout(kLayout);
    CHECK(current.changes == 0 && current.layout == kLayout);
    const std::string onlyOsc = "[Window][stripOsc]\nPos=5,6\nSize=7,8\nCollapsed=1\n";
    const ws::Migration osc = ws::migrateLayout(onlyOsc);
    CHECK(osc.changes == 1 && osc.statusFrom == "stripOsc");
    CHECK(osc.layout.find("[Window][status]\nPos=5,6\nSize=7,8\nCollapsed=1\n") != std::string::npos);
    CHECK(ws::migrateLayout(osc.layout).changes == 0);
    CHECK(ws::migrateLayout("[Window][Status###status]\nPos=1,1\n[Window][stripMaster]\nPos=2,2\n").changes == 0);
    CHECK(ws::migrateLayout("").changes == 0);
    CHECK(ws::migrateLayout("[Window][stripMasterX]\nPos=1,1\n").changes == 0);
}

void testKeepOlderLayout() {
    const fs::path dir = scratch("keep");
    CHECK(!ws::keepOlderLayout(dir, "NyrexVJ 0.121.0").kept);
    writeAll(dir / "layout_v8.ini", kOldLayout);
    writeAll(dir / "layout_v7.ini", kLayout);
    const ws::Kept kept = ws::keepOlderLayout(dir, "NyrexVJ 0.121.0");
    CHECK(kept.kept && kept.from == "layout_v8.ini" && kept.changes == 1 && kept.error.empty());
    std::string layout;
    ws::Header header;
    CHECK(ws::load(dir, ws::kKeptLayoutName, layout, &header).ok);
    CHECK(layout.find("###status]") != std::string::npos);
    CHECK(header.app == "NyrexVJ 0.121.0 (layout_v8.ini)");
    CHECK(header.width == 0 && header.height == 0);
    CHECK(fs::exists(dir / "layout_v8.ini"));
    CHECK(!ws::keepOlderLayout(dir, "NyrexVJ 0.121.0").kept);
    const fs::path fresh = scratch("keepcurrent");
    writeAll(fresh / "layout_v8.ini", kOldLayout);
    writeAll(fresh / ws::kLayoutFile, kLayout);
    CHECK(!ws::keepOlderLayout(fresh, "NyrexVJ 0.121.0").kept);
    CHECK(ws::list(fresh).empty());
    const fs::path damaged = scratch("keepdamaged");
    writeAll(damaged / "layout_v7.ini", std::string("[Window][x]\nPos=1,1\n\x01\n"));
    const ws::Kept bad = ws::keepOlderLayout(damaged, "NyrexVJ 0.121.0");
    CHECK(!bad.kept && bad.from == "layout_v7.ini" && !bad.error.empty());
    CHECK(ws::list(damaged).empty());
}

void testFixedKeysAndNavigation() {
    CHECK(!sc::reservedReason(sc::Binding{"F", true, false, false}, sc::Scope::Global).empty());
    CHECK(sc::reservedReason(sc::Binding{"F", true, true, false}, sc::Scope::Global).empty());
    CHECK(sc::reservedReason(sc::Binding{"F", true, false, false}, sc::Scope::Node).empty());
    CHECK(sc::reservedReason(sc::Binding{"F", false, false, false}, sc::Scope::Graph).empty());
    sc::Table table;
    CHECK(!table.set(sc::Action::Fullscreen, sc::Binding{"F", true, false, false}).ok);
    sc::Table loaded;
    const sc::LoadResult result = loaded.fromJson("{\"version\":1,\"bindings\":{\"fullscreen\":\"Ctrl+F\"}}");
    CHECK(result.state == sc::LoadState::Loaded);
    CHECK(loaded.get(sc::Action::Fullscreen) == sc::defaultBinding(sc::Action::Fullscreen));
    CHECK(!result.notes.empty());
    for (int i = 0; i < sc::kActionCount; ++i) {
        const sc::Action action = static_cast<sc::Action>(i);
        CHECK(sc::reservedReason(sc::defaultBinding(action), sc::scopeOf(action)).empty());
    }
    for (const char* key : {"Space", "Enter", "Tab", "Left", "Right", "Up", "Down", "PageUp", "PageDown", "Home", "End"}) {
        CHECK(sc::usedByKeyboardNavigation(sc::Binding{key, false, false, false}));
        CHECK(!sc::usedByKeyboardNavigation(sc::Binding{key, true, false, false}));
        CHECK(!sc::usedByKeyboardNavigation(sc::Binding{key, false, false, true}));
    }
    CHECK(!sc::usedByKeyboardNavigation(sc::Binding{"Space", false, true, false}));
    CHECK(sc::usedByKeyboardNavigation(sc::Binding{"PageDown", false, true, false}));
    CHECK(!sc::usedByKeyboardNavigation(sc::Binding{"B", false, false, false}));
    CHECK(!sc::usedByKeyboardNavigation(sc::Binding{"Delete", false, false, false}));
    CHECK(sc::usedByKeyboardNavigation(sc::defaultBinding(sc::Action::NextDeck)));
    CHECK(sc::usedByKeyboardNavigation(sc::defaultBinding(sc::Action::PreviousDeck)));
}

int main() {
    testInterfaceSettings();
    testLayoutMigration();
    testKeepOlderLayout();
    testFixedKeysAndNavigation();
    testNames();
    testReservedAndKeys();
    testLayoutCheck();
    testFileHeader();
    testStore();
    testStoreLimitsAndDamage();
    testShare();
    testQuarantine();
    testDefaultShortcuts();
    testParse();
    testKeys();
    testSet();
    testMatches();
    testJson();
    testShortcutFiles();
    testShortcutFocus();
    testSingleKeysStayOutOfEditors();
    testColumnAndDeckKeys();
    testBuiltinPresets();
    testPresetNames();
    testUserPresets();
    testOldShortcutFileKeepsWorking();
    testScopes();
    testEditorDefaults();
    testConflictRules();
    testEditorReserved();
    testNewKeyNames();
    testEditorFiles();
    testEditorPresets();
    testEditorFocus();
    testRandomEdits();
    testContrast();
    return testing::finish();
}
