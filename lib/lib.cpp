#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <math.h>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "lib.h"
#include "parser/parser.h"
#include "pattern/pattern.h"
#include "instruments/instruments.h"
#include "note/note.h"


namespace {
const float kBaseNoteFreq = 440.0f;
const int kBaseNoteIndex = 57;
const float kNotesPerOctave = 12.0f;
} // namesapce

float PitchIndexToFreq(int note) {
    return kBaseNoteFreq * std::pow(2.0f, (note - kBaseNoteIndex) / kNotesPerOctave);
}


void Generator::CollectInfoFromNotesToTimeline(
    const Pattern* pattern, long long offset_samples, float samples_per_unit
) {
    const std::vector<Note>& notes = pattern->GetNotes();
    for (int i = 0; i < notes.size(); ++i) {
        Note note = notes[i];
        Event event;
        
        event.start = note.GetStart() * samples_per_unit + offset_samples;
        event.duration = note.GetDuration() * samples_per_unit;
        event.frequency = PitchIndexToFreq(note.GetPitch());
        event.instrument = note.GetInstrument();
        event.velocity = note.GetVelocity();
        
        timeline_.push_back(event);
    } 
}
void Generator::MergePatterns(const Pattern* pattern, long long offset_samples) {
    float samples_per_unit = 60.0f / bpm_ / pattern->GetResolution() * kSampleRate_;

    CollectInfoFromNotesToTimeline(pattern, offset_samples, samples_per_unit);

    std::vector<std::pair<int, const Pattern*>> requirements = pattern->GetRequirements();
    for (int i = 0; i < requirements.size(); ++i) {
        const Pattern* pat = requirements[i].second;
        MergePatterns(pat, offset_samples + requirements[i].first * samples_per_unit);
    }
}

void Generator::WriteWavHeader(std::ofstream& file, const std::vector<float>& buffer) const {
    WavHeader header;
    header.sample_rate = kSampleRate_;
    header.data_size = buffer.size() * sizeof(int16_t);
    header.overall_size = header.data_size + 36;
    header.byterate = header.sample_rate * 2;
    header.bits_per_sample = kDepth_;
    header.block_align = header.channels * header.bits_per_sample / 8;

    file.write(reinterpret_cast<const char*>(&header), sizeof(WavHeader));
}

void Generator::WriteWav(const std::string& path, const std::vector<float>& buffer) {
    std::ofstream file(path, std::ios::binary);
    if (!file.is_open()) {
        std::cerr << "Failed to open output file: " << path << std::endl;
        return;
    }
    WriteWavHeader(file, buffer);

    for (size_t i = 0; i < buffer.size(); ++i) {
        float sample = buffer[i];
        float clamped = std::max(-1.0f, std::min(1.0f, sample));
        
        int16_t pcm = static_cast<int16_t>(clamped * 32767);
        file.write(reinterpret_cast<const char*>(&pcm), sizeof(int16_t));
    }
    
    file.close();
}

Generator::Generator(const std::string& config_file, const std::string& dest) {
    if (!std::filesystem::exists(config_file)) {
        std::cerr << "not existing config file\n";
        return;
    }
    config_path_ = config_file;
    destination_path_ = dest;
}

void Generator::Generate() {
    timeline_.clear();
    ConfigParser config(config_path_);
    if (!config.Parse()) {
        return;
    }
    bpm_ = config.GetBpm();
    patterns_ = config.GetPatterns();
    main_pattern_ = patterns_["main"];

    MergePatterns(main_pattern_, 0);

    std::sort(timeline_.begin(), timeline_.end(), [](const Event& lhs, const Event& rhs){
        return lhs.start < rhs.start;
    });

    long long track_duration = 0;
    for (int i = 0; i < timeline_.size(); ++i) {
        track_duration = std::max(track_duration, timeline_[i].start + timeline_[i].duration);
    }

    
    std::vector<float> buffer(track_duration, 0.0f);
    for (int i = 0; i < timeline_.size(); ++i) {
        Event event = timeline_[i];

        std::vector<float> audio = event.instrument->Render(
            event.frequency, event.duration, event.velocity, kSampleRate_
        );

        if (event.start + audio.size() > buffer.size()) {
            buffer.resize(event.start + audio.size(), 0.0f);
        }
        for (size_t j = 0; j < audio.size(); ++j) {
            if (event.start + j < buffer.size()) {
                buffer[event.start + j] += audio[j];
            }
        }
    }

    WriteWav(destination_path_, buffer);
}
