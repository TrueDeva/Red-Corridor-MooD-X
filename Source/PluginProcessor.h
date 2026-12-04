#pragma once

#include <JuceHeader.h>

#include "Dsp/PsxReverb.h"
#include "Midi/MidiMappingState.h"
#include "Sampler/PsxSampler.h"

#include <array>
#include <atomic>
#include <memory>
#include <vector>

class RedCorridorMoodXAudioProcessor final : public juce::AudioProcessor,
                                             public juce::ChangeBroadcaster,
                                             private juce::AsyncUpdater
{
public:
  enum class BrowserCategory { all = 0, loops = 1, oneShots = 2 };
  enum class AssetState
  {
    missing,
    chdFoundCacheMissing,
    ready
  };

  struct AssetStatus
  {
    AssetState state = AssetState::missing;
    juce::String message;
    juce::String doomImagePath;
    juce::String cachePath;
    bool catalogueReady = false;
  };

  struct SampleListItem
  {
    juce::String path;
    juce::String displayName;
    juce::String detail;
    juce::String usage;
    juce::String category;
    int sequence = -1;
    float evidencedReleaseSeconds = 0.8f;
    std::uint16_t releaseSrRegister = 0;
    bool hasReleaseEvidence = false;
    bool releaseEvidenceClamped = false;
    bool available = false;
    bool nativeLoop = false;
    int patchId = -1;
    juce::String role;
    juce::String evidence;
  };

  RedCorridorMoodXAudioProcessor();
  ~RedCorridorMoodXAudioProcessor() override = default;

  void prepareToPlay(double sampleRate, int maximumExpectedSamplesPerBlock) override;
  void releaseResources() override;
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }

  const juce::String getName() const override { return JucePlugin_Name; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override;

  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}

  void getStateInformation(juce::MemoryBlock& destinationData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  bool attachDoomImage(const juce::File& file);
  void discoverDoomAssets();
  void selectSample(int index);
  void applyReleaseEvidenceForSample(int index);
  [[nodiscard]] int sampleCount() const;
  [[nodiscard]] int selectedSampleIndex() const;
  [[nodiscard]] SampleListItem sampleListItem(int index) const;
  [[nodiscard]] bool nativeLoopFilterEnabled() const noexcept
  {
    return browserCategory() == BrowserCategory::loops;
  }
  void setNativeLoopFilterEnabled(bool enabled) noexcept
  {
    setBrowserCategory(enabled ? BrowserCategory::loops : BrowserCategory::all);
  }
  [[nodiscard]] BrowserCategory browserCategory() const noexcept
  {
    return static_cast<BrowserCategory>(browserCategory_.load(std::memory_order_acquire));
  }
  void setBrowserCategory(BrowserCategory category) noexcept
  {
    browserCategory_.store(juce::jlimit(0, 2, static_cast<int>(category)), std::memory_order_release);
  }
  [[nodiscard]] AssetStatus assetStatus() const;
  [[nodiscard]] static juce::File defaultAssetDirectory();

  void beginMidiLearn(const juce::String& parameterId);
  void clearMidiMapping(const juce::String& parameterId);
  [[nodiscard]] int midiControllerForParameter(const juce::String& parameterId) const;
  [[nodiscard]] juce::String midiLearnStatusText() const;
  [[nodiscard]] redcorridor::midi::LearnStatus midiLearnStatus() const noexcept
  {
    return midiMappings_.status();
  }

  juce::AudioProcessorValueTreeState& parameters() noexcept { return parameters_; }
  juce::MidiKeyboardState& keyboardState() noexcept { return keyboardState_; }

  static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
  struct SampleSlot
  {
    juce::String path;
    juce::String displayName;
    juce::String detail;
    redcorridor::sampler::PatchMetadata metadata;
    std::shared_ptr<const redcorridor::sampler::SampleData> sample;
  };

  struct LibrarySnapshot
  {
    std::vector<SampleSlot> slots;
    int selectedIndex = -1;
  };

  struct OwnedSample
  {
    juce::String path;
    juce::String metadataSignature;
    juce::int64 fileSize = 0;
    juce::int64 modificationTimeMilliseconds = 0;
    std::shared_ptr<const redcorridor::sampler::SampleData> sample;
  };

  [[nodiscard]] std::shared_ptr<const LibrarySnapshot> library() const noexcept;
  void publishLibrary(std::shared_ptr<const LibrarySnapshot> next);
  void selectPatchById(int patchId);
  void applySelectedReleaseEvidence();
  [[nodiscard]] SampleSlot loadSlot(const juce::String& path,
                                    redcorridor::sampler::PatchMetadata metadata);
  [[nodiscard]] std::vector<redcorridor::sampler::PatchMetadata>
    loadPatchCatalogue(const juce::File& patchDirectory, bool& verified,
                       int sourceFrameScale) const;
  [[nodiscard]] bool loadDoomPatchCache(const juce::File& patchDirectory,
                                        int sourceFrameScale,
                                        const juce::String& cacheDescription);
  [[nodiscard]] static bool hasChdHeader(const juce::File& file);
  void processMidiMappings(const juce::MidiBuffer& midiMessages) noexcept;
  void handleAsyncUpdate() override;

  juce::AudioProcessorValueTreeState parameters_;
  juce::AudioFormatManager formatManager_;
  juce::MidiKeyboardState keyboardState_;
  redcorridor::sampler::PsxSampler sampler_;
  redcorridor::dsp::PsxReverb reverb_;
  redcorridor::midi::MidiMappingState midiMappings_;
  std::array<juce::RangedAudioParameter*, redcorridor::midi::learnTargets.size()>
    midiLearnParameters_ {};
  std::shared_ptr<const LibrarySnapshot> library_;
  std::atomic<const redcorridor::sampler::SampleData*> selectedSample_ {nullptr};
  std::atomic<AssetState> assetState_ {AssetState::missing};
  std::atomic<bool> catalogueReady_ {false};
  std::atomic<int> browserCategory_ {0};
  juce::String doomImagePath_;
  juce::String cachePath_;
  juce::String cacheDescription_;

  // Decoded samples have stable addresses for the instance lifetime. The audio
  // thread therefore receives one lock-free raw pointer and never owns/frees data.
  std::vector<OwnedSample> ownedSamples_;
  mutable juce::CriticalSection libraryEditLock_;

  redcorridor::dsp::ReverbMode appliedReverbMode_ = redcorridor::dsp::ReverbMode::off;
  redcorridor::sampler::PlaybackMode appliedPlaybackMode_
    = redcorridor::sampler::PlaybackMode::native;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedCorridorMoodXAudioProcessor)
};
