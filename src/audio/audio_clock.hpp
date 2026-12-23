#pragma once

#include "audio/audio_features.hpp"
#include "audio/beat_tracker.hpp"
#include "core/beat_clock.hpp"

namespace nvj {

struct AudioClockOptions {
    bool follow = false;
    BeatFold fold = BeatFold::Off;
};

SyncObservation audioObservation(const AudioFeatures& features, BeatFold fold);
void driveClockFromAudio(BeatClock& clock, const AudioFeatures& features, const AudioClockOptions& options);

}
