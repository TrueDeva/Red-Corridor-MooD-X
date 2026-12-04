#include "PsxSampler.h"
#include "PsxPitch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace redcorridor::sampler
{
namespace
{
constexpr auto gaussianPhases = 256;
constexpr auto centreGain = 0.70710678118f;
constexpr auto attackSeconds = 0.005;
constexpr auto decaySeconds = 0.080;
constexpr auto sustainLevel = 0.78f;
constexpr auto minimumLoopFrames = 32;
constexpr auto defaultPitchBendRangeSemitones = 2.0f;

using GaussianRow = std::array<float, 4>;
using GaussianTable = std::array<GaussianRow, gaussianPhases>;

const GaussianTable gaussianTable = []
{
  GaussianTable table {};
  for (int phase = 0; phase < gaussianPhases; ++phase)
  {
    const auto fraction = static_cast<double>(phase) / gaussianPhases;
    double sum = 0.0;
    for (int tap = 0; tap < 4; ++tap)
    {
      const auto samplePosition = static_cast<double>(tap - 1);
      const auto distance = samplePosition - fraction;
      const auto weight = std::exp(-2.0 * distance * distance);
      table[static_cast<std::size_t>(phase)][static_cast<std::size_t>(tap)]
        = static_cast<float>(weight);
      sum += weight;
    }

    for (auto& weight : table[static_cast<std::size_t>(phase)])
      weight = static_cast<float>(weight / sum);
  }
  return table;
}();

std::pair<int, int> findAudibleBounds(const juce::AudioBuffer<float>& mono)
{
  const auto length = mono.getNumSamples();
  if (length <= 0)
    return {0, 0};

  const auto* samples = mono.getReadPointer(0);
  float peak = 0.0f;
  for (int frame = 0; frame < length; ++frame)
    peak = std::max(peak, std::abs(samples[frame]));

  if (peak <= 1.0e-6f)
    return {0, length};

  const auto threshold = std::max(1.0e-5f, peak * 0.015f);
  auto first = 0;
  while (first < length && std::abs(samples[first]) < threshold)
    ++first;

  auto end = length;
  while (end > first && std::abs(samples[end - 1]) < threshold)
    --end;

  if (end - first < minimumLoopFrames)
    return {0, length};

  return {first, end};
}
} // namespace

juce::String PatchMetadata::signature() const
{
  return juce::String(patchIndex) + "|" + displayName + "|" + role + "|"
    + category + "|" + usage + "|" + evidence + "|" + juce::String(sequence) + "|"
    + juce::String(evidencedReleaseSeconds, 6) + "|"
    + juce::String(static_cast<int>(releaseSrRegister)) + "|"
    + juce::String(hasReleaseEvidence ? 1 : 0) + "|"
    + juce::String(nativeLoopEnabled ? 1 : 0) + "|"
    + juce::String(nativeLoopStartFrame) + "|" + juce::String(nativeLoopEndFrame);
}

SampleData::SampleData(juce::AudioBuffer<float> monoPcm, double sourceSampleRate,
                       PatchMetadata metadata, int instrumentLoopStart,
                       int instrumentLoopEnd)
  : monoPcm_(std::move(monoPcm)),
    sourceSampleRate_(sourceSampleRate),
    metadata_(std::move(metadata)),
    instrumentLoopStart_(instrumentLoopStart),
    instrumentLoopEnd_(instrumentLoopEnd)
{
}

std::shared_ptr<const SampleData> SampleData::decode(juce::AudioFormatReader& reader,
                                                     juce::int64 framesToLoad,
                                                     PatchMetadata metadata)
{
  if (reader.sampleRate <= 0.0 || reader.lengthInSamples <= 0 || framesToLoad <= 0)
    return {};

  const auto boundedFrames = juce::jmin(reader.lengthInSamples, framesToLoad);
  if (boundedFrames > static_cast<juce::int64>(std::numeric_limits<int>::max()))
    return {};

  const auto frameCount = static_cast<int>(boundedFrames);
  const auto sourceChannels = juce::jlimit(1, 2, static_cast<int>(reader.numChannels));
  juce::AudioBuffer<float> source(sourceChannels, frameCount);
  source.clear();
  if (!reader.read(&source, 0, frameCount, 0, true, sourceChannels > 1))
    return {};

  juce::AudioBuffer<float> mono(1, frameCount);
  auto* destination = mono.getWritePointer(0);
  const auto* left = source.getReadPointer(0);
  const auto* right = sourceChannels > 1 ? source.getReadPointer(1) : nullptr;
  for (int frame = 0; frame < frameCount; ++frame)
  {
    const auto value = right != nullptr ? 0.5f * (left[frame] + right[frame]) : left[frame];
    destination[frame] = std::isfinite(value) ? juce::jlimit(-1.0f, 1.0f, value) : 0.0f;
  }

  metadata.nativeLoopEnabled = metadata.nativeLoopEnabled
    && metadata.nativeLoopStartFrame >= 0
    && metadata.nativeLoopEndFrame <= frameCount
    && metadata.nativeLoopEndFrame - metadata.nativeLoopStartFrame >= minimumLoopFrames;
  if (!metadata.nativeLoopEnabled)
  {
    metadata.nativeLoopStartFrame = 0;
    metadata.nativeLoopEndFrame = 0;
  }

  auto [instrumentStart, instrumentEnd] = findAudibleBounds(mono);
  if (metadata.nativeLoopEnabled)
  {
    instrumentStart = metadata.nativeLoopStartFrame;
    instrumentEnd = metadata.nativeLoopEndFrame;
  }

  return std::shared_ptr<const SampleData>(
    new SampleData(std::move(mono), reader.sampleRate, std::move(metadata),
                   instrumentStart, instrumentEnd));
}

float SampleData::valueAt(int index) const noexcept
{
  return monoPcm_.getSample(0, index);
}

void PsxSampler::prepare(double outputSampleRate)
{
  outputSampleRate_ = outputSampleRate > 1.0 ? outputSampleRate : 44100.0;
  noise_.prepare(outputSampleRate_);
  reset();
}

void PsxSampler::reset() noexcept
{
  for (auto& voice : voices_)
    stopVoice(voice);
  channelVolume_.fill(1.0f);
  channelExpression_.fill(1.0f);
  channelPitchBendSemitones_.fill(0.0f);
  sustainPedal_.fill(false);
  nextVoiceAge_ = 1;
  noise_.reset();
}

void PsxSampler::setSample(const SampleData* sample) noexcept
{
  if (sample == currentSample_)
    return;

  for (auto& voice : voices_)
    stopVoice(voice);
  currentSample_ = sample;
}

void PsxSampler::setReleaseSeconds(float seconds) noexcept
{
  releaseSeconds_ = juce::jlimit(0.02f, 30.0f, seconds);
}

void PsxSampler::setCrossfadeMilliseconds(float milliseconds) noexcept
{
  crossfadeMilliseconds_ = juce::jlimit(0.0f, 100.0f, milliseconds);
}

void PsxSampler::setVoiceAlchemyParameters(
  const VoiceAlchemyParameters& parameters) noexcept
{
  const auto structuralChange = parameters.enabled != alchemy_.enabled
    || parameters.modulatorSource != alchemy_.modulatorSource;
  alchemy_ = parameters;
  alchemy_.modulationDepth = juce::jlimit(0.0f, 1.0f, alchemy_.modulationDepth);
  alchemy_.modulatorSemitones = juce::jlimit(-48.0f, 24.0f,
                                             alchemy_.modulatorSemitones);
  alchemy_.noiseShift = juce::jlimit(0, 15, alchemy_.noiseShift);
  alchemy_.noiseStep = juce::jlimit(0, 3, alchemy_.noiseStep);
  noise_.setClock(alchemy_.noiseShift, alchemy_.noiseStep);
  if (structuralChange)
    reset();
}

void PsxSampler::renderNextBlock(juce::AudioBuffer<float>& output,
                                 const juce::MidiBuffer& midi,
                                 int startSample,
                                 int numberOfSamples) noexcept
{
  startSample = juce::jlimit(0, output.getNumSamples(), startSample);
  if (numberOfSamples < 0)
    numberOfSamples = output.getNumSamples() - startSample;
  const auto endSample = juce::jlimit(startSample, output.getNumSamples(),
                                      startSample + numberOfSamples);
  auto renderPosition = startSample;

  for (const auto metadata : midi)
  {
    if (metadata.samplePosition < startSample || metadata.samplePosition >= endSample)
      continue;

    const auto eventPosition = juce::jlimit(renderPosition, endSample, metadata.samplePosition);
    renderRange(output, renderPosition, eventPosition - renderPosition);
    renderPosition = eventPosition;
    handleMidi(metadata.data, metadata.numBytes);
  }

  renderRange(output, renderPosition, endSample - renderPosition);
}

int PsxSampler::activeVoiceCount() const noexcept
{
  return static_cast<int>(std::count_if(voices_.begin(), voices_.end(),
    [](const Voice& voice) { return voice.active(); }));
}

void PsxSampler::handleMidi(const std::uint8_t* data, int numberOfBytes) noexcept
{
  if (data == nullptr || numberOfBytes < 1)
    return;

  const auto status = data[0];
  if (status < 0x80 || status >= 0xF0)
    return;

  const auto messageType = static_cast<std::uint8_t>(status & 0xF0);
  const auto midiChannel = static_cast<int>(status & 0x0F) + 1;

  if (messageType == 0x90 && numberOfBytes >= 3 && data[2] != 0)
  {
    startVoice(midiChannel, data[1], static_cast<float>(data[2]) / 127.0f);
    return;
  }

  if ((messageType == 0x80 || messageType == 0x90) && numberOfBytes >= 3)
  {
    for (auto& voice : voices_)
      if (voice.active() && voice.midiChannel == midiChannel
          && voice.midiNote == data[1])
      {
        voice.keyHeld = false;
        if (sustainPedal_[static_cast<std::size_t>(midiChannel - 1)])
          voice.sustained = true;
        else
          releaseVoice(voice);
      }
    return;
  }

  if (messageType == 0xE0 && numberOfBytes >= 3)
  {
    const auto channelIndex = static_cast<std::size_t>(midiChannel - 1);
    const auto value = static_cast<int>(data[1])
      | (static_cast<int>(data[2]) << 7);
    const auto normalised = value >= 8192
      ? static_cast<float>(value - 8192) / 8191.0f
      : static_cast<float>(value - 8192) / 8192.0f;
    channelPitchBendSemitones_[channelIndex]
      = normalised * defaultPitchBendRangeSemitones;
    for (auto& voice : voices_)
      if (voice.active() && voice.midiChannel == midiChannel)
        applyChannelPitchBend(voice);
    return;
  }

  if (messageType != 0xB0 || numberOfBytes < 3)
    return;

  const auto controller = static_cast<int>(data[1]);
  const auto value = static_cast<int>(data[2]);
  const auto channelIndex = static_cast<std::size_t>(midiChannel - 1);
  if (controller == 7)
    channelVolume_[channelIndex] = static_cast<float>(value) / 127.0f;
  else if (controller == 11)
    channelExpression_[channelIndex] = static_cast<float>(value) / 127.0f;
  else if (controller == 64)
  {
    const auto wasDown = sustainPedal_[channelIndex];
    sustainPedal_[channelIndex] = value >= 64;
    if (wasDown && !sustainPedal_[channelIndex])
      for (auto& voice : voices_)
        if (voice.active() && voice.midiChannel == midiChannel && !voice.keyHeld)
          releaseVoice(voice);
  }
  else if (controller == 120)
  {
    for (auto& voice : voices_)
      if (voice.active() && voice.midiChannel == midiChannel)
        stopVoice(voice);
  }
  else if (controller == 121)
  {
    channelExpression_[channelIndex] = 1.0f;
    channelPitchBendSemitones_[channelIndex] = 0.0f;
    sustainPedal_[channelIndex] = false;
    for (auto& voice : voices_)
      if (voice.active() && voice.midiChannel == midiChannel)
      {
        applyChannelPitchBend(voice);
        if (!voice.keyHeld)
          releaseVoice(voice);
      }
  }
  else if (controller == 123)
  {
    for (auto& voice : voices_)
      if (voice.active() && voice.midiChannel == midiChannel)
      {
        voice.keyHeld = false;
        if (sustainPedal_[channelIndex])
          voice.sustained = true;
        else
          releaseVoice(voice);
      }
  }
}

void PsxSampler::startVoice(int midiChannel, int midiNote, float velocity) noexcept
{
  if (currentSample_ == nullptr || currentSample_->lengthInSamples() == 0)
    return;

  if (alchemy_.enabled)
  {
    auto pairIndex = voiceCount;
    for (std::size_t index = 0; index < voiceCount; index += 2)
      if (!voices_[index].active() && !voices_[index + 1].active())
      {
        pairIndex = index;
        break;
      }

    if (pairIndex == voiceCount)
    {
      pairIndex = 0;
      for (std::size_t index = 2; index < voiceCount; index += 2)
        if (voices_[index + 1].age < voices_[pairIndex + 1].age)
          pairIndex = index;
    }

    stopVoice(voices_[pairIndex]);
    stopVoice(voices_[pairIndex + 1]);
    initialiseVoice(voices_[pairIndex], midiChannel, midiNote, velocity,
                    alchemy_.modulatorSemitones, true);
    initialiseVoice(voices_[pairIndex + 1], midiChannel, midiNote, velocity,
                    0.0, false);
    return;
  }

  auto voiceToUse = voices_.end();
  for (auto iterator = voices_.begin(); iterator != voices_.end(); ++iterator)
    if (!iterator->active())
    {
      voiceToUse = iterator;
      break;
    }

  if (voiceToUse == voices_.end())
    voiceToUse = std::min_element(voices_.begin(), voices_.end(),
      [](const Voice& left, const Voice& right) { return left.age < right.age; });

  initialiseVoice(*voiceToUse, midiChannel, midiNote, velocity, 0.0, false);
}

void PsxSampler::initialiseVoice(Voice& voice, int midiChannel, int midiNote,
                                 float velocity, double pitchOffsetSemitones,
                                 bool isModulator) noexcept
{
  voice.sample = currentSample_;
  voice.position = 0.0;
  const auto pitchRatio = std::pow(
    2.0, (static_cast<double>(midiNote - rootMidiNote) + pitchOffsetSemitones) / 12.0);
  voice.baseIncrement = (currentSample_->sourceSampleRate() / outputSampleRate_) * pitchRatio;
  voice.velocity = juce::jlimit(0.0f, 1.0f, velocity);
  voice.envelope = 0.0f;
  voice.releaseStep = 0.0f;
  voice.midiChannel = midiChannel;
  voice.midiNote = midiNote;
  voice.age = nextVoiceAge_++;
  voice.stage = EnvelopeStage::attack;
  voice.hasLooped = false;
  voice.isModulator = isModulator;
  voice.keyHeld = true;
  voice.sustained = false;
  applyChannelPitchBend(voice);
}

void PsxSampler::applyChannelPitchBend(Voice& voice) noexcept
{
  if (voice.sample == nullptr)
    return;
  const auto channelIndex = static_cast<std::size_t>(
    juce::jlimit(1, 16, voice.midiChannel) - 1);
  const auto bendRatio = std::pow(
    2.0, static_cast<double>(channelPitchBendSemitones_[channelIndex]) / 12.0);
  voice.increment = clampPsxPlaybackIncrement(
    voice.baseIncrement * bendRatio, outputSampleRate_,
    sourceFrameScale(voice.sample->sourceSampleRate()));
}

void PsxSampler::releaseVoice(Voice& voice) noexcept
{
  if (!voice.active() || voice.stage == EnvelopeStage::release)
    return;

  voice.stage = EnvelopeStage::release;
  voice.sustained = false;
  voice.releaseStep = voice.envelope
    / static_cast<float>(std::max(1.0, outputSampleRate_ * releaseSeconds_));
}

PsxSampler::LoopBounds PsxSampler::loopBounds(const SampleData& sample) const noexcept
{
  LoopBounds loop;
  if (playbackMode_ == PlaybackMode::oneShot)
    return loop;

  if (playbackMode_ == PlaybackMode::native)
  {
    if (!sample.hasNativeLoop())
      return loop;
    loop.start = sample.nativeLoopStart();
    loop.end = sample.nativeLoopEnd();
  }
  else
  {
    loop.start = sample.instrumentLoopStart();
    loop.end = sample.instrumentLoopEnd();
    loop.smooth = true;
  }

  const auto loopLength = loop.end - loop.start;
  loop.enabled = loop.start >= 0 && loop.end <= sample.lengthInSamples()
    && loopLength >= minimumLoopFrames;
  if (!loop.enabled)
    return {};

  if (loop.smooth && crossfadeMilliseconds_ > 0.0f)
  {
    const auto requested = juce::roundToInt(
      sample.sourceSampleRate() * crossfadeMilliseconds_ / 1000.0);
    loop.crossfade = juce::jlimit(0, loopLength / 4, requested);
    loop.smooth = loop.crossfade >= 2;
  }
  else
  {
    loop.smooth = false;
  }
  return loop;
}

void PsxSampler::renderRange(juce::AudioBuffer<float>& output,
                             int startSample,
                             int numberOfSamples) noexcept
{
  if (alchemy_.enabled)
  {
    renderAlchemyRange(output, startSample, numberOfSamples);
    return;
  }

  if (numberOfSamples <= 0 || output.getNumChannels() == 0)
    return;

  auto* left = output.getWritePointer(0);
  auto* right = output.getNumChannels() > 1 ? output.getWritePointer(1) : nullptr;

  for (int frame = startSample; frame < startSample + numberOfSamples; ++frame)
  {
    float mixed = 0.0f;
    for (auto& voice : voices_)
    {
      if (!voice.active() || voice.sample == nullptr)
        continue;

      const auto loop = loopBounds(*voice.sample);
      if (!loop.enabled && voice.position >= voice.sample->lengthInSamples())
      {
        stopVoice(voice);
        continue;
      }

      const auto envelope = advanceEnvelope(voice);
      if (!voice.active())
        continue;

      mixed += interpolate(voice, loop) * voice.velocity * envelope
        * channelGain(voice);
      voice.position += voice.increment;
      advancePosition(voice, loop);
    }

    const auto centred = mixed * centreGain;
    left[frame] += centred;
    if (right != nullptr)
      right[frame] += centred;
  }
}

void PsxSampler::renderAlchemyRange(juce::AudioBuffer<float>& output,
                                    int startSample,
                                    int numberOfSamples) noexcept
{
  if (numberOfSamples <= 0 || output.getNumChannels() == 0)
    return;

  auto* left = output.getWritePointer(0);
  auto* right = output.getNumChannels() > 1 ? output.getWritePointer(1) : nullptr;

  for (int frame = startSample; frame < startSample + numberOfSamples; ++frame)
  {
    const auto sharedNoise = alchemy_.modulatorSource == AlchemyModulatorSource::spuNoise
      ? noise_.nextSample() : 0.0f;
    float mixed = 0.0f;

    for (std::size_t index = 0; index < voiceCount; index += 2)
    {
      auto& modulator = voices_[index];
      auto& carrier = voices_[index + 1];
      if (!carrier.active() || carrier.sample == nullptr)
        continue;

      const auto carrierLoop = loopBounds(*carrier.sample);
      if (voiceAtEnd(carrier, carrierLoop))
      {
        stopVoice(modulator);
        stopVoice(carrier);
        continue;
      }

      float modulatorOutput = 0.0f;
      if (modulator.active() && modulator.sample != nullptr)
      {
        const auto modulatorEnvelope = advanceEnvelope(modulator);
        if (modulator.active())
        {
          if (alchemy_.modulatorSource == AlchemyModulatorSource::spuNoise)
            modulatorOutput = sharedNoise * modulator.velocity * modulatorEnvelope;
          else
          {
            const auto modulatorLoop = loopBounds(*modulator.sample);
            if (!voiceAtEnd(modulator, modulatorLoop))
            {
              modulatorOutput = interpolate(modulator, modulatorLoop)
                * modulator.velocity * modulatorEnvelope;
              modulator.position += modulator.increment;
              advancePosition(modulator, modulatorLoop);
            }
            else
              stopVoice(modulator);
          }
        }
      }

      const auto carrierEnvelope = advanceEnvelope(carrier);
      if (!carrier.active())
      {
        stopVoice(modulator);
        continue;
      }

      const auto performanceGain = channelGain(carrier);
      mixed += interpolate(carrier, carrierLoop) * carrier.velocity * carrierEnvelope
        * performanceGain;
      if (alchemy_.monitorModulator)
        mixed += modulatorOutput * performanceGain;

      const auto pitchFactor = spuPmonPitchFactor(modulatorOutput,
                                                  alchemy_.modulationDepth);
      carrier.position += clampPsxPlaybackIncrement(carrier.increment * pitchFactor,
                                                    outputSampleRate_,
                                                    sourceFrameScale(
                                                      carrier.sample->sourceSampleRate()));
      advancePosition(carrier, carrierLoop);
    }

    const auto centred = mixed * centreGain;
    left[frame] += centred;
    if (right != nullptr)
      right[frame] += centred;
  }
}

bool PsxSampler::voiceAtEnd(const Voice& voice, const LoopBounds& loop) const noexcept
{
  return !loop.enabled && voice.position >= voice.sample->lengthInSamples();
}

float PsxSampler::interpolate(const Voice& voice, const LoopBounds& loop) const noexcept
{
  if (!loop.enabled || !loop.smooth
      || voice.position < static_cast<double>(loop.end - loop.crossfade))
    return interpolateAt(voice, voice.position, loop, voice.hasLooped, loop.enabled);

  const auto crossfadeStart = static_cast<double>(loop.end - loop.crossfade);
  const auto phase = juce::jlimit(0.0, 1.0,
    (voice.position - crossfadeStart) / static_cast<double>(loop.crossfade));
  const auto headPosition = static_cast<double>(loop.start)
    + (voice.position - crossfadeStart);
  const auto tail = interpolateAt(voice, voice.position, loop, false, false);
  const auto head = interpolateAt(voice, headPosition, loop, true, true);
  const auto angle = static_cast<float>(phase) * juce::MathConstants<float>::halfPi;
  const auto tailGain = std::cos(angle);
  const auto headGain = std::sin(angle);
  // Normalise the sin/cos ratio to unity sum. This retains a smooth curved
  // hand-off without the +3 dB swell that equal-power gains can create when a
  // pad's loop endpoints are strongly correlated.
  const auto normalisation = std::max(1.0e-6f, tailGain + headGain);
  return (tail * tailGain + head * headGain) / normalisation;
}

float PsxSampler::interpolateAt(const Voice& voice, double position,
                                const LoopBounds& loop, bool wrapLower,
                                bool wrapUpper) const noexcept
{
  const auto length = voice.sample->lengthInSamples();
  if (length <= 0)
    return 0.0f;

  const auto integralPosition = static_cast<int>(std::floor(position));
  const auto fraction = position - integralPosition;
  const auto phase = juce::jlimit(0, gaussianPhases - 1,
                                 static_cast<int>(fraction * gaussianPhases));
  const auto& weights = gaussianTable[static_cast<std::size_t>(phase)];
  const auto loopLength = loop.end - loop.start;

  float output = 0.0f;
  for (int tap = 0; tap < 4; ++tap)
  {
    auto index = integralPosition + tap - 1;
    if (loop.enabled && loopLength > 0)
    {
      if (index >= loop.end)
      {
        if (wrapUpper)
          index = loop.start + (index - loop.end) % loopLength;
        else
          index = loop.end - 1;
      }
      else if (index < loop.start && wrapLower)
      {
        const auto distance = loop.start - index;
        index = loop.end - 1 - ((distance - 1) % loopLength);
      }
    }
    index = juce::jlimit(0, length - 1, index);
    output += voice.sample->valueAt(index) * weights[static_cast<std::size_t>(tap)];
  }
  return output;
}

void PsxSampler::advancePosition(Voice& voice, const LoopBounds& loop) const noexcept
{
  if (!loop.enabled || voice.position < loop.end)
    return;

  const auto continuationStart = loop.start + (loop.smooth ? loop.crossfade : 0);
  const auto continuationLength = std::max(1, loop.end - continuationStart);
  const auto overshoot = voice.position - static_cast<double>(loop.end);
  voice.position = continuationStart
    + std::fmod(std::max(0.0, overshoot), static_cast<double>(continuationLength));
  voice.hasLooped = true;
}

float PsxSampler::advanceEnvelope(Voice& voice) noexcept
{
  switch (voice.stage)
  {
    case EnvelopeStage::attack:
      voice.envelope += static_cast<float>(1.0 / std::max(1.0, outputSampleRate_ * attackSeconds));
      if (voice.envelope >= 1.0f)
      {
        voice.envelope = 1.0f;
        voice.stage = EnvelopeStage::decay;
      }
      break;

    case EnvelopeStage::decay:
      voice.envelope -= static_cast<float>((1.0 - sustainLevel)
                                           / std::max(1.0, outputSampleRate_ * decaySeconds));
      if (voice.envelope <= sustainLevel)
      {
        voice.envelope = sustainLevel;
        voice.stage = EnvelopeStage::sustain;
      }
      break;

    case EnvelopeStage::sustain:
      voice.envelope = sustainLevel;
      break;

    case EnvelopeStage::release:
      voice.envelope -= voice.releaseStep;
      if (voice.envelope <= 0.0f || voice.releaseStep <= 0.0f)
        stopVoice(voice);
      break;

    case EnvelopeStage::off:
      break;
  }

  return voice.envelope;
}

void PsxSampler::stopVoice(Voice& voice) noexcept
{
  voice.sample = nullptr;
  voice.position = 0.0;
  voice.velocity = 0.0f;
  voice.envelope = 0.0f;
  voice.releaseStep = 0.0f;
  voice.midiNote = -1;
  voice.hasLooped = false;
  voice.isModulator = false;
  voice.keyHeld = false;
  voice.sustained = false;
  voice.stage = EnvelopeStage::off;
}

float PsxSampler::channelGain(const Voice& voice) const noexcept
{
  const auto channel = static_cast<std::size_t>(juce::jlimit(1, 16, voice.midiChannel) - 1);
  return channelVolume_[channel] * channelExpression_[channel];
}

} // namespace redcorridor::sampler
