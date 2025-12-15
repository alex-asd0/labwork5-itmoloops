#include <cmath>
#include <vector>
#include <fstream>
#include <filesystem>
#include <string>
#include <iostream>
#include <math.h>
#include <utility>
#include <unordered_map>

#include "../effects/effects.h"
#include "../instruments/instruments.h"
#include "../note/note.h"
#include "../pattern/pattern.h"

#include "parser.h"


bool LineReader::IsHashtagNote(const std::string& line, int pos) {
    return (pos > 0 && pos < line.length() - 1 && 'A' <= line[pos - 1] 
    && line[pos - 1] <= 'G' && line[pos - 1] != 'E' 
    && line[pos - 1] != 'B' && '0' <= line[pos + 1] 
    && line[pos + 1] <= '8');
}

LineReader::LineReader(const std::string& line, char delim)
:delim_(delim)
{
    pos_ = line.find_first_not_of(' ');
    int end = line.find_last_not_of(' ') + 1;
    int hash_pos = line.find_first_of('#');
    if (hash_pos != std::string::npos) {
        if (IsHashtagNote(line, hash_pos)) {

            hash_pos = line.find_first_of('#', hash_pos + 1);
        }
    }
    else {
        hash_pos = end;
    }
    if (hash_pos != std::string::npos) {
        end = std::min(end, hash_pos);
    }
    if (end < pos_ || pos_ == std::string::npos) {
        line_ = "";
    } else {
        line_ = line.substr(pos_);
    }
    pos_ = 0;
}

std::string LineReader::GetNextWord(char delim) {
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

std::string LineReader::GetProccessedLine() const {
    return line_;
}

int ConfigParser::PitchToIndex(const std::string& pitch) {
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

bool ConfigParser::ParseEffect(LineReader& reader, std::vector<BaseEffect*>& effects) {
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

std::pair<std::string, std::string> ConfigParser::SplitByEq(const std::string& word) {
    int eq_pos = word.find_first_of('=');
    std::string key = word.substr(0, eq_pos);
    std::string val = word.substr(eq_pos + 1);
    return {key, val};
}

void ConfigParser::SetEffects(
    const std::string& name, const std::vector<BaseEffect*>& effects
) {
    for (int i = 0; i < effects.size(); ++i) {
        instruments_[name]->AddEffect(effects[i]);
    }
}

bool ConfigParser::ParseInstrument(
    std::ifstream& file, const std::string& name, const std::string& type
) {
    float attack = 0;
    float release = 0;
    int root = -1;
    std::string path;
    int loop_first = -1;
    int loop_second = -1;
    int duty = -1;
    std::vector<BaseEffect*> effects;

    std::string buff;
    while (std::getline(file, buff)) {
        LineReader line(buff, ' ');
        if (line.GetProccessedLine().empty()) {
            continue;
        }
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
            root = PitchToIndex(val);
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
        std::cerr << "incorrect attack or release\n";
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

bool ConfigParser::ParsePattern(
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
        if (reader.GetProccessedLine().empty()) {
            continue;
        }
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
            if (!instrument) {

                std::cerr << "not existing instrument " << word << " line " << line << '\n';
                return false; 
            }

            int pitch = PitchToIndex(reader.GetNextWord());
            int duration = std::stoi(reader.GetNextWord());

            int velocity = std::stoi(reader.GetNextWord());
            pattern->AddNote(Note(unit, instrument, pitch, duration, velocity));
        }
    }
    return true;
}

ConfigParser::ConfigParser(const std::string& name)
: name_(name)
{

}
    
ConfigParser::~ConfigParser() {
    for (auto it = patterns_.begin(); it != patterns_.end(); ++it) {
        delete it->second;
    }
    for (auto it = instruments_.begin(); it != instruments_.end(); ++it) {
        delete it->second;
    }
}

std::unordered_map<std::string, Pattern*> ConfigParser::GetPatterns() const {
    return patterns_;
}

int ConfigParser::GetBpm() const {
    return bpm_;
}

bool ConfigParser::Parse() {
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
            if (!ParseInstrument(file, name, type)) {
                std::cerr << "something went wrong in parsing\n";
                return 0;
            }
        }
        else if (word == "pattern") {
            std::string name = reader.GetNextWord();
            reader.GetNextWord();
            int resolution = std::stoi(reader.GetNextWord());
            if (!ParsePattern(file, name, resolution)) {
                std::cerr << "something went wrong in parsing\n";
                return 0;
            }
        }
    }
    std::cout << "successfully parsed\n";
    return 1;
}
