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

#include "parser/parser.h"
#include "pattern/pattern.h"
#include "instruments/instruments.h"
#include "note/note.h"

class Generator {
private:
    const size_t kSampleRate_ = 44100;
    int bpm_;
    Pattern* main_pattern_;

    std::vector<float> notes_frequency_;
    void GenerateNotes() {
        float base_note = 16.351601;
        notes_frequency_.push_back(base_note);
        float coef = 1.05946309;
        for (int i = 1; i < 12; ++i) {
            notes_frequency_.push_back(notes_frequency_[i - 1] * coef);
        }
        for (int i = 12; i < 12 * 9; ++i) {
            notes_frequency_.push_back(notes_frequency_[i - 12] * 2);
        }
    }

    float PitchToFrequency(int pitch) {
        return notes_frequency_[pitch];
    }
    struct Event {
        long long start;
        long long duration;
        float frequency;
        float velocity;
        BaseInstrument* instrument;
    };
    std::vector<Event> timeline_;
    std::unordered_map<std::string, Pattern*> patterns_;
    void MergePatterns(const Pattern* pattern, long long offset_samples) {
        float samples_per_unit = 60.0f / bpm_ / pattern->GetResolution() * kSampleRate_;

        const std::vector<Note>& notes = pattern->GetNotes();
        for (int i = 0; i < notes.size(); ++i) {
            Note note = notes[i];
            Event event;
            event.start = note.GetStart() * samples_per_unit + offset_samples;
            event.duration = note.GetDuration() * samples_per_unit;
            event.frequency = PitchToFrequency(note.GetPitch());
            event.instrument = note.GetInstrument();
            event.velocity = note.GetVelocity();
            
            timeline_.push_back(event);
        }

        std::vector<std::pair<int, const Pattern*>> requirements = pattern->GetRequirements();
        for (int i = 0; i < requirements.size(); ++i) {
            const Pattern* pat = requirements[i].second;
            MergePatterns(pat, offset_samples + requirements[i].first * samples_per_unit);
        }
    }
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

    void WriteWav(const std::string& path, const std::vector<float>& buffer) {
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Failed to open output file: " << path << std::endl;
            return;
        }

        WavHeader header;
        header.sample_rate = kSampleRate_;
        header.data_size = buffer.size() * sizeof(int16_t);
        header.overall_size = header.data_size + 36;
        header.byterate = header.sample_rate * 2;
        header.bits_per_sample = 16;
        header.block_align = header.channels * header.bits_per_sample / 8;

        file.write(reinterpret_cast<const char*>(&header), sizeof(WavHeader));

        for (float sample : buffer) {
            float clamped = std::max(-1.0f, std::min(1.0f, sample));
            
            int16_t pcm = static_cast<int16_t>(clamped * 32767);
            
            file.write(reinterpret_cast<const char*>(&pcm), sizeof(int16_t));
        }
        
        file.close();
    }
public:
    Generator(const std::string& config_file, const std::string& dest) {
        if (!std::filesystem::exists(config_file)) {
            std::cerr << "not existing config file\n";
            return;
        }
        config_path_ = config_file;
        destination_path_ = dest;

        GenerateNotes();
    }

    void Generate() {
        timeline_.clear();
        ConfigParser config(config_path_);
        config.Parse();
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

            float duration_sec = (float)event.duration / kSampleRate_;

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
};
