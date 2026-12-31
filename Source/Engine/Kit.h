#pragma once

#include <juce_core/juce_core.h>

#include <vector>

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
    Tom0,
    Tom1,
    Tom2,
    Tom3,
    Floor1,
    Floor2,
    Rim,
    Pedal,
    Bell,
    Octoban,
    Gong,
    Count
};

enum class KitConfig : int
{
    FourTom = 0,
    ProgSixTom,
    Maximalist,
    Count
};

constexpr int kPieceCount = static_cast<int> (Piece::Count);

struct PieceInfo
{
    Piece piece;
    const char* name;
    const char* shortName;
    const char* sampleKey;
    int midiNote;
    float defaultPan;
    juce::uint32 colour;
};

const PieceInfo& pieceInfo (Piece piece);
const PieceInfo& pieceInfo (int index);
juce::String panLabel (float pan);
juce::String levelDbLabel (float linearLevel);
juce::String signedDbLabel (float db);
const char* kitConfigName (KitConfig config);
std::vector<Piece> visiblePieces (KitConfig config);
std::vector<Piece> tomPieces (KitConfig config);
bool pieceVisible (KitConfig config, Piece piece);
constexpr int kReasonNoteOffset = 12;
int midiNoteForPiece (Piece piece, int noteOffset = 0);
int pieceIndexForMidi (int midiNote, int noteOffset = 0);
const char* reasonNoteName (int midiNote);
juce::String padNoteLabel (Piece piece, int noteOffset);
float defaultPanFor (KitConfig config, Piece piece);

} // namespace drumminator
