#include "effects.h"

#include <cstddef>
#include <cmath>
#include <math.h>
#include <vector>

Gain::Gain(float coef) 
    :coef_(coef) 
    {}

void Gain::Apply(std::vector<float>& signal, long long sample_rate) const {
    for (int t = 0; t < signal.size(); ++t) {
        signal[t] *= coef_;
    }
}


Echo::Echo(float delay, float decay) 
    :delay_(delay),
    decay_(decay)
    {}

void Echo::Apply(std::vector<float>& signal, long long sample_rate) const {
    float delay_sample = delay_ * sample_rate;
    for (size_t t = signal.size() - 1; t >= delay_sample; --t) {
        signal[t] += decay_ * signal[t - delay_sample];
    }
}


Tremolo::Tremolo(float freq, float depth) 
    :freq_(freq),
    depth_(depth) 
    {}

void Tremolo::Apply(std::vector<float>& signal, long long sample_rate) const {
    for (size_t t = 0; t < signal.size(); ++t) {
        signal[t] *= 1 - depth_ + depth_ * std::sin(2 * M_PI * freq_ * t);
    }
}
