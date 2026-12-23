#include "check.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <string>

namespace {

namespace utf = nvj::utf;

const std::string kMixed = "a\xC3\xBC\xE2\x82\xAC\xF0\x9F\x8E\xB5z";

void testCutNeverSplitsACharacter() {
    for (size_t most = 0; most <= kMixed.size() + 3; ++most) {
        const std::string part = utf::cut(kMixed, most);
        CHECK(part.size() <= most && utf::valid(part));
        CHECK(kMixed.compare(0, part.size(), part) == 0);
        CHECK(nlohmann::json(part).dump().size() >= 2);
    }
    CHECK(utf::cut(kMixed, 2) == "a" && utf::cut(kMixed, 3) == "a\xC3\xBC" && utf::cut(kMixed, 100) == kMixed);
    std::string text = kMixed;
    utf::clamp(text, 9);
    CHECK(text == "a\xC3\xBC\xE2\x82\xAC");
    CHECK(utf::cut("", 4).empty());
}

void testCopyIntoAFixedField() {
    char field[4];
    utf::copyTo(field, std::string("a\xC3\xBC\xC3\xBC"));
    CHECK(std::string(field) == "a\xC3\xBC");
    utf::copyTo(field, std::string());
    CHECK(field[0] == 0);
    utf::copyTo(field, std::string("abcdef"));
    CHECK(std::string(field) == "abc");
}

void testBrokenTextIsRepaired() {
    const char* broken[] = {"\xC3", "ok\xFF", "\xE2\x82", "\xC0\x80", "\xED\xA0\x80", "\x80\x80"};
    for (const char* text : broken) {
        CHECK(!utf::valid(text));
        const std::string fixed = utf::repaired(text);
        CHECK(utf::valid(fixed));
        CHECK(utf::cut(text, 1).size() <= 1);
    }
    CHECK(utf::repaired(kMixed) == kMixed);
}

void testPathsKeepTheirText() {
    const std::string name = "B\xC3\xBChne/\xE6\x97\xA5\xE6\x9C\xAC.mp4";
    CHECK(utf::fromPath(utf::toPath(name)) == name);
    CHECK(utf::fromPath(utf::toPath(name).stem()) == "\xE6\x97\xA5\xE6\x9C\xAC");
}

void testFileNamesCutInsideACharacter() {
    const std::string lost = "\xEF\xBF\xBD";
    const auto units = [](std::initializer_list<unsigned> values) {
        std::wstring text;
        for (const unsigned value : values) {
            text += static_cast<wchar_t>(value);
        }
        return text;
    };
    CHECK(utf::fromWide(L"Intro 01.mp4") == "Intro 01.mp4");
    CHECK(utf::fromWide(units({'B', 0xFC, 'h', 0x65E5})) == "B\xC3\xBCh\xE6\x97\xA5");
    CHECK(utf::fromWide(units({0xD83D, 0xDE00, '!'})) == "\xF0\x9F\x98\x80!");
    CHECK(utf::fromWide(units({'a', 0xD83D})) == "a" + lost);
    CHECK(utf::fromWide(units({0xD83D, 'a'})) == lost + "a");
    CHECK(utf::fromWide(units({0xDE00, 0xD83D, 0xD83D, 0xDE00})) == lost + lost + "\xF0\x9F\x98\x80");
    CHECK(utf::fromWide(std::wstring()).empty());
}

}

int main() {
    testCutNeverSplitsACharacter();
    testCopyIntoAFixedField();
    testBrokenTextIsRepaired();
    testPathsKeepTheirText();
    testFileNamesCutInsideACharacter();
    return testing::finish();
}
