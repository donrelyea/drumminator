#include "Engine/Kit.h"

#include <cmath>
#include <cstdio>

namespace drumminator {

namespace {
const PieceInfo kPieces[kPieceCount] = {
    { Piece::Kick,    "Kick",        "KICK",     "kick",    36,   0.f,  0xffE11D48 },
    { Piece::Snare,   "Snare",       "SNARE",    "snare",   38,   0.f,  0xffF59E0B },
    { Piece::HiHat,   "Hi-Hat",      "HAT",      "hatc",    42, -40.f,  0xffFBBF24 },
    { Piece::Ride,    "Ride",        "RIDE",     "ride",    51,  30.f,  0xff7DD3FC },
    { Piece::CrashL,  "Crash L",     "CR L",     "crashl",  49, -55.f,  0xffFB7185 },
    { Piece::CrashR,  "Crash R",     "CR R",     "crashr",  57,  55.f,  0xffF472B6 },
    { Piece::China,   "China",       "CHINA",    "china",   52,  65.f,  0xffC084FC },
    { Piece::Splash,  "Splash",      "SPL",      "splash",  55, -65.f,  0xff67E8F9 },
    { Piece::Stack,   "Stack",       "STACK",    "stack",   39,  48.f,  0xffA78BFA },
    { Piece::Tom0,    "Rack Tom 0",  "TOM0",     "tom0",    50, -48.f,  0xff6EE7B7 },
    { Piece::Tom1,    "Rack Tom 1",  "TOM1",     "tom1",    48, -30.f,  0xff34D399 },
    { Piece::Tom2,    "Rack Tom 2",  "TOM2",     "tom2",    47,  10.f,  0xff2DD4BF },
    { Piece::Tom3,    "Rack Tom 3",  "TOM3",     "tom3",    45,  18.f,  0xff5EEAD4 },
    { Piece::Floor1,  "Floor Tom 1", "FL1 TOM",  "floor1",  43,  25.f,  0xff60A5FA },
    { Piece::Floor2,  "Floor Tom 2", "FL2 TOM",  "floor2",  41,  40.f,  0xff818CF8 },
    { Piece::Rim,     "Snare Rim",   "RIM",      "rim",     37,   0.f,  0xffFCD34D },
    { Piece::Pedal,   "Hat Pedal",   "PED",      "pedal",   44, -40.f,  0xffFDE68A },
    { Piece::Bell,    "Ride Bell",   "BELL",     "bell",    53,  30.f,  0xffBAE6FD },
    { Piece::Octoban, "Octoban",     "OCTOBAN",  "octoban", 60, -52.f,  0xffF9A8D4 },
    { Piece::Gong,    "Gong Drum",   "GONG",     "gong",    61,  58.f,  0xffC4B5FD },
};
}

const PieceInfo& pieceInfo (Piece piece)
{
    return kPieces[static_cast<int> (piece)];
}

const PieceInfo& pieceInfo (int index)
{
    return kPieces[juce::jlimit (0, kPieceCount - 1, index)];
}

juce::String panLabel (float pan)
{
    const int v = juce::roundToInt (pan);
    if (v == 0)
        return "C";
    if (v < 0)
        return "L" + juce::String (-v);
    return "R" + juce::String (v);
}

juce::String signedDbLabel (float db)
{
    if (db <= -60.0f)
        return "-inf";
    auto text = juce::String (db, 1);
    if (db > 0.05f)
        text = "+" + text;
    return text;
}

juce::String levelDbLabel (float linearLevel)
{
    if (linearLevel <= 0.0005f)
        return "-inf";
    return signedDbLabel (20.f * std::log10 (linearLevel));
}

const char* kitConfigName (KitConfig config)
{
    switch (config)
    {
        case KitConfig::FourTom:     return "4-Tom (2 Up / 2 Down)";
        case KitConfig::ProgSixTom:  return "Prog 6-Tom (4 Up / 2 Down)";
        case KitConfig::Maximalist:  return "Maximalist (6 Toms + Aux)";
        case KitConfig::Count:       break;
    }
    return "4-Tom (2 Up / 2 Down)";
}

std::vector<Piece> tomPieces (KitConfig config)
{
    if (config == KitConfig::FourTom)
        return { Piece::Tom1, Piece::Tom2, Piece::Floor1, Piece::Floor2 };
    return { Piece::Tom0, Piece::Tom1, Piece::Tom2, Piece::Tom3, Piece::Floor1, Piece::Floor2 };
}

bool pieceVisible (KitConfig config, Piece piece)
{
    if (piece == Piece::Tom0 || piece == Piece::Tom3)
        return config != KitConfig::FourTom;
    if (piece == Piece::Octoban || piece == Piece::Gong)
        return config == KitConfig::Maximalist;
    return piece != Piece::Count;
}

std::vector<Piece> visiblePieces (KitConfig config)
{
    std::vector<Piece> out;
    for (int i = 0; i < kPieceCount; ++i)
    {
        const auto piece = static_cast<Piece> (i);
        if (pieceVisible (config, piece))
            out.push_back (piece);
    }
    return out;
}

int midiNoteForPiece (Piece piece, int noteOffset)
{
    const int note = pieceInfo (piece).midiNote + noteOffset;
    if (note < 0 || note > 127)
        return -1;
    return note;
}

int pieceIndexForMidi (int midiNote, int noteOffset)
{
    midiNote -= noteOffset;
    if (midiNote < 0 || midiNote > 127)
        return -1;
    if (midiNote == 40)
        return static_cast<int> (Piece::Snare);
    if (midiNote == 46)
        return static_cast<int> (Piece::HiHat);
    for (int i = 0; i < kPieceCount; ++i)
        if (kPieces[i].midiNote == midiNote)
            return i;
    return -1;
}

const char* reasonNoteName (int midiNote)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    static thread_local char text[8];
    midiNote = juce::jlimit (0, 127, midiNote);
    // Reason labels middle C (MIDI 60) as C3.
    const int octave = midiNote / 12 - 2;
    std::snprintf (text, sizeof (text), "%s%d", names[midiNote % 12], octave);
    return text;
}

juce::String padNoteLabel (Piece piece, int noteOffset)
{
    const int note = midiNoteForPiece (piece, noteOffset);
    if (note < 0)
        return {};
    return reasonNoteName (note);
}

float defaultPanFor (KitConfig config, Piece piece)
{
    if (config == KitConfig::FourTom)
        return pieceInfo (piece).defaultPan;

    switch (piece)
    {
        case Piece::Tom0:   return -50.f;
        case Piece::Tom1:   return -32.f;
        case Piece::Tom2:   return -8.f;
        case Piece::Tom3:   return 14.f;
        case Piece::Floor1: return 30.f;
        case Piece::Floor2: return 46.f;
        default:            return pieceInfo (piece).defaultPan;
    }
}

} // namespace drumminator
