#pragma once

#include <string>
#include <vector>

namespace nvj {

std::string cleanFfmpegLine(const std::string& line, const std::vector<std::string>& secrets);

class FfmpegLogSecrets {
public:
    explicit FfmpegLogSecrets(std::vector<std::string> values);
    ~FfmpegLogSecrets();
    FfmpegLogSecrets(const FfmpegLogSecrets&) = delete;
    FfmpegLogSecrets& operator=(const FfmpegLogSecrets&) = delete;

    static const std::vector<std::string>& current();

private:
    std::vector<std::string> values_;
    const std::vector<std::string>* outer_ = nullptr;
};

}
