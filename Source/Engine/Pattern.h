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
    ClassicRock,
    HardRock,
    StandardMetal,
    Solo,
    Count
};

enum class GrooveDensity : int
{
    Space = 0,
    Mid,
    Full,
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

enum class FillStyle : int
{
    Auto = 0,
    PeartCascade,
    LinearBurst,
    DoubleKickRamp,
    TripletSweep,
    OctobanRun,
    Count
};

constexpr int kLegacyPresetsPerSection = 3;
constexpr int kPresetsPerSection = 8;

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
    KitConfig kit = KitConfig::FourTom;
    int preset = 0;
    int bars = 4;
    int stepsPerBar = 16;
    int numerator = 4;
    int denominator = 4;
    Turnaround turnaround = Turnaround::Auto;
    FillStyle fillStyle = FillStyle::Auto;
    int fillBeats = 4;
    bool builtFill = false;
    GrooveDensity density = GrooveDensity::Full;
    int suggestedBpm = 148;
    std::vector<Lane> lanes;
};

struct GenerateRequest
{
    Genre genre = Genre::Metalcore;
    Section section = Section::Verse;
    KitConfig kit = KitConfig::FourTom;
    int preset = 0;
    int bars = 4;
    Turnaround turnaround = Turnaround::Auto;
    FillStyle fillStyle = FillStyle::Auto;
    int fillBeats = 4;
    GridSnap snap = GridSnap::Sixteenth;
};

const char* genreName (Genre genre);
const char* sectionName (Section section);
const char* turnaroundName (Turnaround turnaround);
const char* gridSnapName (GridSnap snap);
const char* fillStyleName (FillStyle style);
const char* presetName (Genre genre, Section section, int preset);
const char* densityName (GrooveDensity density);
GrooveDensity presetDensity (Genre genre, Section section, int preset);
int presetTempo (Genre genre, Section section, int preset);
bool isLegacyFactoryPreset (Genre genre, int preset);
int stepsPerBarForSnap (GridSnap snap, int numerator, int denominator);
void remapPatternSnap (Pattern& pattern, int newStepsPerBar);

Pattern generatePattern (const GenerateRequest& request);
Pattern makePreviewPattern (Genre genre, Section section, int bars, Turnaround turnaround);
int countHits (const Pattern& pattern);
bool patternHasPiece (const Pattern& pattern, Piece piece);

} // namespace drumminator
