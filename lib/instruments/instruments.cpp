#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <math.h>
#include <string>
#include <vector>

#include "../effects/effects.h"
#include "instruments.h"

namespace {
const float kBaseNoteFreq = 440.0f;
const int kBaseNoteIndex = 57;
const float kNotesPerOctave = 12.0f;
} // namesapce

float PitchIndexToFrequency(int note) {
    return kBaseNoteFreq * std::pow(2.0f, (note - kBaseNoteIndex) / kNotesPerOctave);
}

BaseInstrument::BaseInstrument(float attack, float release)
    :attack_(attack),
    release_(release)
    {}

void BaseInstrument::ApplyEffects(std::vector<float>& signal, long long sample_rate) const {
    for (int i = 0; i < effects_.size(); ++i) {
        effects_[i]->Apply(signal, sample_rate);
    }
}

void BaseInstrument::ApplyAttackRelease(
    std::vector<float>& signal, float sampling_rate, float duration
) const {
    size_t attack = attack_ * sampling_rate;
    size_t release = release_ * sampling_rate;
    for (size_t sample = 0; sample < signal.size(); ++sample) {
        float coef = 1.0f;
        if (attack > 0 && sample < attack) {
            coef = static_cast<float>(sample) / attack;
        }
        else if (sample >= duration) {
            long long samples_since_end = sample - duration;
            coef = 0.0f;
            if (release > 0 && samples_since_end > 0 && samples_since_end < release) {
                coef = 1.0f - static_cast<float>(samples_since_end) / release;
            }
        }
        signal[sample] *= coef;
    }
}

BaseInstrument::~BaseInstrument() {
    for (int i = 0; i < effects_.size(); ++i) {
        delete effects_[i];
    }
}

void BaseInstrument::AddEffect(BaseEffect* effect) {
    effects_.push_back(effect);
}


Square::Square(float attack, float release, int duty) 
    :BaseInstrument(attack, release),
    duty_(duty / 100.0f)
    {}

std::vector<float> Square::Render(
    float frequency, float duration_samples, float velocity, 
    float sampling_rate
) const {
    std::vector<float> signal(duration_samples + release_ * sampling_rate);
    float period = sampling_rate / frequency;
    float phase = 0;
    float phase_increment = (2 * M_PI * frequency) / sampling_rate;
    for (int i = 0; i < signal.size(); ++i) {

        float val = -1.0f;
        if (phase < 2 * duty_ * M_PI) {
            val = 1.0f;
        }
        signal[i] = val * velocity;
        phase += phase_increment;
        if (phase >= 2 * M_PI) {
            phase -= 2 * M_PI;
        }
    }
    ApplyAttackRelease(signal, sampling_rate, duration_samples);
    ApplyEffects(signal, sampling_rate);
    return signal;
}


Sine::Sine(float attack, float release)
    :BaseInstrument(attack, release)
    {}

std::vector<float> Sine::Render(
    float frequency, float duration_samples, float velocity,
    float sampling_rate
) const {
    std::vector<float> signal(duration_samples + release_ * sampling_rate);
    float phase = 0;

    for (int i = 0; i < signal.size(); ++i) {
        signal[i] = std::sin(phase) * velocity;

        phase += (2 * M_PI * frequency) / sampling_rate;
        if (phase >= 2 * M_PI) {
            phase -= 2 * M_PI;
        }
    }
    ApplyAttackRelease(signal, sampling_rate, duration_samples);
    ApplyEffects(signal, sampling_rate);
    return signal;
}


Triangle::Triangle(float attack, float release) 
    :BaseInstrument(attack, release)
    {}

std::vector<float> Triangle::Render(
    float frequency, float duration_samples, float velocity,
    float sampling_rate
) const {
    std::vector<float> signal(duration_samples + release_ * sampling_rate);
    float phase = 0;
    for (int i = 0; i < signal.size(); ++i) {
        if (phase < M_PI) {
            signal[i] = -velocity + (2 * velocity / M_PI) * phase;
        }
        else {
            signal[i] = 3 * velocity - (2 * velocity / M_PI) * phase;
        }
        phase += (2 * M_PI * frequency) / sampling_rate;
        if (phase >= 2 * M_PI) {
            phase -= 2 * M_PI;
        }
    }
    ApplyAttackRelease(signal, sampling_rate, duration_samples);
    ApplyEffects(signal, sampling_rate);
    return signal;
}


void Sampler::LoadWav() {
    std::ifstream file(source_, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "can't open file " << source_ << '\n';
        return;
    }
    WavHeader header;
    file.read(reinterpret_cast<char*>(&header), sizeof(header));
    if (header.bits_per_sample != 16) {
        std::cerr << "support only 16-bit Wav " << source_ << '\n';
        return;
    }
    if (header.sample_rate != 44100) {
        std::cerr << "support only 44100 Hz wavs " << source_ << '\n';
        return;
    }
    if (header.channels != 1) {
        std::cerr << "support only 1 channel " << source_ << '\n';
        return;
    }

    int samples_count = header.data_size / (header.bits_per_sample / 8);
    sample_data_.resize(samples_count);
    std::vector<int16_t> buffer(samples_count);
    file.read(reinterpret_cast<char*>(buffer.data()), buffer.size() * sizeof(buffer[0]));

    for (int i = 0; i < buffer.size(); ++i) {
        sample_data_[i] = buffer[i] / 32768.0f;
    }
    file.close();
}

Sampler::Sampler(
    float attack, float release,
    const std::string& path,
    int root,
    int loop_start,
    int loop_end
) 
:BaseInstrument(attack, release),
source_(path),
root_(PitchIndexToFrequency(root)),
loop_start_(loop_start),
loop_end_(loop_end)
{
    LoadWav();
}

std::vector<float> Sampler::Render(
    float frequency, float duration_samples, float velocity,
    float sampling_rate
) const {
    std::vector<float> signal(duration_samples + release_ * sampling_rate);
    float rate = frequency / root_;

    bool looping = (loop_end_ > loop_start_);
    double current = 0.0f;

    for (int i = 0; i < signal.size(); ++i) {
        int index = current;
        if (index + 1 >= sample_data_.size()) {
            break;
        }
        float dist_to_index = current - static_cast<float>(index);
        float sample1 = sample_data_[index];
        float sample2 = sample_data_[index + 1];

        float val = sample1 + dist_to_index * (sample2 - sample1);
        signal[i] = val * velocity;

        current += rate;
        if (looping) {
            if (current >= loop_end_) {
                current = loop_start_ + current - loop_end_;
            }
        }
    }
    ApplyAttackRelease(signal, sampling_rate, duration_samples);
    ApplyEffects(signal, sampling_rate);
    
    return signal;
}
