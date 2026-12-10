#include "core/i18n.hpp"

namespace nvj {

extern const Translation kUkrainian[];
extern const int kUkrainianSize;
extern const Translation kGreek[];
extern const int kGreekSize;
extern const Translation kHungarian[];
extern const int kHungarianSize;
extern const Translation kRomanian[];
extern const int kRomanianSize;
extern const Translation kFinnish[];
extern const int kFinnishSize;
extern const Translation kNorwegian[];
extern const int kNorwegianSize;
extern const Translation kSlovak[];
extern const int kSlovakSize;
extern const Translation kSlovenian[];
extern const int kSlovenianSize;
extern const Translation kCroatian[];
extern const int kCroatianSize;
extern const Translation kSerbian[];
extern const int kSerbianSize;
extern const Translation kBulgarian[];
extern const int kBulgarianSize;
extern const Translation kLithuanian[];
extern const int kLithuanianSize;
extern const Translation kLatvian[];
extern const int kLatvianSize;
extern const Translation kEstonian[];
extern const int kEstonianSize;
extern const Translation kCatalan[];
extern const int kCatalanSize;
extern const Translation kIndonesian[];
extern const int kIndonesianSize;
extern const Translation kMalay[];
extern const int kMalaySize;
extern const Translation kVietnamese[];
extern const int kVietnameseSize;
extern const Translation kFilipino[];
extern const int kFilipinoSize;
extern const Translation kChineseTraditional[];
extern const int kChineseTraditionalSize;
extern const Translation kAfrikaans[];
extern const int kAfrikaansSize;
extern const Translation kSwahili[];
extern const int kSwahiliSize;
extern const Translation kIcelandic[];
extern const int kIcelandicSize;
extern const Translation kAzerbaijani[];
extern const int kAzerbaijaniSize;
extern const Translation kKazakh[];
extern const int kKazakhSize;
extern const Translation kAlbanian[];
extern const int kAlbanianSize;
extern const Translation kArmenian[];
extern const int kArmenianSize;
extern const Translation kGeorgian[];
extern const int kGeorgianSize;
extern const Translation kBelarusian[];
extern const int kBelarusianSize;

const ExtraLanguageInfo& extraLanguageInfo(int index) {
    static const ExtraLanguageInfo kInfo[kExtraLanguageCount] = {
        {"uk", "Ukrainian", "Українська", "Ukrainian", FontScript::Extended, kUkrainian, kUkrainianSize},
        {"el", "Greek", "Ελληνικά", "Greek", FontScript::Extended, kGreek, kGreekSize},
        {"hu", "Magyar", nullptr, "Hungarian", FontScript::Extended, kHungarian, kHungarianSize},
        {"ro", "Romanian", "Română", "Romanian", FontScript::Extended, kRomanian, kRomanianSize},
        {"fi", "Suomi", nullptr, "Finnish", FontScript::Latin1, kFinnish, kFinnishSize},
        {"nb", "Norsk bokmål", nullptr, "Norwegian", FontScript::Latin1, kNorwegian, kNorwegianSize},
        {"sk", "Slovak", "Slovenčina", "Slovak", FontScript::Extended, kSlovak, kSlovakSize},
        {"sl", "Slovenian", "Slovenščina", "Slovenian", FontScript::Extended, kSlovenian, kSlovenianSize},
        {"hr", "Hrvatski", nullptr, "Croatian", FontScript::Extended, kCroatian, kCroatianSize},
        {"sr", "Serbian", "Српски", "Serbian", FontScript::Extended, kSerbian, kSerbianSize},
        {"bg", "Bulgarian", "Български", "Bulgarian", FontScript::Extended, kBulgarian, kBulgarianSize},
        {"lt", "Lithuanian", "Lietuvių", "Lithuanian", FontScript::Extended, kLithuanian, kLithuanianSize},
        {"lv", "Latvian", "Latviešu", "Latvian", FontScript::Extended, kLatvian, kLatvianSize},
        {"et", "Eesti", nullptr, "Estonian", FontScript::Extended, kEstonian, kEstonianSize},
        {"ca", "Català", nullptr, "Catalan", FontScript::Latin1, kCatalan, kCatalanSize},
        {"id", "Bahasa Indonesia", nullptr, "Indonesian", FontScript::Latin1, kIndonesian, kIndonesianSize},
        {"ms", "Bahasa Melayu", nullptr, "Malay", FontScript::Latin1, kMalay, kMalaySize},
        {"vi", "Vietnamese", "Tiếng Việt", "Vietnamese", FontScript::Extended, kVietnamese, kVietnameseSize},
        {"fil", "Filipino", nullptr, "Filipino", FontScript::Latin1, kFilipino, kFilipinoSize},
        {"zh-tw", "Chinese (Traditional)", "繁體中文", "Chinese Traditional", FontScript::Chinese, kChineseTraditional, kChineseTraditionalSize},
        {"af", "Afrikaans", nullptr, "Afrikaans", FontScript::Latin1, kAfrikaans, kAfrikaansSize},
        {"sw", "Kiswahili", nullptr, "Swahili", FontScript::Latin1, kSwahili, kSwahiliSize},
        {"is", "Íslenska", nullptr, "Icelandic", FontScript::Latin1, kIcelandic, kIcelandicSize},
        {"az", "Azerbaijani", "Azərbaycan", "Azerbaijani", FontScript::Extended, kAzerbaijani, kAzerbaijaniSize},
        {"kk", "Kazakh", "Қазақ", "Kazakh", FontScript::Extended, kKazakh, kKazakhSize},
        {"sq", "Shqip", nullptr, "Albanian", FontScript::Latin1, kAlbanian, kAlbanianSize},
        {"hy", "Armenian", "Հայերեն", "Armenian", FontScript::Extended, kArmenian, kArmenianSize},
        {"ka", "Georgian", "ქართული", "Georgian", FontScript::Extended, kGeorgian, kGeorgianSize},
        {"be", "Belarusian", "Беларуская", "Belarusian", FontScript::Extended, kBelarusian, kBelarusianSize},
    };
    return kInfo[index < 0 || index >= kExtraLanguageCount ? 0 : index];
}

}
