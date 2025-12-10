#include <string>
#include <fstream>
#include <iostream>
#include <vector>
#include <unordered_map>
#include <map>
#include <algorithm>
#include <exception>

class BaseEffect{
public:
    virtual void Apply() = 0;

    virtual ~BaseEffect() = default;
};

class Gain final: public BaseEffect {
private:
    float coef_;
public:
    Gain(float coef) 
    :coef_(coef) 
    {}

    virtual void Apply() override {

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

    virtual void Apply() override {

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

    virtual void Apply() override {

    }
};

class BaseInstrument {
protected:
    float attack_;
    float release_;
    std::vector<const BaseEffect*> effects_;
public:
    BaseInstrument(float attack, float release)
    :attack_(attack),
    release_(release)
    {
    }

    virtual void Generate() = 0;

    virtual ~BaseInstrument() = default;

    void AddEffect(const BaseEffect* effect) {
        effects_.push_back(effect);
    }
};

class Square final: public BaseInstrument {
private:
    int duty_;
public:
    Square(float attack, float release, int duty) 
    :BaseInstrument(attack, release),
    duty_(duty)
    {}

    virtual void Generate() override {

    }
};

class Sine final: public BaseInstrument {
public:
    Sine(float attack, float release)
    :BaseInstrument(attack, release)
    {}

    virtual void Generate() override {

    }
};

class Triangle final: public BaseInstrument {
public:
    Triangle(float attack, float release) 
    :BaseInstrument(attack, release)
    {}

    virtual void Generate() override {

    }
};

class Sampler final: public BaseInstrument {
private:
    std::string source_;
    int root_;
    int loop_start_;
    int loop_end_;
public:
    Sampler(
        float attack, float release,
        const std::string& path,
        int root,
        int loop_start,
        int loop_end
    ) 
    :BaseInstrument(attack, release),
    source_(path),
    root_(root),
    loop_start_(loop_start),
    loop_end_(loop_end)
    {

    }

    virtual void Generate() override{

    }
};


class Note{
private:
    BaseInstrument* instrument_;
    float start_;
    int duration_;
    int pitch_;
    int velocity_;
public:
    Note(
        float start, BaseInstrument* intstrument, int pitch, 
        int duration, int velocity
    ) 
    : start_(start),
    instrument_(intstrument),
    pitch_(pitch),
    duration_(duration),
    velocity_(velocity)
    {
        
    }

    ~Note() = default;

    void Play() const {
        // TODO: playing note
    }

    int GetStart() const {
        return start_;
    }
};

class Pattern{
private:
    int resolution_;
    std::vector<const Pattern*> requirements_;
    std::vector<const Note> notes_;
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
    void AddRequirement(const Pattern* pattern, int start) {
        // TODO: set start unit (start+) for pattern
        requirements_.push_back(pattern);
    }
};

class ConfigProcessor final {
private:
    std::string name_;
    std::fstream file_;
    std::unordered_map<std::string, Pattern*> patterns_;
    std::unordered_map<std::string, BaseInstrument*> instruments_;
    // std::unordered_map<std::string, Effect*> effects_;
    std::vector<BaseEffect*> effects_;
    
    int bpm_;

    enum class State_ {
        pattern,
        note,
        bpm,
        searching,
        kInstrument
    };
    std::vector<float> notes;
    void GenerateNotes() {
        float base_note = 16.351601;
        notes.push_back(base_note);
        float coef = 1.05946309;
        for (int i = 1; i < 12; ++i) {
            notes.push_back(notes[i - 1] * coef);
        }
        for (int i = 12; i < 12 * 9; ++i) {
            notes.push_back(notes[i - 12] * 2);
        }
    }

    int GetFileSize() const {
        std::fstream file_end(name_, std::ios_base::ate);
        int size = file_end.tellg();
        file_end.close();
        return size;
    }

    int line_pos_ = 0;
    std::string GetNextWord(const std::string& line, const char delim=' ') {
        line_pos_ = line.find_first_not_of(delim, line_pos_);
        int old_pos = line_pos_;
        line_pos_ = line.find_first_of(delim, line_pos_);
        return line.substr(old_pos, line_pos_ - old_pos);
    }

    bool IsUnit(const std::string& str) {
        for (int i = 0; i < str.size(); ++i) {
            if (!std::isdigit(str[i])) {
                return false;
            }
        }
        return true;
    }

    float PitchToValue(const std::string& pitch) {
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
    }

public:
    explicit ConfigProcessor(const std::string& name)
    : name_(name)
    {

    }
    
    ~ConfigProcessor() {
        file_.close();
        // возможно без итератов (вдруг это еще объяснять)
        for (auto it = patterns_.begin(); it != patterns_.end(); ++it) {
            delete it->second;
        }
        for (auto it = instruments_.begin(); it != instruments_.end(); ++it) {
            delete it->second;
        }
        for (auto it = effects_.begin(); it != effects_.end(); ++it) {
            delete *it;
        }
    }

    void Process() {
        file_.open(name_);
        long long size = GetFileSize();

        std::vector<char> buffer(512);
        Pattern* pattern = nullptr;

        State_ state = State_::bpm;

        while (file_.getline(buffer.data(), buffer.size())) {
            line_pos_ = 0;
            std::string line(buffer.data());

            std::string word = GetNextWord(line);
            if (word == "end") {
                state = State_::searching;
                pattern = nullptr;
            }

            if (state == State_::kInstrument) {
                std::string param = GetNextWord(line, '=');
                word = GetNextWord(line);
                if (param == "attack") {
                    float attack = atof(word.c_str());
                }
                else if (param == "release") {
                    float release = atof(word.c_str());
                }
                else if (param == "root") {
                    int root = PitchToValue(word.c_str());
                }
                else if (param == "sample") {
                    std::string path = word;
                }
                else if (param == "loop") {
                    int comma_index = word.find_first_of(',');
                    int first = atoi(word.substr(0, comma_index).c_str());
                    int second = atoi(word.substr(
                        comma_index + 1, 
                        word.length() - comma_index
                    ).c_str());
                }
                else if (param == "duty") {
                    int duty = atoi(word.c_str());
                }
                else if (param == "effect") {
                    word = GetNextWord(line);

                }
            }
            else if (word == "bpm") {
                bpm_ = atoi(GetNextWord(line).c_str());
            }
            else if (word == "pattern") {
                std::string name = GetNextWord(line);
                if (patterns_.find(name) != patterns_.end()) {
                    // BAAAAH
                    std::cerr << "such pattern has already been\n";
                    throw std::runtime_error("dsl error\n");
                }
                GetNextWord(line);
                int resolution = atoi(GetNextWord(line).c_str());
                pattern = new Pattern(name, resolution);
                patterns_[name] = pattern;

                state = State_::pattern;
            }
            else if (IsUnit(word)) {
                int start = atoi(word.c_str());
                word = GetNextWord(line);

                if (word[0] == '@') {
                    Pattern* requirement = patterns_[word.substr(1, word.size() - 1)];
                    pattern->AddRequirement(requirement, start);
                }
                else {
                    BaseInstrument* instrument = instruments_[word];
                    std::string pitch_name = GetNextWord(line);
                    int pitch = PitchToValue(pitch_name);
                    int duration = atoi(GetNextWord(line).c_str());
                    int velocity = atoi(GetNextWord(line).c_str());

                    Note note(start, instrument, pitch, duration, velocity);
                    pattern->AddNote(note);
                }
            }
            else if (word == "instrument") {
                std::string name = GetNextWord(line);
                if (instruments_.find(name) != instruments_.end()) {
                    throw std::runtime_error("such instrument has already existed\n");
                }
                std::string type = GetNextWord(line);
                if (type == "sampler") {
                    // Sampler sampler(name);
                }
            }
        }
    }
};

class Generator{
private:
    
public:
    Generator(const std::string& config_file, const std::string& dest) {
        ConfigProcessor config(config_file);
    }
};
