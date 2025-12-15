#pragma once

#include <algorithm>
#include <vector>
#include <string>
#include <utility>

#include "../note/note.h"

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