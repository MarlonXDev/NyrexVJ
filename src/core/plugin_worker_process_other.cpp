#include "core/plugin_worker_process.hpp"

namespace nvj::worker {

bool workerSupported() {
    return false;
}

std::filesystem::path currentExecutablePath() {
    return std::filesystem::path();
}

std::unique_ptr<NativeProcess> spawnNative(const SpawnOptions&, std::string& error) {
    error = "plugin processes are not available on this system";
    return nullptr;
}

std::unique_ptr<Endpoint> openEndpoint(int, char**, WorkerArguments& arguments) {
    arguments = WorkerArguments();
    return nullptr;
}

void prepareWorkerProcess(const WorkerArguments&) {
}

}
