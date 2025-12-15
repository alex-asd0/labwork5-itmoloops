#pragma once

#include <vector>

#include "../instruments/instruments.h"
#include "../effects/effects.h"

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
    duration_(duration)
    {
        velocity_ = static_cast<float>(velocity) / 100.0f;
    }

    ~Note() = default;

    int GetPitch() const {
        return pitch_;
    }

    int GetStart() const {
        return start_;
    }

    int GetDuration() const {
        return duration_;
    }

    float GetVelocity() const {
        return velocity_;
    }

    BaseInstrument* GetInstrument() const {
        return instrument_;
    }
};
