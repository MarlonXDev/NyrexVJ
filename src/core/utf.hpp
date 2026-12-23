#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

namespace nvj::utf {

size_t cutLength(std::string_view text, size_t maxBytes);
std::string cut(std::string_view text, size_t maxBytes);
void clamp(std::string& text, size_t maxBytes);
bool valid(std::string_view text);
std::string repaired(std::string_view text);
void copyTo(char* buffer, size_t bufferSize, std::string_view text);

template <size_t Size>
void copyTo(char (&buffer)[Size], std::string_view text) {
    copyTo(buffer, Size, text);
}

std::filesystem::path toPath(std::string_view text);
std::string fromPath(const std::filesystem::path& path);
std::string fromWide(std::wstring_view text);

}
