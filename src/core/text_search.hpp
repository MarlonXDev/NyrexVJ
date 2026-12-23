#pragma once

#include <string>
#include <vector>

namespace nvj::textsearch {

std::string fold(const std::string& text);
std::string foldSpelledOut(const std::string& text);
std::vector<std::string> words(const std::string& query);

class Haystack {
public:
    Haystack() = default;
    explicit Haystack(const std::string& text) : plain_(fold(text)), spelled_(foldSpelledOut(text)) {}

    bool contains(const std::string& foldedWord) const;
    bool startsWith(const std::string& foldedText) const;
    bool hasWordStart(const std::string& foldedText) const;

private:
    std::string plain_;
    std::string spelled_;
};

bool matchesAll(const Haystack& haystack, const std::vector<std::string>& foldedWords);

}
