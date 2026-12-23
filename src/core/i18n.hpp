#pragma once

#include <string>

namespace nvj {

enum class Language {
    English = 0,
    German = 1,
    Spanish = 2,
    French = 3,
    Italian = 4,
    Portuguese = 5,
    Dutch = 6,
    Japanese = 7,
    Polish = 8,
    Russian = 9,
    Turkish = 10,
    Swedish = 11,
    Czech = 12,
    Danish = 13,
    Korean = 14,
    Chinese = 15,
};

constexpr int kBuiltInLanguageCount = 16;
constexpr int kExtraLanguageCount = 29;
constexpr int kShippedLanguageCount = kBuiltInLanguageCount + kExtraLanguageCount;

enum class FontScript {
    Latin1 = 0,
    Extended = 1,
    Japanese = 2,
    Korean = 3,
    Chinese = 4,
};

constexpr int kFontScriptCount = 5;

void setLanguage(Language language);
Language currentLanguage();
int languageCount();
const char* languageCode(Language language);
const char* languageLabel(Language language);
Language languageFromCode(const std::string& code);
bool isUserLanguage(Language language);
void setScriptAvailable(FontScript script, bool available);
bool scriptAvailable(FontScript script);
FontScript languageScript(Language language);
bool languageNeedsCjkFont(Language language);
bool languageNeedsUnicodeFont(Language language);
bool isPartialLanguage(Language language);
bool isMachineTranslated(Language language);
const char* languageEnglishName(Language language);
bool languageMatches(Language language, const std::string& query);

const char* tr(const char* english);
const char* trId(const char* english, const char* id);
std::string trMessage(const std::string& english);
std::string trParts(const std::string& english);

struct Translation {
    const char* english;
    const char* text;
};

const Translation* germanTable(int& count);
const Translation* spanishTable(int& count);
const Translation* frenchTable(int& count);
const Translation* italianTable(int& count);
const Translation* portugueseTable(int& count);
const Translation* dutchTable(int& count);
const Translation* japaneseTable(int& count);
const Translation* polishTable(int& count);
const Translation* russianTable(int& count);
const Translation* turkishTable(int& count);
const Translation* swedishTable(int& count);
const Translation* czechTable(int& count);
const Translation* danishTable(int& count);
const Translation* koreanTable(int& count);
const Translation* chineseTable(int& count);
const Translation* builtInTable(Language language, int& count);

struct ExtraLanguageInfo {
    const char* code;
    const char* label;
    const char* nativeLabel;
    const char* englishName;
    FontScript script;
    const Translation* table;
    int count;
};

const ExtraLanguageInfo& extraLanguageInfo(int index);

struct UserLanguageReport {
    int loaded = 0;
    int skipped = 0;
    int skippedTexts = 0;
    std::string firstProblem;
};

UserLanguageReport loadUserLanguages(const std::string& folder);
bool parseUserLanguage(const std::string& jsonText, std::string& code, std::string& name, std::string& error);
std::string languageTemplate();
std::string userLanguageDirectory();
bool writeLanguageTemplate(const std::string& folder, std::string& writtenPath);

}
