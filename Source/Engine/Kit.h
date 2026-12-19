#pragma once

#include <juce_core/juce_core.h>

namespace drumminator {

enum class Piece : int
{
    Kick = 0,
    Snare,
    HiHat,
    Ride,
    CrashL,
    CrashR,
    China,
    Splash,
    Stack,
    Tom1,
    Tom2,
    Floor1,
    Floor2,
    Rim,
    Pedal,
    Bell,
    Count
};

constexpr int kPieceCount = static_cast<int> (Piece::Count);

struct PieceInfo
{
    Piece piece;
    const char* name;
    const char* shortName;
    int midiNote;
    float defaultPan; // drummer perspective, -100..+100
    juce::uint32 colour;
};

const PieceInfo& pieceInfo (Piece piece);
const PieceInfo& pieceInfo (int index);
juce::String panLabel (float pan);

} // namespace drumminator
