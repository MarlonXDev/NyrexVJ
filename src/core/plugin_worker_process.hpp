#pragma once

#include "core/plugin_worker_protocol.hpp"

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace nvj::worker {

bool workerSupported();
std::filesystem::path currentExecutablePath();
int processesAlive();
int readerThreadsAlive();

struct SpawnOptions {
    std::filesystem::path executable;
    size_t sharedBytes = 0;
    uint32_t memoryMiB = 0;
    uint16_t protocol = kProtocolVersion;
};

class NativeProcess {
public:
    virtual ~NativeProcess() = default;
    virtual bool write(const uint8_t* data, size_t size) = 0;
    virtual long read(uint8_t* data, size_t size) = 0;
    virtual void terminate() = 0;
    virtual bool waitExit(double seconds, std::string& text) = 0;
    virtual uint8_t* shared() = 0;
    virtual size_t sharedBytes() const = 0;
    virtual uint32_t pid() const = 0;
};

std::unique_ptr<NativeProcess> spawnNative(const SpawnOptions& options, std::string& error);

enum class WaitResult { Reply, Timeout, Exited, Protocol, Incompatible };

class Process {
public:
    static std::unique_ptr<Process> start(const SpawnOptions& options, std::string& error);
    ~Process();
    Process(const Process&) = delete;
    Process& operator=(const Process&) = delete;

    bool send(MessageType type, uint32_t sequence, const std::vector<uint8_t>& payload);
    WaitResult wait(MessageType expected, uint32_t sequence, double seconds, Message& reply, std::string& detail);
    std::vector<LogMessage> takeLogs();
    void kill();
    bool exited();
    std::string exitText();
    uint8_t* shared() const;
    size_t sharedBytes() const;
    uint32_t pid() const;

private:
    Process() = default;
    void readerMain();

    std::unique_ptr<NativeProcess> native_;
    std::thread reader_;
    std::mutex mutex_;
    std::condition_variable arrived_;
    std::deque<Message> queue_;
    std::vector<LogMessage> logs_;
    bool closed_ = false;
    bool bad_ = false;
    bool incompatible_ = false;
    std::string badText_;
    std::string exitText_;
    bool exitKnown_ = false;
    bool killed_ = false;
    uint16_t protocol_ = kProtocolVersion;
};

struct WorkerArguments {
    bool valid = false;
    uint16_t protocol = 0;
    uint32_t memoryMiB = 0;
    size_t sharedBytes = 0;
};

class Endpoint {
public:
    virtual ~Endpoint() = default;
    virtual long read(uint8_t* data, size_t size) = 0;
    virtual bool write(const uint8_t* data, size_t size) = 0;
    virtual uint8_t* shared() = 0;
    virtual size_t sharedBytes() const = 0;
};

std::unique_ptr<Endpoint> openEndpoint(int argc, char** argv, WorkerArguments& arguments);
void prepareWorkerProcess(const WorkerArguments& arguments);

}
