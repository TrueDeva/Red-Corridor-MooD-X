#include "MidiMappingState.h"

#include <algorithm>

namespace redcorridor::midi
{

MidiMappingState::MidiMappingState() noexcept
{
  resetToDefaults();
}

void MidiMappingState::resetToDefaults() noexcept
{
  clearAll();
  setMapping(1, 91); // General MIDI effects/reverb send.
  setMapping(2, 1);  // Mod Wheel is the requested performance-release control.
  setStatus(LearnEvent::idle, -1, -1, -1);
}

void MidiMappingState::clearAll() noexcept
{
  for (auto& mapping : mappings_)
    mapping.store(-1, std::memory_order_relaxed);
  learningTarget_.store(-1, std::memory_order_release);
  setStatus(LearnEvent::idle, -1, -1, -1);
}

void MidiMappingState::beginLearn(std::size_t target) noexcept
{
  if (target >= learnTargets.size())
    return;
  learningTarget_.store(static_cast<int>(target), std::memory_order_release);
  setStatus(LearnEvent::waiting, static_cast<int>(target), -1, -1);
}

void MidiMappingState::clearMapping(std::size_t target) noexcept
{
  if (target >= mappings_.size())
    return;
  const auto previous = mappings_[target].exchange(-1, std::memory_order_acq_rel);
  if (learningTarget_.load(std::memory_order_acquire) == static_cast<int>(target))
    learningTarget_.store(-1, std::memory_order_release);
  setStatus(LearnEvent::cleared, static_cast<int>(target), previous, -1);
}

LearnEvent MidiMappingState::captureController(int controller) noexcept
{
  const auto target = learningTarget_.load(std::memory_order_acquire);
  if (target < 0)
    return LearnEvent::idle;

  if (isReservedController(controller))
  {
    setStatus(LearnEvent::reservedController, target, controller, -1);
    return LearnEvent::reservedController;
  }

  learningTarget_.store(-1, std::memory_order_release);
  auto displaced = -1;
  for (std::size_t index = 0; index < mappings_.size(); ++index)
  {
    if (static_cast<int>(index) == target)
      continue;
    auto expected = controller;
    if (mappings_[index].compare_exchange_strong(expected, -1,
                                                  std::memory_order_acq_rel))
      displaced = static_cast<int>(index);
  }
  mappings_[static_cast<std::size_t>(target)].store(controller,
                                                    std::memory_order_release);
  const auto event = displaced >= 0 ? LearnEvent::conflict : LearnEvent::learned;
  setStatus(event, target, controller, displaced);
  return event;
}

void MidiMappingState::setMapping(std::size_t target, int controller) noexcept
{
  if (target >= mappings_.size() || controller < 0 || controller > 119
      || isReservedController(controller))
    return;

  for (std::size_t index = 0; index < mappings_.size(); ++index)
    if (index != target && mappings_[index].load(std::memory_order_acquire) == controller)
      mappings_[index].store(-1, std::memory_order_release);
  mappings_[target].store(controller, std::memory_order_release);
}

int MidiMappingState::mapping(std::size_t target) const noexcept
{
  return target < mappings_.size()
    ? mappings_[target].load(std::memory_order_acquire) : -1;
}

int MidiMappingState::learningTarget() const noexcept
{
  return learningTarget_.load(std::memory_order_acquire);
}

LearnStatus MidiMappingState::status() const noexcept
{
  return {static_cast<LearnEvent>(statusEvent_.load(std::memory_order_acquire)),
          statusTarget_.load(std::memory_order_acquire),
          statusController_.load(std::memory_order_acquire),
          statusDisplacedTarget_.load(std::memory_order_acquire)};
}

int MidiMappingState::targetForParameter(std::string_view parameterId) noexcept
{
  const auto found = std::find_if(learnTargets.begin(), learnTargets.end(),
    [parameterId](const LearnTarget& target) { return target.parameterId == parameterId; });
  return found != learnTargets.end()
    ? static_cast<int>(std::distance(learnTargets.begin(), found)) : -1;
}

bool MidiMappingState::isReservedController(int controller) noexcept
{
  // These retain MIDI channel-mode/performance semantics and must not also
  // mutate an unrelated plug-in parameter.
  return controller == 7 || controller == 11 || controller == 64
    || controller >= 120;
}

void MidiMappingState::setStatus(LearnEvent event, int target, int controller,
                                 int displacedTarget) noexcept
{
  statusTarget_.store(target, std::memory_order_relaxed);
  statusController_.store(controller, std::memory_order_relaxed);
  statusDisplacedTarget_.store(displacedTarget, std::memory_order_relaxed);
  statusEvent_.store(static_cast<int>(event), std::memory_order_release);
}

} // namespace redcorridor::midi
