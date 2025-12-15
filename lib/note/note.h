#pragma once

#include "../instruments/instruments.h"
#include "../effects/effects.h"

#include <vector>

class Note {
private:
    BaseInstrument* instrument_;
    float start_;
    int duration_;
    int pitch_;
    float velocity_;
public:
    Note(
        float start, BaseInstrument* intstrument, int pitch, 
        int duration, int velocity
    )
    : start_(start),
    instrument_(intstrument),
    pitch_(pitch),
    duration_(duration),
    velocity_(velocity / 100.0f)
    {
    }

    ~Note() = default;

    std::vector<float> Play(int bpm, int sampling_rate) const {
        // float duration_samples = 60.0f / bpm / resol
        // return instrument_->Render(pitch_, duration_ / )
    }

    int GetPitch() const {
        return pitch_;
    }

    int GetStart() const {
        return start_;
    }

    int GetDuration() const {
        return duration_;
    }

    BaseInstrument* GetInstrument() const {
        return instrument_;
    }
};
