#include <string>
#include <fstream>
#include <iostream>
#include <vector>
#include <unordered_map>
#include <filesystem>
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

    virtual ~BaseInstrument() {
        for (int i = 0; i < effects_.size(); ++i) {
            delete effects_[i];
        }
    }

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
        int loop_start=0,
        int loop_end=0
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


class Note {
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
        std::vector<float> time;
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
    void AddRequirement(const Pattern* pattern, int start) {
        // TODO: set start unit (start+) for pattern
        requirements_.push_back(pattern);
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
    const size_t kMaxLineLength = 512;
    std::string name_;
    std::unordered_map<std::string, Pattern*> patterns_;
    std::unordered_map<std::string, BaseInstrument*> instruments_;
    
    int bpm_;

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
        buff.reserve(kMaxLineLength);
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
                root = PitchToValue(val);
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
        line.reserve(kMaxLineLength);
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
                int pitch = PitchToValue(reader.GetNextWord());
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

class Generator{
private:
    
public:
    Generator(const std::string& config_file, const std::string& dest) {
        ConfigParser config(config_file);
    }
};
