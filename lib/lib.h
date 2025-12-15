#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

#include "parser/parser.h"
#include "pattern/pattern.h"
#include "instruments/instruments.h"
#include "note/note.h"

class Generator {
private:
    const size_t kSampleRate_ = 44100;
    const int kDepth_ = 16;

    int bpm_;
    Pattern* main_pattern_;

    struct Event {
        long long start;
        long long duration;
        float frequency;
        float velocity;
        BaseInstrument* instrument;
    };
    std::vector<Event> timeline_;
    std::unordered_map<std::string, Pattern*> patterns_;

    void CollectInfoFromNotesToTimeline(
        const Pattern* pattern, long long offset_samples, float samples_per_unit
    );
    
    void MergePatterns(const Pattern* pattern, long long offset_samples);

    std::string config_path_;
    std::string destination_path_;

    #pragma pack(push, 1)
    struct WavHeader {
        char riff[4] = {'R', 'I', 'F', 'F'};
        int32_t overall_size;
        char wave[4] = {'W', 'A', 'V', 'E'};
        char fmt_chunk_marker[4] = {'f', 'm', 't', ' '};
        int32_t length_of_fmt = 16;
        int16_t format_type = 1;
        int16_t channels = 1;
        int32_t sample_rate;
        int32_t byterate;
        int16_t block_align;
        int16_t bits_per_sample;
        char data_chunk_header[4] = {'d', 'a', 't', 'a'};
        int32_t data_size;
    };
    #pragma pack(pop)

    void WriteWavHeader(std::ofstream& file, const std::vector<float>& buffer) const;
    
    void WriteWav(const std::string& path, const std::vector<float>& buffer);
public:
    Generator(const std::string& config_file, const std::string& dest);

    void Generate();
};
