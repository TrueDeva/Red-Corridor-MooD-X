#pragma once

#include "../Dsp/PsxReverb.h"

#include <cstdint>
#include <optional>
#include <vector>

namespace redcorridor::research
{
enum class ReverbAuthenticity : std::uint8_t
{
  doomUsed,
  psyqOnly,
  custom
};

struct DoomReverbAssignment
{
  dsp::ReverbMode mode = dsp::ReverbMode::off;
  std::uint16_t depth = 0;
  std::vector<int> maps;
};

struct DoomReverbEvidence
{
  int sequence = -1;
  std::vector<DoomReverbAssignment> assignments;
  std::size_t auditionDefaultIndex = 0;
};

[[nodiscard]] ReverbAuthenticity authenticityForMode(dsp::ReverbMode mode) noexcept;
[[nodiscard]] const char* authenticityLabel(ReverbAuthenticity authenticity) noexcept;
[[nodiscard]] std::optional<DoomReverbEvidence> evidenceForSequence(int sequence);
[[nodiscard]] float normalisedDepth(std::uint16_t depth) noexcept;
} // namespace redcorridor::research
