#include "Engine/FactoryGrooves.h"

#include <algorithm>

namespace drumminator {

bool isLegacyGenre (Genre genre)
{
    return genre >= Genre::Metalcore && genre <= Genre::ProgRock;
}

bool isLegacyFactoryPreset (Genre genre, int preset)
{
    return isLegacyGenre (genre) && preset >= 0 && preset < kLegacyPresetsPerSection;
}

const char* densityName (GrooveDensity density)
{
    switch (density)
    {
        case GrooveDensity::Space: return "Space";
        case GrooveDensity::Mid:   return "Mid";
        case GrooveDensity::Full:  return "Full";
        case GrooveDensity::Count: break;
    }
    return "Full";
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

int humanVel (int base, int bar, int step, int salt, int spread = 3)
{
    const int wobble = ((bar * 19 + step * 11 + salt * 5) % (spread * 2 + 1)) - spread;
    return juce::jlimit (1, 127, base + wobble);
}

void ensureLanes (Pattern& p)
{
    for (auto piece : visiblePieces (p.kit))
        laneFor (p, piece);
}

Piece tomAt (const Pattern& p, int index)
{
    const auto toms = tomPieces (p.kit);
    if (toms.empty())
        return Piece::Floor1;
    const int n = (int) toms.size();
    return toms[static_cast<size_t> ((index % n + n) % n)];
}

void hatsQuarters (Pattern& p, int bar, int vel, int salt)
{
    auto& hats = laneFor (p, Piece::HiHat);
    const int o = bar * p.stepsPerBar;
    const int q = juce::jmax (1, p.stepsPerBar / 4);
    for (int b = 0; b < 4; ++b)
        addHit (hats, o + b * q, humanVel (vel + (b == 0 ? 8 : 0), bar, b, salt));
}

void hatsEighths (Pattern& p, int bar, int vel, int salt, bool accentQuarters = true)
{
    auto& hats = laneFor (p, Piece::HiHat);
    const int o = bar * p.stepsPerBar;
    const int e = juce::jmax (1, p.stepsPerBar / 8);
    for (int i = 0; i < 8; ++i)
    {
        const bool quarter = (i % 2) == 0;
        addHit (hats, o + i * e, humanVel (vel + (accentQuarters && quarter ? 10 : -6), bar, i, salt), ! quarter);
    }
}

void hatsSixteenths (Pattern& p, int bar, int vel, int salt)
{
    auto& hats = laneFor (p, Piece::HiHat);
    const int o = bar * p.stepsPerBar;
    for (int s = 0; s < p.stepsPerBar; ++s)
        addHit (hats, o + s, humanVel (vel + ((s % 4) == 0 ? 14 : ((s % 2) == 0 ? 4 : -10)), bar, s, salt), (s % 2) == 1);
}

void rideQuarters (Pattern& p, int bar, int vel, int salt)
{
    auto& ride = laneFor (p, Piece::Ride);
    const int o = bar * p.stepsPerBar;
    const int q = juce::jmax (1, p.stepsPerBar / 4);
    for (int b = 0; b < 4; ++b)
        addHit (ride, o + b * q, humanVel (vel + (b == 0 ? 8 : 0), bar, b, salt));
}

void rideEighths (Pattern& p, int bar, int vel, int salt)
{
    auto& ride = laneFor (p, Piece::Ride);
    const int o = bar * p.stepsPerBar;
    const int e = juce::jmax (1, p.stepsPerBar / 8);
    for (int i = 0; i < 8; ++i)
        addHit (ride, o + i * e, humanVel (vel + ((i % 2) == 0 ? 10 : -4), bar, i, salt));
}

void backbeat (Pattern& p, int bar, int vel, int salt)
{
    auto& snare = laneFor (p, Piece::Snare);
    const int o = bar * p.stepsPerBar;
    const int q = juce::jmax (1, p.stepsPerBar / 4);
    addHit (snare, o + q, humanVel (vel, bar, 1, salt));
    addHit (snare, o + 3 * q, humanVel (vel + 2, bar, 3, salt));
}

void halfTimeSnare (Pattern& p, int bar, int vel, int salt)
{
    addHit (laneFor (p, Piece::Snare), bar * p.stepsPerBar + p.stepsPerBar / 2, humanVel (vel, bar, 2, salt));
}

void pedalBackbeat (Pattern& p, int bar)
{
    const int o = bar * p.stepsPerBar;
    const int q = juce::jmax (1, p.stepsPerBar / 4);
    addHit (laneFor (p, Piece::Pedal), o + q, 68);
    addHit (laneFor (p, Piece::Pedal), o + 3 * q, 66);
}

void crashDownbeat (Pattern& p, int bar, int vel)
{
    addHit (laneFor (p, Piece::CrashL), bar * p.stepsPerBar, vel);
}

void chorusColour (Pattern& p, int bar, GrooveDensity density)
{
    if (p.section != Section::Chorus && p.section != Section::IntroOutro)
        return;
    if (bar == 0)
        crashDownbeat (p, 0, density == GrooveDensity::Space ? 108 : 120);
    if (density == GrooveDensity::Full && bar % 2 == 1)
        addHit (laneFor (p, Piece::CrashR), bar * p.stepsPerBar + p.stepsPerBar / 2, 104);
}

void writeSpaceCompanion (Pattern& p)
{
    ensureLanes (p);
    auto& kick = laneFor (p, Piece::Kick);
    auto& snare = laneFor (p, Piece::Snare);
    const int q = juce::jmax (1, p.stepsPerBar / 4);

    for (int bar = 0; bar < p.bars; ++bar)
    {
        const int o = bar * p.stepsPerBar;
        switch (p.preset)
        {
            case 3: // Space Kick-Snare
                addHit (kick, o + 0, humanVel (116, bar, 0, 3));
                addHit (kick, o + 2 * q, humanVel (110, bar, 2, 3));
                backbeat (p, bar, 120, 3);
                break;
            case 4: // Space Hat Quarters
                addHit (kick, o + 0, humanVel (114, bar, 0, 4));
                addHit (kick, o + 2 * q, humanVel (108, bar, 2, 4));
                backbeat (p, bar, 118, 4);
                hatsQuarters (p, bar, 70, 4);
                pedalBackbeat (p, bar);
                break;
            case 5: // Space Ride Verse
                addHit (kick, o + 0, humanVel (114, bar, 0, 5));
                if (bar % 2 == 1)
                    addHit (kick, o + 2 * q + q / 2, humanVel (100, bar, 5, 5));
                backbeat (p, bar, 118, 5);
                rideQuarters (p, bar, 74, 5);
                break;
            case 6: // Space Half-Time
                addHit (kick, o + 0, humanVel (118, bar, 0, 6));
                addHit (kick, o + 2 * q, humanVel (108, bar, 2, 6));
                halfTimeSnare (p, bar, 122, 6);
                hatsQuarters (p, bar, 64, 6);
                break;
            default: // Space Two-Beat
                addHit (kick, o + 0, humanVel (116, bar, 0, 7));
                halfTimeSnare (p, bar, 120, 7);
                if (bar == 0)
                    crashDownbeat (p, 0, 104);
                break;
        }

        if (p.section == Section::Chorus && p.preset != 7 && bar == 0)
            crashDownbeat (p, 0, 110);
        if (p.section == Section::Breakdown)
        {
            addHit (snare, o + 2 * q, humanVel (120, bar, 2, 8));
        }
    }
}

void writeClassicRock (Pattern& p)
{
    ensureLanes (p);
    auto& kick = laneFor (p, Piece::Kick);
    auto& ghost = laneFor (p, Piece::Rim);
    const int q = juce::jmax (1, p.stepsPerBar / 4);
    const int e = juce::jmax (1, p.stepsPerBar / 8);
    const auto density = presetDensity (p.genre, p.section, p.preset);

    if (p.preset == 4 || p.preset == 5)
        p.stepsPerBar = 24;

    const int spb = p.stepsPerBar;
    const int beat = juce::jmax (1, spb / 4);

    for (int bar = 0; bar < p.bars; ++bar)
    {
        const int o = bar * spb;
        switch (p.preset)
        {
            case 0: // Straight 8ths Full
                addHit (kick, o + 0, humanVel (118, bar, 0, 10));
                addHit (kick, o + 4, humanVel (104, bar, 4, 10));
                addHit (kick, o + 8, humanVel (114, bar, 8, 10));
                addHit (kick, o + 10, humanVel (102, bar, 10, 10));
                backbeat (p, bar, 122, 10);
                addHit (ghost, o + 6, 34, true);
                addHit (ghost, o + 14, 30, true);
                hatsEighths (p, bar, 78, 10);
                pedalBackbeat (p, bar);
                break;
            case 1: // Straight 8ths Space
                addHit (kick, o + 0, humanVel (116, bar, 0, 11));
                addHit (kick, o + 8, humanVel (110, bar, 8, 11));
                backbeat (p, bar, 120, 11);
                hatsQuarters (p, bar, 68, 11);
                break;
            case 2: // Four Floor Full
                for (int b = 0; b < 4; ++b)
                    addHit (kick, o + b * q, humanVel (116 - b, bar, b, 12));
                backbeat (p, bar, 122, 12);
                hatsEighths (p, bar, 76, 12);
                pedalBackbeat (p, bar);
                break;
            case 3: // Four Floor Space
                for (int b = 0; b < 4; ++b)
                    addHit (kick, o + b * q, humanVel (114, bar, b, 13));
                backbeat (p, bar, 118, 13);
                rideQuarters (p, bar, 70, 13);
                break;
            case 4: // Shuffle Pocket Mid
                addHit (kick, o + 0, humanVel (116, bar, 0, 14));
                addHit (kick, o + 2 * beat, humanVel (112, bar, 2, 14));
                addHit (kick, o + 3 * beat + 4, humanVel (100, bar, 3, 14));
                addHit (laneFor (p, Piece::Snare), o + beat, humanVel (120, bar, 1, 14));
                addHit (laneFor (p, Piece::Snare), o + 3 * beat, humanVel (122, bar, 3, 14));
                addHit (ghost, o + beat + 4, 32, true);
                for (int b = 0; b < 4; ++b)
                {
                    addHit (laneFor (p, Piece::HiHat), o + b * beat, humanVel (82, bar, b, 14));
                    addHit (laneFor (p, Piece::HiHat), o + b * beat + 4, humanVel (64, bar, b + 4, 14), true);
                }
                break;
            case 5: // Shuffle Space
                addHit (kick, o + 0, humanVel (114, bar, 0, 15));
                addHit (kick, o + 2 * beat, humanVel (108, bar, 2, 15));
                addHit (laneFor (p, Piece::Snare), o + beat, humanVel (118, bar, 1, 15));
                addHit (laneFor (p, Piece::Snare), o + 3 * beat, humanVel (120, bar, 3, 15));
                for (int b = 0; b < 4; ++b)
                    addHit (laneFor (p, Piece::Ride), o + b * beat, humanVel (72, bar, b, 15));
                break;
            case 6: // Ballad Ride Space
                addHit (kick, o + 0, humanVel (108, bar, 0, 16));
                if (bar % 2 == 1)
                    addHit (kick, o + 2 * q, humanVel (98, bar, 2, 16));
                halfTimeSnare (p, bar, 112, 16);
                rideQuarters (p, bar, 66, 16);
                addHit (ghost, o + q, 28, true);
                break;
            default: // Half-Time Mid
                addHit (kick, o + 0, humanVel (118, bar, 0, 17));
                addHit (kick, o + 6, humanVel (104, bar, 6, 17));
                addHit (kick, o + 8, humanVel (112, bar, 8, 17));
                halfTimeSnare (p, bar, 122, 17);
                hatsEighths (p, bar, 72, 17);
                addHit (ghost, o + 4, 32, true);
                break;
        }

        juce::ignoreUnused (e, density);
        chorusColour (p, bar, density);
        if (p.section == Section::Breakdown && p.preset < 6)
        {
            // Keep the selected groove identity, just leave a little more air.
        }
        if (bar == 0 && p.preset != 1 && p.preset != 3 && p.preset != 5 && p.preset != 6)
            crashDownbeat (p, 0, 116);
    }
}

void writeHardRock (Pattern& p)
{
    ensureLanes (p);
    auto& kick = laneFor (p, Piece::Kick);
    auto& ghost = laneFor (p, Piece::Rim);
    const int q = juce::jmax (1, p.stepsPerBar / 4);
    const auto density = presetDensity (p.genre, p.section, p.preset);

    for (int bar = 0; bar < p.bars; ++bar)
    {
        const int o = bar * p.stepsPerBar;
        switch (p.preset)
        {
            case 0: // Hard Rock Drive Full
                addHit (kick, o + 0, humanVel (120, bar, 0, 20));
                addHit (kick, o + 3, humanVel (106, bar, 3, 20));
                addHit (kick, o + 8, humanVel (116, bar, 8, 20));
                addHit (kick, o + 11, humanVel (104, bar, 11, 20));
                backbeat (p, bar, 124, 20);
                addHit (ghost, o + 6, 36, true);
                addHit (ghost, o + 14, 32, true);
                hatsEighths (p, bar, 82, 20);
                pedalBackbeat (p, bar);
                break;
            case 1: // Hard Rock Drive Space
                addHit (kick, o + 0, humanVel (118, bar, 0, 21));
                addHit (kick, o + 8, humanVel (112, bar, 8, 21));
                backbeat (p, bar, 122, 21);
                hatsQuarters (p, bar, 70, 21);
                break;
            case 2: // Punk 8ths Full
                addHit (kick, o + 0, humanVel (122, bar, 0, 22));
                addHit (kick, o + 8, humanVel (118, bar, 8, 22));
                addHit (kick, o + 10, humanVel (108, bar, 10, 22));
                backbeat (p, bar, 124, 22);
                hatsEighths (p, bar, 86, 22);
                break;
            case 3: // Punk 8ths Space
                addHit (kick, o + 0, humanVel (120, bar, 0, 23));
                addHit (kick, o + 8, humanVel (116, bar, 8, 23));
                backbeat (p, bar, 122, 23);
                hatsQuarters (p, bar, 78, 23);
                break;
            case 4: // Open Hat Chorus Full
                addHit (kick, o + 0, humanVel (118, bar, 0, 24));
                addHit (kick, o + 6, humanVel (106, bar, 6, 24));
                addHit (kick, o + 8, humanVel (114, bar, 8, 24));
                backbeat (p, bar, 123, 24);
                hatsEighths (p, bar, 80, 24);
                addHit (laneFor (p, Piece::HiHat), o + 14, 108);
                break;
            case 5: // Ride Anthem Mid
                addHit (kick, o + 0, humanVel (116, bar, 0, 25));
                addHit (kick, o + 8, humanVel (112, bar, 8, 25));
                addHit (kick, o + 10, humanVel (100, bar, 10, 25));
                backbeat (p, bar, 121, 25);
                rideEighths (p, bar, 78, 25);
                addHit (ghost, o + 7, 30, true);
                break;
            case 6: // Half-Time Stomp Mid
                addHit (kick, o + 0, humanVel (122, bar, 0, 26));
                addHit (kick, o + 4, humanVel (108, bar, 4, 26));
                addHit (kick, o + 8, humanVel (116, bar, 8, 26));
                halfTimeSnare (p, bar, 124, 26);
                hatsEighths (p, bar, 74, 26);
                addHit (ghost, o + 12, 32, true);
                break;
            default: // Half-Time Space
                addHit (kick, o + 0, humanVel (118, bar, 0, 27));
                addHit (kick, o + 8, humanVel (110, bar, 8, 27));
                halfTimeSnare (p, bar, 120, 27);
                rideQuarters (p, bar, 68, 27);
                break;
        }

        juce::ignoreUnused (q);
        chorusColour (p, bar, density);
        if (bar == 0 && density != GrooveDensity::Space)
            crashDownbeat (p, 0, 118);
    }
}

void writeStandardMetal (Pattern& p)
{
    ensureLanes (p);
    auto& kick = laneFor (p, Piece::Kick);
    auto& ghost = laneFor (p, Piece::Rim);
    const int q = juce::jmax (1, p.stepsPerBar / 4);
    const auto density = presetDensity (p.genre, p.section, p.preset);

    if (p.preset == 4)
        p.stepsPerBar = 24;

    const int spb = p.stepsPerBar;
    const int beat = juce::jmax (1, spb / 4);

    for (int bar = 0; bar < p.bars; ++bar)
    {
        const int o = bar * spb;
        switch (p.preset)
        {
            case 0: // Double 16ths Full
                for (int s = 0; s < spb; ++s)
                    addHit (kick, o + s, humanVel (108 + ((s % 4) == 0 ? 12 : 0), bar, s, 30));
                backbeat (p, bar, 124, 30);
                hatsEighths (p, bar, 76, 30);
                addHit (ghost, o + 6, 32, true);
                break;
            case 1: // Double 16ths Space
                for (int s = 0; s < spb; s += 2)
                    addHit (kick, o + s, humanVel (110 + ((s % 4) == 0 ? 8 : 0), bar, s, 31));
                addHit (kick, o + spb - 2, humanVel (112, bar, 14, 31));
                addHit (kick, o + spb - 1, humanVel (114, bar, 15, 31));
                backbeat (p, bar, 120, 31);
                rideQuarters (p, bar, 70, 31);
                break;
            case 2: // Gallop Full
                for (int b = 0; b < 4; ++b)
                {
                    addHit (kick, o + b * 4, humanVel (120, bar, b, 32));
                    addHit (kick, o + b * 4 + 2, humanVel (108, bar, b + 4, 32));
                    addHit (kick, o + b * 4 + 3, humanVel (112, bar, b + 8, 32));
                }
                backbeat (p, bar, 124, 32);
                hatsEighths (p, bar, 78, 32);
                break;
            case 3: // Gallop Space
                for (int b = 0; b < 4; ++b)
                {
                    addHit (kick, o + b * 4, humanVel (116, bar, b, 33));
                    if (b == 1 || b == 3)
                    {
                        addHit (kick, o + b * 4 + 2, humanVel (104, bar, b + 4, 33));
                        addHit (kick, o + b * 4 + 3, humanVel (108, bar, b + 8, 33));
                    }
                }
                backbeat (p, bar, 120, 33);
                rideQuarters (p, bar, 72, 33);
                break;
            case 4: // Triplet Double Full
                for (int s = 0; s < spb; s += 2)
                    addHit (kick, o + s, humanVel (110 + ((s % beat) == 0 ? 10 : 0), bar, s, 34));
                addHit (laneFor (p, Piece::Snare), o + beat, humanVel (123, bar, 1, 34));
                addHit (laneFor (p, Piece::Snare), o + 3 * beat, humanVel (125, bar, 3, 34));
                for (int b = 0; b < 4; ++b)
                    addHit (laneFor (p, Piece::Ride), o + b * beat, humanVel (76, bar, b, 34));
                break;
            case 5: // Thrash Skank Full
                for (int s = 0; s < spb; s += 2)
                    addHit (kick, o + s, humanVel (114 + ((s % 4) == 0 ? 8 : 0), bar, s, 35));
                backbeat (p, bar, 125, 35);
                hatsEighths (p, bar, 84, 35);
                if (bar % 2 == 0)
                    addHit (laneFor (p, Piece::China), o + 0, 108);
                break;
            case 6: // Breakdown Space
                addHit (kick, o + 0, humanVel (122, bar, 0, 36));
                addHit (kick, o + 3, humanVel (108, bar, 3, 36));
                addHit (kick, o + 8, humanVel (116, bar, 8, 36));
                halfTimeSnare (p, bar, 124, 36);
                addHit (laneFor (p, Piece::China), o + 0, 100);
                addHit (ghost, o + 4, 30, true);
                break;
            default: // Blast Drive Full
                for (int s = 0; s < spb; ++s)
                {
                    addHit (kick, o + s, humanVel (110 + ((s % 4) == 0 ? 10 : 0), bar, s, 37));
                    addHit (laneFor (p, Piece::Snare), o + s, humanVel (s % 2 == 0 ? 118 : 108, bar, s, 38), s % 2 == 1);
                }
                hatsSixteenths (p, bar, 70, 37);
                break;
        }

        juce::ignoreUnused (q);
        if (p.preset != 7)
            chorusColour (p, bar, density);
        if (bar == 0 && density != GrooveDensity::Space && p.preset != 5)
            crashDownbeat (p, 0, 118);
        if (p.section == Section::Breakdown && p.preset != 6 && p.preset != 7)
            addHit (laneFor (p, Piece::China), o + spb / 2, 96);
    }
}

void writeSolo (Pattern& p)
{
    ensureLanes (p);
    auto& kick = laneFor (p, Piece::Kick);
    auto& snare = laneFor (p, Piece::Snare);
    auto& crashL = laneFor (p, Piece::CrashL);
    auto& crashR = laneFor (p, Piece::CrashR);
    const auto toms = tomPieces (p.kit);
    const int nToms = juce::jmax (1, (int) toms.size());

    if (p.preset == 1)
        p.stepsPerBar = 24;

    const int spb = p.stepsPerBar;
    const int beat = juce::jmax (1, spb / 4);
    const int lastBar = juce::jmax (0, p.bars - 1);

    for (int bar = 0; bar < p.bars; ++bar)
    {
        const int o = bar * spb;
        const float arc = p.bars <= 1 ? 1.f : (float) bar / (float) lastBar;
        const int lift = juce::roundToInt (arc * 16.f);

        switch (p.preset)
        {
            case 0: // Kit March Full
                for (int b = 0; b < 4; ++b)
                {
                    addHit (kick, o + b * beat, humanVel (108 + lift, bar, b, 40, 5));
                    addHit (laneFor (p, tomAt (p, bar + b)), o + b * beat + beat / 2, humanVel (96 + lift, bar, b, 41, 5));
                    addHit (snare, o + b * beat + juce::jmax (1, beat / 4), humanVel (88 + lift, bar, b, 42, 4));
                }
                if (bar % 2 == 1)
                    addHit (crashL, o + 0, 110 + lift);
                break;
            case 1: // Triplet Tom Roll Full
                for (int s = 0; s < spb; ++s)
                {
                    const auto piece = (s % 3 == 2) ? Piece::Snare : tomAt (p, s / 2 + bar);
                    addHit (laneFor (p, piece), o + s, humanVel (84 + lift + (s % 6 == 0 ? 10 : 0), bar, s, 43, 6));
                    if (s % beat == 0)
                        addHit (kick, o + s, humanVel (104 + lift, bar, s, 44, 4));
                }
                if (bar == 0 || bar == lastBar)
                    addHit (crashR, o + 0, 114 + lift);
                break;
            case 2: // Floor Thunder Full
                addHit (kick, o + 0, humanVel (118 + lift / 2, bar, 0, 45, 4));
                addHit (kick, o + 2 * beat, humanVel (112 + lift / 2, bar, 2, 45, 4));
                for (int s = 0; s < spb; s += 2)
                    addHit (laneFor (p, (s / 2) % 2 == 0 ? Piece::Floor1 : Piece::Floor2),
                            o + s, humanVel (100 + lift, bar, s, 46, 5));
                addHit (snare, o + beat, humanVel (108 + lift, bar, 1, 47, 4));
                if (bar % 2 == 0)
                    addHit (crashL, o + 0, 108 + lift);
                break;
            case 3: // Crash Cascade Mid
                addHit (kick, o + 0, humanVel (112 + lift, bar, 0, 48, 4));
                addHit (snare, o + 2 * beat, humanVel (114 + lift, bar, 2, 48, 4));
                for (int b = 0; b < 4; ++b)
                    addHit (laneFor (p, tomAt (p, b + bar)), o + b * beat, humanVel (98 + lift, bar, b, 49, 5));
                addHit (crashL, o + 0, 112 + lift);
                addHit (crashR, o + 2 * beat, 104 + lift);
                if (bar % 2 == 1)
                    addHit (laneFor (p, Piece::Splash), o + 3 * beat, 96 + lift);
                break;
            case 4: // Building Dynamics Full
                if (arc < 0.25f)
                {
                    addHit (kick, o + 0, humanVel (86, bar, 0, 50, 4));
                    addHit (snare, o + beat, humanVel (78, bar, 1, 50, 4));
                    addHit (laneFor (p, tomAt (p, 0)), o + 3 * beat, humanVel (74, bar, 3, 50, 4));
                    rideQuarters (p, bar, 60, 50);
                }
                else if (arc < 0.55f)
                {
                    addHit (kick, o + 0, humanVel (104, bar, 0, 51, 4));
                    addHit (snare, o + beat, humanVel (100, bar, 1, 51, 4));
                    addHit (snare, o + 3 * beat, humanVel (104, bar, 3, 51, 4));
                    for (int b = 0; b < 4; ++b)
                        addHit (laneFor (p, tomAt (p, b)), o + b * beat + beat / 2, humanVel (90, bar, b, 51, 5));
                    hatsEighths (p, bar, 68, 51);
                }
                else if (arc < 0.8f)
                {
                    for (int s = 0; s < spb; s += 2)
                        addHit (laneFor (p, tomAt (p, s / 2)), o + s, humanVel (100 + lift, bar, s, 52, 5));
                    addHit (kick, o + 0, humanVel (114, bar, 0, 52, 4));
                    addHit (kick, o + 2 * beat, humanVel (110, bar, 2, 52, 4));
                    addHit (crashL, o + 0, 108);
                }
                else
                {
                    for (int s = 0; s < spb; ++s)
                        addHit (laneFor (p, (s % 2 == 0) ? tomAt (p, s) : Piece::Snare),
                                o + s, humanVel (108 + lift, bar, s, 53, 5));
                    addHit (kick, o + 0, 122);
                    addHit (crashL, o + 0, 124);
                    addHit (crashR, o + 2 * beat, 118);
                }
                break;
            case 5: // Loose Live Pocket Mid
                addHit (kick, o + 0, humanVel (110, bar, 0, 54, 6));
                if (bar % 2 == 0)
                    addHit (kick, o + 2 * beat + 2, humanVel (96, bar, 6, 54, 6));
                addHit (snare, o + beat, humanVel (108, bar, 1, 55, 6));
                addHit (snare, o + 3 * beat + 1, humanVel (72, bar, 7, 55, 5), true);
                addHit (laneFor (p, tomAt (p, bar)), o + 2 * beat, humanVel (94, bar, 2, 56, 6));
                addHit (laneFor (p, tomAt (p, bar + 2)), o + 3 * beat, humanVel (90, bar, 3, 56, 6));
                rideEighths (p, bar, 68, 54);
                if (bar == lastBar)
                    addHit (crashL, o + 0, 116);
                break;
            case 6: // Tom Circle Space
                addHit (kick, o + 0, humanVel (108, bar, 0, 57, 4));
                for (int b = 0; b < 4; ++b)
                    addHit (laneFor (p, tomAt (p, bar + b)), o + b * beat, humanVel (92 + b * 2, bar, b, 58, 5));
                if (bar % 2 == 1)
                    addHit (snare, o + 2 * beat, humanVel (100, bar, 2, 57, 4));
                if (bar == 0)
                    addHit (crashR, o + 0, 100);
                break;
            default: // Finale Roll Full
                for (int s = 0; s < spb; ++s)
                {
                    const int denser = bar >= lastBar - 1 ? 1 : 2;
                    if (s % denser != 0)
                        continue;
                    addHit (laneFor (p, tomAt (p, s + bar)), o + s, humanVel (92 + lift + s, bar, s, 59, 5));
                    if (s % beat == 0)
                        addHit (kick, o + s, humanVel (110 + lift, bar, s, 60, 4));
                }
                addHit (snare, o + 3 * beat, humanVel (116 + lift, bar, 3, 61, 4));
                if (bar == lastBar)
                {
                    addHit (crashL, o + 0, 126);
                    addHit (crashR, o + 2 * beat, 122);
                    addHit (kick, o + spb - 1, 124);
                    addHit (snare, o + spb - 1, 124);
                }
                else if (bar % 2 == 0)
                    addHit (crashL, o + 0, 112 + lift);
                break;
        }

        juce::ignoreUnused (nToms);
    }
}

} // namespace

const char* factoryPresetName (Genre genre, Section section, int preset)
{
    juce::ignoreUnused (section);
    preset = juce::jlimit (0, kPresetsPerSection - 1, preset);

    static const char* companions[5] = {
        "Space Kick-Snare", "Space Hat Quarters", "Space Ride Verse", "Space Half-Time", "Space Two-Beat"
    };
    static const char* classic[8] = {
        "Straight 8ths Full", "Straight 8ths Space", "Four Floor Full", "Four Floor Space",
        "Shuffle Pocket Mid", "Shuffle Space", "Ballad Ride Space", "Half-Time Mid"
    };
    static const char* hard[8] = {
        "Hard Rock Drive Full", "Hard Rock Drive Space", "Punk 8ths Full", "Punk 8ths Space",
        "Open Hat Chorus Full", "Ride Anthem Mid", "Half-Time Stomp Mid", "Half-Time Space"
    };
    static const char* metal[8] = {
        "Double 16ths Full", "Double 16ths Space", "Gallop Full", "Gallop Space",
        "Triplet Double Full", "Thrash Skank Full", "Breakdown Space", "Blast Drive Full"
    };
    static const char* solo[8] = {
        "Kit March Full", "Triplet Tom Roll Full", "Floor Thunder Full", "Crash Cascade Mid",
        "Building Dynamics Full", "Loose Live Pocket Mid", "Tom Circle Space", "Finale Roll Full"
    };

    if (isLegacyGenre (genre) && preset >= kLegacyPresetsPerSection)
        return companions[preset - kLegacyPresetsPerSection];
    if (genre == Genre::ClassicRock)
        return classic[preset];
    if (genre == Genre::HardRock)
        return hard[preset];
    if (genre == Genre::StandardMetal)
        return metal[preset];
    if (genre == Genre::Solo)
        return solo[preset];
    return classic[preset];
}

GrooveDensity presetDensity (Genre genre, Section section, int preset)
{
    juce::ignoreUnused (section);
    preset = juce::jlimit (0, kPresetsPerSection - 1, preset);

    if (isLegacyFactoryPreset (genre, preset))
        return preset == 0 ? GrooveDensity::Mid : GrooveDensity::Full;

    if (isLegacyGenre (genre))
        return GrooveDensity::Space;

    auto fromName = [] (const char* name) -> GrooveDensity
    {
        const juce::String text (name);
        if (text.contains ("Space"))
            return GrooveDensity::Space;
        if (text.contains ("Mid"))
            return GrooveDensity::Mid;
        return GrooveDensity::Full;
    };
    return fromName (factoryPresetName (genre, section, preset));
}

int presetTempo (Genre genre, Section section, int preset)
{
    juce::ignoreUnused (section);
    preset = juce::jlimit (0, kPresetsPerSection - 1, preset);

    if (isLegacyGenre (genre))
    {
        if (preset >= kLegacyPresetsPerSection)
        {
            if (genre == Genre::Deathcore || genre == Genre::Blackened)
                return 168;
            if (genre == Genre::ProgRock || genre == Genre::AltRock)
                return 112;
            return 128;
        }
        if (genre == Genre::Deathcore || genre == Genre::Blackened)
            return 188;
        if (genre == Genre::Djent || genre == Genre::ProgMetal)
            return 132;
        if (genre == Genre::ProgRock)
            return 108;
        return 148;
    }

    static const int classic[8] = { 118, 118, 120, 120, 112, 112, 72, 88 };
    static const int hard[8]    = { 126, 126, 178, 178, 124, 120, 98, 98 };
    static const int metal[8]   = { 172, 172, 156, 156, 144, 192, 104, 208 };
    static const int solo[8]    = { 108, 112, 100, 116, 104, 96, 92, 110 };

    if (genre == Genre::ClassicRock)
        return classic[preset];
    if (genre == Genre::HardRock)
        return hard[preset];
    if (genre == Genre::StandardMetal)
        return metal[preset];
    if (genre == Genre::Solo)
        return solo[preset];
    return 120;
}

void writeFactoryGroove (Pattern& pattern)
{
    if (isLegacyGenre (pattern.genre))
        writeSpaceCompanion (pattern);
    else if (pattern.genre == Genre::ClassicRock)
        writeClassicRock (pattern);
    else if (pattern.genre == Genre::HardRock)
        writeHardRock (pattern);
    else if (pattern.genre == Genre::StandardMetal)
        writeStandardMetal (pattern);
    else
        writeSolo (pattern);
}

} // namespace drumminator
