#include "SpuVoiceAlchemy.h"

#include <algorithm>
#include <cmath>

namespace redcorridor::sampler
{

float spuPmonPitchFactor(float modulatorOutput, float depth) noexcept
{
  const auto boundedDepth = std::clamp(depth, 0.0f, 1.0f);
  const auto scaled = std::clamp(modulatorOutput, -1.0f, 1.0f) * boundedDepth;
  const auto fixed = std::clamp(static_cast<int>(std::lrint(scaled * 32768.0f)),
                                -32768, 32767);
  return static_cast<float>(fixed + 32768) / 32768.0f;
}

void SpuNoiseGenerator::prepare(double outputSampleRate) noexcept
{
  outputSampleRate_ = outputSampleRate > 1.0 ? outputSampleRate : 44100.0;
  reset();
}

void SpuNoiseGenerator::reset() noexcept
{
  spuClockPhase_ = 0.0;
  level_ = 1;
  timer_ = 0;
}

void SpuNoiseGenerator::setClock(int shift, int step) noexcept
{
  shift_ = std::clamp(shift, 0, 15);
  step_ = std::clamp(step, 0, 3);
}

float SpuNoiseGenerator::nextSample() noexcept
{
  // The hardware generator is clocked at the SPU's 44.1 kHz rate. Holding or
  // advancing it here keeps one global source when a host runs at another rate.
  spuClockPhase_ += 44100.0 / outputSampleRate_;
  while (spuClockPhase_ >= 1.0)
  {
    clockOnce();
    spuClockPhase_ -= 1.0;
  }

  return static_cast<float>(static_cast<std::int16_t>(level_)) / 32768.0f;
}

void SpuNoiseGenerator::clockOnce() noexcept
{
  timer_ -= 4 + step_;
  const auto period = 0x20000 >> shift_;
  const auto advanceLevel = [this]
  {
    const auto parity = ((level_ >> 15) ^ (level_ >> 12) ^ (level_ >> 11)
                         ^ (level_ >> 10) ^ 1u) & 1u;
    level_ = static_cast<std::uint16_t>((level_ << 1) | parity);
  };

  if (timer_ < 0)
  {
    advanceLevel();
    timer_ += period;
    if (timer_ < 0)
    {
      advanceLevel();
      timer_ += period;
    }
  }
}

} // namespace redcorridor::sampler
