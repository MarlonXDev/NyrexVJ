#include "core/composition.hpp"
#include "core/i18n.hpp"
#include "core/manual.hpp"
#include "core/node_graph.hpp"
#include "core/param_animation.hpp"
#include "core/shader_editor.hpp"
#include "core/shortcuts.hpp"
#include "render/clip_library.hpp"
#include "render/effect_library.hpp"
#include "scene3d/geometry_graph.hpp"
#include "scene3d/scene_look.hpp"
#include "update/changelog.hpp"
#include "check.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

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

bool hasNonAscii(const std::string& text) {
    for (char c : text) {
        if (static_cast<unsigned char>(c) >= 0x80) {
            return true;
        }
    }
    return false;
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
        int nonAscii = 0;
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
            CHECK(nvj::languageScript(static_cast<nvj::Language>(l)) != nvj::FontScript::Latin1 || latinOnly(text));
            CHECK(english == "Slowest 5%" || percentCount(english) == percentCount(text));
            nonAscii += hasNonAscii(text) ? 1 : 0;
        }
        const nvj::FontScript script = nvj::languageScript(static_cast<nvj::Language>(l));
        if (script == nvj::FontScript::Japanese || script == nvj::FontScript::Korean || script == nvj::FontScript::Chinese || l == static_cast<int>(nvj::Language::Russian)) {
            CHECK(nonAscii * 10 > count * 8);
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

    nvj::setLanguage(nvj::Language::Polish);
    CHECK(std::string(nvj::tr("Save")) == "Zapisz");
    CHECK(std::string(nvj::trId("Save", "x")) == "Zapisz###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Dostępna aktualizacja: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "Brak połączenia z GitHub: HTTP 404");

    nvj::setLanguage(nvj::Language::Russian);
    CHECK(std::string(nvj::tr("Save")) == "Сохранить");
    CHECK(std::string(nvj::trId("Save", "x")) == "Сохранить###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Доступно обновление: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "Не удалось связаться с GitHub: HTTP 404");

    nvj::setLanguage(nvj::Language::Turkish);
    CHECK(std::string(nvj::tr("Save")) == "Kaydet");
    CHECK(std::string(nvj::trId("Save", "x")) == "Kaydet###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Güncelleme mevcut: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "GitHub'a ulaşılamadı: HTTP 404");

    nvj::setLanguage(nvj::Language::Swedish);
    CHECK(std::string(nvj::tr("Save")) == "Spara");
    CHECK(std::string(nvj::trId("Save", "x")) == "Spara###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Uppdatering tillgänglig: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "Kunde inte nå GitHub: HTTP 404");

    nvj::setLanguage(nvj::Language::Czech);
    CHECK(std::string(nvj::tr("Save")) == "Uložit");
    CHECK(std::string(nvj::trId("Save", "x")) == "Uložit###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Dostupná aktualizace: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "GitHub není dostupný: HTTP 404");

    nvj::setLanguage(nvj::Language::Danish);
    CHECK(std::string(nvj::tr("Save")) == "Gem");
    CHECK(std::string(nvj::trId("Save", "x")) == "Gem###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "Opdatering tilgængelig: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "GitHub kunne ikke nås: HTTP 404");

    nvj::setLanguage(nvj::Language::Korean);
    CHECK(std::string(nvj::tr("Save")) == "저장");
    CHECK(std::string(nvj::trId("Save", "x")) == "저장###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "업데이트 사용 가능: v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "GitHub에 연결할 수 없습니다: HTTP 404");

    nvj::setLanguage(nvj::Language::Chinese);
    CHECK(std::string(nvj::tr("Save")) == "保存");
    CHECK(std::string(nvj::trId("Save", "x")) == "保存###x");
    CHECK(nvj::trMessage("Update available: v1.0.0") == "有可用更新： v1.0.0");
    CHECK(nvj::trMessage("Could not reach GitHub: HTTP 404") == "无法连接到 GitHub： HTTP 404");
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
    CHECK(nvj::languageFromCode("pl") == nvj::Language::Polish);
    CHECK(nvj::languageFromCode("ru") == nvj::Language::Russian);
    CHECK(nvj::languageFromCode("tr") == nvj::Language::Turkish);
    CHECK(nvj::languageFromCode("sv") == nvj::Language::Swedish);
    CHECK(nvj::languageFromCode("cs") == nvj::Language::Czech);
    CHECK(nvj::languageFromCode("da") == nvj::Language::Danish);
    CHECK(nvj::languageFromCode("ko") == nvj::Language::Korean);
    CHECK(nvj::languageFromCode("zh") == nvj::Language::Chinese);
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
    CHECK(std::string(nvj::languageLabel(nvj::Language::Polish)) == "Polski");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Turkish)) == "Türkçe");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Swedish)) == "Svenska");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Danish)) == "Dansk");
    CHECK(nvj::scriptAvailable(nvj::FontScript::Latin1));
    CHECK(!nvj::scriptAvailable(nvj::FontScript::Extended));
    CHECK(!nvj::scriptAvailable(nvj::FontScript::Japanese));
    CHECK(!nvj::scriptAvailable(nvj::FontScript::Korean));
    CHECK(!nvj::scriptAvailable(nvj::FontScript::Chinese));
    CHECK(std::string(nvj::languageLabel(nvj::Language::Japanese)) == "Japanese");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Russian)) == "Russian");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Czech)) == "Czech");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Korean)) == "Korean");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Chinese)) == "Chinese");
    nvj::setScriptAvailable(nvj::FontScript::Japanese, true);
    nvj::setScriptAvailable(nvj::FontScript::Extended, true);
    nvj::setScriptAvailable(nvj::FontScript::Korean, true);
    nvj::setScriptAvailable(nvj::FontScript::Chinese, true);
    CHECK(std::string(nvj::languageLabel(nvj::Language::Japanese)) == "日本語");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Russian)) == "Русский");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Czech)) == "Čeština");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Korean)) == "한국어");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Chinese)) == "简体中文");
    CHECK(std::string(nvj::languageLabel(nvj::Language::Polish)) == "Polski");
    nvj::setScriptAvailable(nvj::FontScript::Japanese, false);
    nvj::setScriptAvailable(nvj::FontScript::Extended, false);
    nvj::setScriptAvailable(nvj::FontScript::Korean, false);
    nvj::setScriptAvailable(nvj::FontScript::Chinese, false);
    nvj::setScriptAvailable(nvj::FontScript::Latin1, false);
    CHECK(nvj::scriptAvailable(nvj::FontScript::Latin1));
    CHECK(nvj::languageNeedsCjkFont(nvj::Language::Japanese));
    CHECK(nvj::languageNeedsCjkFont(nvj::Language::Korean));
    CHECK(nvj::languageNeedsCjkFont(nvj::Language::Chinese));
    CHECK(!nvj::languageNeedsCjkFont(nvj::Language::Italian));
    CHECK(!nvj::languageNeedsCjkFont(nvj::Language::Russian));
    CHECK(nvj::languageNeedsUnicodeFont(nvj::Language::Russian));
    CHECK(nvj::languageNeedsUnicodeFont(nvj::Language::Polish));
    CHECK(nvj::languageNeedsUnicodeFont(nvj::Language::Czech));
    CHECK(nvj::languageNeedsUnicodeFont(nvj::Language::Turkish));
    CHECK(nvj::languageNeedsUnicodeFont(nvj::Language::Japanese));
    CHECK(!nvj::languageNeedsUnicodeFont(nvj::Language::Danish));
    CHECK(!nvj::languageNeedsUnicodeFont(nvj::Language::Swedish));
    CHECK(!nvj::languageNeedsUnicodeFont(nvj::Language::German));
    CHECK(nvj::languageScript(nvj::Language::Korean) == nvj::FontScript::Korean);
    CHECK(nvj::languageScript(nvj::Language::Chinese) == nvj::FontScript::Chinese);
    CHECK(nvj::languageScript(nvj::Language::English) == nvj::FontScript::Latin1);
    CHECK(nvj::languageCount() >= nvj::kBuiltInLanguageCount);
    for (int i = 0; i < nvj::languageCount(); ++i) {
        const nvj::Language language = static_cast<nvj::Language>(i);
        CHECK(nvj::languageFromCode(nvj::languageCode(language)) == language);
        CHECK(std::string(nvj::languageLabel(language)).size() > 1);
    }
}

void testExtraLanguages() {
    CHECK(nvj::kShippedLanguageCount == nvj::kBuiltInLanguageCount + nvj::kExtraLanguageCount);
    for (int i = 0; i < nvj::kExtraLanguageCount; ++i) {
        const nvj::ExtraLanguageInfo& info = nvj::extraLanguageInfo(i);
        const nvj::Language language = nvj::languageFromCode(info.code);
        CHECK(static_cast<int>(language) == nvj::kBuiltInLanguageCount + i);
        CHECK(!nvj::isPartialLanguage(language));
        CHECK(nvj::isMachineTranslated(language));
        CHECK(!nvj::isUserLanguage(language));
        int german = 0;
        nvj::germanTable(german);
        CHECK(info.count == german);
        CHECK(nvj::languageScript(language) == info.script);
        nvj::setLanguage(language);
        CHECK(nvj::currentLanguage() == language);
        CHECK(std::string(nvj::tr("Unknown text")) == "Unknown text");
        CHECK(std::string(nvj::tr("Version ")).back() == ' ');
        CHECK(std::string(nvj::tr("Search languages")) != "Search languages");
        CHECK(std::string(nvj::tr("Material presets")) != "Material presets");
        CHECK(std::string(nvj::tr("Depth for effects")) != "Depth for effects");
    }
    nvj::setLanguage(nvj::languageFromCode("uk"));
    CHECK(std::string(nvj::tr("Save")) == "\xD0\x97\xD0\xB1\xD0\xB5\xD1\x80\xD0\xB5\xD0\xB3\xD1\x82\xD0\xB8");
    nvj::setLanguage(nvj::Language::English);
    CHECK(!nvj::isPartialLanguage(nvj::Language::German));
    CHECK(!nvj::isMachineTranslated(nvj::Language::English));
    CHECK(!nvj::isMachineTranslated(nvj::Language::German));
    CHECK(nvj::isMachineTranslated(nvj::Language::French));
    CHECK(nvj::languageMatches(nvj::Language::German, "germ"));
    CHECK(nvj::languageMatches(nvj::Language::German, "DEUTSCH"));
    CHECK(nvj::languageMatches(nvj::Language::German, "  de "));
    CHECK(nvj::languageMatches(nvj::Language::German, ""));
    CHECK(!nvj::languageMatches(nvj::Language::German, "zzz"));
    CHECK(nvj::languageMatches(nvj::languageFromCode("uk"), "ukrain"));
    CHECK(nvj::languageMatches(nvj::languageFromCode("zh-tw"), "tradition"));
    CHECK(nvj::languageMatches(nvj::Language::Japanese, "japan"));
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
    CHECK(nvj::languageCount() == nvj::kShippedLanguageCount);

    std::string code;
    std::string name;
    std::string error;
    CHECK(!nvj::parseUserLanguage("not json", code, name, error));
    CHECK(!nvj::parseUserLanguage("[]", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"name":"Suomi","translations":{}})", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"code":"FI","name":"Suomi","translations":{}})", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"code":"fi","name":"","translations":{}})", code, name, error));
    CHECK(!nvj::parseUserLanguage(R"({"code":"fi","name":"Suomi"})", code, name, error));
    CHECK(nvj::parseUserLanguage(R"({"code":"fi","name":"Suomi","translations":{}})", code, name, error));
    CHECK(code == "fi" && name == "Suomi");

    writeFile(folder / "suomi.json", R"({"code":"x-fi","name":"Suomi","translations":{"Save":"Tallenna","Saved preset: ":"Esiasetus tallennettu:","Close":"Sulje","Open":"","Stop":"停止","Count":5}})");
    writeFile(folder / "broken.json", "{ nope");
    writeFile(folder / "clash.json", R"({"code":"de","name":"Doppelt","translations":{"Save":"x"}})");
    writeFile(folder / "notes.txt", "ignored");

    const nvj::UserLanguageReport report = nvj::loadUserLanguages(folder.string());
    CHECK(report.loaded == 1);
    CHECK(report.skipped == 2);
    CHECK(report.skippedTexts == 2);
    CHECK(!report.firstProblem.empty());
    CHECK(nvj::languageCount() == nvj::kShippedLanguageCount + 1);

    const nvj::Language finnish = nvj::languageFromCode("x-fi");
    CHECK(static_cast<int>(finnish) == nvj::kShippedLanguageCount);
    CHECK(nvj::isUserLanguage(finnish));
    CHECK(!nvj::isUserLanguage(nvj::Language::French));
    CHECK(std::string(nvj::languageCode(finnish)) == "x-fi");
    CHECK(std::string(nvj::languageLabel(finnish)) == "Suomi");

    nvj::setLanguage(finnish);
    CHECK(nvj::currentLanguage() == finnish);
    CHECK(std::string(nvj::tr("Save")) == "Tallenna");
    CHECK(std::string(nvj::tr("Close")) == "Sulje");
    CHECK(std::string(nvj::tr("Open")) == "Open");
    CHECK(std::string(nvj::tr("Stop")) == "Stop");
    CHECK(std::string(nvj::tr("Count")) == "Count");
    CHECK(std::string(nvj::tr("Unknown text")) == "Unknown text");
    CHECK(nvj::trMessage("Saved preset: demo") == "Esiasetus tallennettu: demo");
    CHECK(std::string(nvj::trId("Save", "x")) == "Tallenna###x");

    const nvj::UserLanguageReport again = nvj::loadUserLanguages(folder.string());
    CHECK(again.loaded == 1);
    CHECK(nvj::currentLanguage() == finnish);
    CHECK(std::string(nvj::tr("Save")) == "Tallenna");

    std::string complete = R"({"code":"whole","name":"Whole","translations":{"Save":"Tallenna")";
    for (int i = 0; i < 9000; ++i) {
        complete += ",\"" + std::string(60, 'a') + std::to_string(i) + "\":\"" + std::string(70, 'b') + std::to_string(i) + "\"";
    }
    writeFile(folder / "whole.json", complete + "}}");
    CHECK(complete.size() > 1024 * 1024);
    CHECK(nvj::loadUserLanguages(folder.string()).loaded == 2);
    nvj::setLanguage(nvj::languageFromCode("whole"));
    int translated = 0;
    for (int i = 0; i < 9000; ++i) {
        translated += std::string(nvj::tr((std::string(60, 'a') + std::to_string(i)).c_str())) == std::string(70, 'b') + std::to_string(i) ? 1 : 0;
    }
    CHECK(translated == 9000);
    std::filesystem::remove(folder / "whole.json");
    nvj::setLanguage(finnish);

    std::filesystem::remove(folder / "suomi.json");
    const nvj::UserLanguageReport gone = nvj::loadUserLanguages(folder.string());
    CHECK(gone.loaded == 0);
    CHECK(nvj::currentLanguage() == nvj::Language::English);
    CHECK(std::string(nvj::tr("Save")) == "Save");
    CHECK(nvj::languageFromCode("x-fi") == nvj::Language::English);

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

bool hasGerman(const std::string& english, const std::string& where) {
    static const std::set<std::string> keys = [] {
        std::set<std::string> list;
        int count = 0;
        const nvj::Translation* table = nvj::germanTable(count);
        for (int i = 0; i < count; ++i) {
            list.insert(table[i].english);
        }
        return list;
    }();
    static const std::set<std::string> same = {"BPM", "Shadertoy", "3.14159..."};
    const bool found = !english.empty() && (keys.count(english) == 1 || same.count(english) == 1);
    if (!found) {
        std::fprintf(stderr, "no German text for %s: \"%s\"\n", where.c_str(), english.c_str());
    }
    return found;
}

void testNodeTexts() {
    for (const nvj::NodeSpec& spec : nvj::nodeCatalogue()) {
        CHECK(hasGerman(nvj::nodeDescription(spec.id), std::string("node ") + spec.id));
    }
    for (int i = 0; i < nvj::kGeoNodeTypeCount; ++i) {
        CHECK(hasGerman(nvj::geoNodeLabel(static_cast<nvj::GeoNodeType>(i)), "geometry node"));
    }
    for (const nvj::shaderedit::Reference& entry : nvj::shaderedit::references()) {
        CHECK(hasGerman(entry.group, "shader reference"));
        CHECK(hasGerman(entry.help, std::string("shader reference ") + entry.name));
    }
}

void testSourceNames() {
    for (int i = 0; i < nvj::AudioBandCount; ++i) {
        CHECK(hasGerman(nvj::audioBandName(i), "modulation source"));
    }
    for (int i = 0; i < nvj::ModTargetCount; ++i) {
        CHECK(hasGerman(nvj::modTargetName(i), "modulation target"));
    }
    for (int i = 0; i < nvj::LfoShapeCount; ++i) {
        CHECK(hasGerman(nvj::lfoShapeName(i), "LFO shape"));
    }
    for (int i = 0; i < nvj::kLfoRateCount; ++i) {
        CHECK(hasGerman(nvj::lfoRateName(i), "LFO rate"));
    }
    for (int i = 0; i < nvj::EffectReactModeCount; ++i) {
        CHECK(hasGerman(nvj::reactModeName(i), "react mode"));
    }
    for (int i = 0; i < nvj::AnimSourceCount; ++i) {
        CHECK(hasGerman(nvj::animSourceLabel(i), "animation source"));
    }
    for (int i = 0; i < nvj::AnimPlayCount; ++i) {
        CHECK(hasGerman(nvj::animPlayLabel(i), "animation play mode"));
    }
    for (int i = 0; i < nvj::AnimStartCount; ++i) {
        CHECK(hasGerman(nvj::animStartLabel(i), "animation start"));
    }
    for (const nvj::SceneLayerControl& control : nvj::sceneLayerControls()) {
        const std::string label = control.label;
        const size_t split = label.find('/');
        CHECK(hasGerman(label.substr(0, split), "scene control"));
        CHECK(split == std::string::npos || hasGerman(label.substr(split + 1), "scene control"));
    }
}

std::string sourceText(const std::string& folder, const std::string& extension) {
    std::set<std::filesystem::path> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(std::filesystem::path(NYREXVJ_SOURCE_DIR) / "src" / folder, ec)) {
        if (entry.path().extension() == extension) {
            files.insert(entry.path());
        }
    }
    std::string text;
    for (const std::filesystem::path& file : files) {
        std::ifstream stream(file, std::ios::binary);
        text.append(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
        text += '\n';
    }
    text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
    return text;
}

bool wordCharacter(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

std::vector<std::string> enumeratorsOf(const std::string& headers, const std::string& type) {
    std::vector<std::string> names;
    const size_t head = headers.find("enum class " + type + " {");
    const size_t open = head == std::string::npos ? head : headers.find('{', head);
    const size_t close = open == std::string::npos ? open : headers.find('}', open);
    for (size_t at = open; at != std::string::npos && at < close; at = headers.find(',', at + 1)) {
        const size_t start = headers.find_first_not_of(" \n\t", at + 1);
        size_t end = start;
        while (end < close && wordCharacter(headers[end])) {
            ++end;
        }
        if (end > start) {
            names.push_back(headers.substr(start, end - start));
        }
    }
    return names;
}

std::vector<std::string> quotedAfter(const std::string& code, const std::string& lead) {
    std::vector<std::string> texts;
    for (size_t at = code.find(lead + "\""); at != std::string::npos; at = code.find(lead + "\"", at + 1)) {
        const size_t start = at + lead.size() + 1;
        const size_t end = code.find('"', start);
        if ((at == 0 || !wordCharacter(code[at - 1])) && end != std::string::npos) {
            texts.push_back(code.substr(start, end - start));
        }
    }
    return texts;
}

bool allGerman(const std::vector<std::string>& texts, const std::string& where) {
    return !texts.empty() && std::all_of(texts.begin(), texts.end(), [&where](const std::string& text) { return hasGerman(text, where); });
}

std::string bodyOfLabelFunction(const std::string& code, const std::string& statement) {
    for (const std::string ending : {"Name(", "Label("}) {
        const size_t call = statement.find(ending);
        if (call == std::string::npos) {
            continue;
        }
        size_t start = call;
        while (start > 0 && wordCharacter(statement[start - 1])) {
            --start;
        }
        const std::string name = statement.substr(start, call + ending.size() - start);
        for (size_t at = code.find(" " + name); at != std::string::npos; at = code.find(" " + name, at + 1)) {
            const size_t stop = code.find_first_of("{;", at);
            if (stop != std::string::npos && code[stop] == '{') {
                return code.substr(stop, code.find("\n}\n", stop) - stop);
            }
        }
    }
    return std::string();
}

bool labelledInGerman(const std::string& code, const std::string& type, const std::string& item) {
    const std::string where = type + "::" + item;
    const std::string label = "case " + where + ":";
    for (size_t at = code.find(label); at != std::string::npos; at = code.find(label, at + 1)) {
        size_t start = code.find_first_not_of(" \n", at + label.size());
        while (code.compare(start, 5, "case ") == 0) {
            start = code.find_first_not_of(" \n", code.find(":\n", start) + 2);
        }
        const std::string statement = code.substr(start, std::min(code.find("case ", start), code.find("default:", start)) - start);
        std::vector<std::string> texts = quotedAfter(statement, "tr(");
        if (texts.empty()) {
            texts = quotedAfter(statement, "return ");
        }
        if (texts.empty()) {
            const std::string body = bodyOfLabelFunction(code, statement);
            texts = quotedAfter(body, "tr(");
            if (texts.empty() && body.find("tr(") != std::string::npos) {
                return true;
            }
        }
        if (!texts.empty()) {
            return allGerman(texts, where);
        }
    }
    std::fprintf(stderr, "no label in the interface for %s\n", where.c_str());
    return false;
}

void testControlNames() {
    const std::string headers = sourceText("control", ".hpp");
    const std::string code = sourceText("app", ".cpp");
    CHECK(!headers.empty() && !code.empty());
    for (const std::string type : {"ControlItem", "ControlKind", "EventNodeType", "EventKind", "EventSource", "CompareOp", "LogicOp", "StateMode", "ActionMode", "ActionWhen"}) {
        const std::vector<std::string> items = enumeratorsOf(headers, type);
        CHECK(items.size() > 2);
        for (const std::string& item : items) {
            CHECK(labelledInGerman(code, type, item));
        }
    }
    for (int i = 0; i < nvj::shortcuts::kActionCount; ++i) {
        const auto action = static_cast<nvj::shortcuts::Action>(i);
        if (nvj::shortcuts::columnOf(action) < 0 && nvj::shortcuts::deckOf(action) < 0) {
            CHECK(hasGerman(nvj::shortcuts::info(action).label, "shortcut"));
        }
    }
    for (int i = 0; i < nvj::shortcuts::kScopeCount; ++i) {
        CHECK(hasGerman(nvj::shortcuts::scopeInfo(static_cast<nvj::shortcuts::Scope>(i)).label, "shortcut scope"));
    }
}

void testShortcutKeys() {
    const nvj::shortcuts::Binding binding{"PageDown", true, true, false};
    CHECK(nvj::shortcuts::format(binding) == "Ctrl+Shift+PageDown");
    nvj::setLanguage(nvj::Language::German);
    CHECK(nvj::shortcuts::format(binding) == "Strg+Umschalt+Bild ab");
    CHECK(nvj::shortcuts::keyLabel("Comma") == ",");
    nvj::shortcuts::Table table;
    CHECK(table.set(nvj::shortcuts::Action::Settings, binding).ok);
    CHECK(table.toJson().find("Ctrl+Shift+PageDown") != std::string::npos);
    nvj::setLanguage(nvj::Language::English);
}

void testMessageParts() {
    nvj::setLanguage(nvj::Language::German);
    CHECK(nvj::trParts("RTX 4080: Out of memory; second: The file is empty") == "RTX 4080: Nicht genug Arbeitsspeicher; second: Die Datei ist leer");
    CHECK(nvj::trParts("Could not download the checksum file: Out of memory") == "Die Prüfsummen-Datei konnte nicht geladen werden: Nicht genug Arbeitsspeicher");
    CHECK(nvj::trParts("nothing known here") == "nothing known here");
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
        CHECK(def.body.find("vec4 effect(vec2 uv, vec4 p)") != std::string::npos || def.plan);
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
    testExtraLanguages();
    testUserLanguages();
    testNameTables();
    testNodeTexts();
    testSourceNames();
    testControlNames();
    testShortcutKeys();
    testMessageParts();
    testChangelogs();
    testChangelogItems();
    testWelcome();
    testLibraries();
    return testing::finish();
}
