#include "Engine/Kit.h"

namespace drumminator {

namespace {
const PieceInfo kPieces[kPieceCount] = {
    { Piece::Kick,   "Kick",        "KICK",  36,   0.f,  0xffE11D48 },
    { Piece::Snare,  "Snare",       "SNARE", 38,   0.f,  0xffF59E0B },
    { Piece::HiHat,  "Hi-Hat",      "HAT",   42, -40.f,  0xffFBBF24 },
    { Piece::Ride,   "Ride",        "RIDE",  51,  30.f,  0xff7DD3FC },
    { Piece::CrashL, "Crash L",     "CR L",  49, -55.f,  0xffFB7185 },
    { Piece::CrashR, "Crash R",     "CR R",  57,  55.f,  0xffF472B6 },
    { Piece::China,  "China",       "CHINA", 52,  65.f,  0xffC084FC },
    { Piece::Splash, "Splash",      "SPL",   55, -65.f,  0xff67E8F9 },
    { Piece::Stack,  "Stack",       "STACK", 39,  48.f,  0xffA78BFA },
    { Piece::Tom1,   "Rack Tom 1",  "TOM1",  48, -30.f,  0xff34D399 },
    { Piece::Tom2,   "Rack Tom 2",  "TOM2",  47,  10.f,  0xff2DD4BF },
    { Piece::Floor1, "Floor Tom 1", "FL1",   43,  25.f,  0xff60A5FA },
    { Piece::Floor2, "Floor Tom 2", "FL2",   41,  40.f,  0xff818CF8 },
    { Piece::Rim,    "Snare Rim",   "RIM",   37,   0.f,  0xffFCD34D },
    { Piece::Pedal,  "Hat Pedal",   "PED",   44, -40.f,  0xffFDE68A },
    { Piece::Bell,   "Ride Bell",   "BELL",  53,  30.f,  0xffBAE6FD },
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

} // namespace drumminator
