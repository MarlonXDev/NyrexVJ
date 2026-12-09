#include "check.hpp"
#include "core/keyboard_layout.hpp"
#include "core/shortcuts.hpp"

#include <string>

namespace kb = nvj::keyboard;

namespace {

void testDetect() {
    CHECK(kb::detect("q", "w", "y", "z") == kb::Layout::Qwerty);
    CHECK(kb::detect("Q", "W", "Y", "Z") == kb::Layout::Qwerty);
    CHECK(kb::detect("q", "w", "z", "y") == kb::Layout::Qwertz);
    CHECK(kb::detect("a", "z", "y", "w") == kb::Layout::Azerty);
    CHECK(kb::detect("", "", "", "") == kb::Layout::Unknown);
    CHECK(kb::detect("\xD0\xB9", "\xD1\x86", "\xD0\xBD", "\xD1\x8F") == kb::Layout::Other);
    CHECK(kb::detect("'", ",", "f", ";") == kb::Layout::Other);
    CHECK(std::string(kb::layoutName(kb::Layout::Qwertz)) == "QWERTZ");
    CHECK(std::string(kb::layoutName(kb::Layout::Azerty)) == "AZERTY");
}

void testTranslate() {
    std::string name;
    CHECK(kb::translateLayoutChar("z", name) && name == "Z");
    CHECK(kb::translateLayoutChar("Q", name) && name == "Q");
    CHECK(kb::translateLayoutChar("7", name) && name == "7");
    CHECK(kb::translateLayoutChar("-", name) && name == "Minus");
    CHECK(kb::translateLayoutChar("=", name) && name == "Equal");
    CHECK(kb::translateLayoutChar(",", name) && name == "Comma");
    CHECK(kb::translateLayoutChar(".", name) && name == "Period");
    CHECK(kb::translateLayoutChar("/", name) && name == "Slash");
    CHECK(kb::translateLayoutChar(";", name) && name == "Semicolon");
    CHECK(kb::translateLayoutChar("[", name) && name.empty());
    CHECK(!kb::translateLayoutChar("\xC3\x9F", name) && name.empty());
    CHECK(!kb::translateLayoutChar("", name));
    CHECK(!kb::translateLayoutChar("ab", name));
    for (const char* text : {"a", "m", "0", "9", "-", "=", ",", ".", "/", ";"}) {
        CHECK(kb::translateLayoutChar(text, name) && nvj::shortcuts::knownKey(name));
    }
}

void testLabels() {
    CHECK(kb::capLabel("a") == "A");
    CHECK(kb::capLabel("\xC3\xBC") == "\xC3\x9C");
    CHECK(kb::capLabel("\xC3\xB6") == "\xC3\x96");
    CHECK(kb::capLabel("\xC3\x9F") == "\xC3\x9F");
    CHECK(kb::capLabel("\xC3\xB7") == "\xC3\xB7");
    CHECK(kb::capLabel("#") == "#");
    CHECK(kb::sameLabel("z", "Z"));
    CHECK(!kb::sameLabel("-", "\xC3\x9F"));
}

}

int main() {
    testDetect();
    testTranslate();
    testLabels();
    return testing::finish();
}
