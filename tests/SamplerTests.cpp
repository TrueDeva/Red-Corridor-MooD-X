#include "Sampler/PsxSampler.h"
#include "State/LegacyStateMigration.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <numeric>
#include <string_view>
#include <vector>

namespace
{

using redcorridor::sampler::PatchMetadata;
using redcorridor::sampler::PlaybackMode;
using redcorridor::sampler::PsxSampler;
using redcorridor::sampler::SampleData;
using redcorridor::sampler::AlchemyModulatorSource;
using redcorridor::sampler::VoiceAlchemyParameters;

constexpr auto fixtureSampleRate = 44'100.0;
int failureCount = 0;

void expect(bool condition, std::string_view message)
{
  if (condition)
    return;

  ++failureCount;
  std::cerr << "FAIL: " << message << '\n';
}

class GeneratedAudioReader final : public juce::AudioFormatReader
{
public:
  explicit GeneratedAudioReader(std::vector<float> samples)
    : AudioFormatReader(nullptr, "generated test fixture"), samples_(std::move(samples))
  {
    sampleRate = fixtureSampleRate;
    bitsPerSample = 32;
    lengthInSamples = static_cast<juce::int64>(samples_.size());
    numChannels = 1;
    usesFloatingPointData = true;
  }

  bool readSamples(int* const* destinationChannels,
                   int numberOfDestinationChannels,
                   int destinationOffset,
                   juce::int64 sourceStart,
                   int numberOfSamples) override
  {
    for (int channel = 0; channel < numberOfDestinationChannels; ++channel)
    {
      if (destinationChannels[channel] == nullptr)
        continue;

      auto* destination = reinterpret_cast<float*>(destinationChannels[channel])
        + destinationOffset;
      for (int frame = 0; frame < numberOfSamples; ++frame)
      {
        const auto sourceFrame = sourceStart + frame;
        destination[frame] = sourceFrame >= 0
          && sourceFrame < static_cast<juce::int64>(samples_.size())
          ? samples_[static_cast<std::size_t>(sourceFrame)] : 0.0f;
      }
    }
    return true;
  }

private:
  std::vector<float> samples_;
};

std::shared_ptr<const SampleData> makeSample(std::vector<float> values,
                                             int nativeLoopStart = 0,
                                             int nativeLoopEnd = 0)
{
  GeneratedAudioReader reader(std::move(values));
  PatchMetadata metadata;
  metadata.patchIndex = 999;
  metadata.displayName = "Generated fixture";
  metadata.evidence = "synthetic-test-data";
  metadata.nativeLoopEnabled = nativeLoopEnd > nativeLoopStart;
  metadata.nativeLoopStartFrame = nativeLoopStart;
  metadata.nativeLoopEndFrame = nativeLoopEnd;
  return SampleData::decode(reader, reader.lengthInSamples, std::move(metadata));
}

juce::MidiBuffer noteOnAt(int frame = 0)
{
  juce::MidiBuffer midi;
  midi.addEvent(juce::MidiMessage::noteOn(1, PsxSampler::rootMidiNote,
                                          static_cast<juce::uint8>(127)), frame);
  return midi;
}

void addController(juce::MidiBuffer& midi, int channel, int controller,
                   int value, int frame)
{
  midi.addEvent(juce::MidiMessage::controllerEvent(channel, controller, value), frame);
}

bool allFinite(const juce::AudioBuffer<float>& buffer)
{
  for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    for (int frame = 0; frame < buffer.getNumSamples(); ++frame)
      if (!std::isfinite(buffer.getSample(channel, frame)))
        return false;
  return true;
}

double absoluteSum(const juce::AudioBuffer<float>& buffer)
{
  double sum = 0.0;
  for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    for (int frame = 0; frame < buffer.getNumSamples(); ++frame)
      sum += std::abs(buffer.getSample(channel, frame));
  return sum;
}

double absoluteDifference(const juce::AudioBuffer<float>& left,
                          const juce::AudioBuffer<float>& right)
{
  double sum = 0.0;
  for (int channel = 0; channel < left.getNumChannels(); ++channel)
    for (int frame = 0; frame < left.getNumSamples(); ++frame)
      sum += std::abs(left.getSample(channel, frame) - right.getSample(channel, frame));
  return sum;
}

void testNativeLoopPlaysIntroOnceThenWrapsEndToStart()
{
  constexpr int loopStart = 5'000;
  constexpr int loopEnd = 6'000;
  std::vector<float> source(6'500, 0.08f);
  for (int frame = loopStart; frame < loopEnd; ++frame)
  {
    const auto phase = static_cast<float>(frame - loopStart)
      / static_cast<float>(loopEnd - loopStart);
    source[static_cast<std::size_t>(frame)] = 0.65f * std::sin(
      juce::MathConstants<float>::twoPi * 3.0f * phase);
  }
  std::fill(source.begin() + loopEnd, source.end(), -0.31f);

  const auto sample = makeSample(std::move(source), loopStart, loopEnd);
  expect(sample != nullptr && sample->hasNativeLoop(), "native loop metadata is accepted");

  PsxSampler sampler;
  sampler.prepare(fixtureSampleRate);
  sampler.setSample(sample.get());
  sampler.setPlaybackMode(PlaybackMode::native);

  juce::AudioBuffer<float> output(2, 7'100);
  output.clear();
  sampler.renderNextBlock(output, noteOnAt());

  // Once the envelope has settled, the first pass through the loop must recur
  // sample-for-sample. The 8-frame inset avoids interpolation taps at the seam.
  float largestCycleDifference = 0.0f;
  for (int offset = 8; offset < 900; ++offset)
    largestCycleDifference = std::max(largestCycleDifference,
      std::abs(output.getSample(0, loopStart + offset)
               - output.getSample(0, loopEnd + offset)));

  expect(largestCycleDifference < 1.0e-5f,
    "native playback wraps from loop end to loop start");
  expect(std::abs(output.getSample(0, 4'700)) > 1.0e-3f,
    "native playback includes the intro on its first pass");
  expect(std::abs(output.getSample(0, 6'700)
                  - output.getSample(0, 4'700)) > 1.0e-2f,
    "native playback does not replay the intro after wrapping");
  expect(sampler.activeVoiceCount() == 1, "native loop remains active while held");
}

void testOneShotStopsEvenWhenNativeLoopExists()
{
  std::vector<float> source(512);
  for (std::size_t frame = 0; frame < source.size(); ++frame)
    source[frame] = 0.5f * std::sin(static_cast<float>(frame) * 0.09f);
  const auto sample = makeSample(std::move(source), 64, 448);

  PsxSampler sampler;
  sampler.prepare(fixtureSampleRate);
  sampler.setSample(sample.get());
  sampler.setPlaybackMode(PlaybackMode::oneShot);

  juce::AudioBuffer<float> output(2, 1'024);
  output.clear();
  sampler.renderNextBlock(output, noteOnAt());

  expect(absoluteSum(output) > 1.0e-3, "one-shot produces audio before its end");
  expect(sampler.activeVoiceCount() == 0, "one-shot stops at the sample end");
  bool tailIsSilent = true;
  for (int frame = 600; frame < output.getNumSamples(); ++frame)
    tailIsSilent = tailIsSilent && output.getSample(0, frame) == 0.0f
      && output.getSample(1, frame) == 0.0f;
  expect(tailIsSilent, "one-shot leaves silence after the sample end");
}

void testSampleReplacementCutsOffOldVoices()
{
  const auto first = makeSample(std::vector<float>(512, 0.4f), 64, 448);
  const auto replacement = makeSample(std::vector<float>(512, -0.2f), 64, 448);
  PsxSampler sampler;
  sampler.prepare(fixtureSampleRate);
  sampler.setSample(first.get());

  juce::AudioBuffer<float> output(2, 256);
  output.clear();
  sampler.renderNextBlock(output, noteOnAt());
  expect(sampler.activeVoiceCount() == 1,
    "the source sample owns an active voice before replacement");

  sampler.setSample(replacement.get());
  expect(sampler.activeVoiceCount() == 0,
    "replacing cache sample data cuts off every voice owned by the old sample");
}

void testDerivedInstrumentLoopIsSmoothAndFinite()
{
  constexpr int sourceLength = 4'096;
  std::vector<float> source(sourceLength);
  for (int frame = 0; frame < sourceLength; ++frame)
  {
    const auto phase = static_cast<float>(frame) / static_cast<float>(sourceLength - 1);
    source[static_cast<std::size_t>(frame)] = 0.8f - 1.6f * phase;
  }
  const auto sample = makeSample(std::move(source));
  expect(sample != nullptr && !sample->hasNativeLoop(),
    "derived-loop fixture has no native repeat metadata");

  PsxSampler sampler;
  sampler.prepare(fixtureSampleRate);
  sampler.setSample(sample.get());
  sampler.setPlaybackMode(PlaybackMode::instrument);
  sampler.setCrossfadeMilliseconds(25.0f);

  juce::AudioBuffer<float> output(2, 20'000);
  output.clear();
  sampler.renderNextBlock(output, noteOnAt());

  float largestSteadyStep = 0.0f;
  for (int frame = 5'000; frame < output.getNumSamples(); ++frame)
    largestSteadyStep = std::max(largestSteadyStep,
      std::abs(output.getSample(0, frame) - output.getSample(0, frame - 1)));

  expect(allFinite(output), "derived loop output remains finite");
  expect(absoluteSum(output) > 1.0, "derived loop produces nonzero sustained audio");
  expect(largestSteadyStep < 0.02f,
    "derived loop crossfade avoids a discontinuity at each repeat");
  expect(sampler.activeVoiceCount() == 1,
    "derived loop remains an instrument while the note is held");
}

void testLongReleaseIsControlledByNoteOffNotTheLoopBoundary()
{
  auto sample = makeSample(std::vector<float>(512, 0.4f), 64, 448);
  PsxSampler sampler;
  sampler.prepare(fixtureSampleRate);
  sampler.setSample(sample.get());
  sampler.setPlaybackMode(PlaybackMode::native);
  sampler.setReleaseSeconds(2.0f);

  constexpr int noteOffFrame = 6'000;
  juce::MidiBuffer midi = noteOnAt();
  midi.addEvent(juce::MidiMessage::noteOff(1, PsxSampler::rootMidiNote), noteOffFrame);
  juce::AudioBuffer<float> firstPass(2, noteOffFrame + 44'100);
  firstPass.clear();
  sampler.renderNextBlock(firstPass, midi);

  expect(sampler.activeVoiceCount() == 1,
    "voice remains active halfway through a two-second release");
  expect(std::abs(firstPass.getSample(0, firstPass.getNumSamples() - 1)) > 1.0e-3f,
    "long release continues audibly across many loop boundaries");

  juce::AudioBuffer<float> secondPass(2, 50'000);
  secondPass.clear();
  sampler.renderNextBlock(secondPass, {});
  expect(sampler.activeVoiceCount() == 0, "voice stops after the configured release time");
  expect(secondPass.getMagnitude(0, 48'000, 2'000) == 0.0f,
    "release completion leaves a silent tail");
}

void testVoiceAlchemyConsumesAdjacentPairs()
{
  auto sample = makeSample(std::vector<float>(2'048, 0.35f), 64, 1'984);
  PsxSampler sampler;
  sampler.prepare(fixtureSampleRate);
  sampler.setSample(sample.get());
  VoiceAlchemyParameters alchemy;
  alchemy.enabled = true;
  sampler.setVoiceAlchemyParameters(alchemy);

  juce::MidiBuffer midi;
  for (int note = 0; note < 12; ++note)
    midi.addEvent(juce::MidiMessage::noteOn(1, PsxSampler::rootMidiNote + note,
                                            static_cast<juce::uint8>(100)), 0);
  juce::AudioBuffer<float> output(2, 256);
  output.clear();
  sampler.renderNextBlock(output, midi);
  expect(sampler.activeVoiceCount() == 24,
    "Voice Alchemy spends two adjacent voices per held note");

  juce::MidiBuffer thirteenth;
  thirteenth.addEvent(juce::MidiMessage::noteOn(
    1, PsxSampler::rootMidiNote + 12, static_cast<juce::uint8>(100)), 0);
  output.clear();
  sampler.renderNextBlock(output, thirteenth);
  expect(sampler.activeVoiceCount() == 24,
    "a thirteenth Alchemy note steals one complete pair without exceeding the SPU budget");
}

void testPmonChangesCarrierAndMonitorIsOptional()
{
  std::vector<float> source(4'096);
  for (std::size_t frame = 0; frame < source.size(); ++frame)
    source[frame] = 0.7f * std::sin(static_cast<float>(frame) * 0.071f);
  auto sample = makeSample(std::move(source), 128, 4'000);

  const auto render = [&sample](float depth, bool monitor)
  {
    PsxSampler sampler;
    sampler.prepare(fixtureSampleRate);
    sampler.setSample(sample.get());
    VoiceAlchemyParameters alchemy;
    alchemy.enabled = true;
    alchemy.modulationDepth = depth;
    alchemy.modulatorSemitones = -12.0f;
    alchemy.monitorModulator = monitor;
    sampler.setVoiceAlchemyParameters(alchemy);
    juce::AudioBuffer<float> output(2, 8'192);
    output.clear();
    sampler.renderNextBlock(output, noteOnAt());
    return output;
  };

  const auto unmodulated = render(0.0f, false);
  const auto modulated = render(0.75f, false);
  const auto monitored = render(0.75f, true);
  expect(allFinite(modulated), "PMON carrier output remains finite");
  expect(absoluteDifference(unmodulated, modulated) > 10.0,
    "PMON depth materially changes carrier playback pitch");
  expect(absoluteDifference(modulated, monitored) > 10.0,
    "modulator monitoring is audible but optional");
}

void testSharedNoiseClockIsDeterministicAndConfigurable()
{
  auto sample = makeSample(std::vector<float>(4'096, 0.45f), 128, 4'000);
  const auto render = [&sample](int shift, int step)
  {
    PsxSampler sampler;
    sampler.prepare(fixtureSampleRate);
    sampler.setSample(sample.get());
    VoiceAlchemyParameters alchemy;
    alchemy.enabled = true;
    alchemy.modulatorSource = AlchemyModulatorSource::spuNoise;
    alchemy.modulationDepth = 1.0f;
    alchemy.noiseShift = shift;
    alchemy.noiseStep = step;
    alchemy.monitorModulator = true;
    sampler.setVoiceAlchemyParameters(alchemy);
    juce::AudioBuffer<float> output(2, 4'096);
    output.clear();
    sampler.renderNextBlock(output, noteOnAt());
    return output;
  };

  const auto first = render(8, 0);
  const auto repeat = render(8, 0);
  const auto faster = render(12, 3);
  expect(absoluteDifference(first, repeat) == 0.0,
    "shared SPU noise restarts deterministically for repeatable research renders");
  expect(absoluteDifference(first, faster) > 10.0,
    "SPU Shift and Step settings alter the shared noise clock");
}

void testPmonFixedPointTransfer()
{
  expect(std::abs(redcorridor::sampler::spuPmonPitchFactor(0.0f, 1.0f) - 1.0f)
           < 1.0e-6f,
    "zero modulator output preserves the carrier base pitch");
  expect(redcorridor::sampler::spuPmonPitchFactor(-1.0f, 1.0f) == 0.0f,
    "full negative PMON reaches the documented zero factor");
  expect(redcorridor::sampler::spuPmonPitchFactor(1.0f, 1.0f) > 1.99f,
    "full positive PMON approaches the documented two-times factor");
}

void testSemanticVolumeExpressionAndChannelIsolation()
{
  auto sample = makeSample(std::vector<float>(2'048, 0.5f), 64, 1'984);
  const auto render = [&sample](int noteChannel, int controllerChannel,
                                int controller)
  {
    PsxSampler sampler;
    sampler.prepare(fixtureSampleRate);
    sampler.setSample(sample.get());
    juce::MidiBuffer midi;
    addController(midi, controllerChannel, controller, 0, 0);
    midi.addEvent(juce::MidiMessage::noteOn(noteChannel, PsxSampler::rootMidiNote,
                                            static_cast<juce::uint8>(127)), 0);
    juce::AudioBuffer<float> output(2, 512);
    output.clear();
    sampler.renderNextBlock(output, midi);
    return absoluteSum(output);
  };

  expect(render(1, 1, 7) == 0.0, "CC7 zero silences its MIDI channel");
  expect(render(1, 1, 11) == 0.0, "CC11 zero silences expression on its MIDI channel");
  expect(render(2, 1, 7) > 1.0,
    "channel volume on channel 1 does not change voices on channel 2");
}

void testSustainAndResetAllControllers()
{
  auto sample = makeSample(std::vector<float>(2'048, 0.5f), 64, 1'984);
  PsxSampler sampler;
  sampler.prepare(fixtureSampleRate);
  sampler.setSample(sample.get());
  sampler.setReleaseSeconds(0.02f);

  juce::MidiBuffer held;
  held.addEvent(juce::MidiMessage::noteOn(1, PsxSampler::rootMidiNote,
                                          static_cast<juce::uint8>(127)), 0);
  addController(held, 1, 64, 127, 100);
  held.addEvent(juce::MidiMessage::noteOff(1, PsxSampler::rootMidiNote), 200);
  juce::AudioBuffer<float> output(2, 512);
  output.clear();
  sampler.renderNextBlock(output, held);
  expect(sampler.activeVoiceCount() == 1,
    "CC64 holds a released key without retriggering it");

  juce::MidiBuffer reset;
  addController(reset, 1, 11, 0, 0);
  addController(reset, 1, 121, 0, 1);
  output.setSize(2, 2'048);
  output.clear();
  sampler.renderNextBlock(output, reset);
  expect(sampler.activeVoiceCount() == 0,
    "CC121 releases notes deferred by sustain");

  juce::MidiBuffer nextNote;
  nextNote.addEvent(juce::MidiMessage::noteOn(1, PsxSampler::rootMidiNote,
                                              static_cast<juce::uint8>(127)), 0);
  output.setSize(2, 512);
  output.clear();
  sampler.renderNextBlock(output, nextNote);
  expect(absoluteSum(output) > 1.0,
    "CC121 restores expression while releasing the sustain pedal");

  PsxSampler volumeSampler;
  volumeSampler.prepare(fixtureSampleRate);
  volumeSampler.setSample(sample.get());
  juce::MidiBuffer volumeReset;
  addController(volumeReset, 1, 7, 0, 0);
  addController(volumeReset, 1, 121, 0, 1);
  volumeReset.addEvent(juce::MidiMessage::noteOn(
    1, PsxSampler::rootMidiNote, static_cast<juce::uint8>(127)), 2);
  output.clear();
  volumeSampler.renderNextBlock(output, volumeReset);
  expect(absoluteSum(output) == 0.0,
    "RP-015 Reset All Controllers does not reset Channel Volume");
}

void testChannelPitchBendMovesActiveAndFutureVoices()
{
  std::vector<float> source(8'192);
  for (std::size_t frame = 0; frame < source.size(); ++frame)
    source[frame] = static_cast<float>(std::sin(
      2.0 * juce::MathConstants<double>::pi
      * 173.0 * static_cast<double>(frame) / fixtureSampleRate));
  auto sample = makeSample(std::move(source), 128, 8'000);

  const auto render = [&sample](bool bendBeforeNote, bool resetBeforeNote)
  {
    PsxSampler sampler;
    sampler.prepare(fixtureSampleRate);
    sampler.setSample(sample.get());
    juce::MidiBuffer midi;
    if (bendBeforeNote)
      midi.addEvent(juce::MidiMessage::pitchWheel(1, 16'383), 0);
    if (resetBeforeNote)
      addController(midi, 1, 121, 0, 1);
    midi.addEvent(juce::MidiMessage::noteOn(
      1, PsxSampler::rootMidiNote, static_cast<juce::uint8>(127)), 2);
    if (!bendBeforeNote && !resetBeforeNote)
      midi.addEvent(juce::MidiMessage::pitchWheel(1, 16'383), 256);
    juce::AudioBuffer<float> output(2, 1'024);
    output.clear();
    sampler.renderNextBlock(output, midi);
    return output;
  };

  const auto activeBend = render(false, false);
  const auto futureBend = render(true, false);
  const auto resetBend = render(true, true);

  PsxSampler centredSampler;
  centredSampler.prepare(fixtureSampleRate);
  centredSampler.setSample(sample.get());
  auto centredMidi = noteOnAt(2);
  juce::AudioBuffer<float> centred(2, 1'024);
  centred.clear();
  centredSampler.renderNextBlock(centred, centredMidi);

  expect(absoluteDifference(activeBend, centred) > 20.0,
    "pitch bend changes voices that are already sounding");
  expect(absoluteDifference(futureBend, centred) > 20.0,
    "pitch bend state applies to notes started after the bend message");
  expect(absoluteDifference(resetBend, centred) < 0.001,
    "CC121 centres pitch bend before the next note");
}

void testGranularCloudStateRetiresToSourceSafely()
{
  juce::ValueTree state("RED_CORRIDOR_STATE");
  const auto addParameter = [&state](const juce::String& id, float value)
  {
    juce::ValueTree parameter("PARAM");
    parameter.setProperty("id", id, nullptr);
    parameter.setProperty("value", value, nullptr);
    state.appendChild(parameter, nullptr);
  };
  addParameter("engineMode", 1.0f);
  addParameter("grainPosition", 0.8f);
  addParameter("grainFreeze", 1.0f);
  addParameter("outputGain", -3.0f);
  juce::ValueTree asset("ASSET");
  asset.setProperty("selectedPatch", 87, nullptr);
  state.appendChild(asset, nullptr);

  expect(redcorridor::state::retireGranularCloud(state),
    "legacy Cloud state is detected and migrated");
  expect(state.getNumChildren() == 2,
    "retired engine and grain parameters are removed");
  expect(state.getChild(0).getProperty("id").toString() == "outputGain",
    "unrelated plug-in parameters are preserved");
  expect(static_cast<int>(state.getChildWithName("ASSET").getProperty("selectedPatch")) == 87,
    "asset state is preserved");
  expect(!redcorridor::state::retireGranularCloud(state),
    "state migration is idempotent");
}

} // namespace

int main()
{
  testNativeLoopPlaysIntroOnceThenWrapsEndToStart();
  testOneShotStopsEvenWhenNativeLoopExists();
  testSampleReplacementCutsOffOldVoices();
  testDerivedInstrumentLoopIsSmoothAndFinite();
  testLongReleaseIsControlledByNoteOffNotTheLoopBoundary();
  testVoiceAlchemyConsumesAdjacentPairs();
  testPmonChangesCarrierAndMonitorIsOptional();
  testSharedNoiseClockIsDeterministicAndConfigurable();
  testPmonFixedPointTransfer();
  testSemanticVolumeExpressionAndChannelIsolation();
  testSustainAndResetAllControllers();
  testChannelPitchBendMovesActiveAndFutureVoices();
  testGranularCloudStateRetiresToSourceSafely();

  if (failureCount != 0)
  {
    std::cerr << failureCount << " sampler test assertion(s) failed.\n";
    return EXIT_FAILURE;
  }

  std::cout << "Sampler tests passed.\n";
  return EXIT_SUCCESS;
}
