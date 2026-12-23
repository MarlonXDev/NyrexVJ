#include "audio/audio_clock.hpp"

namespace nvj {

SyncObservation audioObservation(const AudioFeatures& features, BeatFold fold) {
    SyncObservation observation;
    observation.source = SyncSource::Audio;
    if (!features.beatNow || features.beatTrust <= 0.0f) {
        return observation;
    }
    observation.hasPhase = true;
    observation.beat = 0.0;
    observation.modulus = !features.tracking && fold == BeatFold::Half ? 0.5 : 1.0;
    observation.age = features.beatAge;
    observation.confidence = features.beatTrust;
    if (features.bpm > 0.0f) {
        observation.hasTempo = true;
        observation.bpm = features.bpm;
    }
    return observation;
}

void driveClockFromAudio(BeatClock& clock, const AudioFeatures& features, const AudioClockOptions& options) {
    if (!options.follow || !features.active) {
        return;
    }
    const SyncObservation observation = audioObservation(features, options.fold);
    clock.report(observation);
    clock.assist(observation);
}

}
