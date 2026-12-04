#pragma once

#include <JuceHeader.h>

namespace redcorridor::state
{
// Removes the retired v0.2 Cloud selector and controls. With no engine selector
// in the current product, the resulting state is unambiguously SOURCE mode.
[[nodiscard]] bool retireGranularCloud(juce::ValueTree& parameterState);
} // namespace redcorridor::state
