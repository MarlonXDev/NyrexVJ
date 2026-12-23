#include "platform/power.hpp"

#import <Foundation/Foundation.h>

namespace nvj::platform {

namespace {

id<NSObject> activity = nil;

}

void tuneProcessForLive() {}

void restoreProcessTuning() {
    keepAwake(false);
}

bool keepAwake(bool on) {
    NSProcessInfo* process = [NSProcessInfo processInfo];
    if (!on) {
        if (activity != nil) {
            [process endActivity:activity];
            activity = nil;
        }
        return true;
    }
    if (activity == nil) {
        activity = [process beginActivityWithOptions:NSActivityUserInitiated | NSActivityIdleDisplaySleepDisabled reason:@"An output, a stream or a recording is running"];
    }
    return activity != nil;
}

}
