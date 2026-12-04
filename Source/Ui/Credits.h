#pragma once
#include <JuceHeader.h>
namespace redcorridor::ui
{
struct CreditEntry
{
  juce::String group, name, description, notice, url;
};
const std::vector<CreditEntry>& creditEntries();
juce::String alchemyHistory();
inline constexpr auto projectSourceUrl = "https://github.com/TrueDeva/Red-Corridor-MooD-X";
inline constexpr auto spuResearchUrl =
  "https://psx-spx.consoledev.net/soundprocessingunitspu/#1f801d90h-voice-023-pitch-modulation-enable-flags-pmon";
inline constexpr auto akaoResearchUrl =
  "https://github.com/vgmtrans/vgmtrans/tree/33673176917c122627d4c317b69130c4ffbdffcc/src/main/formats/Akao";
}
