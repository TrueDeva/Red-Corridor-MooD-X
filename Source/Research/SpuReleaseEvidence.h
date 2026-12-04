#pragma once

#include <cstdint>

namespace redcorridor::research
{
struct SpuReleaseEvidence
{
  float seconds = 0.8f;
  std::uint16_t srRegister = 0;
  int shift = 0;
  bool exponential = false;
  bool clampedToHostRange = false;
};

// Converts the packed WESS/SPU SR register into a practical host release time.
// Linear releases are measured to zero. Exponential releases use the -80 dB
// amplitude crossing because the hardware curve approaches zero asymptotically.
[[nodiscard]] SpuReleaseEvidence spuReleaseEvidence(std::uint16_t srRegister) noexcept;
} // namespace redcorridor::research

