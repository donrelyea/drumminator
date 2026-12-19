#include "Engine/Pattern.h"

#include <algorithm>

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
        case Genre::ProgRock:   return "Progressive Rock";
        case Genre::Count:      break;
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

namespace {

void addHit (Lane& lane, int step, int velocity, bool ghost = false)
{
    lane.hits.push_back ({ step, velocity, ghost });
}

Lane makeLane (Piece piece)
{
    Lane lane;
    lane.piece = piece;
    return lane;
}

void fillHats (Lane& hats, int steps, int baseVel, bool openOnAnd)
{
    for (int s = 0; s < steps; ++s)
    {
        const bool accent = (s % 4) == 0;
        const int vel = accent ? baseVel + 12 : baseVel - (s % 2 == 0 ? 4 : 14);
        addHit (hats, s, juce::jlimit (28, 127, vel), ! accent && (s % 2 == 1));
        juce::ignoreUnused (openOnAnd);
    }
}

} // namespace

Pattern makePreviewPattern (Genre genre, Section section, int bars, Turnaround turnaround)
{
    Pattern p;
    p.genre = genre;
    p.section = section;
    p.bars = juce::jlimit (1, 8, bars);
    p.turnaround = turnaround;
    p.stepsPerBar = 16;
    p.numerator = 4;
    p.denominator = 4;

    if (genre == Genre::Djent || genre == Genre::ProgMetal)
    {
        p.numerator = 7;
        p.denominator = 8;
        p.stepsPerBar = 14;
    }
    else if (genre == Genre::ProgRock)
    {
        p.numerator = 5;
        p.denominator = 4;
        p.stepsPerBar = 20;
    }

    const int steps = p.bars * p.stepsPerBar;
    const int spb = p.stepsPerBar;

    auto kick  = makeLane (Piece::Kick);
    auto snare = makeLane (Piece::Snare);
    auto ghost = makeLane (Piece::Rim);
    auto hats  = makeLane (Piece::HiHat);
    auto ride  = makeLane (Piece::Ride);
    auto crash = makeLane (Piece::CrashL);
    auto tom1  = makeLane (Piece::Tom1);
    auto tom2  = makeLane (Piece::Tom2);
    auto fl1   = makeLane (Piece::Floor1);
    auto fl2   = makeLane (Piece::Floor2);
    auto china = makeLane (Piece::China);

    const bool chorus = section == Section::Chorus || section == Section::IntroOutro;
    const bool breakdown = section == Section::Breakdown;
    const bool build = section == Section::Build || section == Section::Transition;

    for (int bar = 0; bar < p.bars; ++bar)
    {
        const int o = bar * spb;
        const bool lastBar = bar == p.bars - 1;
        const bool fillBar = lastBar && turnaround != Turnaround::Off;

        if (breakdown)
        {
            addHit (kick, o + 0, 124);
            addHit (kick, o + 3, 118);
            addHit (kick, o + 6, 120);
            addHit (kick, o + 10, 122);
            addHit (snare, o + 8, 126);
            addHit (china, o + 0, 118);
            addHit (china, o + 8, 112);
            addHit (ghost, o + 4, 36, true);
            addHit (ghost, o + 12, 32, true);
        }
        else if (genre == Genre::Deathcore)
        {
            for (int s = 0; s < spb; s += 2)
                addHit (kick, o + s, 110 + (s % 4 == 0 ? 12 : 0));
            addHit (snare, o + 4, 124);
            addHit (snare, o + 12, 126);
            addHit (ghost, o + 7, 34, true);
            addHit (ghost, o + 15, 30, true);
            fillHats (hats, 0, 0, false);
            for (int s = 0; s < spb; ++s)
                addHit (hats, o + s, 70 + ((s % 2) == 0 ? 18 : 0));
        }
        else if (genre == Genre::Djent || genre == Genre::ProgMetal)
        {
            addHit (kick, o + 0, 122);
            addHit (kick, o + 3, 108);
            addHit (kick, o + 5, 116);
            addHit (kick, o + 8, 120);
            addHit (kick, o + 11, 110);
            addHit (snare, o + 4, 124);
            addHit (snare, o + 10, 122);
            addHit (ghost, o + 2, 38, true);
            addHit (ghost, o + 7, 32, true);
            addHit (ghost, o + 13, 36, true);
            for (int s = 0; s < spb; s += 2)
                addHit (ride, o + s, 78 + ((s % 4) == 0 ? 16 : 0));
            if (bar == 0)
                addHit (crash, o + 0, 120);
        }
        else if (genre == Genre::ProgRock)
        {
            addHit (kick, o + 0, 112);
            addHit (kick, o + 6, 104);
            addHit (kick, o + 10, 110);
            addHit (kick, o + 16, 108);
            addHit (snare, o + 8, 118);
            addHit (snare, o + 18, 116);
            addHit (ghost, o + 4, 40, true);
            addHit (ghost, o + 12, 36, true);
            for (int s = 0; s < spb; s += 2)
                addHit (hats, o + s, 74 + ((s % 4) == 0 ? 14 : 0));
            if (chorus)
                addHit (ride, o + 0, 96);
        }
        else if (genre == Genre::NuMetal || genre == Genre::HeavyRock || genre == Genre::AltRock)
        {
            addHit (kick, o + 0, 118);
            addHit (kick, o + 6, 108);
            addHit (kick, o + 8, 114);
            addHit (kick, o + 11, 102);
            addHit (snare, o + 4, 122);
            addHit (snare, o + 12, 124);
            addHit (ghost, o + 3, 34, true);
            addHit (ghost, o + 7, 30, true);
            addHit (ghost, o + 10, 36, true);
            addHit (ghost, o + 15, 28, true);
            const int hatStep = genre == Genre::AltRock ? 2 : 2;
            for (int s = 0; s < spb; s += hatStep)
                addHit (chorus ? ride : hats, o + s, 80 + ((s % 4) == 0 ? 16 : 0));
            if (bar == 0)
                addHit (crash, o + 0, 118);
        }
        else if (genre == Genre::Blackened)
        {
            for (int s = 0; s < spb; ++s)
                addHit (kick, o + s, 100 + ((s % 2) == 0 ? 10 : 0));
            addHit (snare, o + 4, 120);
            addHit (snare, o + 12, 122);
            for (int s = 0; s < spb; s += 2)
                addHit (ride, o + s, 86);
            if (bar == 0)
                addHit (crash, o + 0, 114);
        }
        else
        {
            // Metalcore verse / chorus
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
            {
                const int vel = (s % 4 == 0) ? 96 : (s % 2 == 0 ? 78 : 58);
                addHit (chorus ? ride : hats, o + s, vel, s % 2 == 1);
            }
            if (bar == 0)
                addHit (crash, o + 0, 122);
            if (chorus && (bar % 2 == 0))
                addHit (china, o + 0, 110);
        }

        if (build && ! fillBar)
        {
            const int ramp = 70 + bar * 12;
            addHit (snare, o + spb - 4, ramp);
            addHit (snare, o + spb - 2, ramp + 10);
            addHit (tom1, o + spb - 3, ramp + 6);
        }

        if (fillBar)
        {
            // Clear late-bar groove and write a 1-bar turnaround.
            auto stripFrom = [&] (Lane& lane, int fromStep)
            {
                lane.hits.erase (std::remove_if (lane.hits.begin(), lane.hits.end(),
                    [&] (const Hit& h) { return h.step >= fromStep; }), lane.hits.end());
            };
            const int fillStart = o + juce::jmax (0, spb - 16);
            stripFrom (kick, fillStart);
            stripFrom (snare, fillStart);
            stripFrom (ghost, fillStart);
            stripFrom (hats, fillStart);
            stripFrom (ride, fillStart);

            addHit (snare, fillStart + 0, 96);
            addHit (snare, fillStart + 2, 104);
            addHit (tom1,  fillStart + 4, 110);
            addHit (tom1,  fillStart + 6, 114);
            addHit (tom2,  fillStart + 8, 116);
            addHit (fl1,   fillStart + 10, 120);
            addHit (fl1,   fillStart + 11, 112);
            addHit (fl2,   fillStart + 12, 118);
            addHit (fl2,   fillStart + 13, 122);
            addHit (kick,  fillStart + 0, 120);
            addHit (kick,  fillStart + 8, 118);
            addHit (kick,  fillStart + 14, 124);
            addHit (crash, juce::jmin (steps - 1, (bar + 1) * spb - 1), 127);
            if (turnaround == Turnaround::TransitionCue || turnaround == Turnaround::Auto)
                addHit (china, fillStart + 12, 108);
        }
    }

    juce::ignoreUnused (steps);

    p.lanes = { kick, snare, ghost, hats, ride, crash, tom1, tom2, fl1, fl2, china };
    return p;
}

} // namespace drumminator
