#include "control/link_bridge_runner.hpp"

#include "core/log.hpp"

namespace nvj::linkbridge {

Runner::Runner() = default;

Runner::~Runner() {
    stop();
}

bool Runner::start(const std::filesystem::path& program, const std::vector<std::string>& arguments, std::string& error) {
    stop();
    std::unique_ptr<ChildProcess> child = startChildProcess(program, arguments, error);
    if (!child) {
        return false;
    }
    shared_ = std::make_shared<Shared>();
    ChildProcess* raw = child.get();
    process_ = std::move(child);
    reader_.start([keep = shared_, raw]() {
        char buffer[2048];
        while (true) {
            const long got = raw->read(buffer, sizeof(buffer));
            if (got <= 0) {
                break;
            }
            std::lock_guard<std::mutex> lock(keep->mutex);
            keep->partial.append(buffer, static_cast<size_t>(got));
            size_t newline;
            while ((newline = keep->partial.find('\n')) != std::string::npos) {
                std::string line = keep->partial.substr(0, newline);
                keep->partial.erase(0, newline + 1);
                while (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                if (line.size() > 300) {
                    line.resize(300);
                }
                if (!line.empty()) {
                    keep->lines.push_back(line);
                    if (keep->lines.size() > 50) {
                        keep->lines.pop_front();
                    }
                }
            }
            if (keep->partial.size() > 4096) {
                keep->partial.clear();
            }
        }
        std::lock_guard<std::mutex> lock(keep->mutex);
        keep->ended = true;
    });
    logLine("link bridge: started " + program.filename().string());
    return true;
}

void Runner::stop() {
    if (!process_) {
        return;
    }
    process_->terminate();
    if (!reader_.stop(5.0)) {
        process_.release();
    }
    process_.reset();
    logLine("link bridge: stopped");
}

bool Runner::started() const {
    return process_ != nullptr;
}

bool Runner::ended() const {
    if (!shared_) {
        return false;
    }
    std::lock_guard<std::mutex> lock(shared_->mutex);
    return shared_->ended;
}

std::string Runner::lastLine() const {
    if (!shared_) {
        return std::string();
    }
    std::lock_guard<std::mutex> lock(shared_->mutex);
    return shared_->lines.empty() ? std::string() : shared_->lines.back();
}

unsigned long Runner::pid() const {
    return process_ ? process_->pid() : 0ul;
}

}
