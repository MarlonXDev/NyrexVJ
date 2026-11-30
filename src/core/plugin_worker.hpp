#pragma once

namespace nvj::worker {

bool isWorkerCommand(int argc, char** argv);
int runPluginWorker(int argc, char** argv);

}
