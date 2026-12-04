#include "ReverbTailEvidence.h"

#include <array>

namespace redcorridor::research
{
namespace
{
constexpr std::array<ReverbTailEvidence, static_cast<std::size_t>(dsp::ReverbMode::count)>
  measurements {{
    {0.0f, 0.0f, 0.0f, 0.0f, ReverbTailDisplay::none},
    {1.158f, 0.748f, 0.753f, 1.104f, ReverbTailDisplay::t30},
    {0.915f, 0.869f, 0.894f, 1.283f, ReverbTailDisplay::t30},
    {1.423f, 0.917f, 0.916f, 1.362f, ReverbTailDisplay::t30},
    {2.548f, 2.095f, 2.142f, 3.125f, ReverbTailDisplay::t30},
    {3.239f, 2.111f, 2.060f, 2.810f, ReverbTailDisplay::t30},
    {6.089f, 4.298f, 4.160f, 5.558f, ReverbTailDisplay::t30},
    {155.812f, 33.388f, 22.259f, 29.678f, ReverbTailDisplay::sustained},
    {4.454f, 0.0f, 0.0f, 0.742f, ReverbTailDisplay::noiseFloorTail},
    {1.233f, 1.563f, 1.667f, 2.449f, ReverbTailDisplay::t30}
  }};
}

const ReverbTailEvidence& reverbTailEvidence(dsp::ReverbMode mode) noexcept
{
  const auto index = static_cast<std::size_t>(mode);
  return measurements[index < measurements.size() ? index : 0];
}

} // namespace redcorridor::research
