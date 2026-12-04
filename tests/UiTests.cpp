#include "PluginEditor.h"
#include "Research/DoomReverbEvidence.h"
#include <iostream>
#include <cmath>
#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
#endif

namespace
{
using namespace redcorridor::ui;
int failures = 0;
void check(bool condition, const char* message)
{
  if (!condition) { ++failures; std::cerr << "FAIL UI: " << message << '\n'; }
}
void pump(int milliseconds = 40)
{
  const auto end = juce::Time::getMillisecondCounter() + static_cast<juce::uint32>(milliseconds);
  do
  {
#if JUCE_WINDOWS
    MSG msg {};
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
#endif
    juce::Thread::sleep(1);
  } while (juce::Time::getMillisecondCounter() < end);
}
juce::Component* find(juce::Component& parent, const juce::String& id)
{
  if (parent.getComponentID() == id) return &parent;
  for (auto* child : parent.getChildren())
    if (auto* result = find(*child, id)) return result;
  return nullptr;
}
template <typename T> T& control(juce::Component& parent, const char* id)
{
  auto* result = dynamic_cast<T*>(find(parent, id));
  if (result == nullptr) { std::cerr << "Missing UI control: " << id << '\n'; std::abort(); }
  return *result;
}
void click(juce::Component& parent, const char* id)
{
  control<juce::Button>(parent, id).triggerClick(); pump();
}
float value(RedCorridorMoodXAudioProcessor& p, const char* id)
{ return p.parameters().getRawParameterValue(id)->load(); }
void set(RedCorridorMoodXAudioProcessor& p, const char* id, float v)
{
  auto* parameter = p.parameters().getParameter(id);
  parameter->setValueNotifyingHost(parameter->convertTo0to1(v));
}
juce::MouseEvent mouse(juce::Component& c, juce::Point<float> position, bool down = true,
                       int button = juce::ModifierKeys::leftButtonModifier)
{
  const auto now = juce::Time::getCurrentTime();
  return {juce::Desktop::getInstance().getMainMouseSource(), position,
    juce::ModifierKeys(down ? button : 0),
    1, 0, 0, 0, 0, &c, &c, now, position, now, 1, false};
}
void snapshot(juce::Component& c, const juce::String& name, float scale = 1)
{
  const auto destination = juce::SystemStats::getEnvironmentVariable("MOODX_UI_SNAPSHOTS", {});
  if (destination.isEmpty()) return;
  juce::File directory(destination);
  check(directory.createDirectory().wasOk(), "snapshot directory is writable");
  juce::FileOutputStream stream(directory.getChildFile(name + ".png"));
  check(stream.openedOk(), "snapshot opens");
  stream.setPosition(0); stream.truncate();
  check(juce::PNGImageFormat().writeImageToStream(c.createComponentSnapshot(c.getLocalBounds(), true, scale), stream),
    "full editor snapshot writes");
}

void browserModel()
{
  std::vector<PatchItem> items(4);
  const int ids[] {24, 3, 2, 12};
  for (int i = 0; i < 4; ++i)
  {
    auto& item = items[static_cast<std::size_t>(i)];
    item.patchId = ids[i]; item.nativeLoop = i % 2 == 0;
    item.displayName = juce::String::formatted("%03d  ", ids[i]) + "Cathedral wind";
    item.usage = "MAP 27, cathedral"; item.category = i < 2 ? "Music" : "SFX";
  }
  const auto all = makeBrowserRows(items, BrowserCategory::all, {});
  check(all.size() == 6, "All has exactly two headings");
  check(all[0].heading() && all[0].loops && all[3].heading() && !all[3].loops, "loop group precedes one-shots");
  check(all[1].sampleIndex == 2 && all[2].sampleIndex == 0 && all[4].sampleIndex == 1 && all[5].sampleIndex == 3,
    "both groups have stable patch-number order");
  const auto searched = makeBrowserRows(items, BrowserCategory::all, "CATHeDRAL 027");
  check(searched.empty(), "numeric matching does not invent metadata");
  const auto maps = makeBrowserRows(items, BrowserCategory::all, "map 27");
  check(maps.size() == all.size(), "case-insensitive usage/map search keeps grouping");
  const auto number = makeBrowserRows(items, BrowserCategory::all, "024");
  check(number.size() == 2 && number[1].sampleIndex == 0, "search supports patch number");
  check(makeBrowserRows(items, BrowserCategory::loops, {}).size() == 3, "Loops uses native metadata");
  check(makeBrowserRows(items, BrowserCategory::oneShots, {}).size() == 3, "One-shots uses native metadata");
  check(makeBrowserRows({}, BrowserCategory::all, {}).empty(), "missing library has no fake headings");
}
void browserState()
{
  RedCorridorMoodXAudioProcessor p;
  check(p.browserCategory() == BrowserCategory::all, "fresh browser starts in All");
  const auto selected = p.selectedSampleIndex();
  for (auto category : {BrowserCategory::all, BrowserCategory::loops, BrowserCategory::oneShots})
  {
    p.setBrowserCategory(category);
    juce::MemoryBlock state; p.getStateInformation(state);
    RedCorridorMoodXAudioProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(restored.browserCategory() == category, "all three categories round-trip");
    check(restored.selectedSampleIndex() == selected, "browser state preserves sounding patch");
  }
  for (bool loops : {false, true})
  {
    juce::MemoryBlock state; p.getStateInformation(state);
    auto xml = juce::AudioProcessor::getXmlFromBinary(state.getData(), static_cast<int>(state.getSize()));
    auto* browser = xml->getChildByName("BROWSER");
    browser->removeAttribute("category"); browser->setAttribute("schemaVersion", 1);
    browser->setAttribute("nativeLoopsOnly", loops);
    juce::AudioProcessor::copyXmlToBinary(*xml, state);
    RedCorridorMoodXAudioProcessor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    check(restored.browserCategory() == (loops ? BrowserCategory::loops : BrowserCategory::all),
      "v1 loop-only preference migrates without changing selection");
  }
}
void mapEvidence()
{
  for (int number = 1; number <= 59; ++number)
  {
    const auto* reference = mapReference(number);
    check(reference != nullptr && reference->number == number && juce::String(reference->name).isNotEmpty(),
      "every retail PlayStation map has numbered metadata");
    check(juce::String(reference->url).startsWith("https://www.classicdoom.com/psxmaps/d")
      && juce::String(reference->url).endsWith("-m.htm"), "map links use the verified PlayStation atlas, not PC pages");
  }
  check(juce::String(mapReference(31)->name) == "Entryway", "PSX MAP31 is Entryway, not PC Doom II's secret map");
  check(mapReference(0) == nullptr && mapReference(60) == nullptr && mapReference(-1) == nullptr,
    "unknown and non-retail table entries do not invent map links");
  const auto rows = mapReverbRows(90);
  check(rows.size() == 4, "reused sequence has one row for each of its four maps");
  if (rows.size() == 4)
  {
    check(rows[0].map == 1 && rows[1].map == 15 && rows[2].map == 31 && rows[3].map == 50,
      "map table is in map-number order, not grouped by preset");
    check(rows[0].mode == redcorridor::dsp::ReverbMode::space && rows[0].depth == 0x0fff && rows[0].autoChoice,
      "map 01 retains Space and its original depth");
    check(rows[1].mode == redcorridor::dsp::ReverbMode::hall && rows[1].depth == 0x1fff && !rows[1].autoChoice,
      "same sequence on map 15 retains Hall and its different depth");
    check(rows[3].mode == redcorridor::dsp::ReverbMode::studioC && rows[3].depth == 0x2fff && !rows[3].autoChoice,
      "same sequence on map 50 retains Studio C");
  }
  for (int sequence = 90; sequence <= 109; ++sequence)
  {
    const auto evidence = redcorridor::research::evidenceForSequence(sequence);
    const auto table = mapReverbRows(sequence);
    int count = 0, previous = 0;
    for (const auto& assignment : evidence->assignments) count += static_cast<int>(assignment.maps.size());
    check(static_cast<int>(table.size()) == count, "table includes every recovered assignment");
    for (const auto& entry : table)
    {
      check(entry.map > previous && entry.map <= 60, "map rows are unique and exclude non-map sentinel");
      previous = entry.map;
    }
  }
  check(mapReverbRows(-1).empty(), "missing sequence does not invent a map setting");
  StoryCard card;
  juce::String opened;
  card.onOpenLink = [&](const juce::String& url) { opened = url; };
  PatchStory known; known.title = "Shared sequence"; known.maps = rows;
  card.setStory(known); card.setSize(860, 570);
  check(control<juce::ComboBox>(card, "storyMapChoice").getNumItems() == 4 && opened.isEmpty(),
    "history links cover recovered associations without opening a browser automatically");
  click(card, "storyMaps");
  control<juce::TableListBox>(card, "storyMapTable").selectRow(2); pump();
  check(control<juce::ComboBox>(card, "storyMapChoice").getSelectedId() == 31 && opened.isEmpty(),
    "table selection prepares the correct guide but does not open it");
  click(card, "storyMapLink");
  check(opened == mapReference(31)->url, "explicit guide action opens the selected PSX map");
  click(card, "storyDetails");
  check(!find(card, "storyMapLink")->isVisible(), "evidence page does not duplicate map navigation");
  PatchStory absent; absent.title = "No catalogue record";
  card.setStory(absent); card.setSize(860, 570);
  click(card, "storyMaps");
  check(find(card, "storyMapEmpty")->isVisible() && !find(card, "storyMapTable")->isVisible(),
    "missing evidence has an explicit empty state, not an empty misleading table");
  check(!find(card, "storyMapLink")->isVisible() && !find(card, "storyMapLink")->isEnabled(),
    "unmapped patches do not gain invented historical links");
}
void brandingAndCredits()
{
  auto mark = createBrandMark();
  check(mark != nullptr && mark->getDrawableBounds().getWidth() > 500
    && mark->getDrawableBounds().getHeight() > 570, "original Illustrator ankh loads as complete vector artwork");
  const auto heading = readingFont(ReadingRole::heading);
  check(heading.getTypefacePtr()->getName() == "MooDX Reading"
    && heading.getTypefacePtr()->getStyle().containsIgnoreCase("semibold")
    && heading.getHeight() == 28, "editorial section headings use the genuine Crimson Pro semibold instance at 28");
  check(readingFont(ReadingRole::prose).getTypefacePtr()->getName().contains("Crimson Pro")
    && readingFont(ReadingRole::notice).getTypefacePtr()->getName().contains("Crimson Pro")
    && readingFont(ReadingRole::technical).getTypefaceName() == "Segoe UI",
    "prose and notices are editorial while paths and MIDI data retain precision");
  const auto inscription = brandFont(BrandFont::inscription, 46);
  check(inscription.getTypefacePtr()->getName() == "MooDX Inscription"
    && inscription.getTypefacePtr()->getStyle().containsIgnoreCase("semibold"),
    "wordmark loads the genuine embedded weight-600 instance, not synthetic bold");
  check(uiFont().getTypefaceName() == "Segoe UI" && displayFont().getTypefaceName() == "Segoe UI"
    && displayFont().getTypefaceStyle() == "Semibold", "operational headings and controls share Segoe UI");
  juce::TextEditor reading;
  reading.setMultiLine(true);
  const std::vector<ReadingBlock> mixed {
    {"Evidence\n", ReadingRole::heading}, {"A source narrative.\n\n", ReadingRole::prose},
    {"C:\\Library\\Source.WMD\n", ReadingRole::technical},
    {"Copyright 2020\nAll terms remain unchanged.\n", ReadingRole::notice}};
  setReadingBlocks(reading, mixed);
  check(reading.getText() == readingPlainText(mixed) && reading.getLineSpacing() == 1.22f,
    "editorial blocks preserve exact technical strings, notices and paragraph boundaries");
  const juce::String original = "HISTORY\n\nA paragraph with punctuation.\n\nEVIDENCE\n\nThe last paragraph.\n\n";
  for (bool narrative : {true, false})
  {
    setReadingText(reading, original, narrative);
    check(reading.getText() == original, "reading typography preserves every character and trailing paragraph");
  }
  const char* expected[] {"Cinzel", "Crimson Pro", "Crimson Pro", "Fraunces", "Fraunces", "Shippori Mincho"};
  for (int i = 0; i < 6; ++i)
  {
    auto font = brandFont(static_cast<BrandFont>(i), 24);
    check(font.getTypefacePtr() != nullptr && font.getTypefacePtr()->getName().containsIgnoreCase(expected[i]),
      "each embedded brand face resolves without substituting a system font");
  }
  int fontCount = 0, libraryCount = 0;
  for (const auto& entry : creditEntries())
  {
    if (entry.group == "Bundled Gehenna fonts")
    {
      ++fontCount;
      check(entry.notice.contains("SIL OPEN FONT LICENSE Version 1.1") && entry.notice.contains("DISCLAIMER")
        && entry.notice.contains("Copyright"), "every font family includes its complete offline OFL and copyright");
    }
    if (entry.group == "Bundled framework & libraries")
    {
      ++libraryCount;
      check(entry.notice.length() > 200, "every bundled library entry has an offline notice");
    }
    if (entry.name == "MooD-X / Gehenna2035")
      check(entry.description.contains("AGPL-3.0-only") && entry.notice.contains("GNU AFFERO GENERAL PUBLIC LICENSE")
        && entry.notice.contains("END OF TERMS AND CONDITIONS"), "the project's selected AGPL terms are available in full");
    if (entry.name == "JUCE 8.0.13")
      check(entry.description.contains("use JUCE under the GNU Affero General Public License, version 3")
        && entry.notice.contains("The JUCE Framework Dependencies"), "JUCE's selected license and upstream notice are shown");
    check(entry.url.startsWith("https://"), "source links use HTTPS");
  }
  check(fontCount == 4 && libraryCount == 10, "catalogue covers four brand families and ten bundled software notices");
  check(alchemyHistory().contains("VGMTrans") && alchemyHistory().contains("not a port of AKAO")
    && alchemyHistory().contains("No automatic gain reduction"), "history distinguishes JRPG research, original work and monitoring risk");
}
void keyboard()
{
  juce::Component surface;
  surface.setBounds(40, 160, 1600, 120);
  // JUCE's real keyboard hit test asks Windows' WindowFromPoint. Keep this
  // short-lived fixture above unrelated desktop windows, without activating it.
  surface.setAlwaysOnTop(true);
  surface.addToDesktop(juce::ComponentPeer::windowIsTemporary);
  surface.setVisible(true);
  juce::MidiKeyboardState state;
  auto keys = std::make_unique<InstrumentKeyboard>(state);
  surface.addAndMakeVisible(*keys);
  for (int width : {856, 1016, 1025, 1026, 1027, 1496})
  {
    keys->setSize(width, 90);
    const auto geometry = KeyboardGeometry::forWidth(width);
    int whiteCount = 0;
    for (int note = keys->getRangeStart(); note <= keys->getRangeEnd(); ++note)
      if (!juce::MidiMessage::isMidiNoteBlack(note)) ++whiteCount;
    check(whiteCount == geometry.whiteKeys, "actual range includes terminal C");
    check(std::abs(keys->getRectangleForKey(keys->getRangeStart()).getX()) < 0.001f, "first C aligned");
    check(std::abs(keys->getRectangleForKey(keys->getRangeEnd()).getRight() - width) < 0.001f, "terminal C ends at right edge");
    check(geometry.keyWidth >= 18, "white keys remain at least 18 logical pixels");
    for (float scale : {1.0f, 1.5f, 2.0f})
      check(std::abs(keys->getRectangleForKey(keys->getRangeEnd()).getRight() * scale - width * scale) < 0.002f,
        "fractional display scaling keeps right edge aligned");
  }
  keys->setSize(1016, 74);
  surface.toFront(false);
  pump();
  check(keys->getRangeStart() == 24 && keys->getRangeEnd() == 96, "default is C1-C7");
  check(keys->getOctaveForMiddleC() == 4 && keys->getWhiteNoteText(60) == "C4", "MIDI 60 is C4");
  const auto c4 = keys->getRectangleForKey(60).getBottomLeft() + juce::Point<float>(8, -8);
  const auto cs4 = keys->getRectangleForKey(61).getCentre();
  keys->mouseDown(mouse(*keys, cs4));
  if (!state.isNoteOn(1, 61))
  {
    std::cerr << "Keyboard diagnostic: surface " << surface.getBounds().toString() << ", key bounds " << keys->getBounds().toString()
              << ", surface contains " << surface.contains(cs4) << ", key at position " << (surface.getComponentAt(cs4) == keys.get())
              << ", C# centre " << cs4.toString() << ", contains " << keys->reallyContains(cs4, false)
              << ", hit note " << keys->getNoteAndVelocityAtPosition(cs4).note << "; notes:";
    for (int n = 0; n < 128; ++n) if (state.isNoteOnForChannels(0xffff, n)) std::cerr << ' ' << n;
    std::cerr << '\n';
  }
  check(state.isNoteOn(1, 61) && !state.isNoteOn(1, 60), "black-key centre hits black note");
  keys->mouseDrag(mouse(*keys, c4));
  check(!state.isNoteOn(1, 61) && state.isNoteOn(1, 60), "glissando releases old note");
  keys->mouseUp(mouse(*keys, c4, false));
  check(!state.isNoteOn(1, 60), "mouse-up releases note");
  state.processNextMidiEvent(juce::MidiMessage::noteOn(1, 64, 0.8f));
  keys->mouseDown(mouse(*keys, c4));
  keys->setSize(1026, 90);
  check(!state.isNoteOn(1, 60) && state.isNoteOn(1, 64), "resize releases UI notes, preserves external held note");
  auto e4 = keys->getRectangleForKey(64).getBottomLeft() + juce::Point<float>(8, -8);
  keys->mouseDown(mouse(*keys, e4));
  keys.reset();
  check(state.isNoteOn(1, 64), "closing mouse gesture on externally held same note does not silence it");
  keys = std::make_unique<InstrumentKeyboard>(state); keys->setSize(1016, 74);
  surface.addAndMakeVisible(*keys);
  keys->mouseDown(mouse(*keys, c4));
  keys.reset();
  check(!state.isNoteOn(1, 60) && state.isNoteOn(1, 64), "closing editor releases only UI-owned notes");
  state.processNextMidiEvent(juce::MidiMessage::noteOff(1, 64));
  check(!state.isNoteOn(1, 64), "external note-off remains effective");
}
void editor()
{
  RedCorridorMoodXAudioProcessor p;
  p.prepareToPlay(44100, 128);
  set(p, "reverbDepth", 0.417f);
  set(p, "releaseSeconds", 2.73f);
  set(p, "reverbFollowEvidence", 1);
  set(p, "releaseFollowEvidence", 1);
  auto e = std::make_unique<RedCorridorMoodXAudioProcessorEditor>(p);
  pump();
  check(std::abs(value(p, "reverbDepth") - 0.417f) < .0011f && std::abs(value(p, "releaseSeconds") - 2.73f) < .011f,
    "opening editor does not reapply automatic values");
  check(value(p, "releaseFollowEvidence") > .5f && value(p, "reverbFollowEvidence") > .5f,
    "opening editor does not switch to Manual");
  const int selected = p.selectedSampleIndex();
  click(*e, "filterOneShots");
  auto& search = control<juce::TextEditor>(*e, "patchSearch");
  search.setText("not-a-patch-942", true); pump();
  check(p.selectedSampleIndex() == selected, "filtering and searching never select a patch");
  snapshot(*e, "empty-results");
  check(control<juce::Label>(*e, "selectedPatchName").getText().isNotEmpty(), "sounding patch stays visible when filtered out");
  click(*e, "openOptions"); click(*e, "optionsMidi"); click(*e, "optionsAbout");
  auto& options = control<OptionsPanel>(*e, "optionsPanel");
  auto& information = control<juce::TextEditor>(*e, "optionsInformation");
  for (const auto size : {juce::Point<int>(960, 640), juce::Point<int>(1120, 720), juce::Point<int>(1600, 1000)})
  {
    e->setSize(size.x, size.y);
    for (const auto* page : {"optionsLibrary", "optionsMidi", "optionsAbout"})
    {
      click(*e, page);
      auto& tab = control<juce::TextButton>(*e, page);
      check(tab.getLookAndFeel().getTextButtonFont(tab, tab.getHeight()).getHeight() == 17,
        "all Options tabs use the enlarged navigation type");
      check(information.getWidth() >= 540 && information.getHeight() >= 280,
        "every Options page retains a usable reading column at all sizes");
      information.setHighlightedRegion({0, 8});
      options.refresh();
      check(information.getHighlightedRegion() == juce::Range<int>(0, 8),
        "Options refresh preserves reading selection instead of rebuilding the text");
      information.setHighlightedRegion({0, 0});
      for (float scale : {1.0f, 1.5f, 2.0f})
        snapshot(*e, juce::String(page) + "-" + juce::String(size.x) + "-" + juce::String(juce::roundToInt(scale * 100)), scale);
    }
  }
  e->setSize(1120, 720); click(*e, "optionsAbout");
  juce::String opened;
  options.onOpenLink = [&](const juce::String& url) { opened = url; };
  auto& helpTopic = control<juce::ComboBox>(*e, "helpTopic");
  auto& credits = control<juce::ComboBox>(*e, "licenseChoice");
  check(information.getText().contains("Version " + juce::String(JucePlugin_VersionString))
    && information.getText().contains("GNU Affero General Public License, version 3"),
    "About identifies the running version and release license");
  check(information.getText().contains("affiliated with, sponsored by, or endorsed by Sony Interactive Entertainment or id Software")
    && information.getText().contains("trademarks of their respective owners")
    && information.getText().contains("original artwork shipped with MooD-X follows AGPL-3.0-only")
    && information.getText().contains("independent implementations supply research and comparison evidence"),
    "About discloses independence, trademarks, artwork terms and research references");
  check(!credits.isVisible() && find(*e, "optionsLicenses") == nullptr, "Credits only appear within About");
  helpTopic.setSelectedId(2, juce::sendNotificationSync);
  check(information.getText() == alchemyHistory(), "Alchemy help exposes the researched history");
  snapshot(*e, "alchemy-history");
  information.moveCaretToEnd(false);
  snapshot(*e, "alchemy-history-end");
  click(*e, "helpSecondaryLink"); check(opened == akaoResearchUrl, "JRPG research link resolves to pinned AKAO sources");
  opened.clear();
  helpTopic.setSelectedId(3, juce::sendNotificationSync); snapshot(*e, "licenses-overview");
  check(credits.isVisible() && credits.getNumItems() == static_cast<int>(creditEntries().size()),
    "all credits are reachable from About / Help");
  for (int i = 0; i < credits.getNumItems(); ++i)
  {
    credits.setSelectedItemIndex(i, juce::sendNotificationSync);
    const auto& entry = creditEntries()[static_cast<std::size_t>(i)];
    check(information.getText().contains(entry.description),
      "license selection displays the matching attribution");
    check(entry.notice.isEmpty() || information.getText().contains(entry.notice),
      "editorial license layout retains every character of the full upstream notice");
    if (entry.name == "Cinzel")
    {
      snapshot(*e, "licenses-cinzel");
      e->setSize(960, 640);
      check(information.getHeight() >= 280 && !credits.getBounds().intersects(information.getBounds()),
        "Credits retains a usable reading area at minimum editor size");
      snapshot(*e, "licenses-cinzel-min-150", 1.5f);
      e->setSize(1120, 720);
      click(*e, "licenseSourceLink"); check(opened == entry.url, "license link opens only the selected source");
      opened.clear();
    }
    if (entry.name == "Crimson Pro") snapshot(*e, "licenses-crimson-pro");
  }
  check(opened.isEmpty(), "license navigation does not launch websites");
  helpTopic.setSelectedId(1, juce::sendNotificationSync);
  check(!credits.isVisible() && information.getText().contains("GNU Affero General Public License, version 3"),
    "returning to About hides the credits controls and restores the overview");
  click(*e, "optionsLibrary");
  snapshot(*e, "options-library"); click(*e, "closeOptions");
  p.sendChangeMessage(); pump();
  check(std::abs(value(p, "reverbDepth") - .417f) < .0011f && std::abs(value(p, "releaseSeconds") - 2.73f) < .011f,
    "Options and browser refresh do not reapply automatic settings");
  p.discoverDoomAssets(); pump();
  check(std::abs(value(p, "releaseSeconds") - 2.73f) < .011f, "library rescan does not reapply release");
  search.clear(); click(*e, "filterAll");
  if (p.sampleCount() > 0)
  {
    auto& browser = control<PatchBrowser>(*e, "patchBrowser");
    auto& list = control<juce::ListBox>(*e, "patchList");
    if (auto* heading = list.getComponentForRowNumber(0))
      check(!heading->isAccessible(),
        "section heading is not selectable in accessibility");
    list.selectRow(0); pump();
    check(p.selectedSampleIndex() == selected, "heading cannot select a patch");
    for (std::size_t row = 0; row < browser.rows().size(); ++row)
    {
      const auto index = browser.rows()[row].sampleIndex;
      if (index < 0 || index == selected) continue;
      list.scrollToEnsureRowIsOnscreen(static_cast<int>(row)); pump();
      auto* hit = list.getComponentForRowNumber(static_cast<int>(row));
      check(hit != nullptr, "patch has pointer hit area");
      if (hit == nullptr) break;
      hit->mouseMove(mouse(*hit, {30, 19}, false)); pump(650);
      check(!find(*e, "patchStory")->isVisible(), "hovering does not open a story");
      const auto right = mouse(*hit, {30, 19}, true, juce::ModifierKeys::rightButtonModifier);
      const auto selectedRow = list.getSelectedRow();
      hit->mouseDown(right); e->mouseDown(right); hit->mouseUp(right); pump();
      check(find(*e, "patchStory")->isVisible(), "right-click opens history");
      check(control<juce::Label>(*e, "storyTitle").getText() == patchName(p.sampleListItem(index)),
        "context click inspects the clicked patch, not the sounding patch");
      check(p.selectedSampleIndex() == selected && list.getSelectedRow() == selectedRow,
        "right-click on another patch preserves sound and browser selection");
      check(std::abs(value(p, "reverbDepth") - .417f) < .0011f && std::abs(value(p, "releaseSeconds") - 2.73f) < .011f,
        "opening another patch's history never reapplies automatic settings");
      click(*e, "closeStory");
      hit->mouseDown(mouse(*hit, {30, 19})); pump();
      check(p.selectedSampleIndex() == index, "left-click still selects the requested sound");
      break;
    }
    for (std::size_t row = 0; row < browser.rows().size(); ++row)
    {
      const auto index = browser.rows()[row].sampleIndex;
      if (index >= 0 && index != selected && redcorridor::research::evidenceForSequence(p.sampleListItem(index).sequence))
      { list.selectRow(static_cast<int>(row)); pump(); break; }
    }
    check(value(p, "reverbFollowEvidence") > .5f && value(p, "releaseFollowEvidence") > .5f,
      "automatically applied patch values keep Auto enabled");
    click(*e, "patchInfo");
    check(find(*e, "patchStory")->isVisible(), "information button opens story");
    snapshot(*e, "patch-story");
    const auto storyPatch = p.selectedSampleIndex();
    const auto storyRelease = value(p, "releaseSeconds"), storyDepth = value(p, "reverbDepth");
    click(*e, "storyMaps"); snapshot(*e, "patch-map-reverb");
    auto& mapTable = control<juce::TableListBox>(*e, "storyMapTable");
    check(mapTable.getTableListBoxModel()->getNumRows() > 0, "music patch exposes recovered maps in a real table");
    mapTable.selectRow(0); pump();
    e->setSize(960, 640); snapshot(*e, "patch-map-reverb-min-150", 1.5f);
    e->setSize(1120, 720);
    click(*e, "storyDetails"); snapshot(*e, "patch-story-details");
    check(control<juce::TextEditor>(*e, "storyBody").getText().containsIgnoreCase("RECONSTRUCTION BOUNDARIES"),
      "evidence page explains provenance and reconstruction limits");
    auto& storyBody = control<juce::TextEditor>(*e, "storyBody");
    check(storyBody.getFont().getTypefacePtr()->getName().contains("Crimson Pro")
      && storyBody.getWidth() == 660, "Evidence shares History's serif face and reading measure");
    e->setSize(960, 640); snapshot(*e, "evidence-min-150", 1.5f);
    storyBody.moveCaretToEnd(false); snapshot(*e, "evidence-end-min-150", 1.5f);
    e->setSize(1120, 720);
    click(*e, "storyHistory");
    e->setSize(960, 640); snapshot(*e, "history-min-150", 1.5f); e->setSize(1120, 720);
    check(control<juce::TextEditor>(*e, "storyBody").getText().containsIgnoreCase("IN THE GAME"), "history has readable sections");
    control<juce::TextEditor>(*e, "storyBody").moveCaretToEnd(false);
    snapshot(*e, "patch-story-end");
    check(p.selectedSampleIndex() == storyPatch && value(p, "releaseSeconds") == storyRelease && value(p, "reverbDepth") == storyDepth,
      "all story sections and table selection are read-only");
    check(e->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey)) && !find(*e, "patchStory")->isVisible(),
      "Escape dismisses story");
    click(*e, "patchInfo"); e->mouseDown(mouse(*e, {5, 5}));
    check(!find(*e, "patchStory")->isVisible(), "outside click dismisses story");
    list.keyPressed(juce::KeyPress(juce::KeyPress::F10Key, juce::ModifierKeys::shiftModifier, 0));
    check(find(*e, "patchStory")->isVisible(), "Shift+F10 provides keyboard access to history");
    click(*e, "closeStory");
  }
  control<juce::Slider>(*e, "releaseSeconds").setValue(4.27, juce::sendNotificationSync); pump();
  check(value(p, "releaseFollowEvidence") < .5f, "direct Release edit selects Manual");
  control<juce::Slider>(*e, "reverbDepth").setValue(.222, juce::sendNotificationSync); pump();
  check(value(p, "reverbFollowEvidence") < .5f, "direct Reverb amount edit selects Manual");
  click(*e, "reverbAuto"); pump();
  auto& mode = control<juce::ComboBox>(*e, "reverbMode");
  mode.setSelectedItemIndex((mode.getSelectedItemIndex() + 1) % mode.getNumItems(), juce::sendNotificationSync);
  pump();
  check(value(p, "reverbFollowEvidence") < .5f, "Reverb program edit selects Manual");
  set(p, "reverbFollowEvidence", 1); pump();
  juce::AudioBuffer<float> audio(2, 128); juce::MidiBuffer midi;
  midi.addEvent(juce::MidiMessage::controllerEvent(1, 91, 44), 0);
  p.processBlock(audio, midi); pump();
  check(value(p, "reverbFollowEvidence") < .5f, "mapped CC91 sets Reverb Manual");
  auto& output = control<juce::Slider>(*e, "outputGain");
  const auto outputBefore = output.getValue();
  juce::MouseWheelDetails wheel {}; wheel.deltaY = 1;
  output.mouseWheelMove(mouse(output, {10, 20}, false), wheel);
  check(output.getValue() == outputBefore, "unfocused wheel cannot change Output");
  auto& kb = control<InstrumentKeyboard>(*e, "performanceKeyboard");
  const auto lowBefore = kb.getLowestVisibleKey();
  kb.mouseWheelMove(mouse(kb, {15, 20}, false), wheel);
  check(kb.getLowestVisibleKey() == lowBefore, "keyboard cannot scroll accidentally");
  set(p, "alchemyEnabled", 1); pump();
  auto& warning = control<juce::Label>(*e, "modulatorWarning");
  check(warning.isVisible() && warning.getText().contains("Experimental"), "loudness warning is visible before monitoring");
  check(warning.getText().containsChar(0x00b7) && !warning.getText().containsChar(0x00c2),
    "Unicode UI punctuation is compiled without Windows-codepage mojibake");
  check(control<juce::ToggleButton>(*e, "alchemyMonitor").getTooltip().contains("Shared noise"),
    "monitor explains the specific noise hazard before enabling");
  set(p, "alchemySource", 1); click(*e, "alchemyMonitor"); pump();
  check(warning.getText().contains("LOUD NOISE MONITOR"), "active shared-noise monitoring has a prominent warning");
  check(value(p, "outputGain") == static_cast<float>(outputBefore), "warning does not silently change Output");
  snapshot(*e, "noise-monitor-warning");
  set(p, "alchemyMonitor", 0); set(p, "alchemySource", 0); pump();
  for (const auto& size : {juce::Point<int>(960, 640), juce::Point<int>(1120, 720), juce::Point<int>(1600, 1000)})
  {
    e->setSize(size.x, size.y); pump();
    for (float scale : {1.0f, 1.5f, 2.0f})
      snapshot(*e, juce::String(size.x) + "x" + juce::String(size.y) + "-" + juce::String(juce::roundToInt(scale * 100)), scale);
    for (const auto* id : {"releaseSeconds", "loopCrossfadeMs", "reverbDepth", "alchemyDepth", "alchemyTune", "outputGain", "performanceKeyboard"})
    {
      auto* c = find(*e, id);
      check(c != nullptr && e->getLocalBounds().contains(c->getBounds()), "main controls fit editor bounds");
      if (c != nullptr) check(c->getWidth() > 0 && c->getHeight() >= 28, "main controls have usable area");
    }
    const auto alchemyBounds = find(*e, "alchemyDepth")->getBounds();
    for (const auto* id : {"releaseSeconds", "loopCrossfadeMs", "reverbDepth", "alchemyDepth", "alchemyTune", "alchemyNoiseShift", "outputGain"})
    {
      auto& slider = control<juce::Slider>(*e, id);
      juce::Label* valueLabel = nullptr;
      for (auto* child : slider.getChildren())
        if (auto* candidate = dynamic_cast<juce::Label*>(child)) valueLabel = candidate;
      check(valueLabel != nullptr, "every sound control has a direct-entry value label");
      if (valueLabel == nullptr) continue;
      if (valueLabel->getFont().getHeight() != typeScale::value || valueLabel->getMinimumHorizontalScale() != 1.0f)
        std::cerr << "Value type scale: " << id << " / font " << valueLabel->getFont().getHeight()
          << " / horizontal scale " << valueLabel->getMinimumHorizontalScale() << '\n';
      check(valueLabel->getFont().getHeight() == typeScale::value
        && valueLabel->getMinimumHorizontalScale() == 1.0f, "values retain the readable type scale without compression");
      for (const auto valueToShow : {slider.getMinimum(), 0.0, slider.getMaximum()})
      {
        juce::GlyphArrangement glyphs;
        const auto text = slider.getTextFromValue(valueToShow);
        glyphs.addLineOfText(valueLabel->getFont(), text, 0, 0);
        const auto available = valueLabel->getBorderSize().subtractedFrom(valueLabel->getLocalBounds()).getWidth();
        if (glyphs.getBoundingBox(0, -1, true).getWidth() > available)
          std::cerr << "Value does not fit: " << id << " / " << text << " / available " << available << '\n';
        check(glyphs.getBoundingBox(0, -1, true).getWidth() <= available, "extreme control values fit without clipping or shrinking");
      }
    }
    set(p, "alchemySource", 1); pump();
    check(find(*e, "alchemyDepth")->getBounds() == alchemyBounds, "changing source keeps module geometry stable");
    snapshot(*e, juce::String(size.x) + "x" + juce::String(size.y) + "-noise");
    set(p, "alchemyMonitor", 1); pump();
    snapshot(*e, juce::String(size.x) + "x" + juce::String(size.y) + "-noise-monitor");
    juce::GlyphArrangement warningGlyphs;
    warningGlyphs.addLineOfText(warning.getFont(), warning.getText(), 0, 0);
    check(warningGlyphs.getBoundingBox(0, -1, true).getWidth() <= warning.getWidth() - 10,
      "active noise warning fits at minimum, default and maximum size without shrinking");
    set(p, "alchemyMonitor", 0);
    set(p, "alchemySource", 0); pump();
  }
  e->setSize(1120, 720); set(p, "alchemyEnabled", 0); pump();
  if (value(p, "releaseFollowEvidence") < .5f) click(*e, "releaseAuto");
  if (value(p, "reverbFollowEvidence") < .5f) click(*e, "reverbAuto");
  snapshot(*e, "default");
  p.keyboardState().processNextMidiEvent(juce::MidiMessage::noteOn(1, 60, .75f));
  snapshot(*e, "incoming-midi-c4");
  p.keyboardState().processNextMidiEvent(juce::MidiMessage::noteOff(1, 60));
  for (int width : {1129, 1130})
  {
    e->setSize(width, 720);
    for (float scale : {1.0f, 1.5f, 2.0f})
      snapshot(*e, "keyboard-breakpoint-" + juce::String(width) + "-" + juce::String(juce::roundToInt(scale * 100)), scale);
  }
  e->setSize(1120, 720);
  control<juce::Label>(*e, "selectedPatchName").setText("A deliberately long recovered patch name for layout verification", juce::dontSendNotification);
  snapshot(*e, "long-name");
  e->setSize(960, 640);
  control<juce::Label>(*e, "selectedPatchName").setText("A deliberately long recovered patch name for layout verification", juce::dontSendNotification);
  snapshot(*e, "long-name-min");
  e.reset();
  const auto releaseBefore = value(p, "releaseSeconds"), depthBefore = value(p, "reverbDepth");
  for (int i = 0; i < 5; ++i)
  {
    e = std::make_unique<RedCorridorMoodXAudioProcessorEditor>(p); pump(10); e.reset();
    check(std::abs(value(p, "releaseSeconds") - releaseBefore) < .011f && std::abs(value(p, "reverbDepth") - depthBefore) < .0011f,
      "repeated editor creation preserves sound controls");
  }
}
void missingLibrary()
{
#if JUCE_WINDOWS
  const auto previous = juce::SystemStats::getEnvironmentVariable("LOCALAPPDATA", {});
  const auto isolated = juce::File::getSpecialLocation(juce::File::tempDirectory)
    .getNonexistentChildFile("moodx-ui-missing-library", {}, false);
  SetEnvironmentVariableW(L"LOCALAPPDATA", isolated.getFullPathName().toWideCharPointer());
  {
    RedCorridorMoodXAudioProcessor p;
    check(p.sampleCount() == 0, "isolated missing library contains no patches");
    RedCorridorMoodXAudioProcessorEditor e(p);
    set(p, "releaseSeconds", 2.23f); set(p, "reverbDepth", .645f); pump();
    if (value(p, "releaseFollowEvidence") < .5f) click(e, "releaseAuto");
    if (value(p, "reverbFollowEvidence") < .5f) click(e, "reverbAuto");
    check(std::abs(value(p, "releaseSeconds") - 2.23f) < .011f && std::abs(value(p, "reverbDepth") - .645f) < .0011f,
      "missing source information retains current Release and Reverb");
    pump(); snapshot(e, "missing-library");
    click(e, "openOptions"); snapshot(e, "missing-library-options");
  }
  SetEnvironmentVariableW(L"LOCALAPPDATA", previous.toWideCharPointer());
#endif
}
}
int runUiTests()
{
  browserModel(); browserState(); mapEvidence(); brandingAndCredits(); keyboard(); editor(); missingLibrary();
  std::cout << "UI assertions: " << failures << " failure(s).\n";
  return failures;
}
