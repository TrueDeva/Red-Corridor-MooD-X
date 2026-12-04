#include "Dsp/PsxReverb.h"
#include "Midi/MidiMappingState.h"
#include "Research/DoomReverbEvidence.h"
#include "Research/ReverbTailEvidence.h"
#include "Research/SpuReleaseEvidence.h"
#include "Sampler/PsxPitch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace
{

using redcorridor::dsp::PsxReverb;
using redcorridor::dsp::ReverbMode;

struct ExpectedPreset
{
  ReverbMode mode;
  std::string_view name;
  std::size_t workAreaBytes;
};

constexpr std::array expectedPresets {
  ExpectedPreset {ReverbMode::off, "Off", 16},
  ExpectedPreset {ReverbMode::room, "Room", 9'920},
  ExpectedPreset {ReverbMode::studioA, "Studio A", 8'000},
  ExpectedPreset {ReverbMode::studioB, "Studio B", 18'496},
  ExpectedPreset {ReverbMode::studioC, "Studio C", 28'640},
  ExpectedPreset {ReverbMode::hall, "Hall", 44'512},
  ExpectedPreset {ReverbMode::space, "Space", 63'168},
  ExpectedPreset {ReverbMode::echo, "Echo", 98'368},
  ExpectedPreset {ReverbMode::delay, "Delay", 98'368},
  ExpectedPreset {ReverbMode::pipe, "Pipe", 15'360}
};

int failureCount = 0;

void expect(bool condition, std::string_view message)
{
  if (condition)
    return;

  ++failureCount;
  std::cerr << "FAIL: " << message << '\n';
}

void testPresetMetadata()
{
  expect(PsxReverb::modeCount() == expectedPresets.size(), "preset count");

  for (const auto& expected : expectedPresets)
  {
    expect(PsxReverb::modeName(expected.mode) == expected.name, "preset name");
    expect(PsxReverb::workAreaBytes(expected.mode) == expected.workAreaBytes,
      "preset work-area size");
  }

  const auto invalidMode = static_cast<ReverbMode>(255);
  expect(std::string_view {PsxReverb::modeName(invalidMode)} == "Off",
    "invalid preset name falls back to Off");
  expect(PsxReverb::workAreaBytes(invalidMode) == 16,
    "invalid preset size falls back to Off");
}

void testOffIsSilent()
{
  PsxReverb reverb;
  reverb.setDepth(1.0f);

  for (int frame = 0; frame < 64; ++frame)
  {
    const auto output = reverb.process(0.75f, -0.5f);
    expect(output.left == 0.0f && output.right == 0.0f, "Off output is silent");
  }

  expect(reverb.updateCount() == 0, "Off does not update the reverb network");
}

void testMidiMappingDefaultsLearnAndConflicts()
{
  using redcorridor::midi::LearnEvent;
  using redcorridor::midi::MidiMappingState;

  MidiMappingState mappings;
  expect(mappings.mapping(1) == 91, "CC91 defaults to reverb depth");
  expect(mappings.mapping(2) == 1, "CC1 Mod Wheel defaults to release time");

  mappings.beginLearn(0);
  expect(mappings.captureController(7) == LearnEvent::reservedController,
    "semantic CC7 cannot also learn an unrelated parameter");
  expect(mappings.learningTarget() == 0,
    "a reserved controller leaves MIDI Learn armed");
  expect(mappings.captureController(91) == LearnEvent::conflict,
    "learning an occupied CC reports a conflict");
  expect(mappings.mapping(0) == 91 && mappings.mapping(1) == -1,
    "a conflict moves the CC instead of double-mapping it");

  mappings.clearMapping(0);
  expect(mappings.mapping(0) == -1, "unlearn clears the selected mapping");
  mappings.resetToDefaults();
  expect(mappings.mapping(1) == 91 && mappings.mapping(2) == 1,
    "mapping reset restores semantic defaults");
}

void testHalfRateUpdateCount()
{
  PsxReverb reverb;
  reverb.setMode(ReverbMode::hall);
  reverb.setSampleRate(PsxReverb::referenceOutputRate);

  constexpr auto outputFrames = static_cast<int>(PsxReverb::referenceOutputRate);
  for (int frame = 0; frame < outputFrames; ++frame)
    static_cast<void>(reverb.process(0.0f, 0.0f));

  expect(reverb.updateCount() == static_cast<std::uint64_t>(PsxReverb::reverbUpdateRate),
    "44.1 kHz output produces exactly 22.05 kHz reverb updates");
}

void testImpulseTailsAreFiniteAndNonzero()
{
  PsxReverb reverb;
  reverb.setSampleRate(PsxReverb::referenceOutputRate);
  reverb.setDepth(1.0f);

  constexpr int renderFrames = 3 * static_cast<int>(PsxReverb::referenceOutputRate);

  for (std::size_t presetIndex = 1; presetIndex < expectedPresets.size(); ++presetIndex)
  {
    const auto mode = expectedPresets[presetIndex].mode;
    reverb.setMode(mode);

    double absoluteTailSum = 0.0;
    bool allFinite = true;

    for (int frame = 0; frame < renderFrames; ++frame)
    {
      const auto impulse = frame == 0 ? 0.5f : 0.0f;
      const auto output = reverb.process(impulse, impulse);
      allFinite = allFinite && std::isfinite(output.left) && std::isfinite(output.right);

      if (frame > 1)
        absoluteTailSum += std::abs(output.left) + std::abs(output.right);
    }

    expect(allFinite, "impulse tail remains finite");
    expect(absoluteTailSum > 1.0e-6, "impulse produces a nonzero tail");
  }
}

void testModeChangeClearsTail()
{
  PsxReverb reverb;
  reverb.setSampleRate(PsxReverb::referenceOutputRate);
  reverb.setDepth(1.0f);
  reverb.setMode(ReverbMode::space);

  bool producedTail = false;
  constexpr int primeFrames = 2 * static_cast<int>(PsxReverb::referenceOutputRate);

  for (int frame = 0; frame < primeFrames; ++frame)
  {
    const auto impulse = frame == 0 ? 0.5f : 0.0f;
    const auto output = reverb.process(impulse, impulse);
    producedTail = producedTail || std::abs(output.left) > 1.0e-8f
      || std::abs(output.right) > 1.0e-8f;
  }

  expect(producedTail, "Space is active before changing mode");

  reverb.setMode(ReverbMode::studioA);
  expect(reverb.updateCount() == 0, "mode change resets update position");

  bool foundStaleTail = false;
  for (int frame = 0; frame < 16'384; ++frame)
  {
    const auto output = reverb.process(0.0f, 0.0f);
    foundStaleTail = foundStaleTail || output.left != 0.0f || output.right != 0.0f;
  }

  expect(!foundStaleTail, "mode change clears the previous reverb work area and held output");
}

void testPitchLimitsAreHostRateIndependent()
{
  constexpr std::array hostRates {44'100.0, 48'000.0, 96'000.0, 192'000.0};

  for (const auto hostRate : hostRates)
  {
    const auto maximum = redcorridor::sampler::clampPsxPlaybackIncrement(100.0, hostRate);
    const auto minimum = redcorridor::sampler::clampPsxPlaybackIncrement(0.0, hostRate);
    expect(std::abs(maximum * hostRate - 176'400.0) < 1.0e-9,
      "maximum pitch consumes four 44.1 kHz source samples per PSX tick");
    expect(std::abs(minimum * hostRate - (44'100.0 / 4096.0)) < 1.0e-9,
      "minimum pitch consumes a host-independent source rate");

    const auto derivedMaximum = redcorridor::sampler::clampPsxPlaybackIncrement(
      100.0, hostRate, 4.0);
    const auto derivedMinimum = redcorridor::sampler::clampPsxPlaybackIncrement(
      0.0, hostRate, 4.0);
    expect(std::abs(derivedMaximum * hostRate - 16.0 * 44'100.0) < 1.0e-9,
      "4x cache preserves the authentic upper transposition range");
    expect(std::abs(derivedMinimum * hostRate - 4.0 * 44'100.0 / 4096.0) < 1.0e-9,
      "4x cache preserves the authentic lower transposition range");
  }

  expect(std::abs(redcorridor::sampler::sourceFrameScale(11'025.0) - 1.0) < 1.0e-9,
    "authentic cache uses the original increment bounds");
  expect(std::abs(redcorridor::sampler::sourceFrameScale(44'100.0) - 4.0) < 1.0e-9,
    "derived cache reports four source frames per authentic frame");
}

void testReverbTailEvidenceIsHonestAboutMetricChoice()
{
  using redcorridor::research::ReverbTailDisplay;
  using redcorridor::research::reverbTailEvidence;
  expect(std::abs(reverbTailEvidence(ReverbMode::hall).t30Seconds - 2.060f) < 0.001f,
    "Hall exposes its measured T30 estimate");
  expect(reverbTailEvidence(ReverbMode::space).display == ReverbTailDisplay::t30,
    "Space uses a statistical decay estimate");
  expect(reverbTailEvidence(ReverbMode::delay).display == ReverbTailDisplay::noiseFloorTail,
    "sparse Delay repeats are not mislabelled as RT60");
  expect(reverbTailEvidence(ReverbMode::echo).display == ReverbTailDisplay::sustained,
    "window-limited Echo is labelled sustained instead of a false finite RT60");
  expect(reverbTailEvidence(ReverbMode::off).display == ReverbTailDisplay::none,
    "Off does not claim a decay time");
}

void testSpuReleaseEvidenceDecodesPackedSrRegister()
{
  using redcorridor::research::spuReleaseEvidence;
  const auto quickLinear = spuReleaseEvidence(0x5FCC);
  expect(!quickLinear.exponential && quickLinear.shift == 12,
    "SR bitfields recover linear mode and release shift");
  expect(std::abs(quickLinear.seconds - 0.186f) < 0.002f,
    "linear SR release measures from full level to zero at the SPU clock");

  const auto longExponential = spuReleaseEvidence(0xDFEF);
  expect(longExponential.exponential && longExponential.shift == 15,
    "SR exponential release mode is preserved");
  expect(std::abs(longExponential.seconds - 4.038f) < 0.003f,
    "exponential SR release uses the documented -80 dB perceptual crossing");

  const auto extreme = spuReleaseEvidence(0x5FDE);
  expect(extreme.clampedToHostRange && std::abs(extreme.seconds - 30.0f) < 0.001f,
    "release evidence beyond the instrument range is honestly clamped to 30 seconds");
}

void testDepthChangesLevelWithoutChangingDecayShape()
{
  PsxReverb full;
  PsxReverb quarter;
  full.setMode(ReverbMode::hall);
  quarter.setMode(ReverbMode::hall);
  full.setDepth(1.0f);
  quarter.setDepth(0.25f);

  float largestScaleError = 0.0f;
  for (int frame = 0; frame < 120'000; ++frame)
  {
    const auto impulse = frame == 0 ? 0.12589254f : 0.0f;
    const auto fullWet = full.process(impulse, impulse);
    const auto quarterWet = quarter.process(impulse, impulse);
    largestScaleError = std::max(largestScaleError,
      std::abs(quarterWet.left - fullWet.left * 0.25f));
    largestScaleError = std::max(largestScaleError,
      std::abs(quarterWet.right - fullWet.right * 0.25f));
  }
  expect(largestScaleError < 1.0e-7f,
    "Depth scales wet output without changing the decay trajectory");
}

void testDoomReverbEvidence()
{
  using redcorridor::research::ReverbAuthenticity;
  using redcorridor::research::authenticityForMode;
  using redcorridor::research::evidenceForSequence;

  expect(authenticityForMode(ReverbMode::hall) == ReverbAuthenticity::doomUsed,
    "Hall is labelled Doom-used");
  expect(authenticityForMode(ReverbMode::room) == ReverbAuthenticity::psyqOnly,
    "Room is labelled PsyQ-only");
  expect(authenticityForMode(static_cast<ReverbMode>(255)) == ReverbAuthenticity::custom,
    "unknown programs are labelled custom");

  const auto sequence90 = evidenceForSequence(90);
  expect(sequence90.has_value(), "sequence 90 has recovered map evidence");
  if (sequence90)
  {
    expect(sequence90->assignments.size() == 3,
      "sequence 90 exposes Space, Hall, and Studio C");
    const auto& audition = sequence90->assignments[sequence90->auditionDefaultIndex];
    expect(audition.mode == ReverbMode::space && audition.depth == 0x0FFF,
      "sequence 90 audition default is its most frequent map assignment");
    expect(audition.maps.size() == 2 && audition.maps[0] == 1 && audition.maps[1] == 31,
      "sequence 90 Space assignment preserves both map references");
  }

  const auto sequence94 = evidenceForSequence(94);
  expect(sequence94.has_value() && sequence94->assignments.size() == 2,
    "sequence 94 exposes both recovered assignments");
  expect(!evidenceForSequence(777).has_value(),
    "unknown sequences do not invent reverb evidence");

  std::array<int, static_cast<std::size_t>(ReverbMode::count)> modeCounts {};
  std::array<bool, 60> coveredMaps {};
  for (int sequence = 90; sequence <= 109; ++sequence)
  {
    const auto recovered = evidenceForSequence(sequence);
    expect(recovered.has_value(), "every retail Doom music sequence has map evidence");
    if (!recovered)
      continue;
    for (const auto& assignment : recovered->assignments)
    {
      modeCounts[static_cast<std::size_t>(assignment.mode)]
        += static_cast<int>(assignment.maps.size());
      for (const auto map : assignment.maps)
        coveredMaps[static_cast<std::size_t>(map - 1)] = true;
    }
  }
  expect(modeCounts[static_cast<std::size_t>(ReverbMode::studioA)] == 2,
    "recovered table contains two Studio A map assignments");
  expect(modeCounts[static_cast<std::size_t>(ReverbMode::studioB)] == 10,
    "recovered table contains ten Studio B map assignments");
  expect(modeCounts[static_cast<std::size_t>(ReverbMode::studioC)] == 11,
    "recovered table contains eleven Studio C map assignments");
  expect(modeCounts[static_cast<std::size_t>(ReverbMode::hall)] == 23,
    "recovered table contains twenty-three Hall map assignments");
  expect(modeCounts[static_cast<std::size_t>(ReverbMode::space)] == 13,
    "recovered table contains thirteen Space map assignments");
  expect(std::count(coveredMaps.begin(), coveredMaps.end(), true) == 59,
    "all 59 active retail map assignments are represented");
  expect(std::abs(redcorridor::research::normalisedDepth(0x1FFF) - 0.2499771f)
           < 1.0e-5f,
    "SPU depth converts to the host-normalised control");
}

} // namespace

int main()
{
  testPresetMetadata();
  testOffIsSilent();
  testHalfRateUpdateCount();
  testImpulseTailsAreFiniteAndNonzero();
  testModeChangeClearsTail();
  testPitchLimitsAreHostRateIndependent();
  testReverbTailEvidenceIsHonestAboutMetricChoice();
  testSpuReleaseEvidenceDecodesPackedSrRegister();
  testDepthChangesLevelWithoutChangingDecayShape();
  testDoomReverbEvidence();
  testMidiMappingDefaultsLearnAndConflicts();

  if (failureCount != 0)
  {
    std::cerr << failureCount << " PsxReverb test assertion(s) failed.\n";
    return EXIT_FAILURE;
  }

  std::cout << "PsxReverb tests passed.\n";
  return EXIT_SUCCESS;
}
