#pragma once

#include "Engine/Kit.h"

#include <array>
#include <vector>

namespace drumminator {

enum class Genre : int
{
    Metalcore = 0,
    Deathcore,
    Djent,
    NuMetal,
    Blackened,
    AltRock,
    HeavyRock,
    ProgMetal,
    ProgRock,
    Count
};

enum class Section : int
{
    Verse = 0,
    Chorus,
    Breakdown,
    Build,
    Transition,
    IntroOutro,
    Count
};

enum class Turnaround : int
{
    Off = 0,
    RepeatCue,
    TransitionCue,
    Auto,
    Count
};

enum class GridSnap : int
{
    Sixteenth = 0,
    Eighth,
    SixteenthTriplet,
    ThirtySecond,
    Count
};

enum class EditTool : int
{
    Pencil = 0,
    Erase,
    Velocity,
    Count
};

struct Hit
{
    int step = 0;       // 16th-note index
    int velocity = 100;
    bool ghost = false;
};

struct Lane
{
    Piece piece = Piece::Kick;
    std::vector<Hit> hits;
};

struct Pattern
{
    Genre genre = Genre::Metalcore;
    Section section = Section::Verse;
    int bars = 4;
    int stepsPerBar = 16;
    int numerator = 4;
    int denominator = 4;
    Turnaround turnaround = Turnaround::Auto;
    int fillBeats = 4; // 1-bar fill shown as 4 beats
    std::vector<Lane> lanes;
};

const char* genreName (Genre genre);
const char* sectionName (Section section);
const char* turnaroundName (Turnaround turnaround);
const char* gridSnapName (GridSnap snap);
int stepsPerBarForSnap (GridSnap snap, int numerator, int denominator);
void remapPatternSnap (Pattern& pattern, int newStepsPerBar);

Pattern makePreviewPattern (Genre genre, Section section, int bars, Turnaround turnaround);

} // namespace drumminator
