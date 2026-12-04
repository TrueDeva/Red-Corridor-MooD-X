#include "DoomReverbEvidence.h"

#include <algorithm>
#include <array>

namespace redcorridor::research
{
namespace
{
struct SequenceDefinition
{
  int sequence;
  dsp::ReverbMode mode;
  std::uint16_t depth;
};

// Retail-compatible Doom tables reconstructed in PsyDoom's Old_s_sound.cpp.
// Definition zero is silence; definitions 21-29 deliberately reuse sequences
// with different live reverb programs.
constexpr std::array<SequenceDefinition, 31> sequenceDefinitions {{
  {0, dsp::ReverbMode::off, 0x0000},
  {90, dsp::ReverbMode::space, 0x0FFF},
  {91, dsp::ReverbMode::space, 0x0FFF},
  {92, dsp::ReverbMode::studioB, 0x27FF},
  {93, dsp::ReverbMode::hall, 0x17FF},
  {94, dsp::ReverbMode::studioA, 0x23FF},
  {95, dsp::ReverbMode::hall, 0x1FFF},
  {96, dsp::ReverbMode::studioC, 0x26FF},
  {97, dsp::ReverbMode::studioB, 0x2DFF},
  {98, dsp::ReverbMode::studioC, 0x2FFF},
  {99, dsp::ReverbMode::space, 0x0FFF},
  {100, dsp::ReverbMode::hall, 0x1FFF},
  {101, dsp::ReverbMode::hall, 0x1FFF},
  {102, dsp::ReverbMode::space, 0x0FFF},
  {103, dsp::ReverbMode::hall, 0x1FFF},
  {104, dsp::ReverbMode::studioB, 0x27FF},
  {105, dsp::ReverbMode::space, 0x0FFF},
  {106, dsp::ReverbMode::hall, 0x1FFF},
  {107, dsp::ReverbMode::space, 0x0FFF},
  {108, dsp::ReverbMode::hall, 0x1FFF},
  {109, dsp::ReverbMode::studioC, 0x2FFF},
  {108, dsp::ReverbMode::studioC, 0x2FFF},
  {91, dsp::ReverbMode::hall, 0x1FFF},
  {90, dsp::ReverbMode::hall, 0x1FFF},
  {102, dsp::ReverbMode::hall, 0x1FFF},
  {96, dsp::ReverbMode::studioB, 0x27FF},
  {105, dsp::ReverbMode::hall, 0x1FFF},
  {94, dsp::ReverbMode::studioC, 0x2FFF},
  {90, dsp::ReverbMode::studioC, 0x2FFF},
  {106, dsp::ReverbMode::studioC, 0x2FFF},
  {0, dsp::ReverbMode::off, 0x0000}
}};

// Entry N is the music-sequence definition selected by retail map N+1.
// The non-map sentinel after map 60 is intentionally excluded.
constexpr std::array<std::uint8_t, 60> mapSequenceDefinitionIndices {{
  1, 2, 3, 4, 5, 6, 7, 8, 11, 9, 15, 10, 21, 22, 23,
  12, 16, 17, 6, 18, 24, 14, 3, 20, 11, 25, 4, 5, 10, 19,
  1, 9, 14, 12, 8, 13, 18, 20, 15, 19, 11, 26, 12, 29, 6,
  27, 9, 22, 3, 28, 7, 8, 15, 4, 17, 18, 10, 16, 13, 0
}};
} // namespace

ReverbAuthenticity authenticityForMode(dsp::ReverbMode mode) noexcept
{
  switch (mode)
  {
    case dsp::ReverbMode::off:
    case dsp::ReverbMode::studioA:
    case dsp::ReverbMode::studioB:
    case dsp::ReverbMode::studioC:
    case dsp::ReverbMode::hall:
    case dsp::ReverbMode::space:
      return ReverbAuthenticity::doomUsed;
    case dsp::ReverbMode::room:
    case dsp::ReverbMode::echo:
    case dsp::ReverbMode::delay:
    case dsp::ReverbMode::pipe:
      return ReverbAuthenticity::psyqOnly;
    case dsp::ReverbMode::count:
    default:
      return ReverbAuthenticity::custom;
  }
}

const char* authenticityLabel(ReverbAuthenticity authenticity) noexcept
{
  switch (authenticity)
  {
    case ReverbAuthenticity::doomUsed: return "DOOM-USED";
    case ReverbAuthenticity::psyqOnly: return "PSYQ-ONLY";
    case ReverbAuthenticity::custom: return "CUSTOM";
    default: return "CUSTOM";
  }
}

std::optional<DoomReverbEvidence> evidenceForSequence(int sequence)
{
  DoomReverbEvidence evidence;
  evidence.sequence = sequence;

  for (std::size_t mapIndex = 0; mapIndex < mapSequenceDefinitionIndices.size(); ++mapIndex)
  {
    const auto definitionIndex = mapSequenceDefinitionIndices[mapIndex];
    const auto& definition = sequenceDefinitions[definitionIndex];
    if (definition.sequence != sequence)
      continue;

    const auto existing = std::find_if(evidence.assignments.begin(), evidence.assignments.end(),
      [&definition](const DoomReverbAssignment& assignment)
      {
        return assignment.mode == definition.mode && assignment.depth == definition.depth;
      });
    if (existing != evidence.assignments.end())
      existing->maps.push_back(static_cast<int>(mapIndex) + 1);
    else
      evidence.assignments.push_back(
        {definition.mode, definition.depth, {static_cast<int>(mapIndex) + 1}});
  }

  if (evidence.assignments.empty())
    return std::nullopt;

  for (std::size_t index = 1; index < evidence.assignments.size(); ++index)
    if (evidence.assignments[index].maps.size()
        > evidence.assignments[evidence.auditionDefaultIndex].maps.size())
      evidence.auditionDefaultIndex = index;
  return evidence;
}

float normalisedDepth(std::uint16_t depth) noexcept
{
  return std::min(1.0f, static_cast<float>(depth) / 32767.0f);
}
} // namespace redcorridor::research
