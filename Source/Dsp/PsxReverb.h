#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace redcorridor::dsp
{

enum class ReverbMode : std::uint8_t
{
  off = 0,
  room,
  studioA,
  studioB,
  studioC,
  hall,
  space,
  echo,
  delay,
  pipe,
  count
};

struct StereoSample
{
  float left = 0.0f;
  float right = 0.0f;
};

class PsxReverb
{
public:
  static constexpr double referenceOutputRate = 44100.0;
  static constexpr double reverbUpdateRate = 22050.0;

  PsxReverb();

  void setSampleRate(double sampleRate);
  void setMode(ReverbMode mode);
  void setDepth(float depth) noexcept;
  void reset();

  [[nodiscard]] StereoSample process(float inputLeft, float inputRight) noexcept;
  [[nodiscard]] ReverbMode mode() const noexcept { return mode_; }
  [[nodiscard]] float depth() const noexcept { return depth_; }
  [[nodiscard]] std::uint64_t updateCount() const noexcept { return updateCount_; }

  [[nodiscard]] static const char* modeName(ReverbMode mode) noexcept;
  [[nodiscard]] static std::size_t workAreaBytes(ReverbMode mode) noexcept;
  [[nodiscard]] static constexpr std::size_t modeCount() noexcept
  {
    return static_cast<std::size_t>(ReverbMode::count);
  }

private:
  [[nodiscard]] static float q15(std::uint16_t value) noexcept;
  [[nodiscard]] float readAt(std::int64_t relativeSampleOffset) const noexcept;
  void writeAt(std::int64_t relativeSampleOffset, float value) noexcept;
  [[nodiscard]] StereoSample update(float inputLeft, float inputRight) noexcept;

  double sampleRate_ = referenceOutputRate;
  double updatePhase_ = 0.0;
  float accumulatedInputLeft_ = 0.0f;
  float accumulatedInputRight_ = 0.0f;
  std::uint32_t accumulatedInputFrames_ = 0;
  ReverbMode mode_ = ReverbMode::off;
  float depth_ = 0.25f;
  // Allocated once to the largest factory preset; setMode only clears storage.
  std::vector<float> workArea_;
  std::size_t activeWorkAreaSamples_ = 1;
  std::size_t currentSample_ = 0;
  StereoSample heldOutput_;
  std::uint64_t updateCount_ = 0;
};

} // namespace redcorridor::dsp
