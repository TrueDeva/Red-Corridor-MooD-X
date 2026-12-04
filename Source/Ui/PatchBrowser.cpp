#include "PatchBrowser.h"
#include "../Research/DoomReverbEvidence.h"
#include <algorithm>
namespace redcorridor::ui
{
namespace
{
// Cover a section row without mouse selection or a selectable accessibility role.
class SectionHeading final : public juce::Component
{
public:
  ~SectionHeading() override { if (auto* parent = getParentComponent()) parent->setAccessible(true); }
  void parentHierarchyChanged() override
  {
    if (auto* parent = getParentComponent()) parent->setAccessible(false);
  }
};
// Own pointer selection so a context click cannot audition a different patch.
// The ListBox row underneath retains JUCE's keyboard/accessibility selection.
class PatchHitArea final : public juce::Component
{
public:
  PatchHitArea() { setAccessible(false); }
  std::function<void(bool)> onActivate;
  void mouseDown(const juce::MouseEvent& event) override
  {
    if (event.mods.isLeftButtonDown() && !event.mods.isPopupMenu() && onActivate) onActivate(false);
  }
  void mouseUp(const juce::MouseEvent& event) override
  {
    if (event.mods.isPopupMenu() && !event.mouseWasDraggedSinceMouseDown() && onActivate) onActivate(true);
  }
};
}
juce::String patchName(const PatchItem& item)
{
  const auto name = item.displayName.trim();
  // The processor's public name includes the stable numeric ID; display it separately.
  return item.patchId >= 0 && name.startsWith(juce::String::formatted("%03d", item.patchId))
    ? name.substring(3).trimStart() : name;
}
std::vector<BrowserRow> makeBrowserRows(const std::vector<PatchItem>& items,
                                       BrowserCategory category, const juce::String& query)
{
  std::vector<BrowserRow> result;
  const auto words = juce::StringArray::fromTokens(query.toLowerCase(), false);
  for (const bool loops : {true, false})
  {
    if ((category == BrowserCategory::loops && !loops)
        || (category == BrowserCategory::oneShots && loops)) continue;
    std::vector<int> matches;
    for (int index = 0; index < static_cast<int>(items.size()); ++index)
    {
      const auto& item = items[static_cast<std::size_t>(index)];
      if (item.nativeLoop != loops) continue;
      auto searchable = item.displayName + " " + item.usage + " " + item.category + " " + item.role;
      if (const auto evidence = research::evidenceForSequence(item.sequence))
        for (const auto& assignment : evidence->assignments)
        {
          searchable += " " + juce::String(dsp::PsxReverb::modeName(assignment.mode));
          for (int map : assignment.maps) searchable += juce::String::formatted(" map %02d", map);
        }
      searchable = searchable.toLowerCase();
      bool match = true;
      for (const auto& word : words) if (!searchable.contains(word)) { match = false; break; }
      if (match) matches.push_back(index);
    }
    std::stable_sort(matches.begin(), matches.end(), [&items](int a, int b)
    { return items[static_cast<std::size_t>(a)].patchId < items[static_cast<std::size_t>(b)].patchId; });
    if (!matches.empty())
    {
      result.push_back({-1, loops});
      for (int index : matches) result.push_back({index, loops});
    }
  }
  return result;
}
PatchBrowser::PatchBrowser(RedCorridorMoodXAudioProcessor& processor)
  : processor_(processor), list_(*this)
{
  setComponentID("patchBrowser");
  const std::array buttons {&all_, &loops_, &oneShots_};
  for (int index = 0; index < 3; ++index)
  {
    auto& button = *buttons[static_cast<std::size_t>(index)];
    button.setComponentID(index == 0 ? "filterAll" : index == 1 ? "filterLoops" : "filterOneShots");
    button.onClick = [this, index]
    {
      processor_.setBrowserCategory(static_cast<BrowserCategory>(index));
      rebuild();
    };
    addAndMakeVisible(button);
  }
  search_.setComponentID("patchSearch");
  search_.setTextToShowWhenEmpty("Search patches or maps...", palette::ash());
  search_.setFont(uiFont(typeScale::control));
  search_.setIndents(11, 8);
  search_.setTitle("Search patches or maps");
  search_.onTextChange = [this] { rebuild(); };
  search_.onEscapeKey = [this] { search_.clear(); };
  addAndMakeVisible(search_);
  list_.setComponentID("patchList");
  list_.setRowHeight(46);
  list_.setMultipleSelectionEnabled(false);
  list_.setOutlineThickness(0);
  list_.setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
  list_.getViewport()->setScrollBarThickness(10);
  addAndMakeVisible(list_);
  status_.setFont(uiFont(typeScale::caption));
  status_.setMinimumHorizontalScale(1.0f);
  status_.setColour(juce::Label::textColourId, palette::ash());
  empty_.setFont(uiFont(16));
  empty_.setJustificationType(juce::Justification::centred);
  empty_.setInterceptsMouseClicks(false, false);
  addAndMakeVisible(status_);
  addAndMakeVisible(empty_);
  refresh();
}
void PatchBrowser::refresh()
{
  items_.clear();
  for (int index = 0; index < processor_.sampleCount(); ++index)
    items_.push_back(processor_.sampleListItem(index));
  rebuild();
}
void PatchBrowser::rebuild()
{
  const juce::ScopedValueSetter<bool> guard(refreshing_, true);
  const auto category = processor_.browserCategory();
  all_.setToggleState(category == BrowserCategory::all, juce::dontSendNotification);
  loops_.setToggleState(category == BrowserCategory::loops, juce::dontSendNotification);
  oneShots_.setToggleState(category == BrowserCategory::oneShots, juce::dontSendNotification);
  rows_ = makeBrowserRows(items_, category, search_.getText());
  list_.updateContent();
  list_.deselectAllRows();
  int count = 0;
  for (int row = 0; row < static_cast<int>(rows_.size()); ++row)
  {
    const auto index = rows_[static_cast<std::size_t>(row)].sampleIndex;
    if (index < 0) continue;
    ++count;
    if (index == processor_.selectedSampleIndex()) list_.selectRow(row, true, false);
  }
  status_.setText(juce::String(count) + (count == 1 ? " patch" : " patches") + "  /  Right-click for history", juce::dontSendNotification);
  empty_.setText(items_.empty() ? "Your library is not ready.\nOpen Options to set it up."
                              : "No matching patches.\nTry another search or category.", juce::dontSendNotification);
  empty_.setVisible(count == 0);
}
void PatchBrowser::paint(juce::Graphics& g)
{
  drawDoomPanel(g, getLocalBounds().toFloat());
  g.setFont(displayFont());
  g.setColour(palette::bone());
  g.drawText("Patch library", 16, 13, getWidth() - 32, 24, juce::Justification::centredLeft);
}
void PatchBrowser::resized()
{
  auto r = getLocalBounds().reduced(14);
  r.removeFromTop(34);
  auto categories = r.removeFromTop(30);
  const auto width = (categories.getWidth() - 8) / 3;
  all_.setBounds(categories.removeFromLeft(width)); categories.removeFromLeft(4);
  loops_.setBounds(categories.removeFromLeft(width)); categories.removeFromLeft(4);
  oneShots_.setBounds(categories);
  r.removeFromTop(10);
  search_.setBounds(r.removeFromTop(34));
  r.removeFromTop(8);
  status_.setBounds(r.removeFromBottom(22));
  list_.setBounds(r);
  empty_.setBounds(r.reduced(10));
}
int PatchBrowser::getNumRows() { return static_cast<int>(rows_.size()); }
juce::Component* PatchBrowser::refreshComponentForRow(int row, bool, juce::Component* existing)
{
  if (juce::isPositiveAndBelow(row, getNumRows()) && rows_[static_cast<std::size_t>(row)].heading())
  {
    auto* heading = dynamic_cast<SectionHeading*>(existing);
    if (heading == nullptr) { delete existing; heading = new SectionHeading(); }
    heading->setTitle(rows_[static_cast<std::size_t>(row)].loops ? "Loops" : "One-shots");
    return heading;
  }
  if (!juce::isPositiveAndBelow(row, getNumRows())) { delete existing; return nullptr; }
  auto* hit = dynamic_cast<PatchHitArea*>(existing);
  if (hit == nullptr) { delete existing; hit = new PatchHitArea(); }
  hit->onActivate = [this, row](bool context)
  {
    if (!juce::isPositiveAndBelow(row, getNumRows())) return;
    if (context)
    {
      if (onStory) onStory(rows_[static_cast<std::size_t>(row)].sampleIndex);
    }
    else
    {
      if (list_.isShowing()) list_.grabKeyboardFocus();
      list_.selectRow(row);
    }
  };
  return hit;
}
juce::String PatchBrowser::getNameForRow(int row)
{
  if (!juce::isPositiveAndBelow(row, getNumRows())) return {};
  const auto entry = rows_[static_cast<std::size_t>(row)];
  return entry.heading() ? (entry.loops ? "Loops" : "One-shots")
    : items_[static_cast<std::size_t>(entry.sampleIndex)].displayName
      + (entry.loops ? ", loop" : ", one-shot");
}
void PatchBrowser::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected)
{
  if (!juce::isPositiveAndBelow(row, getNumRows())) return;
  const auto entry = rows_[static_cast<std::size_t>(row)];
  if (entry.heading())
  {
    g.setColour(palette::brass());
    g.setFont(uiFont(13, true));
    g.drawText(entry.loops ? "Loops" : "One-shots", 7, 5, 95, height - 5, juce::Justification::centredLeft);
    g.setColour(palette::edgeBrown());
    g.drawHorizontalLine(height / 2 + 3, 97, static_cast<float>(width - 10));
    return;
  }
  const auto& item = items_[static_cast<std::size_t>(entry.sampleIndex)];
  if (selected)
  {
    g.setColour(palette::rustRed().withAlpha(0.65f));
    g.fillRoundedRectangle(juce::Rectangle<float>(1, 1, width - 3.0f, height - 2.0f), 3);
    g.setColour(palette::hotRed());
    g.fillRect(1, 7, 2, height - 14);
  }
  auto r = juce::Rectangle<int>(12, 3, width - 24, height - 6);
  g.setColour(item.available ? palette::bone() : palette::ash());
  g.setFont(uiFont(16, selected));
  g.drawText(patchName(item), r.removeFromTop(23), juce::Justification::centredLeft, true);
  g.setColour(palette::ash());
  g.setFont(uiFont(typeScale::caption));
  g.drawText(juce::String::formatted("%03d  /  ", item.patchId) + (item.category == "SFX" ? "SFX" : "Music"),
    r, juce::Justification::centredLeft);
}
void PatchBrowser::selectedRowsChanged(int row)
{
  if (refreshing_ || !juce::isPositiveAndBelow(row, getNumRows())) return;
  const auto entry = rows_[static_cast<std::size_t>(row)];
  if (entry.heading())
  {
    const juce::ScopedValueSetter<bool> guard(refreshing_, true);
    list_.deselectAllRows();
    for (int index = 0; index < getNumRows(); ++index)
      if (rows_[static_cast<std::size_t>(index)].sampleIndex == processor_.selectedSampleIndex())
        list_.selectRow(index, true, false);
    return;
  }
  if (onSelect) onSelect(entry.sampleIndex);
}
bool PatchBrowser::GroupedList::keyPressed(const juce::KeyPress& key)
{
  const auto code = key.getKeyCode();
  if (code == juce::KeyPress::F10Key && key.getModifiers().isShiftDown())
  {
    const auto row = getSelectedRow();
    if (juce::isPositiveAndBelow(row, browser_.getNumRows()) && browser_.onStory)
      browser_.onStory(browser_.rows_[static_cast<std::size_t>(row)].sampleIndex);
    return true;
  }
  if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey
      || code == juce::KeyPress::homeKey || code == juce::KeyPress::endKey
      || code == juce::KeyPress::pageUpKey || code == juce::KeyPress::pageDownKey)
  {
    const auto direction = code == juce::KeyPress::upKey || code == juce::KeyPress::endKey
      || code == juce::KeyPress::pageUpKey ? -1 : 1;
    auto row = getSelectedRow();
    if (code == juce::KeyPress::homeKey) row = -1;
    if (code == juce::KeyPress::endKey) row = browser_.getNumRows();
    if (code == juce::KeyPress::pageDownKey || code == juce::KeyPress::pageUpKey)
      row = juce::jlimit(-1, browser_.getNumRows(), row + direction * juce::jmax(1, getHeight() / getRowHeight() - 1));
    for (row += direction; juce::isPositiveAndBelow(row, browser_.getNumRows()); row += direction)
      if (!browser_.rows_[static_cast<std::size_t>(row)].heading()) { selectRow(row); break; }
    return true;
  }
  return ListBox::keyPressed(key);
}
}
