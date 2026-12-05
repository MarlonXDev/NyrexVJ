#include "core/child_process.hpp"

#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstring>
#include <thread>

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#ifdef __linux__
#include <sys/prctl.h>
#endif

namespace nvj {

namespace {

class PosixChild : public ChildProcess {
public:
    PosixChild(pid_t pid, int fd) : pid_(pid), fd_(fd) {}

    ~PosixChild() override {
        terminate();
        std::string text;
        waitExit(5.0, text);
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }

    long read(char* data, size_t size) override {
        while (true) {
            const ssize_t got = ::read(fd_, data, size);
            if (got >= 0) {
                return static_cast<long>(got);
            }
            if (errno != EINTR) {
                return -1;
            }
        }
    }

    void terminate() override {
        if (!reaped_ && !terminated_) {
            terminated_ = true;
            ::kill(pid_, SIGKILL);
        }
    }

    bool waitExit(double seconds, std::string& text) override {
        const auto limit = std::chrono::steady_clock::now() + std::chrono::milliseconds(static_cast<long long>(seconds <= 0.0 ? 0.0 : seconds * 1000.0));
        while (true) {
            if (reaped_) {
                text = exitText_;
                return true;
            }
            int status = 0;
            const pid_t result = ::waitpid(pid_, &status, WNOHANG);
            if (result == pid_) {
                reaped_ = true;
                if (WIFEXITED(status)) {
                    exitText_ = "ended with exit code " + std::to_string(WEXITSTATUS(status));
                } else if (WIFSIGNALED(status)) {
                    exitText_ = "was stopped by the signal " + std::to_string(WTERMSIG(status));
                } else {
                    exitText_ = "ended";
                }
                text = exitText_;
                return true;
            }
            if (result < 0 && errno != EINTR) {
                reaped_ = true;
                exitText_ = "ended";
                text = exitText_;
                return true;
            }
            if (std::chrono::steady_clock::now() >= limit) {
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
    }

    unsigned long pid() const override { return static_cast<unsigned long>(pid_); }

private:
    pid_t pid_ = -1;
    int fd_ = -1;
    bool terminated_ = false;
    bool reaped_ = false;
    std::string exitText_;
};

}

std::unique_ptr<ChildProcess> startChildProcess(const std::filesystem::path& executable, const std::vector<std::string>& arguments, std::string& error) {
    if (executable.empty() || ::access(executable.c_str(), X_OK) != 0) {
        error = "the program was not found or cannot be run";
        return nullptr;
    }
    const std::string program = executable.string();
    std::vector<char*> argv;
    argv.push_back(const_cast<char*>(program.c_str()));
    for (const std::string& argument : arguments) {
        argv.push_back(const_cast<char*>(argument.c_str()));
    }
    argv.push_back(nullptr);

    int pipes[2] = {-1, -1};
    if (::pipe(pipes) != 0) {
        error = "the channel to the program could not be created";
        return nullptr;
    }
    ::fcntl(pipes[0], F_SETFD, FD_CLOEXEC);
    ::fcntl(pipes[1], F_SETFD, FD_CLOEXEC);
    const int quiet = ::open("/dev/null", O_RDONLY | O_CLOEXEC);

    const pid_t pid = ::fork();
    if (pid < 0) {
        ::close(pipes[0]);
        ::close(pipes[1]);
        if (quiet >= 0) {
            ::close(quiet);
        }
        error = "the program could not be started";
        return nullptr;
    }
    if (pid == 0) {
#ifdef __linux__
        ::prctl(PR_SET_PDEATHSIG, SIGKILL);
#endif
        if (quiet >= 0) {
            ::dup2(quiet, 0);
        }
        ::dup2(pipes[1], 1);
        ::dup2(pipes[1], 2);
        ::execv(program.c_str(), argv.data());
        ::_exit(127);
    }
    ::close(pipes[1]);
    if (quiet >= 0) {
        ::close(quiet);
    }
    return std::make_unique<PosixChild>(pid, pipes[0]);
}

}
