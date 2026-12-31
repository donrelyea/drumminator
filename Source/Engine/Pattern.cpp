#include "Engine/Pattern.h"
#include "Engine/FactoryGrooves.h"

#include <algorithm>
#include <cmath>

namespace drumminator {

const char* genreName (Genre genre)
{
    switch (genre)
    {
        case Genre::Metalcore:  return "Metalcore";
        case Genre::Deathcore:  return "Deathcore";
        case Genre::Djent:      return "Djent";
        case Genre::NuMetal:    return "Nu-Metal / Alt Metal";
        case Genre::Blackened:  return "Blackened / Atmospheric";
        case Genre::AltRock:    return "Modern Alt Rock";
        case Genre::HeavyRock:  return "Heavy Rock";
        case Genre::ProgMetal:  return "Progressive Metal";
        case Genre::ProgRock:      return "Progressive Rock";
        case Genre::ClassicRock:   return "Classic Rock";
        case Genre::HardRock:      return "Hard Rock";
        case Genre::StandardMetal: return "Standard Metal";
        case Genre::Solo:          return "Solo";
        case Genre::Count:         break;
    }
    return "Metalcore";
}

const char* sectionName (Section section)
{
    switch (section)
    {
        case Section::Verse:      return "Verse";
        case Section::Chorus:     return "Chorus";
        case Section::Breakdown:  return "Breakdown / Bridge";
        case Section::Build:      return "Build";
        case Section::Transition: return "Transition";
        case Section::IntroOutro: return "Intro / Outro";
        case Section::Count:      break;
    }
    return "Verse";
}

const char* turnaroundName (Turnaround turnaround)
{
    switch (turnaround)
    {
        case Turnaround::Off:            return "Off";
        case Turnaround::RepeatCue:      return "Repeat Cue";
        case Turnaround::TransitionCue:  return "Transition Cue";
        case Turnaround::Auto:           return "Auto";
        case Turnaround::Count:          break;
    }
    return "Auto";
}

const char* gridSnapName (GridSnap snap)
{
    switch (snap)
    {
        case GridSnap::Sixteenth:         return "1/16";
        case GridSnap::Eighth:            return "1/8";
        case GridSnap::SixteenthTriplet:  return "1/16T";
        case GridSnap::ThirtySecond:      return "1/32";
        case GridSnap::Count:             break;
    }
    return "1/16";
}

const char* fillStyleName (FillStyle style)
{
    switch (style)
    {
        case FillStyle::Auto:            return "Auto Fill";
        case FillStyle::PeartCascade:    return "Peart Cascade";
        case FillStyle::LinearBurst:     return "Linear Burst";
        case FillStyle::DoubleKickRamp:  return "Double-Kick Ramp";
        case FillStyle::TripletSweep:    return "Triplet Sweep";
        case FillStyle::OctobanRun:      return "Octoban Run";
        case FillStyle::Count:           break;
    }
    return "Auto Fill";
}

const char* presetName (Genre genre, Section section, int preset)
{
    preset = juce::jlimit (0, kPresetsPerSection - 1, preset);
    if (! isLegacyFactoryPreset (genre, preset))
        return factoryPresetName (genre, section, preset);
    static const char* metalcore[6][3] = {
        { "Driving 8ths", "Syncopated Pocket", "Double-Kick Push" },
        { "Anthem Hats", "China Chorus", "Ride Lift" },
        { "Half-Time Crush", "Skip-Kick Pit", "Gong Stomp" },
        { "Snare Ladder", "Tom Climb", "Hat Swell" },
        { "Pickup Crash", "Cascade Cue", "Linear Handoff" },
        { "Open Intro", "Ride Outro", "Splash Tag" }
    };
    static const char* deathcore[6][3] = {
        { "Blast Lattice", "Gravity Blast", "Slam Pocket" },
        { "Bomb Chorus", "China Wall", "Ride Skank" },
        { "Slam Drop", "Half-Time Slam", "Kick Avalanche" },
        { "Blast Build", "Snare Roll", "Tom Barrage" },
        { "Pickup Blast", "Fill Handoff", "China Cut" },
        { "Drone Intro", "Blast Outro", "Silence Tag" }
    };
    static const char* djent[6][3] = {
        { "7/8 Chug", "Polymetric Pocket", "Kick Morse" },
        { "Odd Chorus", "Ride ostinato", "China Answer" },
        { "Half-Time Mesh", "Broken Floor", "Tom Morse" },
        { "Odd Build", "Kick Ramp", "Snare Cascade" },
        { "7/8 Handoff", "Linear Cue", "Bell Pickup" },
        { "Clean Intro", "Ride Outro", "Splash Odd" }
    };
    static const char* numetal[6][3] = {
        { "Bounce Pocket", "Ghost Shuffle", "Kick Skip" },
        { "Open Chorus", "Ride Bounce", "China Hook" },
        { "Half-Time Bounce", "Floor Drop", "Skip Slam" },
        { "Hat Build", "Snare Climb", "Tom Bounce" },
        { "Pickup Bounce", "Fill Cue", "Splash Handoff" },
        { "Clean Intro", "Ride Outro", "Ghost Tag" }
    };
    static const char* blackened[6][3] = {
        { "Tremolo Drive", "Blast Wash", "Ride Storm" },
        { "Epic Chorus", "China Wash", "Bell Ostinato" },
        { "Doom Drop", "Half-Time Wash", "Floor Drone" },
        { "Blast Build", "Cymbal Swell", "Tom Storm" },
        { "Wash Handoff", "Bell Cue", "China Cut" },
        { "Drone Intro", "Ride Outro", "Splash Wash" }
    };
    static const char* altrock[6][3] = {
        { "Driving 8ths", "Ghost Pocket", "Kick Skip" },
        { "Open Chorus", "Ride Lift", "Crash Hook" },
        { "Half-Time Bridge", "Floor Drop", "Skip Pocket" },
        { "Hat Build", "Snare Climb", "Tom Lift" },
        { "Pickup Fill", "Linear Cue", "Splash Handoff" },
        { "Clean Intro", "Ride Outro", "Ghost Tag" }
    };
    static const char* heavyrock[6][3] = {
        { "Straight 8ths", "Shuffle Pocket", "Kick Push" },
        { "Open Chorus", "Ride Anthem", "Crash Hook" },
        { "Half-Time Stomp", "Floor Drop", "Skip Slam" },
        { "Hat Build", "Snare Climb", "Tom Stomp" },
        { "Pickup Fill", "Linear Cue", "China Handoff" },
        { "Clean Intro", "Ride Outro", "Splash Tag" }
    };
    static const char* progmetal[6][3] = {
        { "5/4 Drive", "Linear Pocket", "Kick Morse" },
        { "Odd Chorus", "Bell Ostinato", "China Answer" },
        { "Half-Time Mesh", "Tom Morse", "Floor Cascade" },
        { "Odd Build", "Cascade Climb", "Snare Linear" },
        { "Peart Handoff", "Triplet Cue", "Bell Pickup" },
        { "Clean Intro", "Ride Outro", "Splash Odd" }
    };
    static const char* progrock[6][3] = {
        { "6/8 Drive", "Linear Pocket", "Ride ostinato" },
        { "Odd Chorus", "Bell ostinato", "China Answer" },
        { "Half-Time 6/8", "Tom ostinato", "Floor Cascade" },
        { "Odd Build", "Cascade Climb", "Snare Linear" },
        { "Peart Handoff", "Triplet Cue", "Bell Pickup" },
        { "Clean Intro", "Ride Outro", "Splash Odd" }
    };

    const int s = juce::jlimit (0, 5, static_cast<int> (section));
    switch (genre)
    {
        case Genre::Deathcore:  return deathcore[s][preset];
        case Genre::Djent:      return djent[s][preset];
        case Genre::NuMetal:    return numetal[s][preset];
        case Genre::Blackened:  return blackened[s][preset];
        case Genre::AltRock:    return altrock[s][preset];
        case Genre::HeavyRock:  return heavyrock[s][preset];
        case Genre::ProgMetal:  return progmetal[s][preset];
        case Genre::ProgRock:   return progrock[s][preset];
        case Genre::Metalcore:
        case Genre::Count:
        default:                return metalcore[s][preset];
    }
}

int stepsPerBarForSnap (GridSnap snap, int numerator, int denominator)
{
    const int quarters = juce::jmax (1, numerator * 4 / juce::jmax (1, denominator));
    switch (snap)
    {
        case GridSnap::Eighth:            return quarters * 2;
        case GridSnap::SixteenthTriplet:  return quarters * 6;
        case GridSnap::ThirtySecond:      return quarters * 8;
        case GridSnap::Sixteenth:
        case GridSnap::Count:
        default:                          return quarters * 4;
    }
}

void remapPatternSnap (Pattern& pattern, int newStepsPerBar)
{
    const int oldSteps = juce::jmax (1, pattern.stepsPerBar);
    newStepsPerBar = juce::jmax (1, newStepsPerBar);
    if (oldSteps == newStepsPerBar)
        return;

    for (auto& lane : pattern.lanes)
    {
        for (auto& hit : lane.hits)
            hit.step = juce::jlimit (0, pattern.bars * newStepsPerBar - 1,
                                     juce::roundToInt ((float) hit.step * (float) newStepsPerBar / (float) oldSteps));
    }
    pattern.stepsPerBar = newStepsPerBar;
}

int countHits (const Pattern& pattern)
{
    int n = 0;
    for (const auto& lane : pattern.lanes)
        n += (int) lane.hits.size();
    return n;
}

bool patternHasPiece (const Pattern& pattern, Piece piece)
{
    for (const auto& lane : pattern.lanes)
        if (lane.piece == piece && ! lane.hits.empty())
            return true;
    return false;
}

namespace {

void addHit (Lane& lane, int step, int velocity, bool ghost = false)
{
    if (step < 0)
        return;
    for (auto& hit : lane.hits)
    {
        if (hit.step == step)
        {
            hit.velocity = juce::jmax (hit.velocity, velocity);
            hit.ghost = hit.ghost && ghost;
            return;
        }
    }
    lane.hits.push_back ({ step, juce::jlimit (1, 127, velocity), ghost });
}

int laneIndex (Pattern& pattern, Piece piece)
{
    for (int i = 0; i < (int) pattern.lanes.size(); ++i)
        if (pattern.lanes[static_cast<size_t> (i)].piece == piece)
            return i;
    pattern.lanes.push_back ({ piece, {} });
    return (int) pattern.lanes.size() - 1;
}

Lane& laneFor (Pattern& pattern, Piece piece)
{
    return pattern.lanes[static_cast<size_t> (laneIndex (pattern, piece))];
}

void stripFrom (Lane& lane, int fromStep)
{
    lane.hits.erase (std::remove_if (lane.hits.begin(), lane.hits.end(),
                                     [fromStep] (const Hit& h) { return h.step >= fromStep; }),
                     lane.hits.end());
}

void meterFor (Genre genre, int& num, int& den, int& steps)
{
    num = 4;
    den = 4;
    steps = 16;
    if (genre == Genre::Djent)
    {
        num = 7;
        den = 8;
        steps = 14;
    }
    else if (genre == Genre::ProgMetal)
    {
        num = 5;
        den = 4;
        steps = 20;
    }
    else if (genre == Genre::ProgRock)
    {
        num = 6;
        den = 8;
        steps = 12;
    }
}

void writeGroove (Pattern& p)
{
    const int spb = p.stepsPerBar;
    const bool chorus = p.section == Section::Chorus || p.section == Section::IntroOutro;
    const bool breakdown = p.section == Section::Breakdown;
    const bool building = p.section == Section::Build || p.section == Section::Transition;
    for (auto piece : visiblePieces (p.kit))
        laneFor (p, piece);
    auto& kick = laneFor (p, Piece::Kick);
    auto& snare = laneFor (p, Piece::Snare);
    auto& ghost = laneFor (p, Piece::Rim);
    auto& hats = laneFor (p, Piece::HiHat);
    auto& ride = laneFor (p, Piece::Ride);
    auto& crash = laneFor (p, Piece::CrashL);
    auto& china = laneFor (p, Piece::China);
    auto& pedal = laneFor (p, Piece::Pedal);

    for (int bar = 0; bar < p.bars; ++bar)
    {
        const int o = bar * spb;
        if (breakdown)
        {
            addHit (kick, o + 0, 124);
            addHit (kick, o + juce::jmax (2, spb / 4), 116);
            addHit (kick, o + spb / 2, 120);
            addHit (snare, o + spb / 2, 126);
            addHit (china, o + 0, 118);
            addHit (china, o + spb / 2, 110);
            addHit (ghost, o + spb / 4, 34, true);
            addHit (ghost, o + (3 * spb) / 4, 30, true);
            if (p.kit == KitConfig::Maximalist)
                addHit (laneFor (p, Piece::Gong), o + 0, 108);
            continue;
        }

        if (p.genre == Genre::Deathcore || p.genre == Genre::Blackened)
        {
            const int kickStep = p.genre == Genre::Blackened ? 1 : 2;
            for (int s = 0; s < spb; s += kickStep)
                addHit (kick, o + s, 108 + ((s % 4) == 0 ? 14 : 0));
            addHit (snare, o + spb / 4, 124);
            addHit (snare, o + (3 * spb) / 4, 126);
            addHit (ghost, o + spb / 4 + 2, 32, true);
            for (int s = 0; s < spb; ++s)
                addHit (p.genre == Genre::Blackened ? ride : hats, o + s, 68 + ((s % 2) == 0 ? 18 : 0), s % 2 == 1);
        }
        else if (p.genre == Genre::Djent || p.genre == Genre::ProgMetal || p.genre == Genre::ProgRock)
        {
            addHit (kick, o + 0, 122);
            addHit (kick, o + 3, 108);
            addHit (kick, o + juce::jmin (spb - 1, 5), 116);
            addHit (kick, o + juce::jmin (spb - 1, 8), 120);
            addHit (kick, o + juce::jmin (spb - 1, 11), 110);
            addHit (snare, o + juce::jmin (spb - 1, spb / 3), 124);
            addHit (snare, o + juce::jmin (spb - 1, (2 * spb) / 3), 122);
            addHit (ghost, o + 2, 38, true);
            addHit (ghost, o + juce::jmin (spb - 1, 7), 32, true);
            addHit (ghost, o + juce::jmin (spb - 1, spb - 1), 34, true);
            for (int s = 0; s < spb; s += 2)
                addHit (ride, o + s, 78 + ((s % 4) == 0 ? 16 : 0));
            if (p.kit != KitConfig::FourTom && bar % 2 == 1)
            {
                const auto toms = tomPieces (p.kit);
                for (int i = 0; i < (int) toms.size(); ++i)
                    addHit (laneFor (p, toms[static_cast<size_t> (i)]), o + juce::jmin (spb - 1, 4 + i), 96 + i * 3);
            }
        }
        else if (p.genre == Genre::NuMetal || p.genre == Genre::HeavyRock || p.genre == Genre::AltRock)
        {
            addHit (kick, o + 0, 118);
            addHit (kick, o + juce::jmin (spb - 1, 6), 108);
            addHit (kick, o + spb / 2, 114);
            addHit (kick, o + juce::jmin (spb - 1, spb / 2 + 3), 102);
            addHit (snare, o + spb / 4, 122);
            addHit (snare, o + (3 * spb) / 4, 124);
            addHit (ghost, o + 3, 34, true);
            addHit (ghost, o + 7, 30, true);
            addHit (ghost, o + 10, 36, true);
            addHit (ghost, o + juce::jmin (spb - 1, 15), 28, true);
            for (int s = 0; s < spb; s += 2)
                addHit (chorus ? ride : hats, o + s, 80 + ((s % 4) == 0 ? 16 : 0));
            addHit (pedal, o + spb / 4, 70);
            addHit (pedal, o + (3 * spb) / 4, 68);
        }
        else
        {
            addHit (kick, o + 0, 124);
            addHit (kick, o + 2, 112);
            addHit (kick, o + 3, 108);
            addHit (kick, o + 6, 116);
            addHit (kick, o + 8, 122);
            addHit (kick, o + 10, 110);
            addHit (kick, o + 11, 106);
            addHit (kick, o + 14, 118);
            addHit (snare, o + 4, 126);
            addHit (snare, o + 12, 127);
            addHit (ghost, o + 2, 38, true);
            addHit (ghost, o + 5, 32, true);
            addHit (ghost, o + 7, 36, true);
            addHit (ghost, o + 9, 30, true);
            addHit (ghost, o + 13, 34, true);
            addHit (ghost, o + 15, 28, true);
            for (int s = 0; s < spb; ++s)
                addHit (chorus ? ride : hats, o + s, (s % 4 == 0) ? 96 : (s % 2 == 0 ? 78 : 58), s % 2 == 1);
            if (chorus && (bar % 2 == 0))
                addHit (china, o + 0, 110);
        }

        if (p.preset == 1)
        {
            addHit (kick, o + juce::jmin (spb - 1, 5), 104);
            addHit (ghost, o + juce::jmin (spb - 1, 6), 34, true);
            addHit (laneFor (p, Piece::Bell), o + 0, 88);
            if (bar % 2 == 1)
                addHit (laneFor (p, Piece::Splash), o + spb / 2, 92);
        }
        else if (p.preset == 2)
        {
            addHit (kick, o + 1, 110);
            addHit (kick, o + juce::jmin (spb - 1, 7), 114);
            addHit (kick, o + juce::jmin (spb - 1, 9), 108);
            addHit (kick, o + juce::jmin (spb - 1, 13), 116);
            if (p.section != Section::Breakdown)
                addHit (china, o + juce::jmin (spb - 1, spb / 2), 100);
        }

        if (bar == 0)
            addHit (crash, o + 0, 122);

        if (building)
        {
            const int ramp = 72 + bar * 10;
            addHit (snare, o + juce::jmax (0, spb - 4), ramp);
            addHit (snare, o + juce::jmax (0, spb - 2), ramp + 10);
        }

        if (p.kit == KitConfig::Maximalist && chorus && bar == 0)
            addHit (laneFor (p, Piece::Octoban), o + spb / 2, 100);
    }
}

FillStyle resolvedFillStyle (const Pattern& p)
{
    if (p.fillStyle != FillStyle::Auto)
        return p.fillStyle;
    if (p.genre == Genre::ProgRock || p.genre == Genre::ProgMetal || p.genre == Genre::Djent)
        return FillStyle::PeartCascade;
    if (p.kit == KitConfig::Maximalist)
        return FillStyle::OctobanRun;
    if (p.genre == Genre::Deathcore || p.genre == Genre::Metalcore)
        return FillStyle::DoubleKickRamp;
    return FillStyle::LinearBurst;
}

void resolveDownbeat (Pattern& p, int startStep, int fillSteps, bool transitionCue)
{
    const int last = juce::jmax (0, startStep + fillSteps - 1);
    addHit (laneFor (p, Piece::CrashL), juce::jmin (p.bars * p.stepsPerBar - 1, last), 127);
    addHit (laneFor (p, Piece::Kick), last, 124);
    if (transitionCue)
        addHit (laneFor (p, Piece::China), juce::jmax (startStep, last - 1), 112);
    if (p.numerator != 4 || p.denominator != 4)
        addHit (laneFor (p, Piece::Bell), juce::jmax (startStep, last - 2), 100);
}

void writeFill (Pattern& p, int startStep, int fillSteps, bool transitionCue)
{
    auto toms = tomPieces (p.kit);
    for (auto piece : visiblePieces (p.kit))
        laneFor (p, piece);
    auto& kick = laneFor (p, Piece::Kick);
    auto& snare = laneFor (p, Piece::Snare);
    auto& bell = laneFor (p, Piece::Bell);
    auto& splash = laneFor (p, Piece::Splash);

    for (auto& lane : p.lanes)
        stripFrom (lane, startStep);

    const int n = juce::jmax (1, fillSteps);
    const auto style = resolvedFillStyle (p);

    if (style == FillStyle::PeartCascade || style == FillStyle::TripletSweep)
    {
        const int group = style == FillStyle::TripletSweep ? 3 : 4;
        for (int i = 0; i < n; ++i)
        {
            const int step = startStep + i;
            const int vel = 88 + (i * 34) / n;
            const int tomIndex = (int) toms.size() - 1 - ((i / juce::jmax (1, n / juce::jmax (1, (int) toms.size()))) % juce::jmax (1, (int) toms.size()));
            const int zig = (i % (group * 2) < group) ? tomIndex : juce::jmax (0, tomIndex - 1);
            if (i % group == group - 1)
                addHit (snare, step, vel + 6);
            else
                addHit (laneFor (p, toms[static_cast<size_t> (juce::jlimit (0, (int) toms.size() - 1, zig))]), step, vel);
            if (i % 6 == 0)
                addHit (kick, step, 108);
            if (i % 8 == 4)
                addHit (bell, step, 96);
        }
    }
    else if (style == FillStyle::LinearBurst)
    {
        for (int i = 0; i < n; ++i)
        {
            const int step = startStep + i;
            const int vel = 90 + (i * 30) / n;
            const int voice = i % 3;
            if (voice == 0)
                addHit (snare, step, vel);
            else if (voice == 1)
                addHit (laneFor (p, toms[static_cast<size_t> ((i / 3) % juce::jmax (1, (int) toms.size()))]), step, vel);
            else
                addHit (kick, step, vel);
            if (i == n / 2)
                addHit (splash, step, 94);
        }
    }
    else if (style == FillStyle::DoubleKickRamp)
    {
        for (int i = 0; i < n; ++i)
        {
            const int step = startStep + i;
            addHit (kick, step, 100 + (i * 24) / n);
            if (i % 2 == 0)
                addHit (snare, step, 96 + (i * 20) / n);
            if (i > n / 2)
                addHit (laneFor (p, toms[static_cast<size_t> ((i - n / 2) % juce::jmax (1, (int) toms.size()))]), step, 108);
        }
    }
    else // OctobanRun
    {
        if (p.kit == KitConfig::Maximalist)
            addHit (laneFor (p, Piece::Octoban), startStep, 110);
        for (int i = 0; i < n; ++i)
        {
            const int step = startStep + i;
            const int vel = 92 + (i * 30) / n;
            if (i < 2 && p.kit != KitConfig::FourTom)
                addHit (laneFor (p, Piece::Tom0), step, vel);
            else
                addHit (laneFor (p, toms[static_cast<size_t> (juce::jmin ((int) toms.size() - 1, i * (int) toms.size() / n))]), step, vel);
            if (i % 3 == 2)
                addHit (kick, step, 112);
        }
        if (p.kit == KitConfig::Maximalist)
            addHit (laneFor (p, Piece::Gong), startStep + n - 1, 118);
    }

    resolveDownbeat (p, startStep, fillSteps, transitionCue);
}

void applyBuildToFill (Pattern& p)
{
    const int windowSteps = p.bars * p.stepsPerBar;
    const int fillSteps = juce::jmax (1, p.fillBeats * p.stepsPerBar / juce::jmax (1, p.numerator));
    if (! (p.bars == 2 || p.bars == 4))
        return;
    if (fillSteps >= windowSteps)
        return;
    if (p.section != Section::Transition && p.section != Section::Build && p.turnaround == Turnaround::Off)
        return;

    p.builtFill = true;
    const int buildEnd = windowSteps - fillSteps;
    for (auto piece : visiblePieces (p.kit))
        laneFor (p, piece);
    auto& snare = laneFor (p, Piece::Snare);
    auto& kick = laneFor (p, Piece::Kick);
    auto& hats = laneFor (p, Piece::HiHat);
    const auto toms = tomPieces (p.kit);

    for (int s = 0; s < buildEnd; ++s)
    {
        const float t = (float) s / (float) juce::jmax (1, buildEnd - 1);
        const int vel = 48 + juce::roundToInt (t * 70.f);
        if (s % 2 == 0)
            addHit (snare, s, vel, vel < 70);
        if (s % 4 == 0)
            addHit (kick, s, 90 + juce::roundToInt (t * 30.f));
        if (s % 2 == 1)
            addHit (hats, s, 60 + juce::roundToInt (t * 40.f));
        if (s > buildEnd / 2 && ! toms.empty())
            addHit (laneFor (p, toms[static_cast<size_t> (s % (int) toms.size())]), s, vel);
    }

    writeFill (p, buildEnd, fillSteps, p.turnaround != Turnaround::RepeatCue);
}

void applyTurnaround (Pattern& p)
{
    if (p.turnaround == Turnaround::Off)
        return;
    if (p.section != Section::Verse && p.section != Section::Chorus && p.section != Section::IntroOutro)
        return;
    if (p.builtFill)
        return;

    const int cueSteps = p.turnaround == Turnaround::RepeatCue ? juce::jmax (2, p.stepsPerBar / 4)
                                                              : juce::jmax (4, p.stepsPerBar / 2);
    const int start = p.bars * p.stepsPerBar - cueSteps;
    writeFill (p, start, cueSteps, p.turnaround != Turnaround::RepeatCue);
}

} // namespace

Pattern generatePattern (const GenerateRequest& request)
{
    Pattern p;
    p.genre = request.genre;
    p.section = request.section;
    p.kit = request.kit;
    p.preset = juce::jlimit (0, kPresetsPerSection - 1, request.preset);
    p.bars = juce::jlimit (1, 8, request.bars);
    p.turnaround = request.turnaround;
    p.fillStyle = request.fillStyle;
    p.fillBeats = request.fillBeats;
    meterFor (p.genre, p.numerator, p.denominator, p.stepsPerBar);

    const bool legacy = isLegacyFactoryPreset (p.genre, p.preset);
    if (legacy)
        writeGroove (p);
    else
        writeFactoryGroove (p);

    p.density = presetDensity (p.genre, p.section, p.preset);
    p.suggestedBpm = presetTempo (p.genre, p.section, p.preset);

    const bool transitionWindow = (p.bars == 2 || p.bars == 4)
        && (p.section == Section::Transition || p.section == Section::Build);
    const bool solo = p.genre == Genre::Solo;
    const bool space = p.density == GrooveDensity::Space;
    if (solo)
    {
        // Solos already contain their own arrangement and finale.
    }
    else if (legacy)
    {
        if (transitionWindow)
            applyBuildToFill (p);
        else
            applyTurnaround (p);
    }
    else if (transitionWindow)
        applyBuildToFill (p);
    else if (! space)
        applyTurnaround (p);

    const int nativeSteps = p.stepsPerBar;
    const int snapped = stepsPerBarForSnap (request.snap, p.numerator, p.denominator);
    if (! (nativeSteps == 24 && request.snap == GridSnap::Sixteenth))
        remapPatternSnap (p, snapped);
    return p;
}

Pattern makePreviewPattern (Genre genre, Section section, int bars, Turnaround turnaround)
{
    GenerateRequest req;
    req.genre = genre;
    req.section = section;
    req.bars = bars;
    req.turnaround = turnaround;
    return generatePattern (req);
}

} // namespace drumminator
