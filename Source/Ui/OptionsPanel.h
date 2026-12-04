#pragma once
#include "../PluginProcessor.h"
#include "DoomLookAndFeel.h"
#include "Credits.h"
namespace redcorridor::ui
{
class OptionsPanel final : public juce::Component
{
public:
  explicit OptionsPanel(RedCorridorMoodXAudioProcessor&);
  void refresh();
  void paint(juce::Graphics&) override;
  void resized() override;
  void mouseDown(const juce::MouseEvent&) override;
  bool keyPressed(const juce::KeyPress&) override;
  std::function<void()> onDismiss, onLocate;
  std::function<void(const juce::String&)> onOpenLink;
private:
  void setPage(int);
  juce::Rectangle<int> panelBounds() const;
  RedCorridorMoodXAudioProcessor& processor_;
  juce::TextButton library_ {"Library"}, midi_ {"MIDI"}, about_ {"About / Help"}, close_ {"Close"};
  juce::TextButton locate_ {"Locate CHD..."}, rescan_ {"Rescan"}, folder_ {"Open folder"};
  juce::TextButton repository_ {"Project & documentation"}, reference_ {"Preservation reference"};
  juce::TextButton creditLink_ {"Open project website"};
  juce::ComboBox creditChoice_, helpTopic_;
  juce::Label cacheLabel_;
  juce::ComboBox cache_;
  juce::TextEditor information_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cacheAttachment_;
  int page_ = 0;
};
}
