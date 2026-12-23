#pragma once

#include "app/app.hpp"
#include "core/i18n.hpp"
#include "core/stream_output.hpp"

#include <functional>
#include <string>
#include <utility>

namespace nvj {

inline Question streamEndQuestion(const streamout::Settings& stream, std::function<void()> end) {
    std::string targets;
    for (const streamout::Target& target : streamout::planTargets(stream).targets) {
        targets += (targets.empty() ? "" : "\n") + target.display;
    }
    return {std::string(tr("Stop network output")) + "?", targets, tr("Stop network output"), std::move(end), std::string()};
}

}
