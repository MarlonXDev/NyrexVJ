#pragma once

#include <cstddef>
#include <string>

namespace nvj {

constexpr const char* kDefaultRecordName = "NyrexVJ_{date}_{time}_{dj}";
constexpr size_t kMaxRecordNamePattern = 120;
constexpr size_t kMaxRecordNameBytes = 160;

struct RecordNameParts {
    int year = 2026;
    int month = 1;
    int day = 1;
    int hour = 0;
    int minute = 0;
    int second = 0;
    std::string dj;
    std::string show;
};

std::string safeFileName(const std::string& text, size_t maxBytes);
std::string recordNameFromPattern(const std::string& pattern, const RecordNameParts& parts, const std::string& extension);

}
