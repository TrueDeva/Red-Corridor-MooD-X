#pragma once

#include <cstdint>

namespace redcorridor::sampler
{

enum class AlchemyModulatorSource : std::uint8_t
{
  sourceLoop = 0,
  spuNoise
};

struct VoiceAlchemyParameters
{
  bool enabled = false;
  AlchemyModulatorSource modulatorSource = AlchemyModulatorSource::sourceLoop;
  float modulationDepth = 0.35f;
  float modulatorSemitones = -12.0f;
  int noiseShift = 8;
  int noiseStep = 0;
  bool monitorModulator = false;
};

// Models the SPU PMON fixed-point transfer: voice N-1's signed output offsets
// voice N's pitch factor around unity. Depth is a MooD-X performance control;
// at 100% the transfer itself follows the documented 0..almost-2x range.
[[nodiscard]] float spuPmonPitchFactor(float modulatorOutput,
                                      float depth) noexcept;

class SpuNoiseGenerator final
{
public:
  void prepare(double outputSampleRate) noexcept;
  void reset() noexcept;
  void setClock(int shift, int step) noexcept;
  [[nodiscard]] float nextSample() noexcept;

private:
  void clockOnce() noexcept;

  double outputSampleRate_ = 44100.0;
  double spuClockPhase_ = 0.0;
  std::uint16_t level_ = 1;
  int timer_ = 0;
  int shift_ = 8;
  int step_ = 0;
};

} // namespace redcorridor::sampler
