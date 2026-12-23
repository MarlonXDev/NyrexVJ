#include "control/remote_inputs.hpp"

#include <algorithm>
#include <cmath>

namespace nvj {

namespace {

constexpr int kMaxMotionPackets = 128;
constexpr double kRetrySeconds = 2.0;
constexpr float kWriteStep = 1.0f / 2048.0f;
constexpr float kLearnMinimum = 0.02f;

float movement(const RemoteLearned& entry) {
    return (entry.high - entry.low) / std::max({std::fabs(entry.low), std::fabs(entry.high), 1.0f});
}

}

bool RemoteInputs::numeric(const OscArgument& argument, float& value) {
    switch (argument.type) {
    case OscArgument::Type::Float:
    case OscArgument::Type::Int:
        value = argument.number;
        return std::isfinite(value);
    case OscArgument::Type::True:
        value = 1.0f;
        return true;
    case OscArgument::Type::False:
        value = 0.0f;
        return true;
    default:
        return false;
    }
}

void RemoteInputs::openSocket() {
    error_.clear();
    std::string problem;
    if (!socket_.open(config_.motionPort, config_.motionRemote, problem)) {
        error_ = "The motion port is in use by another program. Choose another port here and in SlimeVR.";
    }
}

void RemoteInputs::configure(const RemoteInputConfig& config) {
    if (configured_ && config == config_) {
        return;
    }
    const bool socketChanged = !configured_ || config.motion != config_.motion || config.motionPort != config_.motionPort || config.motionRemote != config_.motionRemote;
    for (size_t i = 0; i < slots_.size(); ++i) {
        const RemoteInput& before = config_.inputs[i];
        const RemoteInput& after = config.inputs[i];
        if (before.kind != after.kind || before.address != after.address || before.argument != after.argument || before.point != after.point || before.value != after.value) {
            slots_[i] = Slot{};
            values_[i] = 0.0f;
        } else if (before.target != after.target) {
            slots_[i].written = -1.0f;
        }
    }
    config_ = config;
    configured_ = true;
    if (socketChanged) {
        socket_.close();
        error_.clear();
        body_.clear();
        if (config_.motion) {
            openSocket();
        }
    }
}

void RemoteInputs::close() {
    socket_.close();
    configured_ = false;
}

void RemoteInputs::observe(const OscMessage& message) {
    for (size_t a = 0; a < message.arguments.size() && a < 32; ++a) {
        float value = 0.0f;
        if (!numeric(message.arguments[a], value)) {
            continue;
        }
        const int argument = static_cast<int>(a);
        const auto found = std::find_if(candidates_.begin(), candidates_.end(), [&](const RemoteLearned& entry) { return entry.argument == argument && entry.address == message.address; });
        if (found != candidates_.end()) {
            found->low = std::min(found->low, value);
            found->high = std::max(found->high, value);
        } else if (candidates_.size() < kMaxLearnAddresses && message.address.size() <= kMaxRemoteText) {
            candidates_.push_back({message.address, argument, value, value});
        }
    }
}

void RemoteInputs::take(const OscMessage& message, double now, ControlRouter&) {
    if (body_.take(message, now)) {
        return;
    }
    const bool learningOsc = learnSlot_ >= 0 && config_.inputs[static_cast<size_t>(learnSlot_)].kind == RemoteKind::Osc;
    if (learningOsc) {
        observe(message);
    }
    for (size_t i = 0; i < slots_.size(); ++i) {
        const RemoteInput& input = config_.inputs[i];
        if (input.kind != RemoteKind::Osc || input.address != message.address || input.argument >= static_cast<int>(message.arguments.size())) {
            continue;
        }
        float value = 0.0f;
        if (numeric(message.arguments[static_cast<size_t>(input.argument)], value)) {
            slots_[i].raw = value;
            slots_[i].known = true;
        }
    }
}

void RemoteInputs::update(double now, ControlRouter& router) {
    const double dt = std::clamp(now - now_, 0.0, 1.0);
    now_ = now;
    if (config_.motion && !socket_.isOpen()) {
        if (retryAt_ <= 0.0) {
            retryAt_ = now + kRetrySeconds;
        } else if (now >= retryAt_) {
            retryAt_ = now + kRetrySeconds;
            openSocket();
        }
    }
    if (socket_.isOpen()) {
        static thread_local std::array<unsigned char, 65536> buffer;
        for (int packets = 0; packets < kMaxMotionPackets; ++packets) {
            const int received = socket_.receive(buffer.data(), static_cast<int>(buffer.size()));
            if (received <= 0) {
                break;
            }
            parsed_.clear();
            if (parseOscPacket(buffer.data(), static_cast<size_t>(received), parsed_)) {
                ++packets_;
                for (const OscMessage& message : parsed_) {
                    take(message, now, router);
                }
            }
        }
    }
    body_.update(now);
    for (size_t i = 0; i < slots_.size(); ++i) {
        const RemoteInput& input = config_.inputs[i];
        Slot& slot = slots_[i];
        if (input.kind == RemoteKind::Off) {
            values_[i] = 0.0f;
            continue;
        }
        if (input.kind == RemoteKind::Body) {
            slot.known = body_.value(input.point, input.value, slot.raw);
        }
        if (!slot.known) {
            continue;
        }
        if (learnSlot_ == static_cast<int>(i) && input.kind == RemoteKind::Body) {
            if (candidates_.empty()) {
                candidates_.push_back({input.point, 0, slot.raw, slot.raw});
            }
            candidates_[0].low = std::min(candidates_[0].low, slot.raw);
            candidates_[0].high = std::max(candidates_[0].high, slot.raw);
        }
        const float wanted = remoteUnit(input, slot.raw);
        const float follow = input.smooth <= 0.001f || slot.written < -0.5f ? 1.0f : static_cast<float>(1.0 - std::exp(-dt / static_cast<double>(input.smooth)));
        values_[i] += (wanted - values_[i]) * follow;
        if (std::fabs(wanted - values_[i]) < kWriteStep * 0.5f) {
            values_[i] = wanted;
        }
        const bool first = slot.written < -0.5f;
        if (!first && std::fabs(values_[i] - slot.written) < kWriteStep && values_[i] != wanted) {
            continue;
        }
        if (first || values_[i] != slot.written) {
            slot.written = values_[i];
            if (!first && !input.target.empty() && learnSlot_ != static_cast<int>(i)) {
                const int target = controlTargetIndex(input.target);
                if (target >= 0) {
                    router.set(target, values_[i], true);
                }
            }
        }
    }
}

bool RemoteInputs::raw(int slot, float& out) const {
    if (slot < 0 || slot >= kRemoteInputs || !slots_[static_cast<size_t>(slot)].known) {
        return false;
    }
    out = slots_[static_cast<size_t>(slot)].raw;
    return true;
}

void RemoteInputs::startLearn(int slot) {
    learnSlot_ = slot >= 0 && slot < kRemoteInputs ? slot : -1;
    candidates_.clear();
}

bool RemoteInputs::learned(RemoteLearned& best) const {
    float highest = 0.0f;
    bool found = false;
    for (const RemoteLearned& entry : candidates_) {
        const float moved = movement(entry);
        if (moved > highest && entry.high - entry.low >= kLearnMinimum) {
            highest = moved;
            best = entry;
            found = true;
        }
    }
    return found;
}

}
