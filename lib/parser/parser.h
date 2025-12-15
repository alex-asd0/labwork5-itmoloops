#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "../effects/effects.h"
#include "../instruments/instruments.h"
#include "../note/note.h"
#include "../pattern/pattern.h"


class LineReader final {
private:
    std::string line_;
    char delim_;
    int pos_;

    bool IsHashtagNote(const std::string& line, int pos);
public:
    LineReader(const std::string& line, char delim=' ');

    std::string GetNextWord(char delim='\0');

    std::string GetProccessedLine() const;
};

class ConfigParser final {
private:
    std::string name_;
    std::unordered_map<std::string, Pattern*> patterns_;
    std::unordered_map<std::string, BaseInstrument*> instruments_;
    
    int bpm_;

    float PitchToInex(const std::string& pitch);

    bool ParseEffect(LineReader& reader, std::vector<BaseEffect*>& effects);

    std::pair<std::string, std::string> SplitByEq(const std::string& word);

    void SetEffects(const std::string& name, const std::vector<BaseEffect*>& effects);

    bool ParseInstrument(
        std::ifstream& file, const std::string& name, const std::string& type
    );

    bool ParsePattern(
        std::ifstream& file, const std::string& name, int resolution
    );
public:
    explicit ConfigParser(const std::string& name);
    
    ~ConfigParser();

    ConfigParser(const ConfigParser& other) = delete;

    std::unordered_map<std::string, Pattern*> GetPatterns() const;

    int GetBpm() const;

    ConfigParser& operator=(const ConfigParser& other) = delete;

    void Parse();
};
