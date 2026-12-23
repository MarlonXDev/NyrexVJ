#include "core/i18n.hpp"

#include "core/log.hpp"
#include "core/utf.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace nvj {

namespace {

constexpr size_t kMaxLanguageFileBytes = 4 * 1024 * 1024;
constexpr size_t kMaxLanguageEntries = 16000;
constexpr size_t kMaxTextLength = 1000;
constexpr size_t kMaxUserLanguages = 16;

struct LanguageData {
    std::string code;
    std::string label;
    std::unordered_map<std::string, std::string> owned;
    std::unordered_map<std::string_view, const char*> map;
    std::vector<std::pair<std::string_view, const char*>> prefixes;
};

struct BuiltInInfo {
    const char* code;
    const char* label;
    const char* nativeLabel;
    FontScript script;
};

constexpr BuiltInInfo kBuiltIn[kBuiltInLanguageCount] = {
    {"en", "English", nullptr, FontScript::Latin1},
    {"de", "Deutsch", nullptr, FontScript::Latin1},
    {"es", "Espa\xC3\xB1ol", nullptr, FontScript::Latin1},
    {"fr", "Fran\xC3\xA7""ais", nullptr, FontScript::Latin1},
    {"it", "Italiano", nullptr, FontScript::Latin1},
    {"pt", "Portugu\xC3\xAA""s", nullptr, FontScript::Latin1},
    {"nl", "Nederlands", nullptr, FontScript::Latin1},
    {"ja", "Japanese", "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E", FontScript::Japanese},
    {"pl", "Polski", nullptr, FontScript::Extended},
    {"ru", "Russian", "\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9", FontScript::Extended},
    {"tr", "T\xC3\xBCrk\xC3\xA7""e", nullptr, FontScript::Extended},
    {"sv", "Svenska", nullptr, FontScript::Latin1},
    {"cs", "Czech", "\xC4\x8C""e\xC5\xA1tina", FontScript::Extended},
    {"da", "Dansk", nullptr, FontScript::Latin1},
    {"ko", "Korean", "\xED\x95\x9C\xEA\xB5\xAD\xEC\x96\xB4", FontScript::Korean},
    {"zh", "Chinese", "\xE7\xAE\x80\xE4\xBD\x93\xE4\xB8\xAD\xE6\x96\x87", FontScript::Chinese},
};

constexpr const char* kBuiltInEnglish[kBuiltInLanguageCount] = {"English", "German", "Spanish", "French", "Italian", "Portuguese", "Dutch", "Japanese", "Polish", "Russian", "Turkish", "Swedish", "Czech", "Danish", "Korean", "Chinese Simplified"};

bool gScriptAvailable[kFontScriptCount] = {true, false, false, false, false};

Language gLanguage = Language::English;
LanguageData* gActive = nullptr;
std::unique_ptr<LanguageData> gBuiltInData[kBuiltInLanguageCount];
std::unique_ptr<LanguageData> gExtraData[kExtraLanguageCount];
std::vector<std::unique_ptr<LanguageData>> gUserData;
std::vector<std::unique_ptr<LanguageData>> gRetired;

void addPrefix(LanguageData& data, std::string_view key, const char* text) {
    if (key.size() >= 3 && key.back() == ' ') {
        data.prefixes.emplace_back(key, text);
    }
}

LanguageData& builtInData(Language language) {
    const int index = static_cast<int>(language);
    if (!gBuiltInData[index]) {
        auto data = std::make_unique<LanguageData>();
        data->code = kBuiltIn[index].code;
        data->label = kBuiltIn[index].label;
        int count = 0;
        const Translation* table = builtInTable(language, count);
        for (int i = 0; i < count; ++i) {
            data->map.emplace(table[i].english, table[i].text);
            addPrefix(*data, table[i].english, table[i].text);
        }
        gBuiltInData[index] = std::move(data);
    }
    return *gBuiltInData[index];
}

LanguageData& extraData(int extra) {
    if (!gExtraData[extra]) {
        const ExtraLanguageInfo& info = extraLanguageInfo(extra);
        auto data = std::make_unique<LanguageData>();
        data->code = info.code;
        data->label = info.label;
        for (int i = 0; i < info.count; ++i) {
            data->map.emplace(info.table[i].english, info.table[i].text);
            addPrefix(*data, info.table[i].english, info.table[i].text);
        }
        gExtraData[extra] = std::move(data);
    }
    return *gExtraData[extra];
}

LanguageData* dataFor(Language language) {
    const int index = static_cast<int>(language);
    if (index <= 0) {
        return nullptr;
    }
    if (index < kBuiltInLanguageCount) {
        return &builtInData(language);
    }
    if (index < kShippedLanguageCount) {
        return &extraData(index - kBuiltInLanguageCount);
    }
    const size_t user = static_cast<size_t>(index - kShippedLanguageCount);
    return user < gUserData.size() ? gUserData[user].get() : nullptr;
}

bool validCode(const std::string& code) {
    if (code.size() < 2 || code.size() > 12) {
        return false;
    }
    for (char c : code) {
        const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

bool latinOnly(const std::string& text) {
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c < 0x80) {
            continue;
        }
        if ((c == 0xC2 || c == 0xC3) && i + 1 < text.size() && (static_cast<unsigned char>(text[i + 1]) & 0xC0) == 0x80) {
            ++i;
            continue;
        }
        return false;
    }
    return true;
}

std::string matchEdges(const std::string& key, std::string value) {
    while (!value.empty() && value.back() == ' ') {
        value.pop_back();
    }
    size_t lead = 0;
    while (lead < value.size() && value[lead] == ' ') {
        ++lead;
    }
    value.erase(0, lead);
    if (!key.empty() && key.front() == ' ') {
        value.insert(0, " ");
    }
    if (!key.empty() && key.back() == ' ') {
        value.push_back(' ');
    }
    return value;
}

}

void setLanguage(Language language) {
    gLanguage = language;
    gActive = dataFor(language);
    if (!gActive) {
        gLanguage = Language::English;
    }
}

Language currentLanguage() {
    return gLanguage;
}

int languageCount() {
    return kShippedLanguageCount + static_cast<int>(gUserData.size());
}

bool isUserLanguage(Language language) {
    return static_cast<int>(language) >= kShippedLanguageCount;
}

bool isPartialLanguage(Language language) {
    const int index = static_cast<int>(language);
    if (index < kBuiltInLanguageCount || index >= kShippedLanguageCount) {
        return false;
    }
    int german = 0;
    germanTable(german);
    return extraLanguageInfo(index - kBuiltInLanguageCount).count < german;
}

bool isMachineTranslated(Language language) {
    const int index = static_cast<int>(language);
    return index >= 2 && index < kShippedLanguageCount;
}

const char* languageEnglishName(Language language) {
    const int index = static_cast<int>(language);
    if (index >= 0 && index < kBuiltInLanguageCount) {
        return kBuiltInEnglish[index];
    }
    if (index < kShippedLanguageCount) {
        return extraLanguageInfo(index - kBuiltInLanguageCount).englishName;
    }
    LanguageData* data = dataFor(language);
    return data ? data->label.c_str() : kBuiltInEnglish[0];
}

const char* languageCode(Language language) {
    const int index = static_cast<int>(language);
    if (index >= 0 && index < kBuiltInLanguageCount) {
        return kBuiltIn[index].code;
    }
    if (index >= kBuiltInLanguageCount && index < kShippedLanguageCount) {
        return extraLanguageInfo(index - kBuiltInLanguageCount).code;
    }
    LanguageData* data = dataFor(language);
    return data ? data->code.c_str() : kBuiltIn[0].code;
}

void setScriptAvailable(FontScript script, bool available) {
    const int index = static_cast<int>(script);
    if (index > 0 && index < kFontScriptCount) {
        gScriptAvailable[index] = available;
    }
}

bool scriptAvailable(FontScript script) {
    const int index = static_cast<int>(script);
    return index >= 0 && index < kFontScriptCount && gScriptAvailable[index];
}

FontScript languageScript(Language language) {
    const int index = static_cast<int>(language);
    if (index >= 0 && index < kBuiltInLanguageCount) {
        return kBuiltIn[index].script;
    }
    if (index >= kBuiltInLanguageCount && index < kShippedLanguageCount) {
        return extraLanguageInfo(index - kBuiltInLanguageCount).script;
    }
    return FontScript::Latin1;
}

bool languageNeedsCjkFont(Language language) {
    const FontScript script = languageScript(language);
    return script == FontScript::Japanese || script == FontScript::Korean || script == FontScript::Chinese;
}

bool languageNeedsUnicodeFont(Language language) {
    return languageScript(language) != FontScript::Latin1;
}

const char* languageLabel(Language language) {
    const int index = static_cast<int>(language);
    if (index >= 0 && index < kBuiltInLanguageCount) {
        if (kBuiltIn[index].nativeLabel && scriptAvailable(kBuiltIn[index].script)) {
            return kBuiltIn[index].nativeLabel;
        }
        return kBuiltIn[index].label;
    }
    if (index >= kBuiltInLanguageCount && index < kShippedLanguageCount) {
        const ExtraLanguageInfo& info = extraLanguageInfo(index - kBuiltInLanguageCount);
        return info.nativeLabel && scriptAvailable(info.script) ? info.nativeLabel : info.label;
    }
    LanguageData* data = dataFor(language);
    return data ? data->label.c_str() : kBuiltIn[0].label;
}

bool languageMatches(Language language, const std::string& query) {
    std::string needle;
    for (char c : query) {
        if (c != ' ' || !needle.empty()) {
            needle.push_back(static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c));
        }
    }
    while (!needle.empty() && needle.back() == ' ') {
        needle.pop_back();
    }
    if (needle.empty()) {
        return true;
    }
    const auto contains = [&needle](const char* text) {
        if (!text) {
            return false;
        }
        std::string lowered(text);
        for (char& c : lowered) {
            if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
        return lowered.find(needle) != std::string::npos;
    };
    const int index = static_cast<int>(language);
    const char* native = nullptr;
    if (index >= 0 && index < kBuiltInLanguageCount) {
        native = kBuiltIn[index].nativeLabel;
    } else if (index < kShippedLanguageCount) {
        native = extraLanguageInfo(index - kBuiltInLanguageCount).nativeLabel;
    }
    return contains(languageLabel(language)) || contains(native) || contains(languageEnglishName(language)) || contains(languageCode(language));
}

Language languageFromCode(const std::string& code) {
    for (int i = 0; i < languageCount(); ++i) {
        const Language language = static_cast<Language>(i);
        if (code == languageCode(language)) {
            return language;
        }
    }
    return Language::English;
}

const Translation* builtInTable(Language language, int& count) {
    switch (language) {
    case Language::German:
        return germanTable(count);
    case Language::Spanish:
        return spanishTable(count);
    case Language::French:
        return frenchTable(count);
    case Language::Italian:
        return italianTable(count);
    case Language::Portuguese:
        return portugueseTable(count);
    case Language::Dutch:
        return dutchTable(count);
    case Language::Japanese:
        return japaneseTable(count);
    case Language::Polish:
        return polishTable(count);
    case Language::Russian:
        return russianTable(count);
    case Language::Turkish:
        return turkishTable(count);
    case Language::Swedish:
        return swedishTable(count);
    case Language::Czech:
        return czechTable(count);
    case Language::Danish:
        return danishTable(count);
    case Language::Korean:
        return koreanTable(count);
    case Language::Chinese:
        return chineseTable(count);
    default:
        count = 0;
        return nullptr;
    }
}

#ifdef __APPLE__
namespace {

void replaceEvery(std::string& text, const std::string& from, const std::string& to) {
    size_t at = 0;
    while ((at = text.find(from, at)) != std::string::npos) {
        text.replace(at, from.size(), to);
        at += to.size();
    }
}

const char* withSyphon(const char* text) {
    if (text == nullptr || std::strstr(text, "Spout") == nullptr) {
        return text;
    }
    static std::mutex mutex;
    static std::unordered_map<const char*, std::string> cache;
    std::lock_guard<std::mutex> lock(mutex);
    auto found = cache.find(text);
    if (found == cache.end()) {
        std::string changed = text;
        replaceEvery(changed, "Spout2 Capture", "Syphon Client");
        replaceEvery(changed, "Spout", "Syphon");
        found = cache.emplace(text, std::move(changed)).first;
    }
    return found->second.c_str();
}

}
#endif

const char* tr(const char* english) {
    if (!english) {
        return english;
    }
    const char* text = english;
    if (gActive) {
        auto it = gActive->map.find(std::string_view(english));
        if (it != gActive->map.end()) {
            text = it->second;
        }
    }
#ifdef __APPLE__
    return withSyphon(text);
#else
    return text;
#endif
}

std::string trMessage(const std::string& english) {
    if (!gActive || english.empty()) {
        return english;
    }
    auto exact = gActive->map.find(std::string_view(english));
    if (exact != gActive->map.end()) {
        return exact->second;
    }
    const std::pair<std::string_view, const char*>* best = nullptr;
    size_t bestLength = 0;
    for (const auto& entry : gActive->prefixes) {
        if (entry.first.size() > bestLength && english.compare(0, entry.first.size(), entry.first) == 0) {
            best = &entry;
            bestLength = entry.first.size();
        }
    }
    if (best) {
        return std::string(best->second) + trMessage(english.substr(bestLength));
    }
    return english;
}

std::string trParts(const std::string& english) {
    const std::string whole = trMessage(english);
    if (whole != english) {
        return whole;
    }
    for (const char* mark : {"; ", ": "}) {
        const size_t at = english.find(mark);
        if (at != std::string::npos) {
            return trParts(english.substr(0, at)) + mark + trParts(english.substr(at + 2));
        }
    }
    return english;
}

const char* trId(const char* english, const char* id) {
    constexpr int kSlots = 32;
    constexpr int kSize = 192;
    static char buffers[kSlots][kSize];
    static int next = 0;
    char* buffer = buffers[next];
    next = (next + 1) % kSlots;
    std::snprintf(buffer, kSize, "%s###%s", tr(english), id);
    return buffer;
}

bool parseUserLanguage(const std::string& jsonText, std::string& code, std::string& name, std::string& error) {
    nlohmann::json doc = nlohmann::json::parse(jsonText, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        error = "not a JSON object";
        return false;
    }
    auto codeIt = doc.find("code");
    auto nameIt = doc.find("name");
    auto textsIt = doc.find("translations");
    if (codeIt == doc.end() || !codeIt->is_string() || !validCode(codeIt->get<std::string>())) {
        error = "missing or invalid \"code\" (2 to 12 characters: a-z, 0-9, -)";
        return false;
    }
    if (nameIt == doc.end() || !nameIt->is_string() || nameIt->get<std::string>().empty() || nameIt->get<std::string>().size() > 32) {
        error = "missing or invalid \"name\" (1 to 32 characters)";
        return false;
    }
    if (textsIt == doc.end() || !textsIt->is_object()) {
        error = "missing \"translations\" object";
        return false;
    }
    code = codeIt->get<std::string>();
    name = nameIt->get<std::string>();
    return true;
}

UserLanguageReport loadUserLanguages(const std::string& folder) {
    UserLanguageReport report;
    const Language before = gLanguage;
    const std::string beforeCode = languageCode(before);
    gActive = nullptr;
    for (auto& old : gUserData) {
        gRetired.push_back(std::move(old));
    }
    gUserData.clear();

    std::error_code ec;
    std::vector<std::filesystem::path> files;
    if (!folder.empty() && std::filesystem::is_directory(folder, ec)) {
        for (const auto& entry : std::filesystem::directory_iterator(folder, ec)) {
            if (entry.is_regular_file(ec) && entry.path().extension() == ".json") {
                files.push_back(entry.path());
            }
        }
    }
    std::sort(files.begin(), files.end());

    auto problem = [&report](const std::filesystem::path& path, const std::string& text) {
        ++report.skipped;
        if (report.firstProblem.empty()) {
            report.firstProblem = utf::fromPath(path.filename()) + ": " + text;
        }
    };

    for (const auto& path : files) {
        if (gUserData.size() >= kMaxUserLanguages) {
            problem(path, "too many language files");
            continue;
        }
        const auto size = std::filesystem::file_size(path, ec);
        if (ec || size > kMaxLanguageFileBytes) {
            problem(path, "file is too large or unreadable");
            continue;
        }
        std::ifstream stream(path, std::ios::binary);
        std::stringstream buffer;
        buffer << stream.rdbuf();
        const std::string text = buffer.str();
        std::string code;
        std::string name;
        std::string error;
        if (!parseUserLanguage(text, code, name, error)) {
            problem(path, error);
            continue;
        }
        bool duplicate = false;
        for (int i = 0; i < kShippedLanguageCount; ++i) {
            duplicate = duplicate || code == languageCode(static_cast<Language>(i));
        }
        for (const auto& existing : gUserData) {
            duplicate = duplicate || code == existing->code;
        }
        if (duplicate || !latinOnly(name)) {
            problem(path, duplicate ? "language code already in use" : "name uses characters the font cannot show");
            continue;
        }
        const nlohmann::json doc = nlohmann::json::parse(text, nullptr, false);
        auto data = std::make_unique<LanguageData>();
        data->code = code;
        data->label = name;
        for (auto it = doc["translations"].begin(); it != doc["translations"].end(); ++it) {
            if (data->owned.size() >= kMaxLanguageEntries) {
                break;
            }
            if (!it.value().is_string()) {
                continue;
            }
            const std::string& key = it.key();
            std::string value = it.value().get<std::string>();
            if (key.empty() || key.size() > kMaxTextLength || value.size() > kMaxTextLength || value.empty() || !latinOnly(value)) {
                ++report.skippedTexts;
                continue;
            }
            value = matchEdges(key, value);
            data->owned[key] = value;
        }
        for (const auto& entry : data->owned) {
            data->map.emplace(std::string_view(entry.first), entry.second.c_str());
            addPrefix(*data, std::string_view(entry.first), entry.second.c_str());
        }
        gUserData.push_back(std::move(data));
        ++report.loaded;
    }

    setLanguage(languageFromCode(beforeCode));
    return report;
}

std::string languageTemplate() {
    int count = 0;
    const Translation* table = germanTable(count);
    nlohmann::json translations = nlohmann::json::object();
    for (int i = 0; i < count; ++i) {
        translations[table[i].english] = table[i].english;
    }
    nlohmann::json doc;
    doc["code"] = "xx";
    doc["name"] = "My language";
    doc["translations"] = translations;
    return doc.dump(2, ' ', false, nlohmann::json::error_handler_t::replace) + "\n";
}

std::string userLanguageDirectory() {
    return (std::filesystem::path(userDataDir()) / "languages").string();
}

bool writeLanguageTemplate(const std::string& folder, std::string& writtenPath) {
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    const std::filesystem::path path = std::filesystem::path(folder) / "template.json";
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    if (!stream) {
        return false;
    }
    const std::string text = languageTemplate();
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
    stream.close();
    if (!stream) {
        return false;
    }
    writtenPath = path.string();
    return true;
}

}
