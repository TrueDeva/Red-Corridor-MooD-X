// Compare two local VST3 builds without writing sample audio or source media.
#include <JuceHeader.h>
#include <iostream>
#include <vector>
#include <cmath>
#include <cstring>

namespace
{
std::unique_ptr<juce::XmlElement> componentState(juce::AudioPluginInstance& plugin)
{
  juce::MemoryBlock state;
  plugin.getStateInformation(state);
  auto container = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
  if (!container) return {};
  auto* component = container->getChildByName("IComponent");
  if (!component || !state.fromBase64Encoding(component->getAllSubText())) return {};
  return juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
}
bool configure(juce::AudioPluginInstance& plugin, int patch, int playback, int alchemy)
{
  auto state = componentState(plugin);
  if (!state || !state->hasTagName("RED_CORRIDOR_STATE")) return false;
  if (auto* asset = state->getChildByName("ASSET")) asset->setAttribute("selectedPatch", patch);
  else return false;
  const std::pair<const char*, float> parameters[] {
    {"outputGain", -6.0f}, {"releaseSeconds", 0.31f}, {"releaseFollowEvidence", 0.0f},
    {"reverbDepth", 0.3f}, {"reverbMode", 3.0f}, {"reverbFollowEvidence", 0.0f},
    {"playbackMode", static_cast<float>(playback)}, {"loopCrossfadeMs", 25.0f},
    {"alchemyEnabled", alchemy == 0 ? 0.0f : 1.0f}, {"alchemySource", alchemy == 2 || alchemy == 4 ? 1.0f : 0.0f},
    {"alchemyDepth", 0.35f}, {"alchemyTune", -12.0f}, {"alchemyNoiseShift", 8.0f},
    {"alchemyNoiseStep", 1.0f}, {"alchemyMonitor", alchemy >= 3 ? 1.0f : 0.0f}, {"cacheMode", 0.0f}
  };
  for (auto* child : state->getChildIterator())
    for (const auto& parameter : parameters)
      if (child->getStringAttribute("id") == parameter.first) child->setAttribute("value", parameter.second);
  juce::MemoryBlock component;
  juce::AudioProcessor::copyXmlToBinary(*state, component);
  juce::XmlElement container("VST3PluginState");
  container.createNewChildElement("IComponent")->addTextElement(component.toBase64Encoding());
  juce::MemoryBlock encoded;
  juce::AudioProcessor::copyXmlToBinary(container, encoded);
  plugin.setStateInformation(encoded.getData(), static_cast<int>(encoded.getSize()));
  const auto restored = componentState(plugin);
  return restored && restored->getChildByName("ASSET")
    && restored->getChildByName("ASSET")->getIntAttribute("selectedPatch", -1) == patch;
}
std::vector<float> render(juce::AudioPluginInstance& plugin, double rate)
{
  constexpr int blockSize = 128, blocks = 512;
  plugin.setNonRealtime(true);
  plugin.setRateAndBufferSizeDetails(rate, blockSize);
  plugin.prepareToPlay(rate, blockSize);
  std::vector<float> output; output.reserve(blocks * blockSize * 2);
  juce::AudioBuffer<float> buffer(2, blockSize);
  for (int block = 0; block < blocks; ++block)
  {
    buffer.clear();
    juce::MidiBuffer midi;
    if (block == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.7f), 0);
    if (block == 30) midi.addEvent(juce::MidiMessage::noteOn(1, 67, 0.55f), 13);
    if (block == 50) midi.addEvent(juce::MidiMessage::pitchWheel(1, 9000), 21);
    if (block == 80) midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 127), 0);
    if (block == 100) midi.addEvent(juce::MidiMessage::noteOff(1, 60), 8);
    if (block == 120) midi.addEvent(juce::MidiMessage::noteOff(1, 67), 0);
    if (block == 180) midi.addEvent(juce::MidiMessage::controllerEvent(1, 64, 0), 33);
    plugin.processBlock(buffer, midi);
    for (int channel = 0; channel < 2; ++channel)
      output.insert(output.end(), buffer.getReadPointer(channel), buffer.getReadPointer(channel) + blockSize);
  }
  plugin.releaseResources();
  return output;
}
bool sameParameters(juce::AudioPluginInstance& a, juce::AudioPluginInstance& b)
{
  const auto& x = a.getParameters(); const auto& y = b.getParameters();
  if (x.size() != y.size()) return false;
  for (int i = 0; i < x.size(); ++i)
  {
    const auto* xp = dynamic_cast<juce::HostedAudioProcessorParameter*>(x[i]);
    const auto* yp = dynamic_cast<juce::HostedAudioProcessorParameter*>(y[i]);
    if (xp == nullptr || yp == nullptr || xp->getParameterID() != yp->getParameterID()
        || x[i]->getName(256) != y[i]->getName(256)
        || x[i]->getDefaultValue() != y[i]->getDefaultValue()
        || x[i]->getNumSteps() != y[i]->getNumSteps()
        || x[i]->isAutomatable() != y[i]->isAutomatable()
        || x[i]->getLabel() != y[i]->getLabel()) return false;
    for (float normalised : {0.0f, .25f, .5f, .75f, 1.0f})
      if (x[i]->getText(normalised, 256) != y[i]->getText(normalised, 256)) return false;
  }
  return true;
}
}
int main(int argc, char** argv)
{
  if (argc != 3) { std::cerr << "Usage: AudioComparison checkpoint.vst3 redesign.vst3\n"; return 2; }
  juce::ScopedJuceInitialiser_GUI gui;
  juce::VST3PluginFormat format;
  juce::OwnedArray<juce::PluginDescription> before, after;
  format.findAllTypesForFile(before, juce::File(argv[1]).getFullPathName());
  format.findAllTypesForFile(after, juce::File(argv[2]).getFullPathName());
  if (before.size() != 1 || after.size() != 1) { std::cerr << "Cannot identify both local plug-ins\n"; return 2; }
  if (before[0]->uniqueId != after[0]->uniqueId || before[0]->manufacturerName != after[0]->manufacturerName)
  { std::cerr << "Plug-in identity changed\n"; return 1; }
  int cases = 0;
  for (double rate : {44100.0, 48000.0})
    for (int patch : {0, 87, 114})
      for (int playback : {0, 1, 2})
        // Off, source, noise, source+monitor, noise+monitor; rendered in memory,
        // never routed to a device. Equality is not a hearing-safety assessment.
        for (int alchemy : {0, 1, 2, 3, 4})
        {
          juce::String error;
          auto a = format.createInstanceFromDescription(*before[0], rate, 128, error);
          auto b = format.createInstanceFromDescription(*after[0], rate, 128, error);
          if (!a || !b || !sameParameters(*a, *b) || !configure(*a, patch, playback, alchemy)
              || !configure(*b, patch, playback, alchemy))
          { std::cerr << "Identity, parameter, or state validation failed: " << error << '\n'; return 1; }
          const auto x = render(*a, rate), y = render(*b, rate);
          double energy = 0;
          for (float sample : x) energy += static_cast<double>(sample) * sample;
          if (!std::isfinite(energy) || energy < 1e-8 || x.size() != y.size()
              || std::memcmp(x.data(), y.data(), x.size() * sizeof(float)) != 0)
          {
            double peakDifference = 0;
            for (std::size_t i = 0; i < std::min(x.size(), y.size()); ++i)
              peakDifference = std::max(peakDifference, std::abs(static_cast<double>(x[i]) - y[i]));
            std::cerr << "Mismatch: patch " << patch << ", playback " << playback << ", alchemy " << alchemy
                      << ", rate " << rate << ", peak difference " << peakDifference << ", energy " << energy << '\n';
            return 1;
          }
          ++cases;
          std::cout << "Exact " << cases << "/90: patch " << patch << ", playback " << playback
                    << ", alchemy " << alchemy << ", " << rate << " Hz\n";
        }
  std::cout << "PASS: " << cases << " non-silent stereo renders bit-identical; plug-in identity and host parameter ABI unchanged. No audio files saved.\n";
  return 0;
}
