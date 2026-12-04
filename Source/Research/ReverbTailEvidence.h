#pragma once

#include "../Dsp/PsxReverb.h"

namespace redcorridor::research
{

enum class ReverbTailDisplay
{
  none,
  t30,
  noiseFloorTail,
  sustained
};

struct ReverbTailEvidence
{
  float edtSeconds = 0.0f;
  float t20Seconds = 0.0f;
  float t30Seconds = 0.0f;
  float noiseFloorTailSeconds = 0.0f;
  ReverbTailDisplay display = ReverbTailDisplay::none;
};

[[nodiscard]] const ReverbTailEvidence& reverbTailEvidence(
  dsp::ReverbMode mode) noexcept;

} // namespace redcorridor::research
