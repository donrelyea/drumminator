#include "Ui/OutputLegend.h"
#include "Engine/Kit.h"

namespace drumminator {

namespace {
constexpr juce::juce_wchar kEnDash = 0x2013;
constexpr juce::juce_wchar kEmDash = 0x2014;

int pieceIndexForBusName (const juce::String& name)
{
    for (int i = 0; i < kPieceCount; ++i)
        if (name == pieceInfo (i).name)
            return i;
    return -1;
}

juce::String kitTagForPiece (Piece piece)
{
    if (piece == Piece::Tom0 || piece == Piece::Tom3)
        return "6-Tom";
    if (piece == Piece::Octoban || piece == Piece::Gong)
        return "Max";
    return {};
}
} // namespace

juce::String outputPairLabel (int leftChannel, int rightChannel)
{
    return "Out " + juce::String (leftChannel) + juce::String::charToString (kEnDash) + juce::String (rightChannel);
}

juce::String outputLegendFooter()
{
    return juce::String ("Aux outputs run in parallel with Out 1")
        + juce::String::charToString (kEnDash)
        + "2 (Main Mix) "
        + juce::String::charToString (kEmDash)
        + " patch straight to sidechain compressors or separate mixer channels.";
}

std::vector<OutputLegendRow> makeOutputLegend (const DrumminatorProcessor& processor)
{
    std::vector<OutputLegendRow> rows;
    const int busCount = processor.getBusCount (false);
    rows.reserve (static_cast<size_t> (juce::jmax (0, busCount)));

    const auto kit = processor.getKitConfig();
    for (int i = 0; i < busCount; ++i)
    {
        OutputLegendRow row;
        row.busIndex = i;
        row.leftChannel = i * 2 + 1;
        row.rightChannel = i * 2 + 2;
        row.pairLabel = outputPairLabel (row.leftChannel, row.rightChannel);

        if (auto* bus = processor.getBus (false, i))
            row.busName = bus->getName();

        row.mainMix = (i == 0);
        if (row.mainMix)
        {
            row.instrumentName = "Main Mix";
            row.activeInKit = true;
        }
        else
        {
            row.instrumentName = row.busName.isNotEmpty() ? row.busName : ("Aux " + juce::String (i));
            const int pieceIndex = pieceIndexForBusName (row.busName);
            if (pieceIndex >= 0)
            {
                const auto piece = static_cast<Piece> (pieceIndex);
                row.activeInKit = pieceVisible (kit, piece);
                if (! row.activeInKit)
                    row.kitTag = kitTagForPiece (piece);
            }
        }
        rows.push_back (std::move (row));
    }
    return rows;
}

} // namespace drumminator
