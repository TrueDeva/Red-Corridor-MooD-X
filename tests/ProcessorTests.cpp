#include "PluginProcessor.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>

int runUiTests();

namespace
{
int failureCount = 0;

void expect(bool condition, std::string_view message)
{
  if (condition)
    return;
  ++failureCount;
  std::cerr << "FAIL: " << message << '\n';
}

void sendController(RedCorridorMoodXAudioProcessor& processor, int controller,
                    int value)
{
  juce::AudioBuffer<float> output(2, 64);
  juce::MidiBuffer midi;
  midi.addEvent(juce::MidiMessage::controllerEvent(1, controller, value), 0);
  processor.processBlock(output, midi);
}

void testMappedControllerUsesParameterAndPersists()
{
  RedCorridorMoodXAudioProcessor original;
  original.prepareToPlay(44'100.0, 64);
  original.beginMidiLearn("alchemyDepth");
  sendController(original, 23, 96);
  expect(original.midiControllerForParameter("alchemyDepth") == 23,
    "a learned controller is assigned to the selected parameter");
  expect(std::abs(original.parameters().getRawParameterValue("alchemyDepth")->load()
                  - 96.0f / 127.0f) < 0.002f,
    "learned absolute CC input updates the normal APVTS parameter");

  juce::MemoryBlock state;
  original.getStateInformation(state);
  RedCorridorMoodXAudioProcessor restored;
  restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
  expect(restored.midiControllerForParameter("alchemyDepth") == 23,
    "learned mappings survive plug-in state reload");
  expect(restored.midiControllerForParameter("reverbDepth") == 91,
    "unmodified semantic defaults survive beside learned mappings");

  restored.clearMidiMapping("alchemyDepth");
  restored.getStateInformation(state);
  RedCorridorMoodXAudioProcessor unlearned;
  unlearned.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
  expect(unlearned.midiControllerForParameter("alchemyDepth") == -1,
    "an explicitly unlearned mapping remains absent after reload");
}

void testModWheelDefaultsToManualRelease()
{
  RedCorridorMoodXAudioProcessor processor;
  processor.prepareToPlay(44'100.0, 64);
  expect(processor.midiControllerForParameter("releaseSeconds") == 1,
    "CC1 Mod Wheel is the fresh default Release mapping");
  sendController(processor, 1, 96);
  expect(processor.parameters().getRawParameterValue("releaseFollowEvidence")->load() < 0.5f,
    "moving the mapped Release controller disables patch-evidence following");
  const auto* releaseParameter = processor.parameters().getParameter("releaseSeconds");
  const auto expected = releaseParameter->convertFrom0to1(96.0f / 127.0f);
  expect(std::abs(processor.parameters().getRawParameterValue("releaseSeconds")->load()
                  - expected) < 0.011f,
    "Mod Wheel drives the complete host Release range");
}

void testQuickControlParameterOrder()
{
  RedCorridorMoodXAudioProcessor processor;
  const char* expected[] {"Output", "Reverb Depth", "Release", "Loop Crossfade",
                          "PMON Depth", "Modulator Tune", "Noise Shift", "Noise Step"};
  const auto& parameters = processor.getParameters();
  expect(parameters.size() >= 8, "processor exposes at least eight host parameters");
  for (int index = 0; index < 8 && index < parameters.size(); ++index)
    expect(parameters[index]->getName(64) == expected[index],
      "first eight parameters keep the deliberate Quick Control order");
}

void testFreshInstanceReleaseDefault()
{
  RedCorridorMoodXAudioProcessor processor;
  const auto* release = processor.parameters().getRawParameterValue("releaseSeconds");
  expect(release != nullptr, "the performance release parameter exists");
  const auto item = processor.sampleListItem(processor.selectedSampleIndex());
  const auto expected = item.hasReleaseEvidence ? item.evidencedReleaseSeconds : 0.8f;
  expect(release != nullptr && std::abs(release->load() - expected) < 0.011f,
    "a fresh instance follows the selected patch SR evidence or the safe fallback");

  auto* follow = processor.parameters().getParameter("releaseFollowEvidence");
  expect(follow != nullptr, "the release-evidence follow control exists");
  if (follow != nullptr && release != nullptr)
  {
    follow->setValueNotifyingHost(0.0f);
    auto* releaseParameter = processor.parameters().getParameter("releaseSeconds");
    releaseParameter->setValueNotifyingHost(releaseParameter->convertTo0to1(2.5f));
    juce::MemoryBlock state;
    processor.getStateInformation(state);
    RedCorridorMoodXAudioProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    expect(std::abs(restored.parameters().getRawParameterValue("releaseSeconds")->load()
                    - 2.5f) < 0.011f,
      "a saved manual release remains authoritative when evidence-follow is disabled");
  }
}

void testCatalogueFilterPreferencePersistsWithoutChangingSound()
{
  RedCorridorMoodXAudioProcessor original;
  const auto selectedBefore = original.selectedSampleIndex();
  expect(!original.nativeLoopFilterEnabled(),
    "the catalogue opens with the complete patch set by default");
  original.setNativeLoopFilterEnabled(true);
  expect(original.selectedSampleIndex() == selectedBefore,
    "changing the catalogue filter does not change the sounding patch");

  juce::MemoryBlock state;
  original.getStateInformation(state);
  RedCorridorMoodXAudioProcessor restored;
  restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
  expect(restored.nativeLoopFilterEnabled(),
    "the native-loop browser preference survives plug-in state reload");
  expect(restored.selectedSampleIndex() == selectedBefore,
    "restoring the browser preference does not manufacture a patch change");
}

void testPreparedCachesIfPresent()
{
  const auto localAppData = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", {});
  const auto cache = juce::File(localAppData)
    .getChildFile("Gehenna2035").getChildFile("Red Corridor MooD-X")
    .getChildFile("Assets").getChildFile("Cache");
  if (!cache.getChildFile("Patches").isDirectory())
    return;

  RedCorridorMoodXAudioProcessor processor;
  expect(processor.assetStatus().state == RedCorridorMoodXAudioProcessor::AssetState::ready,
    "a complete authentic cache loads without making the CHD a runtime dependency");
  expect(processor.sampleCount() == 122,
    "the prepared authentic cache exposes all 122 patches");

  constexpr int selectedPatch = 114;
  processor.selectSample(selectedPatch);
  expect(processor.selectedSampleIndex() == selectedPatch,
    "the test patch can be selected before a cache transition");

  processor.discoverDoomAssets();
  expect(processor.selectedSampleIndex() == selectedPatch,
    "an authentic-cache rescan preserves patch identity");

  processor.prepareToPlay(96'000.0, 128);
  expect(processor.selectedSampleIndex() == selectedPatch,
    "host sample-rate reinitialisation preserves patch identity");

  if (!cache.getChildFile("Derived-44k").getChildFile("Patches").isDirectory())
    return;
  auto* cacheMode = processor.parameters().getParameter("cacheMode");
  expect(cacheMode != nullptr, "the explicit cache-mode parameter exists");
  if (cacheMode == nullptr)
    return;
  cacheMode->setValueNotifyingHost(1.0f);
  processor.discoverDoomAssets();
  expect(processor.assetStatus().state == RedCorridorMoodXAudioProcessor::AssetState::ready,
    "the verified derived 44.1 kHz cache loads on explicit opt-in");
  expect(processor.assetStatus().cachePath.containsIgnoreCase("Derived-44k"),
    "derived-cache status never masquerades as the authentic source cache");
  expect(processor.selectedSampleIndex() == selectedPatch,
    "switching to the derived cache preserves patch identity");

  juce::MemoryBlock state;
  processor.getStateInformation(state);
  RedCorridorMoodXAudioProcessor restored;
  restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
  expect(restored.selectedSampleIndex() == selectedPatch,
    "state restoration resolves the stable patch identity");

  cacheMode->setValueNotifyingHost(0.0f);
  processor.discoverDoomAssets();
  expect(processor.selectedSampleIndex() == selectedPatch,
    "switching back to the authentic cache preserves patch identity");
}
} // namespace

int main()
{
  juce::ScopedJuceInitialiser_GUI gui;
  testMappedControllerUsesParameterAndPersists();
  testModWheelDefaultsToManualRelease();
  testQuickControlParameterOrder();
  testFreshInstanceReleaseDefault();
  testCatalogueFilterPreferencePersistsWithoutChangingSound();
  testPreparedCachesIfPresent();
  failureCount += runUiTests();
  if (failureCount != 0)
  {
    std::cerr << failureCount << " processor test assertion(s) failed.\n";
    return EXIT_FAILURE;
  }
  std::cout << "Processor tests passed.\n";
  return EXIT_SUCCESS;
}
