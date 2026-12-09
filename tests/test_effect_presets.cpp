#include "check.hpp"
#include "core/effect_presets.hpp"

#include <filesystem>
#include <string>

namespace ep = nvj::effectpresets;

int main() {
    const std::filesystem::path root = std::filesystem::temp_directory_path() / "nyrexvj_effect_presets_test";
    std::error_code ec;
    std::filesystem::remove_all(root, ec);

    CHECK(ep::folderName("Kaleido") == "Kaleido");
    CHECK(ep::folderName("RGB/Split: x") == "RGB_Split_ x");
    CHECK(ep::folderName("..") == "effect");
    CHECK(ep::folderName("") == "effect");
    CHECK(ep::validName("Soft glow"));
    CHECK(ep::validName("Wide-2_b"));
    CHECK(!ep::validName(""));
    CHECK(!ep::validName(" lead"));
    CHECK(!ep::validName("a/b"));
    CHECK(!ep::validName("..x"));
    CHECK(!ep::validName("con"));
    CHECK(!ep::validName(std::string(41, 'a')));

    std::string error;
    CHECK(ep::list(root, "Blur").empty());
    CHECK(ep::save(root, "Blur", "Soft", "{\"a\":1}", error));
    CHECK(ep::save(root, "Blur", "Hard", "{\"a\":2}", error));
    CHECK(!ep::save(root, "Blur", "bad/name", "{}", error) && !error.empty());
    CHECK(!ep::save(root, "Blur", "Empty", "", error));
    const auto names = ep::list(root, "Blur");
    CHECK(names.size() == 2 && names[0] == "Hard" && names[1] == "Soft");
    CHECK(ep::list(root, "Glow").empty());
    std::string text;
    CHECK(ep::load(root, "Blur", "Soft", text) && text == "{\"a\":1}");
    CHECK(!ep::load(root, "Blur", "Missing", text));
    CHECK(!ep::load(root, "Blur", "../x", text));
    CHECK(ep::save(root, "Blur", "Soft", "{\"a\":3}", error));
    CHECK(ep::load(root, "Blur", "Soft", text) && text == "{\"a\":3}");
    CHECK(ep::remove(root, "Blur", "Hard"));
    CHECK(ep::list(root, "Blur").size() == 1);
    std::filesystem::remove_all(root, ec);
    return testing::finish();
}
