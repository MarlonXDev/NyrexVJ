#include "timer_probe.hpp"

#include <cstdio>

#ifdef __APPLE__
#include <pthread.h>
#include <pthread/qos.h>
#endif

namespace {

void report(const char* label) {
    for (const double step : {0.002, 0.005, 0.060}) {
        const nvj_test::TimerProbe probe = nvj_test::measureTimers(step, step > 0.01 ? 10 : 60);
        std::printf("%-28s sleep %5.1f ms: late by %7.2f ms (p95), %7.2f ms at worst\n", label, step * 1000.0, probe.p95 * 1000.0, probe.worst * 1000.0);
    }
}

}

int main() {
    report("default");
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
    report("user interactive");
#endif
    return 0;
}
