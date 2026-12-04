#include "LegacyStateMigration.h"

#include <algorithm>
#include <array>

namespace redcorridor::state
{
bool retireGranularCloud(juce::ValueTree& parameterState)
{
  constexpr std::array retiredParameterIds {
    "engineMode",
    "grainPosition",
    "grainSizeMs",
    "grainDensity",
    "grainSpray",
    "grainPitchSpread",
    "grainStereoSpread",
    "grainReverse",
    "grainFreeze"
  };

  auto changed = false;
  for (int index = parameterState.getNumChildren() - 1; index >= 0; --index)
  {
    const auto child = parameterState.getChild(index);
    const auto id = child.getProperty("id").toString();
    const auto retired = std::any_of(retiredParameterIds.begin(), retiredParameterIds.end(),
      [&id](const char* candidate) { return id == juce::String(candidate); });
    if (!retired)
      continue;

    parameterState.removeChild(index, nullptr);
    changed = true;
  }
  return changed;
}
} // namespace redcorridor::state
