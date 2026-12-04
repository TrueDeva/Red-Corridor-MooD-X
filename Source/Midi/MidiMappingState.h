#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <string_view>

namespace redcorridor::midi
{

struct LearnTarget
{
  std::string_view parameterId;
  std::string_view displayName;
};

// The first eight entries are also the deliberate VST/Quick-Control order.
inline constexpr std::array<LearnTarget, 13> learnTargets {{
  {"outputGain", "Output"},
  {"reverbDepth", "Reverb Depth"},
  {"releaseSeconds", "Release"},
  {"loopCrossfadeMs", "Loop Crossfade"},
  {"alchemyDepth", "PMON Depth"},
  {"alchemyTune", "Modulator Tune"},
  {"alchemyNoiseShift", "Noise Shift"},
  {"alchemyNoiseStep", "Noise Step"},
  {"alchemyMonitor", "Hear Modulator"},
  {"alchemyEnabled", "Pair Adjacent Voices"},
  {"alchemySource", "Alchemy Source"},
  {"playbackMode", "Playback Mode"},
  {"reverbMode", "Reverb Mode"}
}};

enum class LearnEvent
{
  idle,
  waiting,
  learned,
  conflict,
  reservedController,
  cleared
};

struct LearnStatus
{
  LearnEvent event = LearnEvent::idle;
  int target = -1;
  int controller = -1;
  int displacedTarget = -1;
};

class MidiMappingState final
{
public:
  MidiMappingState() noexcept;

  void resetToDefaults() noexcept;
  void clearAll() noexcept;
  void beginLearn(std::size_t target) noexcept;
  void clearMapping(std::size_t target) noexcept;
  [[nodiscard]] LearnEvent captureController(int controller) noexcept;
  void setMapping(std::size_t target, int controller) noexcept;

  [[nodiscard]] int mapping(std::size_t target) const noexcept;
  [[nodiscard]] int learningTarget() const noexcept;
  [[nodiscard]] LearnStatus status() const noexcept;
  [[nodiscard]] static int targetForParameter(std::string_view parameterId) noexcept;
  [[nodiscard]] static bool isReservedController(int controller) noexcept;

private:
  void setStatus(LearnEvent event, int target, int controller,
                 int displacedTarget) noexcept;

  std::array<std::atomic<int>, learnTargets.size()> mappings_;
  std::atomic<int> learningTarget_ {-1};
  std::atomic<int> statusEvent_ {static_cast<int>(LearnEvent::idle)};
  std::atomic<int> statusTarget_ {-1};
  std::atomic<int> statusController_ {-1};
  std::atomic<int> statusDisplacedTarget_ {-1};
};

} // namespace redcorridor::midi
