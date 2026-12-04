#pragma once

#include <algorithm>

namespace redcorridor::sampler
{

constexpr double psxReferenceSampleRate = 44100.0;
constexpr double authenticCacheSampleRate = 11025.0;

inline double clampPsxPlaybackIncrement(double requestedIncrement,
                                        double outputSampleRate,
                                        double sourceFrameScale = 1.0) noexcept
{
  const auto safeOutputRate = outputSampleRate > 1.0
    ? outputSampleRate
    : psxReferenceSampleRate;
  const auto referenceToHostRatio = psxReferenceSampleRate / safeOutputRate;
  const auto safeFrameScale = std::max(1.0, sourceFrameScale);
  return std::clamp(requestedIncrement,
                    safeFrameScale * referenceToHostRatio / 4096.0,
                    safeFrameScale * 4.0 * referenceToHostRatio);
}

inline double sourceFrameScale(double sourceSampleRate) noexcept
{
  return std::max(1.0, sourceSampleRate / authenticCacheSampleRate);
}

} // namespace redcorridor::sampler
