#include "core/composition.hpp"
#include "core/i18n.hpp"
#include "core/manual.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "update/changelog.hpp"
#include "check.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>

namespace {

bool latinOnly(const std::string& text) {
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) {
            continue;
        }
        if ((c == 0xC2 || c == 0xC3) && i + 1 < text.size()) {
            ++i;
            continue;
        }
        return false;
    }
    return true;
}

int percentCount(const std::string& text) {
    int total = 0;
    for (char c : text) {
        total += c == '%' ? 1 : 0;
    }
    return total;
}

void testTable() {
    int germanCount = 0;
    const nvj::Translation* german = nvj::germanTable(germanCount);
    CHECK(germanCount > 200);
    std::set<std::string> germanKeys;
    for (int i = 0; i < germanCount; ++i) {
        germanKeys.insert(german[i].english);
    }
    for (int l = 1; l < nvj::kBuiltInLanguageCount; ++l) {
        int count = 0;
        const nvj::Translation* table = nvj::builtInTable(static_cast<nvj::Language>(l), count);
        CHECK(count == germanCount);
        std::set<std::string> seen;
        for (int i = 0; i < count; ++i) {
            const std::string english = table[i].english;
            const std::string text = table[i].text;
            CHECK(!english.empty());
            CHECK(!text.empty());
            CHECK(seen.insert(english).second);
            CHECK(germanKeys.count(english) == 1);
            CHECK(english.back() == ' ' ? text.back() == ' ' : text.back() != ' ');
            CHECK(english.front() == ' ' ? text.front() == ' ' : text.front() != ' ');
            CHECK(l == static_cast<int>(nvj::Language::Japanese) || latinOnly(text));
            CHECK(english == "Slowest 5%" || percentCount(english) == percentCount(text));
        }
    }
}

void testLookup() {
    nvj::setLanguage(nvj::Language::English);
    CHECK(std::string(nvj::tr("Save")) == "Save");
    CHECK(std::string(nvj::tr("Something unknown")) == "Something unknown");
    CHECK(std::string(nvj::trId("Save", "x")) == "Save###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Update available: v1.0.0");

    nvj::setLanguage(nvj::Language::German);
    CHECK(std::string(nvj::tr("Save")) == "Speichern");
    CHECK(std::string(nvj::tr("Something unknown")) == "Something unknown");
    CHECK(std::string(nvj::trId("Save", "x")) == "Speichern###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Update verfügbar: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "GitHub ist nicht erreichbar: HTTP 404");
    CHECK(nvj::trMessage("Audio device not found") == "Audiogerät nicht gefunden");
    CHECK(nvj::trMessage("Totally new message") == "Totally new message");
    CHECK(nvj::trMessage("").empty());

    nvj::setLanguage(nvj::Language::Spanish);
    CHECK(std::string(nvj::tr("Save")) == "Guardar");
    CHECK(std::string(nvj::tr("Something unknown")) == "Something unknown");
    CHECK(std::string(nvj::trId("Save", "x")) == "Guardar###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Actualización disponible: v1.0.0");
    CHECK(nvj::trMessage("Totally new message") == "Totally new message");

    nvj::setLanguage(nvj::Language::French);
    CHECK(std::string(nvj::tr("Save")) == "Enregistrer");
    CHECK(std::string(nvj::trId("Save", "x")) == "Enregistrer###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Mise à jour disponible : v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "Impossible de joindre GitHub : HTTP 404");
    CHECK(nvj::trMessage("").empty());

    nvj::setLanguage(nvj::Language::Italian);
    CHECK(std::string(nvj::tr("Save")) == "Salva");
    CHECK(std::string(nvj::tr("Something unknown")) == "Something unknown");
    CHECK(std::string(nvj::trId("Save", "x")) == "Salva###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Aggiornamento disponibile: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "Impossibile raggiungere GitHub: HTTP 404");

    nvj::setLanguage(nvj::Language::Portuguese);
    CHECK(std::string(nvj::tr("Save")) == "Salvar");
    CHECK(std::string(nvj::trId("Save", "x")) == "Salvar###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Atualização disponível: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "Não foi possível acessar o GitHub: HTTP 404");

    nvj::setLanguage(nvj::Language::Dutch);
    CHECK(std::string(nvj::tr("Save")) == "Opslaan");
    CHECK(std::string(nvj::trId("Save", "x")) == "Opslaan###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Update beschikbaar: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "Kon GitHub niet bereiken: HTTP 404");

    nvj::setLanguage(nvj::Language::Japanese);
    CHECK(std::string(nvj::tr("Save")) == "保存");
    CHECK(std::string(nvj::trId("Save", "x")) == "保存###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "アップデートがあります: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "GitHubに接続できませんでした: HTTP 404");
    CHECK(nvj::trMessage("").empty());
    nvj::setLanguage(nvj::Language::English);
}

void testLanguageCodes() {
    CHECK(nvj::languageFromCode("de") == nvj::Language::German);
    CHECK(nvj::languageFromCode("en") == nvj::Language::English);
    CHECK(nvj::languageFromCode("es") == nvj::Language::Spanish);
    CHECK(nvj::languageFromCode("fr") == nvj::Language::French);
    CHECK(nvj::languageFromCode("it") == nvj::Language::Italian);
    CHECK(nvj::languageFromCode("pt") == nvj::Language::Portuguese);
    CHECK(nvj::languageFromCode("nl") == nvj::Language::Dutch);
    CHECK(nvj::languageFromCode("ja") == nvj::Language::Japanese);
    CHECK(nvj::languageFromCode("") == nvj::Language::English);
    CHECK(nvj::languageFromCode("xx") == nvj::Language::English);
    CHECK(std::string(nvj::languageCode(nvj::Language::German)) == "de");
    CHECK(std::string(nvj::languageCode(nvj::Language::English)) == "en");
    CHECK(std::string(nvj::languageCode(nvj::Language::Spanish)) == "es");
    CHECK(std::string(nvj::languageCode(nvj::Language::French)) == "fr");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Spanish)) == "Español");
    CHECK(std::string(nvj::languageLabel(nvj::Language::French)) == "Français");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Italian)) == "Italiano");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Portuguese)) == "Português");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Dutch)) == "Nederlands");
    CHECK(!nvj::nativeLabelsAvailable());
    CHECK(std::string(nvj::languageLabel(nvj::Language::Japanese)) == "Japanese");
    nvj::setNativeLabelsAvailable(true);
    CHECK(std::string(nvj::languageLabel(nvj::Language::Japanese)) == "日本語");
    nvj::setNativeLabelsAvailable(false);
    CHECK(nvj::languageNeedsCjkFont(nvj::Language::Japanese));
    CHECK(!nvj::languageNeedsCjkFont(nvj::Language::Italian));
    CHECK(nvj::languageCount() >= nvj::kBuiltInLanguageCount);
    for (int i = 0; i < nvj::languageCount(); ++i) {
        const nvj::Language language = static_cast<nvj::Language>(i);
        CHECK(nvj::languageFromCode(nvj::languageCode(language)) == language);
        CHECK(std::string(nvj::languageLabel(language)).size() > 1);
    }
}

void writeFile(const std::filesystem::path& path, const std::string& text) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream << text;
}

void testUserLanguages() {
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "nyrexvj_test_languages";
    std::error_code ec;
    std::filesystem::remove_all(folder, ec);
    std::filesystem::create_directories(folder);

    const nvj::UserLanguageReport none = nvj::loadUserLanguages(folder.string());
    CHECK(none.loaded == 0 && none.skipped == 0);
    CHECK(nvj::languageCount() == nvj::kBuiltInLanguageCount);

    std::string code;
    std::string name;
    std::string error;
    CHECK(!nvj::parseUserLanguage("not json", code, name, error));
    CHECK(!nvj::parseUserLanguage("[]", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"name":"Svenska","translations":{}})", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"code":"SV","name":"Svenska","translations":{}})", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"code":"sv","name":"","translations":{}})", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"code":"sv","name":"Svenska"})", code, name, error));
    CHECK(nvj::parseUserLanguage(R"({"code":"sv","name":"Svenska","translations":{}})", code, name, error));
    CHECK(code == "sv" && name == "Svenska");

    writeFile(folder / "svenska.json", R"({"code":"sv","name":"Svenska","translations":{"Save":"Spara","Saved preset: ":"Preset sparad:","Close":"Stäng","Open":"","Stop":"停止","Count":5}})");
    writeFile(folder / "broken.json", "{ nope");
    writeFile(folder / "clash.json", R"({"code":"de","name":"Doppelt","translations":{"Save":"x"}})");
    writeFile(folder / "notes.txt", "ignored");

    const nvj::UserLanguageReport report = nvj::loadUserLanguages(folder.string());
    CHECK(report.loaded == 1);
    CHECK(report.skipped == 2);
    CHECK(report.skippedTexts == 2);
    CHECK(!report.firstProblem.empty());
    CHECK(nvj::languageCount() == nvj::kBuiltInLanguageCount + 1);

    const nvj::Language swedish = nvj::languageFromCode("sv");
    CHECK(static_cast<int>(swedish) == nvj::kBuiltInLanguageCount);
    CHECK(nvj::isUserLanguage(swedish));
    CHECK(!nvj::isUserLanguage(nvj::Language::French));
    CHECK(std::string(nvj::languageCode(swedish)) == "sv");
    CHECK(std::string(nvj::languageLabel(swedish)) == "Svenska");

    nvj::setLanguage(swedish);
    CHECK(nvj::currentLanguage() == swedish);
    CHECK(std::string(nvj::tr("Save")) == "Spara");
    CHECK(std::string(nvj::tr("Close")) == "Stäng");
    CHECK(std::string(nvj::tr("Open")) == "Open");
    CHECK(std::string(nvj::tr("Stop")) == "Stop");
    CHECK(std::string(nvj::tr("Count")) == "Count");
    CHECK(std::string(nvj::tr("Unknown text")) == "Unknown text");
    CHECK(nvj::trMessage("Saved preset: demo") == "Preset sparad: demo");
    CHECK(std::string(nvj::trId("Save", "x")) == "Spara###x");

    const nvj::UserLanguageReport again = nvj::loadUserLanguages(folder.string());
    CHECK(again.loaded == 1);
    CHECK(nvj::currentLanguage() == swedish);
    CHECK(std::string(nvj::tr("Save")) == "Spara");

    std::filesystem::remove(folder / "svenska.json");
    const nvj::UserLanguageReport gone = nvj::loadUserLanguages(folder.string());
    CHECK(gone.loaded == 0);
    CHECK(nvj::currentLanguage() == nvj::Language::English);
    CHECK(std::string(nvj::tr("Save")) == "Save");
    CHECK(nvj::languageFromCode("sv") == nvj::Language::English);

    nvj::setLanguage(nvj::Language::German);
    nvj::loadUserLanguages(folder.string());
    CHECK(nvj::currentLanguage() == nvj::Language::German);
    CHECK(std::string(nvj::tr("Save")) == "Speichern");
    nvj::setLanguage(nvj::Language::English);

    std::string written;
    CHECK(nvj::writeLanguageTemplate(folder.string(), written));
    CHECK(std::filesystem::exists(written));
    std::ifstream stream(written, std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
    CHECK(nvj::parseUserLanguage(text, code, name, error));
    CHECK(text == nvj::languageTemplate());
    CHECK(text.find("\"Save\": \"Save\"") != std::string::npos);
    int germanCount = 0;
    nvj::germanTable(germanCount);
    size_t lines = 0;
    for (char c : text) {
        lines += c == '\n' ? 1 : 0;
    }
    CHECK(lines == static_cast<size_t>(germanCount) + 6);

    nvj::loadUserLanguages("");
    std::filesystem::remove_all(folder, ec);
}

void testNameTables() {
    nvj::setLanguage(nvj::Language::German);
    for (int i = 0; i < nvj::BlendModeCount; ++i) {
        CHECK(std::string(nvj::tr(nvj::blendName(i))).size() > 0);
    }
    CHECK(std::string(nvj::tr(nvj::audioBandName(nvj::BandHigh))) == "Höhen");
    CHECK(std::string(nvj::tr(nvj::modTargetName(nvj::TargetBrightness))) == "Helligkeit");
    for (const nvj::EffectDef& def : nvj::effectLibrary()) {
        for (const char* name : def.paramNames) {
            if (name) {
                CHECK(std::string(nvj::tr(name)) != "");
            }
        }
    }
    nvj::setLanguage(nvj::Language::English);
}

void testChangelogs() {
    const auto& english = nvj::changelog(false);
    const auto& german = nvj::changelog(true);
    CHECK(!english.empty());
    CHECK(english.size() == german.size());
    for (size_t i = 0; i < english.size() && i < german.size(); ++i) {
        CHECK(english[i].version == german[i].version);
        CHECK(english[i].date == german[i].date);
        CHECK(!english[i].items.empty());
        CHECK(english[i].items.size() == german[i].items.size());
        for (size_t k = 1; k < english[i].items.size(); ++k) {
            CHECK(nvj::changelogKindRank(english[i].items[k - 1].kind) <= nvj::changelogKindRank(english[i].items[k].kind));
        }
        for (size_t k = 0; k < english[i].items.size() && k < german[i].items.size(); ++k) {
            CHECK(english[i].items[k].kind != nvj::ChangeKind::None);
            CHECK(german[i].items[k].kind != nvj::ChangeKind::None);
            CHECK(english[i].items[k].kind == german[i].items[k].kind);
            CHECK(!english[i].items[k].text.empty());
            CHECK(!german[i].items[k].text.empty());
        }
    }
    for (size_t i = 1; i < english.size(); ++i) {
        CHECK(nvj::isNewerVersion(english[i - 1].version, english[i].version));
    }
}

void testChangelogItems() {
    using nvj::ChangeKind;
    CHECK(nvj::parseChangelogItem("New: a clip").kind == ChangeKind::New);
    CHECK(nvj::parseChangelogItem("New: a clip").text == "a clip");
    CHECK(nvj::parseChangelogItem("Neu: ein Clip").kind == ChangeKind::New);
    CHECK(nvj::parseChangelogItem("Change: a limit").kind == ChangeKind::Change);
    CHECK(nvj::parseChangelogItem("\xC3\x84nderung: eine Grenze").kind == ChangeKind::Change);
    CHECK(nvj::parseChangelogItem("Removed: a button").kind == ChangeKind::Removed);
    CHECK(nvj::parseChangelogItem("Entfernt: ein Knopf").kind == ChangeKind::Removed);
    CHECK(nvj::parseChangelogItem("Fix: a crash").kind == ChangeKind::Fix);
    CHECK(nvj::parseChangelogItem("Note: tests").kind == ChangeKind::Note);
    CHECK(nvj::parseChangelogItem("Hinweis: Tests").kind == ChangeKind::Note);
    CHECK(nvj::parseChangelogItem("Newer things: not a label").kind == ChangeKind::None);
    CHECK(nvj::parseChangelogItem("Newer things: not a label").text == "Newer things: not a label");
    CHECK(nvj::parseChangelogItem("new: lower case is no label").kind == ChangeKind::None);
    CHECK(nvj::parseChangelogItem("").kind == ChangeKind::None);
    CHECK(nvj::parseChangelogItem("Fix:").text.empty());

    const std::vector<nvj::ChangelogItem> notes = nvj::parseChangelogItems("# Title\n\nintro text\n- New: first\n  continued here\n- Fix: second\n- plain\n## 0.1.0\n");
    CHECK(notes.size() == 3);
    CHECK(notes.size() == 3 && notes[0].kind == ChangeKind::New && notes[0].text == "first continued here");
    CHECK(notes.size() == 3 && notes[1].kind == ChangeKind::Fix && notes[1].text == "second");
    CHECK(notes.size() == 3 && notes[2].kind == ChangeKind::None && notes[2].text == "plain");
    const std::vector<nvj::ChangelogItem> released = nvj::parseChangelogItems("- New: a\n- Fix: b\n\n### Test evidence of this build\n\n> banner text\n- not an item\n");
    CHECK(released.size() == 2);
    CHECK(released.size() == 2 && released[1].kind == ChangeKind::Fix && released[1].text == "b");
    const std::vector<nvj::ChangelogItem> glued = nvj::parseChangelogItems("- New: a\n\nloose text after the list\n");
    CHECK(glued.size() == 1 && glued[0].text == "a");
    const std::vector<nvj::ChangelogItem> mixed = nvj::parseChangelogItems("- Removed: r\n- Fix: f\n- Change: c\n- New: n\n- Note: x\n- plain\n- Fix: f2\n- New: n2\n- Change: c2\n");
    const char* expected[] = {"n", "n2", "c", "c2", "f", "f2", "r", "x", "plain"};
    CHECK(mixed.size() == 9);
    for (size_t k = 0; k < mixed.size() && k < 9; ++k) {
        CHECK(mixed[k].text == expected[k]);
    }
    CHECK(nvj::changelogKindRank(ChangeKind::New) < nvj::changelogKindRank(ChangeKind::Change));
    CHECK(nvj::changelogKindRank(ChangeKind::Change) < nvj::changelogKindRank(ChangeKind::Fix));
    CHECK(nvj::changelogKindRank(ChangeKind::Fix) < nvj::changelogKindRank(ChangeKind::Removed));
    CHECK(nvj::changelogKindRank(ChangeKind::Removed) < nvj::changelogKindRank(ChangeKind::Note));
    CHECK(nvj::changelogKindRank(ChangeKind::Note) < nvj::changelogKindRank(ChangeKind::None));
    std::vector<nvj::ChangelogItem> none = nvj::parseChangelogItems("- a\n- b\n- c\n");
    nvj::sortChangelogItems(none);
    CHECK(none.size() == 3 && none[0].text == "a" && none[1].text == "b" && none[2].text == "c");
    CHECK(nvj::parseChangelogItems("").empty());
    CHECK(nvj::parseChangelogItems("NyrexVJ 1.0.0").empty());

    for (const ChangeKind kind : {ChangeKind::New, ChangeKind::Change, ChangeKind::Removed, ChangeKind::Fix, ChangeKind::Note}) {
        CHECK(std::string(nvj::changelogKindLabel(kind, false)).size() > 0);
        CHECK(std::string(nvj::changelogKindLabel(kind, true)).size() > 0);
        CHECK(std::string(nvj::changelogKindMeaning(kind, false)).size() > 0);
        CHECK(std::string(nvj::changelogKindMeaning(kind, true)).size() > 0);
        CHECK(nvj::parseChangelogItem(std::string(nvj::changelogKindLabel(kind, false)) + ": x").kind == kind);
        CHECK(nvj::parseChangelogItem(std::string(nvj::changelogKindLabel(kind, true)) + ": x").kind == kind);
    }
    CHECK(std::string(nvj::changelogKindLabel(ChangeKind::None, false)).empty());

    CHECK(nvj::stripItalicMarks("a *Loaded* b") == "a Loaded b");
    CHECK(nvj::stripItalicMarks("(it used to end in *Loaded*)") == "(it used to end in Loaded)");
    CHECK(nvj::stripItalicMarks("**bold** and *it*") == "**bold** and it");
    CHECK(nvj::stripItalicMarks("`src/core/venue_setup.*` stays") == "`src/core/venue_setup.*` stays");
    CHECK(nvj::stripItalicMarks("5 * 3 * 2") == "5 * 3 * 2");
    CHECK(nvj::stripItalicMarks("a*b*c") == "a*b*c");
    CHECK(nvj::stripItalicMarks("*alone") == "*alone");
    CHECK(nvj::stripItalicMarks("two *one* and *two*.") == "two one and two.");
    CHECK(nvj::stripItalicMarks("") == "");
    CHECK(nvj::stripItalicMarks("*Pro Objekt sortiert, stabile Reihenfolge*") == "Pro Objekt sortiert, stabile Reihenfolge");
    CHECK(nvj::stripItalicMarks("**unclosed bold") == "**unclosed bold");
    CHECK(nvj::stripItalicMarks("`unclosed code *x*") == "`unclosed code *x*");

    const nvj::ManualText spans = nvj::parseInline(nvj::stripItalicMarks("**Not built:** the *Picture* and `code` [ADR](docs/adr/0001.md)."));
    bool bold = false;
    bool code = false;
    bool link = false;
    for (const nvj::ManualSpan& span : spans) {
        bold = bold || (span.style == nvj::SpanStyle::Bold && span.text == "Not built:");
        code = code || (span.style == nvj::SpanStyle::Code && span.text == "code");
        link = link || (span.style == nvj::SpanStyle::Link && span.target == "docs/adr/0001.md");
    }
    CHECK(bold && code && link);
    CHECK(nvj::plainText(spans).find('*') == std::string::npos);
}

void testWelcome() {
    CHECK(nvj::welcomeKind("", "0.3.0") == nvj::WelcomeKind::FirstRun);
    CHECK(nvj::welcomeKind("0.2.0", "0.3.0") == nvj::WelcomeKind::Update);
    CHECK(nvj::welcomeKind("0.3.0", "0.3.0") == nvj::WelcomeKind::None);
    CHECK(nvj::welcomeKind("0.3.0", "0.2.0") == nvj::WelcomeKind::None);
    CHECK(nvj::welcomeKind("0.3.0", "0.3.0-dev") == nvj::WelcomeKind::None);
    CHECK(nvj::welcomeKind("0.2.0", "0.3.0-dev") == nvj::WelcomeKind::Update);
}

void testLibraries() {
    std::set<std::string> names;
    for (const nvj::ClipDef& clip : nvj::clipLibrary()) {
        CHECK(!clip.name.empty());
        CHECK(names.insert(clip.name).second);
        CHECK(clip.isScene() || clip.isMedia() || clip.isGenerator() || clip.body.find("void main()") != std::string::npos);
        CHECK(nvj::clipIndexByName(clip.name) >= 0);
    }
    CHECK(nvj::clipLibrary().size() >= 30);
    names.clear();
    for (const nvj::EffectDef& def : nvj::effectLibrary()) {
        CHECK(!def.name.empty());
        CHECK(names.insert(def.name).second);
        CHECK(def.body.find("vec4 effect(vec2 uv, vec4 p)") != std::string::npos);
        CHECK(def.paramCount() >= 1);
        for (int p = 0; p < nvj::kParamCount; ++p) {
            CHECK(def.defaults[static_cast<size_t>(p)] >= 0.0f && def.defaults[static_cast<size_t>(p)] <= 1.0f);
        }
        CHECK(nvj::effectIndexByName(def.name) >= 0);
    }
    CHECK(nvj::effectLibrary().size() >= 50);
}

}

int main() {
    testTable();
    testLookup();
    testLanguageCodes();
    testUserLanguages();
    testNameTables();
    testChangelogs();
    testChangelogItems();
    testWelcome();
    testLibraries();
    return testing::finish();
}
