#pragma once

#include "core/job_pool.hpp"
#include "media/video_decoder.hpp"

#include <memory>
#include <utility>

namespace nvj::mediajobs {

JobPool& pictures();
JobPool& videos();
JobPool& closing();

void relieve();
int threads();
void closeLater(std::unique_ptr<VideoDecoder> decoder);

template <typename Value>
void discardLater(Value value) {
    std::shared_ptr<Value> held = std::make_shared<Value>(std::move(value));
    closing().post([held = std::move(held)]() mutable { held.reset(); });
}

bool finish(double timeoutSeconds);

}
