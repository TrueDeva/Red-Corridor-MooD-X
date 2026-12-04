#include "InstrumentControls.h"
namespace redcorridor::ui
{
SurfacePanel::SurfacePanel(juce::String title)
  : title_(std::move(title))
{
  setInterceptsMouseClicks(false, false);
}
void SurfacePanel::paint(juce::Graphics& g)
{
  drawDoomPanel(g, getLocalBounds().toFloat());
  g.setColour(palette::bone());
  g.setFont(displayFont());
  g.drawText(title_, 16, 11, getWidth() - 32, 24, juce::Justification::centredLeft);
}
KeyboardGeometry KeyboardGeometry::forWidth(int width) noexcept
{
  KeyboardGeometry result;
  if (width >= 57 * 18)
  {
    result.firstNote = 12;
    result.lastNote = 108;
    result.whiteKeys = 57;
  }
  result.keyWidth = static_cast<float>(juce::jmax(1, width)) / static_cast<float>(result.whiteKeys);
  return result;
}
KeyboardInputBridge::KeyboardInputBridge(juce::MidiKeyboardState& state) : sharedState_(state)
{
  for (int note = 0; note < 128; ++note)
  {
    unsigned mask = 0;
    for (int channel = 1; channel <= 16; ++channel)
      if (state.isNoteOn(channel, note)) mask |= 1u << (channel - 1);
    external_[static_cast<std::size_t>(note)].store(mask);
    owned_[static_cast<std::size_t>(note)].store(0);
  }
  inputState_.addListener(this);
  sharedState_.addListener(this);
}
KeyboardInputBridge::~KeyboardInputBridge()
{
  sharedState_.removeListener(this);
  inputState_.removeListener(this);
  cancelPendingUpdate();
}
void KeyboardInputBridge::handleNoteOn(juce::MidiKeyboardState* source, int channel, int note, float velocity)
{
  const auto i = static_cast<std::size_t>(note);
  const auto bit = 1u << (channel - 1);
  if (source == &inputState_)
  {
    owned_[i].fetch_or(bit);
    if ((external_[i].load() & bit) == 0)
    {
      const juce::ScopedValueSetter<KeyboardInputBridge*> guard(sending_, this);
      sharedState_.noteOn(channel, note, velocity);
    }
  }
  else if (sending_ != this)
  {
    external_[i].fetch_or(bit);
    triggerAsyncUpdate();
  }
}
void KeyboardInputBridge::handleNoteOff(juce::MidiKeyboardState* source, int channel, int note, float velocity)
{
  const auto i = static_cast<std::size_t>(note);
  const auto bit = 1u << (channel - 1);
  if (source == &inputState_)
  {
    owned_[i].fetch_and(~bit);
    if ((external_[i].load() & bit) == 0)
    {
      const juce::ScopedValueSetter<KeyboardInputBridge*> guard(sending_, this);
      sharedState_.noteOff(channel, note, velocity);
    }
  }
  else if (sending_ != this)
  {
    external_[i].fetch_and(~bit);
    if ((owned_[i].load() & bit) != 0)
    {
      const juce::ScopedValueSetter<KeyboardInputBridge*> guard(sending_, this);
      sharedState_.noteOn(channel, note, 0.7f);
    }
    triggerAsyncUpdate();
  }
}
void KeyboardInputBridge::handleAsyncUpdate() { if (onIncomingChange) onIncomingChange(); }
InstrumentKeyboard::InstrumentKeyboard(juce::MidiKeyboardState& state)
  : KeyboardInputBridge(state), MidiKeyboardComponent(inputState_, horizontalKeyboard)
{
  onIncomingChange = [this] { repaint(); };
  setComponentID("performanceKeyboard");
  setOctaveForMiddleC(4);
  setScrollButtonsVisible(false);
  setBlackNoteLengthProportion(0.62f);
  setBlackNoteWidthProportion(0.62f);
  setColour(whiteNoteColourId, palette::bone());
  setColour(blackNoteColourId, palette::voidBlack());
  setColour(keySeparatorLineColourId, palette::bloodBlack());
}
InstrumentKeyboard::~InstrumentKeyboard()
{
  MidiKeyboardComponent::focusLost(focusChangedDirectly);
  onIncomingChange = {};
}
void InstrumentKeyboard::resized()
{
  if (sizing_ || getWidth() <= 0) return;
  const juce::ScopedValueSetter<bool> sizing(sizing_, true);
  MidiKeyboardComponent::focusLost(focusChangedDirectly);
  const auto geometry = KeyboardGeometry::forWidth(getWidth());
  setAvailableRange(geometry.firstNote, geometry.lastNote);
  setKeyWidth(geometry.keyWidth);
  setLowestVisibleKey(geometry.firstNote);
  MidiKeyboardComponent::resized();
}
void InstrumentKeyboard::drawWhiteNote(int note, juce::Graphics& g, juce::Rectangle<float> r,
                                       bool down, bool hover, juce::Colour, juce::Colour)
{
  down = down || sharedState_.isNoteOnForChannels(0xffff, note);
  const auto top = down ? juce::Colour(0xffc18461) : hover ? juce::Colour(0xfff8efd9) : juce::Colour(0xffd5cfbe);
  const auto bottom = down ? juce::Colour(0xffe3b48c) : palette::bone();
  g.setGradientFill(juce::ColourGradient(top, r.getTopLeft(), bottom, r.getBottomLeft(), false));
  g.fillRect(r);
  g.setColour(juce::Colour(0xff77766d));
  g.drawVerticalLine(juce::roundToInt(r.getRight() - 1), r.getY(), r.getBottom());
  g.setColour(juce::Colour(0xff9d9b90));
  g.fillRect(r.withTop(r.getBottom() - 3));
  if (down)
  {
    g.setColour(palette::hotRed());
    g.fillRect(r.withHeight(4));
  }
  if (note % 12 == 0)
  {
    g.setFont(uiFont(typeScale::caption, note == 60));
    g.setColour(palette::bloodBlack());
    g.drawText(juce::MidiMessage::getMidiNoteName(note, true, true, 4),
      r.withTop(r.getBottom() - 22).toNearestInt(), juce::Justification::centred);
    if (note == 60)
    {
      g.setColour(juce::Colour(0xff946d37));
      g.fillEllipse(r.getCentreX() - 2, r.getBottom() - 29, 4, 4);
    }
  }
}
void InstrumentKeyboard::drawBlackNote(int note, juce::Graphics& g, juce::Rectangle<float> r,
                                       bool down, bool hover, juce::Colour)
{
  down = down || sharedState_.isNoteOnForChannels(0xffff, note);
  g.setColour(juce::Colours::black.withAlpha(0.25f));
  g.fillRect(r.translated(2, 2));
  g.setGradientFill(juce::ColourGradient(down ? palette::rustRed() : juce::Colour(0xff303330),
    r.getTopLeft(), palette::voidBlack(), r.getBottomLeft(), false));
  g.fillRect(r);
  g.setColour(down ? palette::hotRed() : hover ? palette::brass() : juce::Colour(0xff4b4e47));
  g.fillRect(r.reduced(2, 0).withTop(r.getBottom() - 5).withHeight(2));
}
std::vector<MapReverbRow> mapReverbRows(int sequence)
{
  std::vector<MapReverbRow> rows;
  if (const auto evidence = research::evidenceForSequence(sequence))
    for (std::size_t i = 0; i < evidence->assignments.size(); ++i)
      for (int map : evidence->assignments[i].maps)
        rows.push_back({map, evidence->assignments[i].mode, evidence->assignments[i].depth,
                        i == evidence->auditionDefaultIndex});
  std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.map < b.map; });
  return rows;
}
StoryCard::StoryCard()
{
  setComponentID("patchStory");
  setWantsKeyboardFocus(true);
  title_.setFont(readingFont(ReadingRole::title));
  title_.setMinimumHorizontalScale(1.0f);
  subtitle_.setFont(uiFont(typeScale::caption));
  subtitle_.setColour(juce::Label::textColourId, palette::brass());
  title_.setComponentID("storyTitle");
  for (auto* label : {&title_, &subtitle_, &mapIntroduction_, &footer_, &empty_, &linkCaption_})
  {
    label->setInterceptsMouseClicks(false, false);
    addAndMakeVisible(*label);
  }
  mapIntroduction_.setFont(readingFont(ReadingRole::prose));
  mapIntroduction_.setMinimumHorizontalScale(1.0f);
  mapIntroduction_.setJustificationType(juce::Justification::topLeft);
  footer_.setFont(uiFont(typeScale::caption));
  footer_.setColour(juce::Label::textColourId, palette::ash());
  footer_.setText("Historical record / Reading does not change your sound.", juce::dontSendNotification);
  empty_.setFont(uiFont(16));
  empty_.setJustificationType(juce::Justification::centred);
  empty_.setText("No recovered map assignment for this patch.\nNo historical setting is inferred.", juce::dontSendNotification);
  empty_.setComponentID("storyMapEmpty");
  linkCaption_.setFont(uiFont(typeScale::caption));
  linkCaption_.setColour(juce::Label::textColourId, palette::ash());
  linkCaption_.setText("Explore on ClassicDOOM / Opens your browser", juce::dontSendNotification);
  mapChoice_.setComponentID("storyMapChoice");
  mapChoice_.setTitle("Related PlayStation map");
  mapLink_.setComponentID("storyMapLink");
  addAndMakeVisible(mapChoice_);
  addAndMakeVisible(mapLink_);
  onOpenLink = [](const juce::String& url) { juce::URL(url).launchInDefaultBrowser(); };
  mapChoice_.onChange = [this]
  {
    mapLink_.setEnabled(mapReference(mapChoice_.getSelectedId()) != nullptr);
    if (const auto* reference = mapReference(mapChoice_.getSelectedId()))
      mapLink_.setTooltip(juce::String(reference->url) + "\nOpens only when clicked; never changes the sound.");
  };
  mapLink_.onClick = [this]
  {
    if (const auto* reference = mapReference(mapChoice_.getSelectedId()))
      if (onOpenLink) onOpenLink(reference->url);
  };
  body_.setComponentID("storyBody");
  body_.setMultiLine(true);
  body_.setReadOnly(true);
  body_.setScrollbarsShown(true);
  body_.setCaretVisible(false);
  body_.setFont(uiFont(15));
  body_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
  body_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
  body_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
  addAndMakeVisible(body_);
  for (auto* button : {&history_, &maps_, &details_, &close_})
  {
    button->getProperties().set("editorialNavigation", true);
    addAndMakeVisible(*button);
  }
  mapChoice_.getProperties().set("editorialNavigation", true);
  mapLink_.getProperties().set("editorialNavigation", true);
  history_.setComponentID("storyHistory");
  maps_.setComponentID("storyMaps");
  details_.setComponentID("storyDetails");
  close_.setComponentID("closeStory");
  history_.onClick = [this] { setPage(0); };
  maps_.onClick = [this] { setPage(1); };
  details_.onClick = [this] { setPage(2); };
  close_.onClick = [this] { if (onDismiss) onDismiss(); };
  table_.setComponentID("storyMapTable");
  table_.setRowHeight(34);
  table_.setHeaderHeight(32);
  table_.setColour(juce::ListBox::backgroundColourId, palette::bloodBlack());
  table_.setColour(juce::ListBox::outlineColourId, palette::edgeBrown());
  table_.setOutlineThickness(1);
  table_.getViewport()->setScrollBarThickness(10);
  const auto columnFlags = juce::TableHeaderComponent::visible;
  table_.getHeader().addColumn("PlayStation map", 1, 320, 280, 500, columnFlags);
  table_.getHeader().addColumn("Original program", 2, 170, 170, 170, columnFlags);
  table_.getHeader().addColumn("Depth", 3, 80, 80, 80, columnFlags);
  table_.getHeader().addColumn("Raw register", 4, 120, 120, 120, columnFlags);
  table_.getHeader().addColumn("Auto uses", 5, 104, 104, 104, columnFlags);
  addAndMakeVisible(table_);
}
void StoryCard::setStory(PatchStory story)
{
  story_ = std::move(story);
  mapChoice_.clear(juce::dontSendNotification);
  for (const auto& row : story_.maps)
    if (const auto* reference = mapReference(row.map))
      mapChoice_.addItem(juce::String::formatted("MAP %02d  /  ", row.map) + reference->name, row.map);
  mapChoice_.setSelectedItemIndex(0, juce::dontSendNotification);
  mapChoice_.onChange();
  title_.setText(story_.title, juce::dontSendNotification);
  subtitle_.setText(story_.subtitle, juce::dontSendNotification);
  mapIntroduction_.setText(story_.mapIntroduction, juce::dontSendNotification);
  table_.deselectAllRows();
  table_.updateContent();
  table_.getViewport()->setViewPosition(0, 0);
  setPage(0);
}
void StoryCard::setPage(int page)
{
  page_ = page;
  history_.setToggleState(page == 0, juce::dontSendNotification);
  maps_.setToggleState(page == 1, juce::dontSendNotification);
  details_.setToggleState(page == 2, juce::dontSendNotification);
  body_.setVisible(page != 1);
  mapIntroduction_.setVisible(page == 1);
  table_.setVisible(page == 1 && !story_.maps.empty());
  empty_.setVisible(page == 1 && story_.maps.empty());
  const auto hasLinks = page != 2 && mapChoice_.getNumItems() > 0;
  mapChoice_.setVisible(hasLinks);
  mapLink_.setVisible(hasLinks);
  mapLink_.setEnabled(hasLinks && mapReference(mapChoice_.getSelectedId()) != nullptr);
  linkCaption_.setVisible(hasLinks);
  std::vector<ReadingBlock> blocks;
  const auto& sections = page == 0 ? story_.history : story_.evidence;
  for (const auto& section : sections)
  {
    blocks.push_back({section.heading + "\n", ReadingRole::heading});
    blocks.push_back({section.text + "\n\n", ReadingRole::prose});
  }
  setReadingBlocks(body_, blocks);
  resized();
}
void StoryCard::paint(juce::Graphics& g)
{
  g.setColour(palette::voidBlack());
  g.fillRoundedRectangle(getLocalBounds().toFloat(), 5);
  g.setColour(palette::brass());
  g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f), 5, 1);
  g.setColour(palette::rustRed());
  g.fillRect((getWidth() - juce::jmin(660, getWidth() - 52)) / 2 - 12, 20, 3, 54);
}
void StoryCard::resized()
{
  auto r = getLocalBounds().reduced(26, 20);
  auto title = r.removeFromTop(42);
  close_.setBounds(title.removeFromRight(70).withHeight(28));
  title.removeFromRight(14);
  const auto readingInset = (r.getWidth() - juce::jmin(660, r.getWidth())) / 2;
  title_.setBounds(title.withTrimmedLeft(readingInset));
  subtitle_.setBounds(r.removeFromTop(22).withTrimmedLeft(readingInset));
  r.removeFromTop(18);
  auto tabs = r.removeFromTop(32);
  history_.setBounds(tabs.removeFromLeft(130)); tabs.removeFromLeft(8);
  maps_.setBounds(tabs.removeFromLeft(150)); tabs.removeFromLeft(8);
  details_.setBounds(tabs.removeFromLeft(130));
  r.removeFromTop(20);
  footer_.setBounds(r.removeFromBottom(22));
  r.removeFromBottom(10);
  if (mapChoice_.isVisible())
  {
    auto links = r.removeFromBottom(32);
    mapLink_.setBounds(links.removeFromRight(160)); links.removeFromRight(10);
    mapChoice_.setBounds(links);
    linkCaption_.setBounds(r.removeFromBottom(24));
    r.removeFromBottom(12);
  }
  body_.setBounds(r.withSizeKeepingCentre(juce::jmin(660, r.getWidth()), r.getHeight()));
  mapIntroduction_.setBounds(r.removeFromTop(84));
  r.removeFromTop(10);
  table_.setBounds(r);
  empty_.setBounds(r);
  table_.getHeader().setColumnWidth(1, juce::jmax(280, r.getWidth() - 170 - 80 - 120 - 104 - 14));
}
bool StoryCard::keyPressed(const juce::KeyPress& key)
{
  if (key == juce::KeyPress::escapeKey) { if (onDismiss) onDismiss(); return true; }
  return false;
}
int StoryCard::getNumRows() { return static_cast<int>(story_.maps.size()); }
void StoryCard::paintRowBackground(juce::Graphics& g, int row, int width, int height, bool selected)
{
  g.fillAll(selected ? palette::rustRed().withAlpha(0.5f)
                    : row % 2 == 0 ? palette::panelBrown() : palette::bloodBlack());
  g.setColour(palette::edgeBrown());
  g.drawHorizontalLine(height - 1, 0, static_cast<float>(width));
}
juce::String StoryCard::cellText(int row, int column) const
{
  if (!juce::isPositiveAndBelow(row, static_cast<int>(story_.maps.size()))) return {};
  const auto& entry = story_.maps[static_cast<std::size_t>(row)];
  switch (column)
  {
    case 1:
      if (const auto* reference = mapReference(entry.map))
        return juce::String::formatted("%02d  /  ", entry.map) + reference->name;
      return juce::String::formatted("%02d  /  No map guide verified", entry.map);
    case 2: return dsp::PsxReverb::modeName(entry.mode);
    case 3: return juce::String(research::normalisedDepth(entry.depth) * 100.0f, 1) + " %";
    case 4: return "0x" + juce::String::toHexString(static_cast<int>(entry.depth)).paddedLeft('0', 4).toUpperCase();
    case 5: return entry.autoChoice ? "This setting" : "";
    default: return {};
  }
}
void StoryCard::paintCell(juce::Graphics& g, int row, int column, int width, int height, bool)
{
  g.setFont(uiFont(16, column == 1));
  g.setColour(column == 5 ? palette::brass() : palette::bone());
  g.drawText(cellText(row, column), 10, 0, width - 16, height,
    column == 3 || column == 4 ? juce::Justification::centredRight : juce::Justification::centredLeft);
}
juce::String StoryCard::getCellTooltip(int row, int column)
{
  // Also used by JUCE's table accessibility handler to expose each cell's text.
  return cellText(row, column);
}
void StoryCard::selectedRowsChanged(int row)
{
  if (juce::isPositiveAndBelow(row, static_cast<int>(story_.maps.size())))
    mapChoice_.setSelectedId(story_.maps[static_cast<std::size_t>(row)].map, juce::sendNotificationSync);
}
}
