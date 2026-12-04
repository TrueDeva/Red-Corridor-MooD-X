#include "Dsp/PsxReverb.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <limits>
#include <vector>

namespace
{
constexpr double sampleRate = 44'100.0;
constexpr int durationSeconds = 30;
constexpr double impulseAmplitude = 0.12589254117941673; // -18 dBFS

double crossingSeconds(const std::vector<double>& decayDb, double threshold)
{
  const auto crossing = std::find_if(decayDb.begin(), decayDb.end(),
    [threshold](double value) { return value <= threshold; });
  return crossing != decayDb.end()
    ? static_cast<double>(std::distance(decayDb.begin(), crossing)) / sampleRate
    : std::numeric_limits<double>::quiet_NaN();
}

double decayEstimate(const std::vector<double>& decayDb, double upperDb,
                     double lowerDb, double multiplier)
{
  const auto upper = crossingSeconds(decayDb, upperDb);
  const auto lower = crossingSeconds(decayDb, lowerDb);
  return std::isfinite(upper) && std::isfinite(lower) && lower > upper
    ? (lower - upper) * multiplier
    : std::numeric_limits<double>::quiet_NaN();
}

void printValue(double value)
{
  if (std::isfinite(value))
    std::cout << std::fixed << std::setprecision(3) << value;
  else
    std::cout << "undefined";
}
} // namespace

int main()
{
  using redcorridor::dsp::PsxReverb;
  using redcorridor::dsp::ReverbMode;
  std::cout << "mode,EDT_s,T20_s,T30_s,tail_-80dB_s,window_limited\n";

  for (std::size_t index = 0; index < PsxReverb::modeCount(); ++index)
  {
    const auto mode = static_cast<ReverbMode>(index);
    PsxReverb reverb;
    reverb.setSampleRate(sampleRate);
    reverb.setMode(mode);
    reverb.setDepth(1.0f);

    std::vector<double> energy(static_cast<std::size_t>(durationSeconds * sampleRate));
    for (std::size_t frame = 0; frame < energy.size(); ++frame)
    {
      const auto impulse = frame == 0 ? static_cast<float>(impulseAmplitude) : 0.0f;
      const auto wet = reverb.process(impulse, impulse);
      energy[frame] = 0.5 * (static_cast<double>(wet.left) * wet.left
                             + static_cast<double>(wet.right) * wet.right);
    }

    for (std::size_t frame = energy.size() - 1; frame > 0; --frame)
      energy[frame - 1] += energy[frame];
    const auto total = energy.front();
    std::vector<double> decayDb(energy.size(), -300.0);
    if (total > 0.0)
      for (std::size_t frame = 0; frame < energy.size(); ++frame)
        decayDb[frame] = 10.0 * std::log10(std::max(energy[frame] / total, 1.0e-30));

    const auto edt = decayEstimate(decayDb, 0.0, -10.0, 6.0);
    const auto t20 = decayEstimate(decayDb, -5.0, -25.0, 3.0);
    const auto t30 = decayEstimate(decayDb, -5.0, -35.0, 2.0);
    const auto floorTail = crossingSeconds(decayDb, -80.0);
    const auto windowLimited = !std::isfinite(floorTail)
      || floorTail > static_cast<double>(durationSeconds - 1);

    std::cout << PsxReverb::modeName(mode) << ',';
    printValue(edt);
    std::cout << ',';
    printValue(t20);
    std::cout << ',';
    printValue(t30);
    std::cout << ',';
    printValue(floorTail);
    std::cout << ',' << (windowLimited ? "yes" : "no") << '\n';
  }
}
