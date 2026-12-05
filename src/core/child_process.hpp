#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace nvj {

class ChildProcess {
public:
    virtual ~ChildProcess() = default;
    virtual long read(char* data, size_t size) = 0;
    virtual void terminate() = 0;
    virtual bool waitExit(double seconds, std::string& text) = 0;
    virtual unsigned long pid() const = 0;
};

std::unique_ptr<ChildProcess> startChildProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments, std::string& error);

}
