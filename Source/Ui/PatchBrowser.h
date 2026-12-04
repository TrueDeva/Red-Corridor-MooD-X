#pragma once
#include "../PluginProcessor.h"
#include "DoomLookAndFeel.h"

namespace redcorridor::ui
{
using BrowserCategory = RedCorridorMoodXAudioProcessor::BrowserCategory;
using PatchItem = RedCorridorMoodXAudioProcessor::SampleListItem;
struct BrowserRow
{
  int sampleIndex = -1;
  bool loops = false;
  bool heading() const noexcept { return sampleIndex < 0; }
};
std::vector<BrowserRow> makeBrowserRows(const std::vector<PatchItem>&, BrowserCategory, const juce::String&);
juce::String patchName(const PatchItem&);

class PatchBrowser final : public juce::Component, private juce::ListBoxModel
{
public:
  explicit PatchBrowser(RedCorridorMoodXAudioProcessor&);
  void refresh();
  void paint(juce::Graphics&) override;
  void resized() override;
  const std::vector<BrowserRow>& rows() const noexcept { return rows_; }
  std::function<void(int)> onSelect;
  std::function<void(int)> onStory;
private:
  class GroupedList final : public juce::ListBox
  {
  public:
    explicit GroupedList(PatchBrowser& browser) : ListBox("Patches", &browser), browser_(browser) {}
    bool keyPressed(const juce::KeyPress&) override;
  private:
    PatchBrowser& browser_;
  };
  int getNumRows() override;
  void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
  juce::Component* refreshComponentForRow(int, bool, juce::Component*) override;
  juce::String getNameForRow(int) override;
  void selectedRowsChanged(int) override;
  void rebuild();
  RedCorridorMoodXAudioProcessor& processor_;
  std::vector<PatchItem> items_;
  std::vector<BrowserRow> rows_;
  juce::TextButton all_ {"All"}, loops_ {"Loops"}, oneShots_ {"One-shots"};
  juce::TextEditor search_;
  juce::Label status_, empty_;
  GroupedList list_;
  bool refreshing_ = false;
};
}
