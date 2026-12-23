#include "platform/power.hpp"

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

namespace nvj::platform {

namespace {

pid_t inhibitor = -1;
int holdOpen = -1;

void reap() {
    if (inhibitor <= 0) {
        return;
    }
    if (waitpid(inhibitor, nullptr, WNOHANG) != 0) {
        inhibitor = -1;
    }
}

}

void tuneProcessForLive() {}

void restoreProcessTuning() {
    keepAwake(false);
}

bool keepAwake(bool on) {
    reap();
    if (!on) {
        if (holdOpen >= 0) {
            ::close(holdOpen);
            holdOpen = -1;
        }
        return true;
    }
    if (inhibitor > 0 && holdOpen >= 0) {
        return true;
    }
    if (holdOpen >= 0) {
        ::close(holdOpen);
        holdOpen = -1;
    }
    int ends[2] = {-1, -1};
    if (::pipe2(ends, O_CLOEXEC) != 0) {
        return false;
    }
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, ends[0], STDIN_FILENO);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    const char* arguments[] = {"systemd-inhibit", "--what=idle:sleep", "--who=NyrexVJ", "--why=An output, a stream or a recording is running", "cat", nullptr};
    pid_t child = -1;
    const int problem = posix_spawnp(&child, arguments[0], &actions, nullptr, const_cast<char* const*>(arguments), environ);
    posix_spawn_file_actions_destroy(&actions);
    ::close(ends[0]);
    if (problem != 0) {
        ::close(ends[1]);
        return false;
    }
    inhibitor = child;
    holdOpen = ends[1];
    return true;
}

}
