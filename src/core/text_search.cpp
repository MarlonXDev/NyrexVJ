#include "core/text_search.hpp"

#include <algorithm>

namespace nvj::textsearch {

namespace {

const char* const kLatinPlain[] = {
    "a", "a", "a", "a", "a", "a", "ae", "c", "e", "e", "e", "e", "i", "i", "i", "i",
    "d", "n", "o", "o", "o", "o", "o", "", "o", "u", "u", "u", "u", "y", "th", "ss",
};

constexpr char kExtendedPlain[] =
    "aaaaaacccccccc" "ddddeeeeeeeeee" "gggggggghhhh" "iiiiiiiiiiiijj" "kkkllllllllll"
    "nnnnnnnnnoooooooo" "rrrrrrssssssss" "ttttttuuuuuuuuuuuu" "wwyyyzzzzzzs";
static_assert(sizeof(kExtendedPlain) == 0x80 + 1, "one letter for every code from 0x100 to 0x17F");

const char* spelledUmlaut(unsigned code) {
    switch (code) {
    case 0xC4:
    case 0xE4:
        return "ae";
    case 0xD6:
    case 0xF6:
        return "oe";
    case 0xDC:
    case 0xFC:
        return "ue";
    default:
        return nullptr;
    }
}

void appendUtf8(std::string& out, unsigned code) {
    if (code < 0x80) {
        out += static_cast<char>(code);
    } else if (code < 0x800) {
        out += static_cast<char>(0xC0 | (code >> 6));
        out += static_cast<char>(0x80 | (code & 0x3F));
    }
}

std::string foldWith(const std::string& text, bool spelled) {
    std::string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        const unsigned lead = static_cast<unsigned char>(text[i]);
        if (lead < 0x80) {
            out += lead >= 'A' && lead <= 'Z' ? static_cast<char>(lead - 'A' + 'a') : static_cast<char>(lead);
            continue;
        }
        const bool pair = lead >= 0xC2 && lead <= 0xDF && i + 1 < text.size() && (static_cast<unsigned char>(text[i + 1]) & 0xC0) == 0x80;
        if (!pair) {
            out += static_cast<char>(lead);
            continue;
        }
        unsigned code = ((lead & 0x1F) << 6) | (static_cast<unsigned char>(text[i + 1]) & 0x3F);
        ++i;
        if (spelled) {
            if (const char* letters = spelledUmlaut(code)) {
                out += letters;
                continue;
            }
        }
        if (code == 0xFF) {
            out += 'y';
            continue;
        }
        if (code >= 0xC0 && code <= 0xFF && code != 0xD7 && code != 0xF7) {
            out += kLatinPlain[(code - 0xC0) % 32];
            continue;
        }
        if (code >= 0x100 && code <= 0x17F) {
            out += kExtendedPlain[code - 0x100];
            continue;
        }
        if (code >= 0x410 && code <= 0x42F) {
            code += 0x20;
        } else if (code >= 0x400 && code <= 0x40F) {
            code += 0x50;
        } else if (code >= 0x391 && code <= 0x3A9) {
            code += 0x20;
        }
        appendUtf8(out, code);
    }
    return out;
}

bool wordStart(const std::string& text, const std::string& wanted) {
    size_t at = text.find(wanted);
    while (at != std::string::npos) {
        if (at == 0 || text[at - 1] == ' ' || text[at - 1] == '-' || text[at - 1] == '(' || text[at - 1] == '/') {
            return true;
        }
        at = text.find(wanted, at + 1);
    }
    return false;
}

}

std::string fold(const std::string& text) {
    return foldWith(text, false);
}

std::string foldSpelledOut(const std::string& text) {
    return foldWith(text, true);
}

std::vector<std::string> words(const std::string& query) {
    std::vector<std::string> list;
    const std::string folded = fold(query);
    size_t start = 0;
    while (start < folded.size()) {
        size_t end = folded.find(' ', start);
        if (end == std::string::npos) {
            end = folded.size();
        }
        if (end > start) {
            list.push_back(folded.substr(start, end - start));
        }
        start = end + 1;
    }
    return list;
}

bool Haystack::contains(const std::string& foldedWord) const {
    return plain_.find(foldedWord) != std::string::npos || spelled_.find(foldedWord) != std::string::npos;
}

bool Haystack::startsWith(const std::string& foldedText) const {
    return plain_.compare(0, foldedText.size(), foldedText) == 0 || spelled_.compare(0, foldedText.size(), foldedText) == 0;
}

bool Haystack::hasWordStart(const std::string& foldedText) const {
    return wordStart(plain_, foldedText) || wordStart(spelled_, foldedText);
}

bool matchesAll(const Haystack& haystack, const std::vector<std::string>& foldedWords) {
    return std::all_of(foldedWords.begin(), foldedWords.end(), [&](const std::string& word) { return haystack.contains(word); });
}

}
