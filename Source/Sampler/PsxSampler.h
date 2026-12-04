#pragma once

#include <JuceHeader.h>

#include <array>
#include <cstdint>
#include <memory>

#include "SpuVoiceAlchemy.h"

namespace redcorridor::sampler
{

enum class PlaybackMode : std::uint8_t
{
  native = 0,
  instrument,
  oneShot
};

struct PatchMetadata
{
  int patchIndex = -1;
  juce::String displayName;
  juce::String role;
  juce::String category;
  juce::String usage;
  juce::String evidence;
  int sequence = -1;
  float evidencedReleaseSeconds = 0.8f;
  std::uint16_t releaseSrRegister = 0;
  bool hasReleaseEvidence = false;
  bool releaseEvidenceClamped = false;
  int nativeLoopStartFrame = 0;
  int nativeLoopEndFrame = 0;
  bool nativeLoopEnabled = false;

  [[nodiscard]] juce::String signature() const;
};

class SampleData final
{
public:
  static std::shared_ptr<const SampleData> decode(juce::AudioFormatReader& reader,
                                                   juce::int64 framesToLoad,
                                                   PatchMetadata metadata);

  [[nodiscard]] const PatchMetadata& metadata() const noexcept { return metadata_; }
  [[nodiscard]] const juce::String& displayName() const noexcept
  {
    return metadata_.displayName;
  }
  [[nodiscard]] double sourceSampleRate() const noexcept { return sourceSampleRate_; }
  [[nodiscard]] int lengthInSamples() const noexcept { return monoPcm_.getNumSamples(); }
  [[nodiscard]] bool hasNativeLoop() const noexcept { return metadata_.nativeLoopEnabled; }
  [[nodiscard]] int nativeLoopStart() const noexcept
  {
    return metadata_.nativeLoopStartFrame;
  }
  [[nodiscard]] int nativeLoopEnd() const noexcept
  {
    return metadata_.nativeLoopEndFrame;
  }
  [[nodiscard]] int instrumentLoopStart() const noexcept { return instrumentLoopStart_; }
  [[nodiscard]] int instrumentLoopEnd() const noexcept { return instrumentLoopEnd_; }

private:
  SampleData(juce::AudioBuffer<float> monoPcm, double sourceSampleRate,
             PatchMetadata metadata, int instrumentLoopStart,
             int instrumentLoopEnd);

  [[nodiscard]] float valueAt(int index) const noexcept;

  juce::AudioBuffer<float> monoPcm_;
  double sourceSampleRate_ = 44100.0;
  PatchMetadata metadata_;
  int instrumentLoopStart_ = 0;
  int instrumentLoopEnd_ = 0;

  friend class PsxSampler;
};

class PsxSampler final
{
public:
  static constexpr std::size_t voiceCount = 24;
  static constexpr int rootMidiNote = 60;

  void prepare(double outputSampleRate);
  void reset() noexcept;
  void setSample(const SampleData* sample) noexcept;
  void setPlaybackMode(PlaybackMode mode) noexcept { playbackMode_ = mode; }
  void setReleaseSeconds(float seconds) noexcept;
  void setCrossfadeMilliseconds(float milliseconds) noexcept;
  void setVoiceAlchemyParameters(const VoiceAlchemyParameters& parameters) noexcept;

  void renderNextBlock(juce::AudioBuffer<float>& output,
                       const juce::MidiBuffer& midi,
                       int startSample = 0,
                       int numberOfSamples = -1) noexcept;

  [[nodiscard]] int activeVoiceCount() const noexcept;
  [[nodiscard]] const SampleData* currentSample() const noexcept
  {
    return currentSample_;
  }

private:
  enum class EnvelopeStage : std::uint8_t
  {
    off,
    attack,
    decay,
    sustain,
    release
  };

  struct Voice
  {
    const SampleData* sample = nullptr;
    double position = 0.0;
    double baseIncrement = 1.0;
    double increment = 1.0;
    float velocity = 0.0f;
    float envelope = 0.0f;
    float releaseStep = 0.0f;
    int midiChannel = 1;
    int midiNote = -1;
    std::uint64_t age = 0;
    EnvelopeStage stage = EnvelopeStage::off;
    bool hasLooped = false;
    bool isModulator = false;
    bool keyHeld = false;
    bool sustained = false;

    [[nodiscard]] bool active() const noexcept { return stage != EnvelopeStage::off; }
  };

  struct LoopBounds
  {
    int start = 0;
    int end = 0;
    int crossfade = 0;
    bool enabled = false;
    bool smooth = false;
  };

  void handleMidi(const std::uint8_t* data, int numberOfBytes) noexcept;
  void startVoice(int midiChannel, int midiNote, float velocity) noexcept;
  void initialiseVoice(Voice& voice, int midiChannel, int midiNote,
                       float velocity, double pitchOffsetSemitones,
                       bool isModulator) noexcept;
  void applyChannelPitchBend(Voice& voice) noexcept;
  void releaseVoice(Voice& voice) noexcept;
  void renderRange(juce::AudioBuffer<float>& output, int startSample,
                   int numberOfSamples) noexcept;
  void renderAlchemyRange(juce::AudioBuffer<float>& output, int startSample,
                          int numberOfSamples) noexcept;
  [[nodiscard]] bool voiceAtEnd(const Voice& voice,
                                const LoopBounds& loop) const noexcept;
  [[nodiscard]] LoopBounds loopBounds(const SampleData& sample) const noexcept;
  [[nodiscard]] float interpolate(const Voice& voice,
                                  const LoopBounds& loop) const noexcept;
  [[nodiscard]] float interpolateAt(const Voice& voice, double position,
                                    const LoopBounds& loop, bool wrapLower,
                                    bool wrapUpper) const noexcept;
  void advancePosition(Voice& voice, const LoopBounds& loop) const noexcept;
  [[nodiscard]] float advanceEnvelope(Voice& voice) noexcept;
  void stopVoice(Voice& voice) noexcept;
  [[nodiscard]] float channelGain(const Voice& voice) const noexcept;

  std::array<Voice, voiceCount> voices_;
  const SampleData* currentSample_ = nullptr;
  double outputSampleRate_ = 44100.0;
  std::uint64_t nextVoiceAge_ = 1;
  float releaseSeconds_ = 4.0f;
  float crossfadeMilliseconds_ = 25.0f;
  PlaybackMode playbackMode_ = PlaybackMode::native;
  VoiceAlchemyParameters alchemy_;
  SpuNoiseGenerator noise_;
  std::array<float, 16> channelVolume_ {};
  std::array<float, 16> channelExpression_ {};
  std::array<float, 16> channelPitchBendSemitones_ {};
  std::array<bool, 16> sustainPedal_ {};
};

} // namespace redcorridor::sampler
