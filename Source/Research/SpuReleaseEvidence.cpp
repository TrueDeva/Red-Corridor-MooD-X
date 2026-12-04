#include "SpuReleaseEvidence.h"

#include <algorithm>
#include <cmath>

namespace redcorridor::research
{
SpuReleaseEvidence spuReleaseEvidence(std::uint16_t srRegister) noexcept
{
  constexpr auto spuClock = 44'100.0;
  constexpr auto fullLevel = 32'767;
  constexpr auto minus80DbLevel = 3;
  constexpr auto maximumHostRelease = 30.0;

  SpuReleaseEvidence result;
  result.srRegister = srRegister;
  result.shift = static_cast<int>(srRegister & 0x1fu);
  result.exponential = (srRegister & 0x20u) != 0;

  if (result.shift == 31)
  {
    result.seconds = static_cast<float>(maximumHostRelease);
    result.clampedToHostRange = true;
    return result;
  }

  const auto counterIncrement = std::max(1, 0x8000 >> std::max(0, result.shift - 11));
  const auto clocksPerStep = (0x8000 + counterIncrement - 1) / counterIncrement;
  auto level = fullLevel;
  std::uint64_t steps = 0;

  if (result.exponential)
  {
    while (level > minus80DbLevel)
    {
      // The SPU uses an arithmetic right shift for a negative exponential
      // decrement, so any non-zero product still advances by at least one.
      const auto magnitude = std::max(1, (8 * level + 0x7fff) / 0x8000);
      level = std::max(0, level - magnitude);
      ++steps;
    }
  }
  else
  {
    const auto magnitude = 8 << std::max(0, 11 - result.shift);
    steps = static_cast<std::uint64_t>((fullLevel + magnitude - 1) / magnitude);
  }

  const auto seconds = static_cast<double>(steps * static_cast<std::uint64_t>(clocksPerStep))
    / spuClock;
  result.clampedToHostRange = seconds > maximumHostRelease;
  result.seconds = static_cast<float>(std::min(seconds, maximumHostRelease));
  return result;
}
} // namespace redcorridor::research

