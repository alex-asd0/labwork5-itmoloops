#include <string>
#include <fstream>
#include <iostream>
#include <vector>
#include <unordered_map>
#include <filesystem>
#include <map>
#include <math.h>
#include <algorithm>
#include <exception>

const float kPi = M_PI;

class BaseEffect{
public:
    virtual void Apply(std::vector<float>& signal, long long sample_rate) const = 0;

    virtual ~BaseEffect() = default;
};

class Gain final: public BaseEffect {
private:
    float coef_;
public:
    Gain(float coef) 
    :coef_(coef) 
    {}

    virtual void Apply(std::vector<float>& signal, long long sample_rate) const override {
        for (int t = 0; t < signal.size(); ++t) {
            signal[t] *= coef_;
        }
    }
};

class Echo final: public BaseEffect {
private:
    float delay_;
    float decay_;
public:
    Echo(float delay, float decay) 
    :delay_(delay),
    decay_(decay)
    {}

    virtual void Apply(std::vector<float>& signal, long long sample_rate) const override {
        float delay_sample = delay_ * sample_rate;
        for (size_t t = signal.size() - 1; t >= delay_sample; --t) {
            signal[t] += decay_ * signal[t - delay_sample];
        }
    }
};

class Tremolo final: public BaseEffect {
private:
    float freq_;
    float depth_;
public:
    Tremolo(float freq, float depth) 
    :freq_(freq),
    depth_(depth) 
    {}

    virtual void Apply(std::vector<float>& signal, long long sample_rate) const override {
        for (size_t t = 0; t < signal.size(); ++t) {
            signal[t] *= 1 - depth_ + depth_ * std::sin(2 * kPi * freq_ * t);
        }
    }
};

class BaseInstrument {
protected:
    float attack_;
    float release_;
    std::vector<BaseEffect*> effects_;
public:
    BaseInstrument(float attack, float release)
    :attack_(attack),
    release_(release)
    {
    }

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const = 0;

    void ApplyEffects(std::vector<float>& signal, long long sample_rate) const {
        for (int i = 0; i < effects_.size(); ++i) {
            effects_[i]->Apply(signal, sample_rate);
        }
    }

    void ApplyAttackRelease(std::vector<float>& signal, float sampling_rate, float duration) const {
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

    virtual ~BaseInstrument() {
        for (int i = 0; i < effects_.size(); ++i) {
            delete effects_[i];
        }
    }
    BaseInstrument(const BaseInstrument&) = delete;
    BaseInstrument& operator=(const BaseInstrument&) = delete;

    void AddEffect(BaseEffect* effect) {
        effects_.push_back(effect);
    }
};

class Square final: public BaseInstrument {
private:
    float duty_;
public:
    Square(float attack, float release, int duty) 
    :BaseInstrument(attack, release),
    duty_(duty / 100.0f)
    {}

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity, 
        float sampling_rate
    ) const override {

        std::vector<float> signal(duration_samples + release_ * sampling_rate);
        float period = sampling_rate / frequency;
        float phase = 0;
        float phase_increment = (2 * kPi * frequency) / sampling_rate;
        for (int i = 0; i < signal.size(); ++i) {

            float val = -1.0f;
            if (phase < 2 * duty_ * kPi) {
                val = 1.0f;
            }
            signal[i] = val * velocity;
            phase += phase_increment;
            if (phase >= 2 * kPi) {
                phase -= 2 * kPi;
            }
        }
        ApplyAttackRelease(signal, sampling_rate, duration_samples);
        ApplyEffects(signal, sampling_rate);
        return signal;
    }
};

class Sine final: public BaseInstrument {
public:
    Sine(float attack, float release)
    :BaseInstrument(attack, release)
    {}

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const override {
        std::vector<float> signal(duration_samples + release_ * sampling_rate);
        float phase = 0;

        for (int i = 0; i < signal.size(); ++i) {
            signal[i] = std::sin(phase) * velocity;

            phase += (2 * kPi * frequency) / sampling_rate;
            if (phase >= 2 * kPi) {
                phase -= 2 * kPi;
            }
        }
        ApplyAttackRelease(signal, sampling_rate, duration_samples);
        ApplyEffects(signal, sampling_rate);
        return signal;
    }
};

class Triangle final: public BaseInstrument {
public:
    Triangle(float attack, float release) 
    :BaseInstrument(attack, release)
    {}

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const override {
        std::vector<float> signal(duration_samples + release_ * sampling_rate);
        float phase = 0;
        for (int i = 0; i < signal.size(); ++i) {
            if (phase < kPi) {
                signal[i] = -velocity + (2 * velocity / kPi) * phase;
            }
            else {
                signal[i] = 3 * velocity - (2 * velocity / kPi) * phase;
            }
            phase += (2 * kPi * frequency) / sampling_rate;
            if (phase >= 2 * kPi) {
                phase -= 2 * kPi;
            }
        }
        ApplyAttackRelease(signal, sampling_rate, duration_samples);
        ApplyEffects(signal, sampling_rate);
        return signal;
    }
};

class Sampler final: public BaseInstrument {
private:
    std::string source_;
    float root_;
    int loop_start_;
    int loop_end_;

    float MidiToFreq(int note) const {
        return 440.0f * std::pow(2.0f, (note - 69) / 12.0f);
    }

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
    void LoadWav() {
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
public:
    Sampler(
        float attack, float release,
        const std::string& path,
        int root,
        int loop_start=0,
        int loop_end=0
    ) 
    :BaseInstrument(attack, release),
    source_(path),
    root_(MidiToFreq(root)),
    loop_start_(loop_start),
    loop_end_(loop_end)
    {
        LoadWav();
    }

    virtual std::vector<float> Render(
        float frequency, float duration_samples, float velocity,
        float sampling_rate
    ) const override{
        std::vector<float> signal(duration_samples + release_ * sampling_rate);
        float rate = frequency / root_;

        bool looping = (loop_end_ > loop_start_);
        double current = 0.0;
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
};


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

class Pattern{
private:
    int resolution_;
    std::vector<std::pair<int, const Pattern*>> requirements_;
    std::vector<Note> notes_;
    std::string name_;

    void SortNotesByUnits() {
        std::sort(notes_.begin(), notes_.end(), 
        [](const Note& lhs, const Note& rhs){
            return lhs.GetStart() <= rhs.GetStart();
        });
    }

public:
    explicit Pattern(const std::string& name, int resolution) 
    : resolution_(resolution)
    {
        name.copy(name_.data(), name.size());
    }

    void AddNote(const Note& note) {
        notes_.push_back(note);
    }

    // void ConnectPattern(const Pattern* pattern, long long offset) {
    //     for (int i = 0; i < pattern->notes_.size(); ++i) {
    //         Note note = pattern->notes_[i];
    //         note.SetOffset(offset);
    //         AddNote(note);
    //     }
    // }
    std::vector<Note> GetNotes() const {
        return notes_;
    }

    void AddRequirement(const Pattern* pattern, int start) {
        requirements_.push_back({start, pattern});
        // ConnectPattern(pattern, start);
    }

    int GetResolution() const {
        return resolution_;
    }

    std::vector<std::pair<int, const Pattern*>> GetRequirements() const {
        return requirements_;
    }
};

class LineReader final {
private:
    std::string line_;
    char delim_;
    int pos_;

    bool IsHashtagNote(int pos) {
        return (pos > 0 && pos < line_.length() - 1 && 'A' <= line_[pos - 1] 
        && line_[pos - 1] <= 'G' && line_[pos - 1] != 'E' 
        && line_[pos - 1] != 'B' && '0' <= line_[pos + 1] 
        && line_[pos + 1] <= '8');
    }
public:
    LineReader(const std::string& line, char delim=' ')
    :delim_(delim)
    {
        pos_ = line.find_first_not_of(' ');
        int end = line.find_last_not_of(' ') + 1;
        int hash_pos = line.find_first_of('#');
        if (hash_pos != std::string::npos) {
            if (IsHashtagNote(hash_pos)) {
                hash_pos = line.find_first_of('#', hash_pos + 1);
            }
        }
        else {
            hash_pos = end;
        }
        end = std::min(end, hash_pos);
        if (end < pos_) {
            line_ = "";
        } else {
            line_ = line.substr(pos_, end - pos_);
        }
        pos_ = 0;
    }

    std::string GetNextWord(char delim='\0') {
        if (delim == '\0') {
            delim = delim_;
        }
        if (pos_ == std::string::npos) {
            return "";
        }
        pos_ = line_.find_first_not_of(delim, pos_);
        if (pos_ == std::string::npos) {
            return "";
        }
        int old_pos = pos_;
        pos_ = line_.find_first_of(delim, pos_);
        return line_.substr(old_pos, pos_ - old_pos);
    }
};

class ConfigParser final {
private:
    std::string name_;
    std::unordered_map<std::string, Pattern*> patterns_;
    std::unordered_map<std::string, BaseInstrument*> instruments_;
    
    int bpm_;

    float PitchToInex(const std::string& pitch) {
        int note_index = 0;
        
        if (pitch[0] < 'C') {
            note_index += 9 + (pitch[0] - 'A') * 2;
        }
        else if (pitch[0] <= 'G') {
            note_index += (pitch[0] - 'C') * 2;
        }
        if (pitch[0] >= 'F') {
            --note_index;
        }

        if (pitch[1] == '#') {
            ++note_index;
        }
        note_index += 12 * (pitch.back() - '0');
        return note_index;
    }

    bool ParseEffect(LineReader& reader, std::vector<BaseEffect*>& effects) {
        std::string type = reader.GetNextWord();
        if (type == "gain") {
            int gain = std::stoi(SplitByEq(reader.GetNextWord()).second);
            if (gain < 0) {
                return false;
            }
            effects.push_back(new Gain(gain));
            return true;
        }
        if (type == "echo") {
            float delay = std::stof(SplitByEq(reader.GetNextWord()).second);
            float decay = std::stof(SplitByEq(reader.GetNextWord()).second);
            if (delay < 0 || decay < 0) {
                return false;
            }
            effects.push_back(new Echo(delay, decay));
            return true;
        }
        float freq = std::stoi(SplitByEq(reader.GetNextWord()).second);
        float depth = std::stof(SplitByEq(reader.GetNextWord()).second);
        effects.push_back(new Tremolo(freq, depth));
        return true;
    }

    std::pair<std::string, std::string> SplitByEq(const std::string& word) {
        int eq_pos = word.find_first_of('=');
        std::string key = word.substr(0, eq_pos);
        std::string val = word.substr(eq_pos + 1);
        return {key, val};
    }

    void SetEffects(const std::string& name, const std::vector<BaseEffect*>& effects) {
        for (int i = 0; i < effects.size(); ++i) {
            instruments_[name]->AddEffect(effects[i]);
        }
    }

    bool ParseInstrument(
        std::ifstream& file, const std::string& name, const std::string& type
    ) {
        float attack = -1;
        float release = -1;
        int root = -1;
        std::string path;
        int loop_first = -1;
        int loop_second = -1;
        int duty = -1;
        std::vector<BaseEffect*> effects;

        std::string buff;
        while (std::getline(file, buff)) {
            LineReader line(buff, ' ');
            std::string word = line.GetNextWord();
            if (word == "end") {
                break;
            }

            if (word == "effect") {
                if (!ParseEffect(line, effects)) {
                    return false;
                }
                continue;
            }

            std::string param = SplitByEq(word).first;
            std::string val = SplitByEq(word).second;
            if (param == "attack") {
                attack = std::stof(val);
            }
            else if (param == "release") {
                release = std::stof(val);
            }
            else if (param == "root") {
                root = PitchToInex(val);
            }
            else if (param == "sample") {
                path = val;
            }
            else if (param == "loop") {
                int comma_index = val.find_first_of(',');
                loop_first = std::stoi(val.substr(0, comma_index));
                loop_second = std::stoi(val.substr(comma_index + 1));
            }
            else if (param == "duty") {
                duty = std::stoi(val);
            }
        }

        if (attack < 0 || release < 0) {
            return false;
        }
        if (type == "sampler") {
            if (!std::filesystem::exists(path) || root < 0) {
                return false;
            }
            if (loop_first < 0) {
                instruments_[name] = new Sampler(attack, release, path, root);
                return true;
            }
            instruments_[name] = new Sampler(attack, release, path, root, loop_first, loop_second);
            return true;
        }
        if (type == "square") {
            if (duty < 0) {
                return false;
            }
            instruments_[name] = new Square(attack, release, duty);
            return true;
        }
        if (type == "sine") {
            instruments_[name] = new Sine(attack, release);
            return true;
        }
        instruments_[name] = new Triangle(attack, release);

        SetEffects(name, effects);
        return true;
    }

    bool ParsePattern(
        std::ifstream& file, const std::string& name, int resolution
    ) {
        if (patterns_.find(name) != patterns_.end()) {
            return false;
        }
        Pattern* pattern = new Pattern(name, resolution);
        patterns_[name] = pattern;

        std::string line;
        while (std::getline(file, line)) {
            LineReader reader(line);
            std::string word = reader.GetNextWord();
            if (word == "end") {
                break;
            }
            int unit = std::stoi(word);
            
            word = reader.GetNextWord();
            if (word[0] == '@') {
                std::string other_pattern = word.substr(1);
                if (patterns_.find(other_pattern) == patterns_.end()) {
                    return false;
                }
                pattern->AddRequirement(patterns_[other_pattern], unit);
            }
            else {
                BaseInstrument* instrument = instruments_[word];
                word = reader.GetNextWord();
                int pitch = PitchToInex(reader.GetNextWord());
                int duration = std::stoi(reader.GetNextWord());
                int velocity = std::stoi(reader.GetNextWord());
                pattern->AddNote(Note(unit, instrument, pitch, duration, velocity));
            }
        }
        return true;
    }
public:
    explicit ConfigParser(const std::string& name)
    : name_(name)
    {

    }
    
    ~ConfigParser() {
        // возможно без итератов (вдруг это еще объяснять)
        for (auto it = patterns_.begin(); it != patterns_.end(); ++it) {
            delete it->second;
        }
        for (auto it = instruments_.begin(); it != instruments_.end(); ++it) {
            delete it->second;
        }
    }

    ConfigParser(const ConfigParser& other) = delete;

    std::unordered_map<std::string, Pattern*> GetPatterns() const {
        return patterns_;
    }

    int GetBpm() const {
        return bpm_;
    }

    ConfigParser& operator=(const ConfigParser& other) = delete;

    void Parse() {
        std::ifstream file(name_);

        std::string line;
        Pattern* pattern = nullptr;
        BaseInstrument* instrument; 

        while (std::getline(file, line)) {
            LineReader reader(line, ' ');
            std::string word = reader.GetNextWord();

            if (word == "bpm") {
                bpm_ = std::stoi(reader.GetNextWord());
            }
            else if (word == "instrument") {
                std::string name = reader.GetNextWord();
                std::string type = reader.GetNextWord();
                ParseInstrument(file, name, type);
            }
            else if (word == "pattern") {
                std::string name = reader.GetNextWord();
                reader.GetNextWord();
                int resolution = std::stoi(reader.GetNextWord());
                ParsePattern(file, name, resolution);
            }
        }
    }
};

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
            return lhs.start <= rhs.start;
        });

        long long track_duration = 0;
        for (int i = 0; i < timeline_.size(); ++i) {
            track_duration = std::max(track_duration, timeline_[i].start + timeline_[i].duration);
        }
        
        std::vector<float> buffer(track_duration);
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
