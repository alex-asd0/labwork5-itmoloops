#pragma once

#include <vector>
#include <string>

#include "../effects/effects.h"

class BaseInstrument {
protected:
    float attack_;
    float release_;
    std::vector<BaseEffect*> effects_;
public:
    BaseInstrument(float attack, float release);

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const = 0;

    void ApplyEffects(std::vector<float>& signal, long long sample_rate) const;

    void ApplyAttackRelease(std::vector<float>& signal, float sampling_rate, float duration) const;

    virtual ~BaseInstrument();

    BaseInstrument(const BaseInstrument&) = delete;
    BaseInstrument& operator=(const BaseInstrument&) = delete;

    void AddEffect(BaseEffect* effect);
};

class Square final: public BaseInstrument {
private:
    float duty_;
public:
    Square(float attack, float release, int duty);

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity, 
        float sampling_rate
    ) const override;
};

class Sine final: public BaseInstrument {
public:
    Sine(float attack, float release);

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const override;
};

class Triangle final: public BaseInstrument {
public:
    Triangle(float attack, float release);

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const override;
};

class Sampler final: public BaseInstrument {
private:
    std::string source_;
    float root_;
    int loop_start_;
    int loop_end_;

    float MidiToFreq(int note) const;

    std::vector<float> sample_data_;
    #pragma pack(push, 1)
    struct WavHeader {
        char riff[4];
        int32_t overall_size;
        char wave[4];
        char fmt_chunk_marker[4];
        int32_t length_of_fmt;
        int16_t format_type;
        int16_t channels;
        int32_t sample_rate;
        int32_t byterate;
        int16_t block_align;
        int16_t bits_per_sample;
        char data_chunk_header[4];
        int32_t data_size;
    };
    #pragma pack(pop)
    void LoadWav();
public:
    Sampler(
        float attack, float release,
        const std::string& path,
        int root,
        int loop_start=0,
        int loop_end=0
    );

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const override;
};
