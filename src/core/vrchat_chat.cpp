#include "core/vrchat_chat.hpp"

#include "core/utf.hpp"

namespace nvj {

namespace {

struct CodePoint {
    char32_t value = 0;
    size_t bytes = 1;
};

CodePoint codePointAt(const std::string& text, size_t at) {
    const auto byte = [&text](size_t index) { return static_cast<char32_t>(static_cast<unsigned char>(text[index])); };
    const char32_t lead = byte(at);
    if (lead < 0x80) {
        return {lead, 1};
    }
    const size_t bytes = lead >= 0xF0 ? 4 : (lead >= 0xE0 ? 3 : 2);
    char32_t value = lead & (0x7Fu >> bytes);
    for (size_t i = 1; i < bytes && at + i < text.size(); ++i) {
        value = (value << 6) | (byte(at + i) & 0x3Fu);
    }
    return {value, bytes};
}

bool between(char32_t code, char32_t first, char32_t last) {
    return code >= first && code <= last;
}

bool isFlagLetter(char32_t code) {
    return between(code, 0x1F1E6, 0x1F1FF);
}

bool belongsToLetterBefore(char32_t code) {
    return code == 0x200D || between(code, 0x0300, 0x036F) || between(code, 0x0483, 0x0489) || between(code, 0x0591, 0x05C7) || between(code, 0x0610, 0x061A) || between(code, 0x064B, 0x065F) || between(code, 0x0900, 0x0903) || between(code, 0x093A, 0x094F) || code == 0x0E31 || between(code, 0x0E34, 0x0E3A) || between(code, 0x0E47, 0x0E4E) || between(code, 0x1AB0, 0x1AFF) || between(code, 0x1DC0, 0x1DFF) || between(code, 0x20D0, 0x20FF) || between(code, 0x3099, 0x309A) || between(code, 0xFE00, 0xFE0F) || between(code, 0xFE20, 0xFE2F) || between(code, 0x1F3FB, 0x1F3FF) || between(code, 0xE0020, 0xE007F) || between(code, 0xE0100, 0xE01EF);
}

bool isBlank(char c) {
    return c == ' ' || c == '\n';
}

std::string withoutControlCodes(const std::string& text) {
    std::string out;
    out.reserve(text.size());
    for (size_t at = 0; at < text.size();) {
        const CodePoint code = codePointAt(text, at);
        const bool newLine = code.value == '\n' || (code.value == '\r' && (at + 1 >= text.size() || text[at + 1] != '\n')) || code.value == 0x2028 || code.value == 0x2029;
        if (newLine) {
            out += '\n';
        } else if (code.value == '\t') {
            out += ' ';
        } else if (code.value >= 0x20 && !between(code.value, 0x7F, 0x9F)) {
            out.append(text, at, code.bytes);
        }
        at += code.bytes;
    }
    return out;
}

void trim(std::string& text) {
    while (!text.empty() && isBlank(text.back())) {
        text.pop_back();
    }
    size_t first = 0;
    while (first < text.size() && isBlank(text[first])) {
        ++first;
    }
    text.erase(0, first);
}

bool wordsAreEmpty(const std::string& pattern, const TokenValues& values, long long wallSeconds) {
    bool known = false;
    for (size_t open = pattern.find('{'); open != std::string::npos; open = pattern.find('{', open + 1)) {
        const size_t close = pattern.find('}', open);
        if (close == std::string::npos) {
            break;
        }
        const std::string word = pattern.substr(open, close - open + 1);
        const std::string value = expandTextTokens(word, values, wallSeconds);
        if (value == word) {
            continue;
        }
        if (!value.empty()) {
            return false;
        }
        known = true;
    }
    return known;
}

}

std::string fitChatbox(const std::string& text) {
    std::string clean = withoutControlCodes(utf::repaired(text));
    trim(clean);
    size_t whole = 0;
    size_t units = 0;
    size_t lines = 1;
    size_t flagLetters = 0;
    char32_t before = 0;
    size_t at = 0;
    while (at < clean.size()) {
        const CodePoint code = codePointAt(clean, at);
        const bool joined = belongsToLetterBefore(code.value) || before == 0x200D || (isFlagLetter(code.value) && flagLetters % 2 == 1);
        if (!joined) {
            whole = at;
        }
        lines += code.value == '\n' ? 1 : 0;
        units += code.value > 0xFFFF ? 2 : 1;
        if (lines > kChatboxLines || units > kChatboxUnits) {
            clean.resize(whole > 0 ? whole : at);
            trim(clean);
            return clean;
        }
        flagLetters = isFlagLetter(code.value) ? flagLetters + 1 : 0;
        before = code.value;
        at += code.bytes;
    }
    return clean;
}

std::string chatboxText(const std::string& pattern, const TokenValues& values, long long wallSeconds) {
    if (wordsAreEmpty(pattern, values, wallSeconds)) {
        return std::string();
    }
    return fitChatbox(expandTextTokens(pattern, values, wallSeconds));
}

std::optional<std::string> ChatboxClock::next(double now, const std::string& text) {
    const double since = now - sentAt_;
    const bool changed = text != shown_;
    if (since < kChatboxGapSeconds || (!changed && (text.empty() || since < kChatboxRepeatSeconds))) {
        return std::nullopt;
    }
    shown_ = text;
    sentAt_ = now;
    return text;
}

void ChatboxClock::forget() {
    shown_.clear();
}

}
