#include "PsxReverb.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace redcorridor::dsp
{
namespace
{

struct Registers
{
  std::uint16_t dAPF1;
  std::uint16_t dAPF2;
  std::uint16_t vIIR;
  std::uint16_t vCOMB1;
  std::uint16_t vCOMB2;
  std::uint16_t vCOMB3;
  std::uint16_t vCOMB4;
  std::uint16_t vWALL;
  std::uint16_t vAPF1;
  std::uint16_t vAPF2;
  std::uint16_t mLSAME;
  std::uint16_t mRSAME;
  std::uint16_t mLCOMB1;
  std::uint16_t mRCOMB1;
  std::uint16_t mLCOMB2;
  std::uint16_t mRCOMB2;
  std::uint16_t dLSAME;
  std::uint16_t dRSAME;
  std::uint16_t mLDIFF;
  std::uint16_t mRDIFF;
  std::uint16_t mLCOMB3;
  std::uint16_t mRCOMB3;
  std::uint16_t mLCOMB4;
  std::uint16_t mRCOMB4;
  std::uint16_t dLDIFF;
  std::uint16_t dRDIFF;
  std::uint16_t mLAPF1;
  std::uint16_t mRAPF1;
  std::uint16_t mLAPF2;
  std::uint16_t mRAPF2;
  std::uint16_t vLIN;
  std::uint16_t vRIN;
};

struct Preset
{
  const char* name;
  std::uint16_t workAreaBase8;
  Registers registers;
};

// Public PsyQ register examples, in the PSX-SPX register order documented at:
// https://psx-spx.consoledev.net/soundprocessingunitspu/#reverb-registers
constexpr std::array<Preset, static_cast<std::size_t>(ReverbMode::count)> presets {{
  {"Off", 0xFFFE, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
  {"Room", 0xFB28, {0x007D, 0x005B, 0x6D80, 0x54B8, 0xBED0, 0x0000, 0x0000, 0xBA80,
    0x5800, 0x5300, 0x04D6, 0x0333, 0x03F0, 0x0227, 0x0374, 0x01EF,
    0x0334, 0x01B5, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x01B4, 0x0136, 0x00B8, 0x005C, 0x8000, 0x8000}},
  {"Studio A", 0xFC18, {0x0033, 0x0025, 0x70F0, 0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00,
    0x5280, 0x4EC0, 0x03E4, 0x031B, 0x03A4, 0x02AF, 0x0372, 0x0266,
    0x031C, 0x025D, 0x025C, 0x018E, 0x022F, 0x0135, 0x01D2, 0x00B7,
    0x018F, 0x00B5, 0x00B4, 0x0080, 0x004C, 0x0026, 0x8000, 0x8000}},
  {"Studio B", 0xF6F8, {0x00B1, 0x007F, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xB4C0,
    0x5280, 0x4EC0, 0x0904, 0x076B, 0x0824, 0x065F, 0x07A2, 0x0616,
    0x076C, 0x05ED, 0x05EC, 0x042E, 0x050F, 0x0305, 0x0462, 0x02B7,
    0x042F, 0x0265, 0x0264, 0x01B2, 0x0100, 0x0080, 0x8000, 0x8000}},
  {"Studio C", 0xF204, {0x00E3, 0x00A9, 0x6F60, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0xA680,
    0x5680, 0x52C0, 0x0DFB, 0x0B58, 0x0D09, 0x0A3C, 0x0BD9, 0x0973,
    0x0B59, 0x08DA, 0x08D9, 0x05E9, 0x07EC, 0x04B0, 0x06EF, 0x03D2,
    0x05EA, 0x031D, 0x031C, 0x0238, 0x0154, 0x00AA, 0x8000, 0x8000}},
  {"Hall", 0xEA44, {0x01A5, 0x0139, 0x6000, 0x5000, 0x4C00, 0xB800, 0xBC00, 0xC000,
    0x6000, 0x5C00, 0x15BA, 0x11BB, 0x14C2, 0x10BD, 0x11BC, 0x0DC1,
    0x11C0, 0x0DC3, 0x0DC0, 0x09C1, 0x0BC4, 0x07C1, 0x0A00, 0x06CD,
    0x09C2, 0x05C1, 0x05C0, 0x041A, 0x0274, 0x013A, 0x8000, 0x8000}},
  {"Space", 0xE128, {0x033D, 0x0231, 0x7E00, 0x5000, 0xB400, 0xB000, 0x4C00, 0xB000,
    0x6000, 0x5400, 0x1ED6, 0x1A31, 0x1D14, 0x183B, 0x1BC2, 0x16B2,
    0x1A32, 0x15EF, 0x15EE, 0x1055, 0x1334, 0x0F2D, 0x11F6, 0x0C5D,
    0x1056, 0x0AE1, 0x0AE0, 0x07A2, 0x0464, 0x0232, 0x8000, 0x8000}},
  {"Echo", 0xCFF8, {0x0001, 0x0001, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x8100,
    0x0000, 0x0000, 0x1FFF, 0x0FFF, 0x1005, 0x0005, 0x0000, 0x0000,
    0x1005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x1004, 0x1002, 0x0004, 0x0002, 0x8000, 0x8000}},
  {"Delay", 0xCFF8, {0x0001, 0x0001, 0x7FFF, 0x7FFF, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x1FFF, 0x0FFF, 0x1005, 0x0005, 0x0000, 0x0000,
    0x1005, 0x0005, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x1004, 0x1002, 0x0004, 0x0002, 0x8000, 0x8000}},
  {"Pipe", 0xF880, {0x0017, 0x0013, 0x70F0, 0x4FA8, 0xBCE0, 0x4510, 0xBEF0, 0x8500,
    0x5F80, 0x54C0, 0x0371, 0x02AF, 0x02E5, 0x01DF, 0x02B0, 0x01D7,
    0x0358, 0x026A, 0x01D6, 0x011E, 0x012D, 0x00B1, 0x011F, 0x0059,
    0x01A0, 0x00E3, 0x0058, 0x0040, 0x0028, 0x0014, 0x8000, 0x8000}}
}};

constexpr std::size_t spuRamBytes = 512u * 1024u;

constexpr std::size_t workAreaBytesForBase(std::uint16_t base8) noexcept
{
  const auto baseBytes = static_cast<std::size_t>(base8) * 8u;
  return baseBytes < spuRamBytes ? spuRamBytes - baseBytes : 0u;
}

constexpr std::size_t maxWorkAreaSamplesForPresets() noexcept
{
  std::size_t maxSamples = 1;
  for (const auto& candidate : presets)
  {
    const auto samples = workAreaBytesForBase(candidate.workAreaBase8) / sizeof(std::int16_t);
    maxSamples = samples > maxSamples ? samples : maxSamples;
  }
  return maxSamples;
}

constexpr std::size_t maxWorkAreaSamples = maxWorkAreaSamplesForPresets();

const Preset& presetForMode(ReverbMode mode) noexcept
{
  const auto index = static_cast<std::size_t>(mode);
  return presets[index < presets.size() ? index : 0];
}

float clampState(float value) noexcept
{
  if (!std::isfinite(value))
    return 0.0f;
  return std::clamp(value, -1.0f, 32767.0f / 32768.0f);
}

std::int64_t registerOffset(std::uint16_t address) noexcept
{
  return static_cast<std::int64_t>(address) * 4;
}

} // namespace

PsxReverb::PsxReverb()
  : workArea_(maxWorkAreaSamples, 0.0f)
{
  reset();
}

void PsxReverb::setSampleRate(double sampleRate)
{
  sampleRate_ = sampleRate > 1.0 ? sampleRate : referenceOutputRate;
  reset();
}

void PsxReverb::setMode(ReverbMode mode)
{
  if (mode >= ReverbMode::count)
    mode = ReverbMode::off;

  if (mode_ == mode)
    return;

  mode_ = mode;
  reset();
}

void PsxReverb::setDepth(float depth) noexcept
{
  depth_ = std::clamp(depth, 0.0f, 1.0f);
}

void PsxReverb::reset()
{
  const auto bytes = workAreaBytes(mode_);
  activeWorkAreaSamples_ = std::clamp<std::size_t>(
    bytes / sizeof(std::int16_t), 1, workArea_.size());
  std::fill_n(workArea_.begin(), activeWorkAreaSamples_, 0.0f);
  currentSample_ = 0;
  updatePhase_ = 0.0;
  accumulatedInputLeft_ = 0.0f;
  accumulatedInputRight_ = 0.0f;
  accumulatedInputFrames_ = 0;
  heldOutput_ = {};
  updateCount_ = 0;
}

StereoSample PsxReverb::process(float inputLeft, float inputRight) noexcept
{
  if (mode_ == ReverbMode::off)
    return {};

  accumulatedInputLeft_ += std::clamp(inputLeft, -1.0f, 1.0f);
  accumulatedInputRight_ += std::clamp(inputRight, -1.0f, 1.0f);
  ++accumulatedInputFrames_;

  updatePhase_ += reverbUpdateRate / sampleRate_;
  while (updatePhase_ >= 1.0)
  {
    const auto divisor = static_cast<float>(std::max<std::uint32_t>(accumulatedInputFrames_, 1));
    heldOutput_ = update(accumulatedInputLeft_ / divisor, accumulatedInputRight_ / divisor);
    accumulatedInputLeft_ = 0.0f;
    accumulatedInputRight_ = 0.0f;
    accumulatedInputFrames_ = 0;
    updatePhase_ -= 1.0;
    ++updateCount_;
  }

  return {heldOutput_.left * depth_, heldOutput_.right * depth_};
}

const char* PsxReverb::modeName(ReverbMode mode) noexcept
{
  return presetForMode(mode).name;
}

std::size_t PsxReverb::workAreaBytes(ReverbMode mode) noexcept
{
  return workAreaBytesForBase(presetForMode(mode).workAreaBase8);
}

float PsxReverb::q15(std::uint16_t value) noexcept
{
  return static_cast<float>(static_cast<std::int16_t>(value)) / 32768.0f;
}

float PsxReverb::readAt(std::int64_t relativeSampleOffset) const noexcept
{
  if (activeWorkAreaSamples_ == 0)
    return 0.0f;

  const auto size = static_cast<std::int64_t>(activeWorkAreaSamples_);
  auto index = (static_cast<std::int64_t>(currentSample_) + relativeSampleOffset) % size;
  if (index < 0)
    index += size;
  return workArea_[static_cast<std::size_t>(index)];
}

void PsxReverb::writeAt(std::int64_t relativeSampleOffset, float value) noexcept
{
  if (activeWorkAreaSamples_ == 0)
    return;

  const auto size = static_cast<std::int64_t>(activeWorkAreaSamples_);
  auto index = (static_cast<std::int64_t>(currentSample_) + relativeSampleOffset) % size;
  if (index < 0)
    index += size;
  workArea_[static_cast<std::size_t>(index)] = clampState(value);
}

StereoSample PsxReverb::update(float inputLeft, float inputRight) noexcept
{
  const auto& r = presetForMode(mode_).registers;
  const auto inputL = inputLeft * q15(r.vLIN);
  const auto inputR = inputRight * q15(r.vRIN);
  const auto wall = q15(r.vWALL);
  const auto iir = q15(r.vIIR);

  const auto lSamePrevious = readAt(registerOffset(r.mLSAME) - 1);
  const auto rSamePrevious = readAt(registerOffset(r.mRSAME) - 1);
  writeAt(registerOffset(r.mLSAME),
    (inputL + readAt(registerOffset(r.dLSAME)) * wall - lSamePrevious) * iir + lSamePrevious);
  writeAt(registerOffset(r.mRSAME),
    (inputR + readAt(registerOffset(r.dRSAME)) * wall - rSamePrevious) * iir + rSamePrevious);

  const auto lDiffPrevious = readAt(registerOffset(r.mLDIFF) - 1);
  const auto rDiffPrevious = readAt(registerOffset(r.mRDIFF) - 1);
  writeAt(registerOffset(r.mLDIFF),
    (inputL + readAt(registerOffset(r.dRDIFF)) * wall - lDiffPrevious) * iir + lDiffPrevious);
  writeAt(registerOffset(r.mRDIFF),
    (inputR + readAt(registerOffset(r.dLDIFF)) * wall - rDiffPrevious) * iir + rDiffPrevious);

  auto outL = readAt(registerOffset(r.mLCOMB1)) * q15(r.vCOMB1)
    + readAt(registerOffset(r.mLCOMB2)) * q15(r.vCOMB2)
    + readAt(registerOffset(r.mLCOMB3)) * q15(r.vCOMB3)
    + readAt(registerOffset(r.mLCOMB4)) * q15(r.vCOMB4);
  auto outR = readAt(registerOffset(r.mRCOMB1)) * q15(r.vCOMB1)
    + readAt(registerOffset(r.mRCOMB2)) * q15(r.vCOMB2)
    + readAt(registerOffset(r.mRCOMB3)) * q15(r.vCOMB3)
    + readAt(registerOffset(r.mRCOMB4)) * q15(r.vCOMB4);

  const auto apf1L = registerOffset(r.mLAPF1) - registerOffset(r.dAPF1);
  const auto apf1R = registerOffset(r.mRAPF1) - registerOffset(r.dAPF1);
  outL -= readAt(apf1L) * q15(r.vAPF1);
  writeAt(registerOffset(r.mLAPF1), outL);
  outL = outL * q15(r.vAPF1) + readAt(apf1L);
  outR -= readAt(apf1R) * q15(r.vAPF1);
  writeAt(registerOffset(r.mRAPF1), outR);
  outR = outR * q15(r.vAPF1) + readAt(apf1R);

  const auto apf2L = registerOffset(r.mLAPF2) - registerOffset(r.dAPF2);
  const auto apf2R = registerOffset(r.mRAPF2) - registerOffset(r.dAPF2);
  outL -= readAt(apf2L) * q15(r.vAPF2);
  writeAt(registerOffset(r.mLAPF2), outL);
  outL = outL * q15(r.vAPF2) + readAt(apf2L);
  outR -= readAt(apf2R) * q15(r.vAPF2);
  writeAt(registerOffset(r.mRAPF2), outR);
  outR = outR * q15(r.vAPF2) + readAt(apf2R);

  currentSample_ = (currentSample_ + 1) % activeWorkAreaSamples_;
  return {std::clamp(outL, -4.0f, 4.0f), std::clamp(outR, -4.0f, 4.0f)};
}

} // namespace redcorridor::dsp
