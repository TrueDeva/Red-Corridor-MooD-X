#include "PluginProcessor.h"

#include "PluginEditor.h"
#include "Research/SpuReleaseEvidence.h"
#include "State/LegacyStateMigration.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
constexpr auto reverbModeParameter = "reverbMode";
constexpr auto reverbDepthParameter = "reverbDepth";
constexpr auto reverbFollowEvidenceParameter = "reverbFollowEvidence";
constexpr auto releaseFollowEvidenceParameter = "releaseFollowEvidence";
constexpr auto playbackModeParameter = "playbackMode";
constexpr auto cacheModeParameter = "cacheMode";
constexpr auto loopParameter = "loop";
constexpr auto releaseParameter = "releaseSeconds";
constexpr auto loopCrossfadeParameter = "loopCrossfadeMs";
constexpr auto outputGainParameter = "outputGain";
constexpr auto alchemyEnabledParameter = "alchemyEnabled";
constexpr auto alchemySourceParameter = "alchemySource";
constexpr auto alchemyDepthParameter = "alchemyDepth";
constexpr auto alchemyTuneParameter = "alchemyTune";
constexpr auto alchemyNoiseShiftParameter = "alchemyNoiseShift";
constexpr auto alchemyNoiseStepParameter = "alchemyNoiseStep";
constexpr auto alchemyMonitorParameter = "alchemyMonitor";
constexpr auto maximumSampleSeconds = 300.0;
constexpr int defaultPatchId = 87;

static_assert(std::atomic<const redcorridor::sampler::SampleData*>::is_always_lock_free,
              "The selected-sample handoff must be lock-free");

juce::StringArray reverbModeNames()
{
  juce::StringArray names;
  for (std::size_t index = 0; index < redcorridor::dsp::PsxReverb::modeCount(); ++index)
    names.add(redcorridor::dsp::PsxReverb::modeName(
      static_cast<redcorridor::dsp::ReverbMode>(index)));
  return names;
}

juce::StringArray playbackModeNames()
{
  return {"Native loop points - SPU data", "Smooth instrument - Beyond SPU", "One-shot"};
}

juce::StringArray cacheModeNames()
{
  return {"Authentic 11.025 kHz / 16-bit", "Derived 44.1 kHz / 24-bit"};
}

juce::StringArray alchemySourceNames()
{
  return {"Source loop", "SPU shared noise"};
}

juce::StringArray noiseStepNames()
{
  return {"Step 4", "Step 5", "Step 6", "Step 7"};
}

int sequenceFromUsage(const juce::String& usage)
{
  constexpr auto marker = "Music song ";
  const auto markerIndex = usage.indexOfIgnoreCase(marker);
  if (markerIndex < 0)
    return -1;

  const auto value = usage.substring(markerIndex + static_cast<int>(std::strlen(marker)))
    .getIntValue();
  return juce::isPositiveAndBelow(value, 128) ? value : -1;
}
} // namespace

RedCorridorMoodXAudioProcessor::RedCorridorMoodXAudioProcessor()
  : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
    parameters_(*this, nullptr, "RED_CORRIDOR_STATE", createParameterLayout())
{
  formatManager_.registerBasicFormats();
  for (std::size_t index = 0; index < redcorridor::midi::learnTargets.size(); ++index)
    midiLearnParameters_[index] = parameters_.getParameter(
      juce::String(redcorridor::midi::learnTargets[index].parameterId.data()));
  std::atomic_store(&library_, std::make_shared<const LibrarySnapshot>());
  discoverDoomAssets();
}

void RedCorridorMoodXAudioProcessor::prepareToPlay(double sampleRate,
                                                    int maximumExpectedSamplesPerBlock)
{
  juce::ignoreUnused(maximumExpectedSamplesPerBlock);
  sampler_.prepare(sampleRate);
  reverb_.setSampleRate(sampleRate);
}

void RedCorridorMoodXAudioProcessor::releaseResources()
{
  sampler_.reset();
  reverb_.reset();
}

bool RedCorridorMoodXAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
  const auto output = layouts.getMainOutputChannelSet();
  return layouts.getMainInputChannelSet().isDisabled()
      && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
}

double RedCorridorMoodXAudioProcessor::getTailLengthSeconds() const
{
  const auto mode = parameters_.getRawParameterValue(reverbModeParameter)->load();
  if (mode >= 0.5f)
    return std::numeric_limits<double>::infinity();

  const auto release = parameters_.getRawParameterValue(releaseParameter)->load();
  return static_cast<double>(release);
}

void RedCorridorMoodXAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                                  juce::MidiBuffer& midiMessages)
{
  juce::ScopedNoDenormals noDenormals;
  const auto numberOfSamples = buffer.getNumSamples();
  buffer.clear();

  processMidiMappings(midiMessages);
  keyboardState_.processNextMidiBuffer(midiMessages, 0, numberOfSamples, true);

  const auto assetsReady = assetState_.load(std::memory_order_acquire) == AssetState::ready;
  const auto* selected = assetsReady
    ? selectedSample_.load(std::memory_order_acquire) : nullptr;
  sampler_.setSample(selected);

  auto playbackIndex = juce::jlimit(
    0, 2, juce::roundToInt(parameters_.getRawParameterValue(playbackModeParameter)->load()));
  const auto requestedPlayback = static_cast<redcorridor::sampler::PlaybackMode>(playbackIndex);
  if (requestedPlayback != appliedPlaybackMode_)
  {
    appliedPlaybackMode_ = requestedPlayback;
    sampler_.setPlaybackMode(requestedPlayback);
  }
  sampler_.setReleaseSeconds(parameters_.getRawParameterValue(releaseParameter)->load());
  sampler_.setCrossfadeMilliseconds(
    parameters_.getRawParameterValue(loopCrossfadeParameter)->load());

  redcorridor::sampler::VoiceAlchemyParameters alchemy;
  alchemy.enabled = parameters_.getRawParameterValue(alchemyEnabledParameter)->load() >= 0.5f;
  alchemy.modulatorSource = parameters_.getRawParameterValue(alchemySourceParameter)->load() >= 0.5f
    ? redcorridor::sampler::AlchemyModulatorSource::spuNoise
    : redcorridor::sampler::AlchemyModulatorSource::sourceLoop;
  alchemy.modulationDepth = parameters_.getRawParameterValue(alchemyDepthParameter)->load();
  alchemy.modulatorSemitones = parameters_.getRawParameterValue(alchemyTuneParameter)->load();
  alchemy.noiseShift = juce::roundToInt(
    parameters_.getRawParameterValue(alchemyNoiseShiftParameter)->load());
  alchemy.noiseStep = juce::roundToInt(
    parameters_.getRawParameterValue(alchemyNoiseStepParameter)->load());
  alchemy.monitorModulator = parameters_.getRawParameterValue(alchemyMonitorParameter)->load()
    >= 0.5f;
  sampler_.setVoiceAlchemyParameters(alchemy);

  sampler_.renderNextBlock(buffer, midiMessages, 0, numberOfSamples);

  const auto modeIndex = juce::jlimit(
    0,
    static_cast<int>(redcorridor::dsp::ReverbMode::count) - 1,
    juce::roundToInt(parameters_.getRawParameterValue(reverbModeParameter)->load()));
  const auto requestedMode = static_cast<redcorridor::dsp::ReverbMode>(modeIndex);
  if (requestedMode != appliedReverbMode_)
  {
    appliedReverbMode_ = requestedMode;
    reverb_.setMode(requestedMode); // Doom-style preset changes clear the shared work area.
  }

  reverb_.setDepth(parameters_.getRawParameterValue(reverbDepthParameter)->load());

  if (buffer.getNumChannels() > 0)
  {
    const auto* leftDry = buffer.getReadPointer(0);
    const auto* rightDry = buffer.getNumChannels() > 1 ? buffer.getReadPointer(1) : leftDry;
    auto* left = buffer.getWritePointer(0);
    auto* right = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;

    for (int sample = 0; sample < numberOfSamples; ++sample)
    {
      const auto wet = reverb_.process(leftDry[sample], rightDry[sample]);
      left[sample] += wet.left;
      if (right != nullptr)
        right[sample] += wet.right;
    }
  }

  const auto outputGain = juce::Decibels::decibelsToGain(
    parameters_.getRawParameterValue(outputGainParameter)->load());
  buffer.applyGain(outputGain);
}

juce::AudioProcessorEditor* RedCorridorMoodXAudioProcessor::createEditor()
{
  return new RedCorridorMoodXAudioProcessorEditor(*this);
}

void RedCorridorMoodXAudioProcessor::getStateInformation(juce::MemoryBlock& destinationData)
{
  auto stateXml = parameters_.copyState().createXml();
  const auto currentLibrary = library();
  auto* assetXml = stateXml->createNewChildElement("ASSET");
  assetXml->setAttribute("schemaVersion", 3);
  auto selectedPatchId = -1;
  if (currentLibrary != nullptr
      && juce::isPositiveAndBelow(currentLibrary->selectedIndex,
                                  static_cast<int>(currentLibrary->slots.size())))
    selectedPatchId = currentLibrary->slots[static_cast<std::size_t>(
      currentLibrary->selectedIndex)].metadata.patchIndex;
  assetXml->setAttribute("selectedPatch", selectedPatchId);
  {
    const juce::ScopedLock editLock(libraryEditLock_);
    assetXml->setAttribute("doomImage", doomImagePath_);
    assetXml->setAttribute("cache", cachePath_);
  }

  auto* mappingsXml = stateXml->createNewChildElement("MIDI_MAPPINGS");
  mappingsXml->setAttribute("schemaVersion", 1);
  for (std::size_t index = 0; index < redcorridor::midi::learnTargets.size(); ++index)
  {
    const auto controller = midiMappings_.mapping(index);
    if (controller < 0)
      continue;
    auto* mapping = mappingsXml->createNewChildElement("MAP");
    mapping->setAttribute("parameter",
      redcorridor::midi::learnTargets[index].parameterId.data());
    mapping->setAttribute("cc", controller);
  }

  auto* browserXml = stateXml->createNewChildElement("BROWSER");
  browserXml->setAttribute("schemaVersion", 2);
  browserXml->setAttribute("category", static_cast<int>(browserCategory()));
  browserXml->setAttribute("nativeLoopsOnly", nativeLoopFilterEnabled());

  copyXmlToBinary(*stateXml, destinationData);
}

void RedCorridorMoodXAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
  const auto stateXml = getXmlFromBinary(data, sizeInBytes);
  if (stateXml == nullptr || !stateXml->hasTagName(parameters_.state.getType()))
    return;

  auto parameterState = juce::ValueTree::fromXml(*stateXml);
  static_cast<void>(redcorridor::state::retireGranularCloud(parameterState));
  const auto samplesState = parameterState.getChildWithName("SAMPLES");
  if (samplesState.isValid())
    parameterState.removeChild(samplesState, nullptr);
  const auto assetState = parameterState.getChildWithName("ASSET");
  if (assetState.isValid())
    parameterState.removeChild(assetState, nullptr);
  const auto midiMappingState = parameterState.getChildWithName("MIDI_MAPPINGS");
  if (midiMappingState.isValid())
    parameterState.removeChild(midiMappingState, nullptr);
  const auto browserState = parameterState.getChildWithName("BROWSER");
  if (browserState.isValid())
    parameterState.removeChild(browserState, nullptr);

  const auto* browserXml = stateXml->getChildByName("BROWSER");
  if (browserXml != nullptr && browserXml->hasAttribute("category"))
    setBrowserCategory(static_cast<BrowserCategory>(browserXml->getIntAttribute("category", 0)));
  else
    setNativeLoopFilterEnabled(browserXml != nullptr
      && browserXml->getBoolAttribute("nativeLoopsOnly", false));

  const auto* mappingsXml = stateXml->getChildByName("MIDI_MAPPINGS");
  if (mappingsXml == nullptr)
    midiMappings_.resetToDefaults();
  else
  {
    midiMappings_.clearAll();
    for (const auto* mapping : mappingsXml->getChildIterator())
    {
      if (!mapping->hasTagName("MAP"))
        continue;
      const auto parameter = mapping->getStringAttribute("parameter").toStdString();
      const auto target = redcorridor::midi::MidiMappingState::targetForParameter(parameter);
      if (target >= 0)
        midiMappings_.setMapping(static_cast<std::size_t>(target),
                                 mapping->getIntAttribute("cc", -1));
    }
  }

  // v0.1 exposed only a Boolean whole-file loop. Migrate that intent once to
  // the explicitly creative smooth-instrument mode, then clear the legacy
  // parameter so it can never disagree with the visible playback selector.
  juce::ValueTree legacyLoopState;
  juce::ValueTree playbackState;
  juce::ValueTree reverbFollowEvidenceState;
  for (auto child : parameterState)
  {
    const auto parameterId = child.getProperty("id").toString();
    if (parameterId == loopParameter)
      legacyLoopState = child;
    else if (parameterId == playbackModeParameter)
      playbackState = child;
    else if (parameterId == reverbFollowEvidenceParameter)
      reverbFollowEvidenceState = child;
  }
  if (!playbackState.isValid())
  {
    playbackState = juce::ValueTree("PARAM");
    playbackState.setProperty("id", playbackModeParameter, nullptr);
    playbackState.setProperty("value",
      legacyLoopState.isValid() && static_cast<bool>(legacyLoopState.getProperty("value"))
        ? 1.0f : 0.0f,
      nullptr);
    parameterState.appendChild(playbackState, nullptr);
  }
  if (legacyLoopState.isValid())
    legacyLoopState.setProperty("value", 0.0f, nullptr);
  if (!reverbFollowEvidenceState.isValid())
  {
    reverbFollowEvidenceState = juce::ValueTree("PARAM");
    reverbFollowEvidenceState.setProperty("id", reverbFollowEvidenceParameter, nullptr);
    reverbFollowEvidenceState.setProperty("value", 1.0f, nullptr);
    parameterState.appendChild(reverbFollowEvidenceState, nullptr);
  }
  const auto ensureParameter = [&parameterState](const juce::String& id, float defaultValue)
  {
    for (const auto child : parameterState)
      if (child.getProperty("id").toString() == id)
        return;

    juce::ValueTree parameter("PARAM");
    parameter.setProperty("id", id, nullptr);
    parameter.setProperty("value", defaultValue, nullptr);
    parameterState.appendChild(parameter, nullptr);
  };
  ensureParameter(alchemyEnabledParameter, 0.0f);
  ensureParameter(alchemySourceParameter, 0.0f);
  ensureParameter(alchemyDepthParameter, 0.35f);
  ensureParameter(alchemyTuneParameter, -12.0f);
  ensureParameter(alchemyNoiseShiftParameter, 8.0f);
  ensureParameter(alchemyNoiseStepParameter, 0.0f);
  ensureParameter(alchemyMonitorParameter, 0.0f);
  ensureParameter(cacheModeParameter, 0.0f);
  ensureParameter(releaseFollowEvidenceParameter, 1.0f);
  parameters_.replaceState(parameterState);

  const auto* assetXml = stateXml->getChildByName("ASSET");
  const auto selectedPatch = assetXml != nullptr
    ? assetXml->getIntAttribute("selectedPatch", -1)
    : -1;
  const auto savedImage = assetXml != nullptr
    ? juce::File(assetXml->getStringAttribute("doomImage"))
    : juce::File();
  if (!savedImage.getFullPathName().isEmpty() && hasChdHeader(savedImage))
    attachDoomImage(savedImage);
  else
    discoverDoomAssets();
  if (selectedPatch >= 0)
    selectPatchById(selectedPatch);
  applySelectedReleaseEvidence();
}

void RedCorridorMoodXAudioProcessor::beginMidiLearn(const juce::String& parameterId)
{
  const auto target = redcorridor::midi::MidiMappingState::targetForParameter(
    parameterId.toStdString());
  if (target < 0)
    return;
  midiMappings_.beginLearn(static_cast<std::size_t>(target));
  sendChangeMessage();
}

void RedCorridorMoodXAudioProcessor::clearMidiMapping(const juce::String& parameterId)
{
  const auto target = redcorridor::midi::MidiMappingState::targetForParameter(
    parameterId.toStdString());
  if (target < 0)
    return;
  midiMappings_.clearMapping(static_cast<std::size_t>(target));
  sendChangeMessage();
}

int RedCorridorMoodXAudioProcessor::midiControllerForParameter(
  const juce::String& parameterId) const
{
  const auto target = redcorridor::midi::MidiMappingState::targetForParameter(
    parameterId.toStdString());
  return target >= 0 ? midiMappings_.mapping(static_cast<std::size_t>(target)) : -1;
}

juce::String RedCorridorMoodXAudioProcessor::midiLearnStatusText() const
{
  const auto status = midiMappings_.status();
  const auto targetName = [status](int target)
  {
    return target >= 0 && target < static_cast<int>(redcorridor::midi::learnTargets.size())
      ? juce::String(redcorridor::midi::learnTargets[static_cast<std::size_t>(target)]
                       .displayName.data())
      : juce::String();
  };

  switch (status.event)
  {
    case redcorridor::midi::LearnEvent::waiting:
      return "LEARN  /  MOVE A CONTROLLER FOR " + targetName(status.target);
    case redcorridor::midi::LearnEvent::learned:
      return "MAPPED  /  CC" + juce::String(status.controller) + " -> "
        + targetName(status.target);
    case redcorridor::midi::LearnEvent::conflict:
      return "CONFLICT  /  CC" + juce::String(status.controller) + " MOVED FROM "
        + targetName(status.displacedTarget) + " TO " + targetName(status.target);
    case redcorridor::midi::LearnEvent::reservedController:
      return "RESERVED  /  CC" + juce::String(status.controller)
        + " KEEPS ITS MIDI PERFORMANCE MEANING; LEARN IS STILL ARMED";
    case redcorridor::midi::LearnEvent::cleared:
      return "UNLEARNED  /  " + targetName(status.target);
    case redcorridor::midi::LearnEvent::idle:
    default:
      return "PITCH BEND +/-2 ST  /  CC1 MOD: RELEASE  /  CC7 VOLUME  /  "
             "CC11 EXPRESSION  /  CC64 SUSTAIN  /  CC91 REVERB";
  }
}

void RedCorridorMoodXAudioProcessor::processMidiMappings(
  const juce::MidiBuffer& midiMessages) noexcept
{
  for (const auto metadata : midiMessages)
  {
    if (metadata.numBytes < 3 || (metadata.data[0] & 0xF0) != 0xB0)
      continue;

    const auto controller = static_cast<int>(metadata.data[1]);
    const auto event = midiMappings_.captureController(controller);
    if (event != redcorridor::midi::LearnEvent::idle)
      triggerAsyncUpdate();

    const auto normalised = static_cast<float>(metadata.data[2]) / 127.0f;
    for (std::size_t target = 0; target < midiLearnParameters_.size(); ++target)
      if (midiMappings_.mapping(target) == controller
          && midiLearnParameters_[target] != nullptr)
      {
        if (redcorridor::midi::learnTargets[target].parameterId == releaseParameter)
          if (auto* follow = parameters_.getParameter(releaseFollowEvidenceParameter))
            follow->setValueNotifyingHost(0.0f);
        if (redcorridor::midi::learnTargets[target].parameterId == reverbDepthParameter
            || redcorridor::midi::learnTargets[target].parameterId == reverbModeParameter)
          if (auto* follow = parameters_.getParameter(reverbFollowEvidenceParameter))
            follow->setValueNotifyingHost(0.0f);
        midiLearnParameters_[target]->setValueNotifyingHost(normalised);
      }
  }
}

void RedCorridorMoodXAudioProcessor::handleAsyncUpdate()
{
  sendChangeMessage();
}

bool RedCorridorMoodXAudioProcessor::attachDoomImage(const juce::File& file)
{
  if (!hasChdHeader(file))
    return false;

  {
    const juce::ScopedLock editLock(libraryEditLock_);
    doomImagePath_ = file.getFullPathName();
  }
  discoverDoomAssets();
  return true;
}

void RedCorridorMoodXAudioProcessor::discoverDoomAssets()
{
  juce::String configuredImagePath;
  {
    const juce::ScopedLock editLock(libraryEditLock_);
    configuredImagePath = doomImagePath_;
  }
  const auto configuredImage = configuredImagePath.isNotEmpty()
    ? juce::File(configuredImagePath) : juce::File();
  const auto defaultImage = defaultAssetDirectory().getChildFile("doom.chd");
  const auto wantsDerived = parameters_.getRawParameterValue(cacheModeParameter)->load() >= 0.5f;
  const auto stableCache = defaultAssetDirectory().getChildFile("Cache");
  const auto tryCacheRoot = [this, wantsDerived](const juce::File& cacheRoot)
  {
    if (wantsDerived)
      return loadDoomPatchCache(cacheRoot.getChildFile("Derived-44k").getChildFile("Patches"),
                                4, "DERIVED 44.1 kHz / 24-bit - transparent 4x, no AI");
    return loadDoomPatchCache(cacheRoot.getChildFile("Patches"), 1,
                              "AUTHENTIC 11.025 kHz / 16-bit decode");
  };
  bool foundReadableImage = false;
  juce::File firstReadableImage;

  const auto tryImage = [this, &foundReadableImage, &firstReadableImage,
                         &tryCacheRoot, wantsDerived](const juce::File& image)
  {
    if (!hasChdHeader(image)
        || (foundReadableImage && image == firstReadableImage))
      return false;

    if (!foundReadableImage)
    {
      const juce::ScopedLock editLock(libraryEditLock_);
      firstReadableImage = image;
      foundReadableImage = true;
      doomImagePath_ = image.getFullPathName();
    }

    if (tryCacheRoot(image.getParentDirectory().getChildFile("Cache")))
    {
      const juce::ScopedLock editLock(libraryEditLock_);
      doomImagePath_ = image.getFullPathName();
      return true;
    }
    if (!wantsDerived && loadDoomPatchCache(image.getParentDirectory().getChildFile("Patches"),
                                            1, "AUTHENTIC 11.025 kHz / 16-bit decode"))
      return true;
    return false;
  };

  // A configured external image/cache wins over the stable library. A verified
  // stable cache is otherwise self-contained playback material: its CHD is
  // provenance for regeneration, not a runtime dependency inside Cubase.
  if (tryImage(configuredImage) || tryCacheRoot(stableCache)
      || tryImage(defaultImage))
    return;

  {
    const juce::ScopedLock editLock(libraryEditLock_);
    cachePath_.clear();
    cacheDescription_.clear();
  }
  assetState_.store(foundReadableImage ? AssetState::chdFoundCacheMissing : AssetState::missing,
                     std::memory_order_release);
  catalogueReady_.store(false, std::memory_order_release);
  publishLibrary(std::make_shared<const LibrarySnapshot>());
}

void RedCorridorMoodXAudioProcessor::selectSample(int index)
{
  const juce::ScopedLock editLock(libraryEditLock_);
  const auto current = library();
  if (current == nullptr || !juce::isPositiveAndBelow(index, static_cast<int>(current->slots.size()))
      || index == current->selectedIndex)
    return;

  auto next = std::make_shared<LibrarySnapshot>(*current);
  next->selectedIndex = index;
  publishLibrary(std::move(next));
  applySelectedReleaseEvidence();
}

void RedCorridorMoodXAudioProcessor::applyReleaseEvidenceForSample(int index)
{
  if (parameters_.getRawParameterValue(releaseFollowEvidenceParameter)->load() < 0.5f)
    return;

  const auto current = library();
  if (current == nullptr || !juce::isPositiveAndBelow(index, static_cast<int>(current->slots.size())))
    return;
  const auto& metadata = current->slots[static_cast<std::size_t>(index)].metadata;
  if (!metadata.hasReleaseEvidence)
    return;

  if (auto* release = parameters_.getParameter(releaseParameter))
    release->setValueNotifyingHost(release->convertTo0to1(metadata.evidencedReleaseSeconds));
}

void RedCorridorMoodXAudioProcessor::applySelectedReleaseEvidence()
{
  applyReleaseEvidenceForSample(selectedSampleIndex());
}

void RedCorridorMoodXAudioProcessor::selectPatchById(int patchId)
{
  const juce::ScopedLock editLock(libraryEditLock_);
  const auto current = library();
  if (current == nullptr)
    return;

  const auto selected = std::find_if(current->slots.begin(), current->slots.end(),
    [patchId](const SampleSlot& slot) { return slot.metadata.patchIndex == patchId; });
  if (selected == current->slots.end())
    return;

  const auto index = static_cast<int>(std::distance(current->slots.begin(), selected));
  if (index == current->selectedIndex)
    return;

  auto next = std::make_shared<LibrarySnapshot>(*current);
  next->selectedIndex = index;
  publishLibrary(std::move(next));
  applySelectedReleaseEvidence();
}

int RedCorridorMoodXAudioProcessor::sampleCount() const
{
  const auto current = library();
  return current != nullptr ? static_cast<int>(current->slots.size()) : 0;
}

int RedCorridorMoodXAudioProcessor::selectedSampleIndex() const
{
  const auto current = library();
  return current != nullptr ? current->selectedIndex : -1;
}

RedCorridorMoodXAudioProcessor::SampleListItem
RedCorridorMoodXAudioProcessor::sampleListItem(int index) const
{
  const auto current = library();
  if (current == nullptr || !juce::isPositiveAndBelow(index, static_cast<int>(current->slots.size())))
    return {};

  const auto& slot = current->slots[static_cast<std::size_t>(index)];
  return {
    slot.path,
    slot.displayName,
    slot.detail,
    slot.metadata.usage,
    slot.metadata.category,
    slot.metadata.sequence,
    slot.metadata.evidencedReleaseSeconds,
    slot.metadata.releaseSrRegister,
    slot.metadata.hasReleaseEvidence,
    slot.metadata.releaseEvidenceClamped,
    slot.sample != nullptr,
    slot.metadata.nativeLoopEnabled,
    slot.metadata.patchIndex,
    slot.metadata.role,
    slot.metadata.evidence
  };
}

RedCorridorMoodXAudioProcessor::AssetStatus
RedCorridorMoodXAudioProcessor::assetStatus() const
{
  const juce::ScopedLock editLock(libraryEditLock_);
  AssetStatus status;
  status.state = assetState_.load(std::memory_order_acquire);
  status.catalogueReady = catalogueReady_.load(std::memory_order_acquire);
  status.doomImagePath = doomImagePath_;
  status.cachePath = cachePath_;

  switch (status.state)
  {
    case AssetState::ready:
      status.message = status.catalogueReady
        ? "READY - " + cacheDescription_ + " / labelled loops"
        : "LIMITED - " + cacheDescription_ + " / catalogue missing";
      break;
    case AssetState::chdFoundCacheMissing:
      status.message = "DISABLED - CHD found, patch cache is missing";
      break;
    case AssetState::missing:
    default:
      status.message = "DISABLED - Doom CHD not found (safe silence)";
      break;
  }
  return status;
}

juce::AudioProcessorValueTreeState::ParameterLayout
RedCorridorMoodXAudioProcessor::createParameterLayout()
{
  juce::AudioProcessorValueTreeState::ParameterLayout layout;
  // Stable first-eight ordering for Cubase Focus/VST Quick Controls.
  layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID(outputGainParameter, 1), "Output",
    juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f), 0.0f,
    juce::AudioParameterFloatAttributes().withLabel("dB")));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID(reverbDepthParameter, 1), "Reverb Depth",
    juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.30f));

  auto releaseRange = juce::NormalisableRange<float>(0.02f, 30.0f, 0.01f);
  releaseRange.setSkewForCentre(4.0f);
  layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID(releaseParameter, 1), "Release", releaseRange, 0.8f,
    juce::AudioParameterFloatAttributes().withLabel("s")));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID(loopCrossfadeParameter, 1), "Loop Crossfade",
    juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 25.0f,
    juce::AudioParameterFloatAttributes().withLabel("ms")));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID(alchemyDepthParameter, 1), "PMON Depth",
    juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID(alchemyTuneParameter, 1), "Modulator Tune",
    juce::NormalisableRange<float>(-48.0f, 24.0f, 1.0f), -12.0f,
    juce::AudioParameterFloatAttributes().withLabel("st")));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
    juce::ParameterID(alchemyNoiseShiftParameter, 1), "Noise Shift",
    juce::NormalisableRange<float>(0.0f, 15.0f, 1.0f), 8.0f));
  layout.add(std::make_unique<juce::AudioParameterChoice>(
    juce::ParameterID(alchemyNoiseStepParameter, 1), "Noise Step",
    noiseStepNames(), 0));

  layout.add(std::make_unique<juce::AudioParameterChoice>(
    juce::ParameterID(playbackModeParameter, 1), "Playback", playbackModeNames(), 0,
    juce::AudioParameterChoiceAttributes().withAutomatable(false)));
  layout.add(std::make_unique<juce::AudioParameterChoice>(
    juce::ParameterID(cacheModeParameter, 1), "Sample Cache", cacheModeNames(), 0,
    juce::AudioParameterChoiceAttributes().withAutomatable(false)));
  layout.add(std::make_unique<juce::AudioParameterChoice>(
    juce::ParameterID(reverbModeParameter, 1), "Reverb", reverbModeNames(), 0,
    juce::AudioParameterChoiceAttributes().withAutomatable(false)));
  layout.add(std::make_unique<juce::AudioParameterBool>(
    juce::ParameterID(reverbFollowEvidenceParameter, 1), "Follow Patch Reverb Evidence", true,
    juce::AudioParameterBoolAttributes().withAutomatable(false)));
  layout.add(std::make_unique<juce::AudioParameterBool>(
    juce::ParameterID(releaseFollowEvidenceParameter, 1), "Follow Patch Release Evidence", true,
    juce::AudioParameterBoolAttributes().withAutomatable(false)));
  layout.add(std::make_unique<juce::AudioParameterBool>(
    juce::ParameterID(loopParameter, 1), "Legacy Loop", false,
    juce::AudioParameterBoolAttributes().withAutomatable(false)));
  layout.add(std::make_unique<juce::AudioParameterBool>(
    juce::ParameterID(alchemyEnabledParameter, 1), "SPU Voice Alchemy", false));
  layout.add(std::make_unique<juce::AudioParameterChoice>(
    juce::ParameterID(alchemySourceParameter, 1), "Alchemy Modulator",
    alchemySourceNames(), 0));
  layout.add(std::make_unique<juce::AudioParameterBool>(
    juce::ParameterID(alchemyMonitorParameter, 1), "Monitor Modulator", false));
  return layout;
}

std::shared_ptr<const RedCorridorMoodXAudioProcessor::LibrarySnapshot>
RedCorridorMoodXAudioProcessor::library() const noexcept
{
  return std::atomic_load(&library_);
}

void RedCorridorMoodXAudioProcessor::publishLibrary(
  std::shared_ptr<const LibrarySnapshot> next)
{
  const redcorridor::sampler::SampleData* selected = nullptr;
  if (next != nullptr
      && juce::isPositiveAndBelow(next->selectedIndex, static_cast<int>(next->slots.size())))
    selected = next->slots[static_cast<std::size_t>(next->selectedIndex)].sample.get();

  std::atomic_store(&library_, std::move(next));
  selectedSample_.store(selected, std::memory_order_release);
  sendChangeMessage();
}

RedCorridorMoodXAudioProcessor::SampleSlot
RedCorridorMoodXAudioProcessor::loadSlot(
  const juce::String& path, redcorridor::sampler::PatchMetadata metadata)
{
  const juce::File file(path);
  if (metadata.displayName.isEmpty())
    metadata.displayName = file.getFileNameWithoutExtension();
  const auto displayName = metadata.patchIndex >= 0
    ? juce::String::formatted("%03d  ", metadata.patchIndex) + metadata.displayName
    : metadata.displayName;
  const auto behavior = metadata.nativeLoopEnabled ? "NATIVE LOOP" : "ONE SOURCE PASS";
  const auto detail = metadata.category + "  /  " + behavior + "  /  " + metadata.role;
  const auto metadataSignature = metadata.signature();
  const auto fileSize = file.getSize();
  const auto modificationTime = file.getLastModificationTime().toMilliseconds();
  SampleSlot slot {path, displayName, detail, metadata, nullptr};
  if (!file.existsAsFile())
    return slot;

  const auto owned = std::find_if(ownedSamples_.begin(), ownedSamples_.end(),
    [&path, &metadataSignature, fileSize, modificationTime](const OwnedSample& candidate)
    {
      return candidate.path == path && candidate.metadataSignature == metadataSignature
        && candidate.fileSize == fileSize
        && candidate.modificationTimeMilliseconds == modificationTime;
    });
  if (owned != ownedSamples_.end())
  {
    slot.sample = owned->sample;
    return slot;
  }

  std::unique_ptr<juce::AudioFormatReader> reader(formatManager_.createReaderFor(file));
  if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
    return slot;

  const auto maximumFrames = static_cast<juce::int64>(reader->sampleRate * maximumSampleSeconds);
  const auto framesToLoad = juce::jmin(reader->lengthInSamples, maximumFrames);
  slot.sample = redcorridor::sampler::SampleData::decode(
    *reader, framesToLoad, std::move(metadata));
  if (slot.sample != nullptr)
    ownedSamples_.push_back({path, metadataSignature, fileSize, modificationTime, slot.sample});
  return slot;
}

std::vector<redcorridor::sampler::PatchMetadata>
RedCorridorMoodXAudioProcessor::loadPatchCatalogue(const juce::File& patchDirectory,
                                                   bool& verified,
                                                   int sourceFrameScale) const
{
  verified = false;
  constexpr auto patchCount = 122;
  std::vector<redcorridor::sampler::PatchMetadata> catalogue;
  catalogue.reserve(patchCount);
  for (int patch = 0; patch < patchCount; ++patch)
  {
    redcorridor::sampler::PatchMetadata metadata;
    metadata.patchIndex = patch;
    metadata.displayName = juce::String::formatted("Patch %03d", patch);
    metadata.category = patch < 86 ? "SFX" : "Music";
    metadata.role = patch < 86 ? "Unlabelled gameplay source" : "Unlabelled score source";
    metadata.evidence = "Fallback: catalogue unavailable";
    catalogue.push_back(std::move(metadata));
  }

  const auto catalogueFile = patchDirectory.getParentDirectory().getChildFile("patch-catalog.json");
  if (!catalogueFile.existsAsFile())
    return catalogue;

  const auto parsed = juce::JSON::parse(catalogueFile.loadFileAsString());
  const auto* root = parsed.getDynamicObject();
  if (root == nullptr || static_cast<int>(root->getProperty("schemaVersion")) != 2
      || static_cast<int>(root->getProperty("patchCount")) != patchCount)
    return catalogue;

  const auto* patches = root->getProperty("patches").getArray();
  if (patches == nullptr || patches->size() != patchCount)
    return catalogue;

  auto parsedCatalogue = catalogue;
  for (int patch = 0; patch < patchCount; ++patch)
  {
    const auto* entry = patches->getReference(patch).getDynamicObject();
    if (entry == nullptr || static_cast<int>(entry->getProperty("index")) != patch)
      return catalogue;

    auto metadata = parsedCatalogue[static_cast<std::size_t>(patch)];
    metadata.displayName = entry->getProperty("displayName").toString().trim();
    metadata.role = entry->getProperty("role").toString().trim();
    metadata.category = entry->getProperty("category").toString().trim();
    metadata.usage = entry->getProperty("usage").toString().trim();
    metadata.evidence = entry->getProperty("evidence").toString().trim();
    metadata.sequence = sequenceFromUsage(metadata.usage);
    if (metadata.displayName.isEmpty() || metadata.role.isEmpty()
        || (metadata.category != "SFX" && metadata.category != "Music"))
      return catalogue;

    const auto loopValue = entry->getProperty("nativeLoop");
    const auto* loop = loopValue.getDynamicObject();
    if (loop == nullptr)
      return catalogue;
    metadata.nativeLoopEnabled = static_cast<bool>(loop->getProperty("enabled"));
    metadata.nativeLoopStartFrame = static_cast<int>(loop->getProperty("startFrame"));
    metadata.nativeLoopEndFrame = static_cast<int>(loop->getProperty("endFrameExclusive"));
    if (metadata.nativeLoopEnabled
        && (metadata.nativeLoopStartFrame < 0
            || metadata.nativeLoopEndFrame <= metadata.nativeLoopStartFrame))
      return catalogue;
    metadata.nativeLoopStartFrame *= sourceFrameScale;
    metadata.nativeLoopEndFrame *= sourceFrameScale;

    const auto* zones = entry->getProperty("wmdZones").getArray();
    if (zones == nullptr || zones->isEmpty())
      return catalogue;
    const juce::DynamicObject* selectedZone = nullptr;
    for (const auto& zoneValue : *zones)
    {
      const auto* zone = zoneValue.getDynamicObject();
      if (zone == nullptr)
        return catalogue;
      if (selectedZone == nullptr)
        selectedZone = zone;
      if (static_cast<int>(zone->getProperty("noteLow")) <= 60
          && static_cast<int>(zone->getProperty("noteHigh")) >= 60)
      {
        selectedZone = zone;
        break;
      }
    }
    const auto srText = selectedZone != nullptr
      ? selectedZone->getProperty("srHex").toString().trim() : juce::String();
    if (!srText.startsWithIgnoreCase("0x") || srText.length() != 6)
      return catalogue;
    const auto srRegister = static_cast<std::uint16_t>(srText.substring(2).getHexValue32());
    const auto releaseEvidence = redcorridor::research::spuReleaseEvidence(srRegister);
    metadata.evidencedReleaseSeconds = releaseEvidence.seconds;
    metadata.releaseSrRegister = srRegister;
    metadata.hasReleaseEvidence = true;
    metadata.releaseEvidenceClamped = releaseEvidence.clampedToHostRange;
    parsedCatalogue[static_cast<std::size_t>(patch)] = std::move(metadata);
  }
  verified = true;
  return parsedCatalogue;
}

bool RedCorridorMoodXAudioProcessor::loadDoomPatchCache(
  const juce::File& patchDirectory, int sourceFrameScale,
  const juce::String& cacheDescription)
{
  if (!patchDirectory.isDirectory())
    return false;

  if (sourceFrameScale != 1)
  {
    const auto manifestFile = patchDirectory.getParentDirectory()
      .getChildFile("derived-cache-manifest.json");
    if (!manifestFile.existsAsFile())
      return false;
    const auto parsed = juce::JSON::parse(manifestFile.loadFileAsString());
    const auto* manifest = parsed.getDynamicObject();
    if (manifest == nullptr
        || static_cast<int>(manifest->getProperty("schemaVersion")) != 1
        || manifest->getProperty("mode").toString() != "transparent-bandlimited-4x"
        || static_cast<int>(manifest->getProperty("sampleRate")) != 44'100
        || static_cast<int>(manifest->getProperty("bitsPerSample")) != 24
        || static_cast<int>(manifest->getProperty("sourceFrameScale")) != sourceFrameScale
        || static_cast<int>(manifest->getProperty("patchCount")) != 122)
      return false;
  }

  juce::Array<juce::File> files;
  patchDirectory.findChildFiles(files, juce::File::findFiles, false, "*.wav");
  std::sort(files.begin(), files.end(), [](const juce::File& left, const juce::File& right)
  {
    return left.getFileName().compareIgnoreCase(right.getFileName()) < 0;
  });
  if (files.size() != 122)
    return false;

  bool catalogueVerified = false;
  const auto catalogue = loadPatchCatalogue(patchDirectory, catalogueVerified,
                                             sourceFrameScale);
  const juce::ScopedLock editLock(libraryEditLock_);
  auto selectedPatchId = defaultPatchId;
  const auto current = library();
  if (current != nullptr
      && juce::isPositiveAndBelow(current->selectedIndex,
                                  static_cast<int>(current->slots.size())))
  {
    const auto currentPatchId = current->slots[static_cast<std::size_t>(
      current->selectedIndex)].metadata.patchIndex;
    if (currentPatchId >= 0)
      selectedPatchId = currentPatchId;
  }

  auto next = std::make_shared<LibrarySnapshot>();
  for (int patch = 0; patch < files.size(); ++patch)
  {
    const auto& file = files.getReference(patch);
    if (file.getFileName() != juce::String::formatted("Patch %03d.wav", patch))
      return false;

    auto slot = loadSlot(file.getFullPathName(),
                         catalogue[static_cast<std::size_t>(patch)]);
    if (slot.sample == nullptr)
      return false;
    next->slots.push_back(std::move(slot));
  }
  const auto restored = std::find_if(next->slots.begin(), next->slots.end(),
    [selectedPatchId](const SampleSlot& slot)
    {
      return slot.metadata.patchIndex == selectedPatchId;
    });
  next->selectedIndex = restored != next->slots.end()
    ? static_cast<int>(std::distance(next->slots.begin(), restored))
    : 0;
  cachePath_ = patchDirectory.getFullPathName();
  cacheDescription_ = cacheDescription;
  catalogueReady_.store(catalogueVerified, std::memory_order_release);
  assetState_.store(AssetState::ready, std::memory_order_release);
  publishLibrary(std::move(next));
  // A library refresh is not a patch-selection gesture.
  if (current == nullptr || current->slots.empty())
    applySelectedReleaseEvidence();
  return true;
}

juce::File RedCorridorMoodXAudioProcessor::defaultAssetDirectory()
{
  const auto localAppData = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", {});
  if (localAppData.isEmpty())
    return {};

  return juce::File(localAppData)
    .getChildFile("Gehenna2035")
    .getChildFile("Red Corridor MooD-X")
    .getChildFile("Assets");
}

bool RedCorridorMoodXAudioProcessor::hasChdHeader(const juce::File& file)
{
  if (!file.existsAsFile() || !file.hasFileExtension("chd"))
    return false;

  juce::FileInputStream stream(file);
  if (!stream.openedOk())
    return false;

  std::array<char, 8> header {};
  if (stream.read(header.data(), static_cast<int>(header.size()))
      != static_cast<int>(header.size()))
    return false;

  constexpr std::array<char, 8> chdMagic {'M', 'C', 'o', 'm', 'p', 'r', 'H', 'D'};
  return std::memcmp(header.data(), chdMagic.data(), chdMagic.size()) == 0;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
  return new RedCorridorMoodXAudioProcessor();
}
