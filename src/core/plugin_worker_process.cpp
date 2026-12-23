#include "core/plugin_worker_process.hpp"

#include "core/guarded.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>

namespace nvj::worker {

namespace {

std::atomic<int> gProcessesAlive{0};
std::atomic<int> gReadersAlive{0};

}

int processesAlive() {
    return gProcessesAlive.load();
}

int readerThreadsAlive() {
    return gReadersAlive.load();
}

std::unique_ptr<Process> Process::start(const SpawnOptions& options, std::string& error) {
    std::unique_ptr<NativeProcess> native = spawnNative(options, error);
    if (!native) {
        return nullptr;
    }
    std::unique_ptr<Process> process(new Process());
    process->native_ = std::move(native);
    process->protocol_ = options.protocol;
    ++gProcessesAlive;
    ++gReadersAlive;
    process->reader_ = std::thread(guarded("Plugin worker reader", [raw = process.get()]() { raw->readerMain(); }));
    return process;
}

Process::~Process() {
    kill();
    if (reader_.joinable()) {
        reader_.join();
    }
    if (native_) {
        native_.reset();
        --gProcessesAlive;
    }
}

void Process::readerMain() {
    struct ReaderCount {
        ~ReaderCount() { --gReadersAlive; }
    } readerCount;
    StreamDecoder decoder(protocol_);
    std::vector<uint8_t> chunk(16384);
    while (true) {
        const long got = native_->read(chunk.data(), chunk.size());
        if (got <= 0) {
            break;
        }
        decoder.feed(chunk.data(), static_cast<size_t>(got));
        bool broken = false;
        while (true) {
            Message message;
            const DecodeStatus status = decoder.next(message);
            if (status == DecodeStatus::NeedMore) {
                break;
            }
            if (status == DecodeStatus::Bad) {
                std::lock_guard<std::mutex> lock(mutex_);
                bad_ = true;
                badText_ = decoder.error();
                incompatible_ = decoder.foundProtocol() != 0 && decoder.foundProtocol() != protocol_;
                broken = true;
                break;
            }
            std::lock_guard<std::mutex> lock(mutex_);
            if (message.type == MessageType::Log) {
                LogMessage log;
                if (decode(message.payload, log) && logs_.size() < 64) {
                    logs_.push_back(std::move(log));
                }
            } else if (queue_.size() < 64) {
                queue_.push_back(std::move(message));
            } else {
                bad_ = true;
                badText_ = "the plugin process sent more messages than were asked for";
                broken = true;
                break;
            }
            arrived_.notify_all();
        }
        if (broken) {
            arrived_.notify_all();
            break;
        }
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);
        closed_ = true;
    }
    arrived_.notify_all();
}

bool Process::send(MessageType type, uint32_t sequence, const std::vector<uint8_t>& payload) {
    const std::vector<uint8_t> bytes = encodeMessage(type, sequence, payload, protocol_);
    return native_->write(bytes.data(), bytes.size());
}

WaitResult Process::wait(MessageType expected, uint32_t sequence, double seconds, Message& reply, std::string& detail) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(std::max(0.0, seconds)));
    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
        while (!queue_.empty()) {
            Message message = std::move(queue_.front());
            queue_.pop_front();
            if (message.type == expected && message.sequence == sequence) {
                reply = std::move(message);
                return WaitResult::Reply;
            }
            detail = std::string("a ") + messageTypeName(message.type) + " arrived where a " + messageTypeName(expected) + " was expected";
            return WaitResult::Protocol;
        }
        if (bad_) {
            detail = badText_;
            return incompatible_ ? WaitResult::Incompatible : WaitResult::Protocol;
        }
        if (closed_) {
            return WaitResult::Exited;
        }
        if (arrived_.wait_until(lock, end) == std::cv_status::timeout) {
            if (!queue_.empty() || bad_ || closed_) {
                continue;
            }
            return WaitResult::Timeout;
        }
    }
}

std::vector<LogMessage> Process::takeLogs() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<LogMessage> out;
    out.swap(logs_);
    return out;
}

void Process::kill() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (killed_) {
            return;
        }
        killed_ = true;
    }
    native_->terminate();
}

bool Process::exited() {
    std::lock_guard<std::mutex> lock(mutex_);
    return closed_;
}

std::string Process::exitText() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (exitKnown_) {
            return exitText_;
        }
    }
    std::string text;
    const bool known = native_->waitExit(1.0, text);
    std::lock_guard<std::mutex> lock(mutex_);
    if (known) {
        exitKnown_ = true;
        exitText_ = text;
    }
    return known ? exitText_ : std::string("the process did not end");
}

uint8_t* Process::shared() const {
    return native_->shared();
}

size_t Process::sharedBytes() const {
    return native_->sharedBytes();
}

uint32_t Process::pid() const {
    return native_->pid();
}

}
