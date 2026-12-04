#include "OptionsPanel.h"
namespace redcorridor::ui
{
namespace
{
enum AboutTopic { overview = 1, alchemy, creditsAndLicenses };
}

OptionsPanel::OptionsPanel(RedCorridorMoodXAudioProcessor& processor) : processor_(processor)
{
  setComponentID("optionsPanel");
  setWantsKeyboardFocus(true);
  for (auto* button : {&library_, &midi_, &about_, &close_, &locate_, &rescan_, &folder_, &repository_, &reference_, &creditLink_})
  {
    button->getProperties().set("editorialNavigation", true);
    addAndMakeVisible(*button);
  }
  for (auto* choice : {&helpTopic_, &creditChoice_, &cache_})
    choice->getProperties().set("editorialNavigation", true);
  library_.setComponentID("optionsLibrary");
  midi_.setComponentID("optionsMidi");
  about_.setComponentID("optionsAbout");
  close_.setComponentID("closeOptions");
  library_.onClick = [this] { setPage(0); };
  midi_.onClick = [this] { setPage(1); };
  about_.onClick = [this] { setPage(2); };
  close_.onClick = [this] { if (onDismiss) onDismiss(); };
  locate_.onClick = [this] { if (onLocate) onLocate(); };
  rescan_.onClick = [this] { processor_.discoverDoomAssets(); refresh(); };
  folder_.onClick = [] { RedCorridorMoodXAudioProcessor::defaultAssetDirectory().startAsProcess(); };
  onOpenLink = [](const juce::String& url) { juce::URL(url).launchInDefaultBrowser(); };
  repository_.onClick = [this] { if (onOpenLink) onOpenLink(helpTopic_.getSelectedId() == alchemy
    ? spuResearchUrl : projectSourceUrl); };
  reference_.onClick = [this] { if (onOpenLink) onOpenLink(helpTopic_.getSelectedId() == alchemy
    ? akaoResearchUrl : "https://archive.org/details/doom_playstation"); };
  repository_.setComponentID("helpPrimaryLink");
  reference_.setComponentID("helpSecondaryLink");
  helpTopic_.setComponentID("helpTopic");
  helpTopic_.setTitle("About / Help topic");
  helpTopic_.addItem("About & playing help", overview);
  helpTopic_.addItem("Alchemy / Hear modulator history", alchemy);
  helpTopic_.addItem("Credits & licenses", creditsAndLicenses);
  helpTopic_.setSelectedId(overview, juce::dontSendNotification);
  helpTopic_.onChange = [this] { refresh(); information_.moveCaretToTop(false); resized(); };
  addAndMakeVisible(helpTopic_);
  creditChoice_.setComponentID("licenseChoice");
  creditChoice_.setTitle("Credit or license");
  juce::String group;
  int id = 0;
  for (const auto& entry : creditEntries())
  {
    if (entry.group != group) { group = entry.group; creditChoice_.addSectionHeading(group); }
    creditChoice_.addItem(entry.name, ++id);
  }
  creditChoice_.setSelectedId(1, juce::dontSendNotification);
  creditChoice_.onChange = [this] { refresh(); information_.moveCaretToTop(false); };
  addAndMakeVisible(creditChoice_);
  creditLink_.setComponentID("licenseSourceLink");
  creditLink_.setTooltip("Opens the selected project's website in your browser. Notices remain available offline.");
  creditLink_.onClick = [this]
  {
    const auto index = creditChoice_.getSelectedItemIndex();
    if (onOpenLink && juce::isPositiveAndBelow(index, static_cast<int>(creditEntries().size())))
      onOpenLink(creditEntries()[static_cast<std::size_t>(index)].url);
  };
  cacheLabel_.setText("Sample format", juce::dontSendNotification);
  cacheLabel_.setFont(uiFont(18, true));
  addAndMakeVisible(cacheLabel_);
  cache_.setComponentID("cacheMode");
  cache_.addItem("Original  /  11.025 kHz, 16-bit", 1);
  cache_.addItem("Resampled  /  44.1 kHz, 24-bit", 2);
  addAndMakeVisible(cache_);
  cacheAttachment_ = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
    processor_.parameters(), "cacheMode", cache_);
  cache_.onChange = [this] { processor_.discoverDoomAssets(); refresh(); };
  information_.setComponentID("optionsInformation");
  information_.setMultiLine(true);
  information_.setReadOnly(true);
  information_.setCaretVisible(false);
  information_.setFont(uiFont(typeScale::body));
  information_.setLineSpacing(1.18f);
  information_.setColour(juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
  information_.setColour(juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
  information_.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
  information_.setIndents(0, 4);
  addAndMakeVisible(information_);
  setPage(0);
}
juce::Rectangle<int> OptionsPanel::panelBounds() const
{
  return getLocalBounds().reduced(16).withWidth(juce::jmin(620, getWidth() - 32))
    .withRightX(getWidth() - 16);
}
void OptionsPanel::setPage(int page)
{
  page_ = page;
  library_.setToggleState(page == 0, juce::dontSendNotification);
  midi_.setToggleState(page == 1, juce::dontSendNotification);
  about_.setToggleState(page == 2, juce::dontSendNotification);
  for (juce::Component* c : std::array<juce::Component*, 5>{&cacheLabel_, &cache_, &locate_, &rescan_, &folder_})
    c->setVisible(page == 0);
  refresh();
  information_.moveCaretToTop(false);
  resized();
}
void OptionsPanel::refresh()
{
  const bool aboutPage = page_ == 2;
  const bool showAlchemy = aboutPage && helpTopic_.getSelectedId() == alchemy;
  const bool showCredits = aboutPage && helpTopic_.getSelectedId() == creditsAndLicenses;
  helpTopic_.setVisible(aboutPage);
  creditChoice_.setVisible(showCredits);
  creditLink_.setVisible(showCredits);
  repository_.setVisible(aboutPage && !showCredits);
  reference_.setVisible(aboutPage && !showCredits);

  std::vector<ReadingBlock> blocks;
  const auto add = [&blocks](ReadingRole role, const juce::String& text, const juce::String& after = "\n\n")
  { blocks.push_back({text + after, role}); };
  const auto heading = [&add](const juce::String& text) { add(ReadingRole::heading, text, "\n"); };
  if (page_ == 0)
  {
    const auto status = processor_.assetStatus();
    add(ReadingRole::prose, status.state == RedCorridorMoodXAudioProcessor::AssetState::ready
      ? juce::String(processor_.sampleCount()) + " patches available."
      : status.state == RedCorridorMoodXAudioProcessor::AssetState::chdFoundCacheMissing
        ? "Your CHD is linked. Run Setup to prepare the patch library, then Rescan."
        : "Library not found. Locate your CHD, run Setup to prepare the samples, then Rescan.");
    add(ReadingRole::prose, "Original keeps the decoded source samples. Resampled uses an offline interpolation; it adds no recovered detail.");
    if (!status.catalogueReady && status.state == RedCorridorMoodXAudioProcessor::AssetState::ready)
      add(ReadingRole::prose, "Patch descriptions are unavailable. Run Setup to restore the catalogue.");
    heading("Library location");
    add(ReadingRole::technical, status.cachePath.isEmpty() ? "Not available" : status.cachePath);
    heading("Source image");
    add(status.doomImagePath.isEmpty() ? ReadingRole::prose : ReadingRole::technical,
      status.doomImagePath.isEmpty() ? "Not linked; a prepared library can play independently." : status.doomImagePath, "");
    folder_.setEnabled(RedCorridorMoodXAudioProcessor::defaultAssetDirectory().isDirectory());
  }
  else if (page_ == 1)
  {
    heading("Controller mappings");
    add(ReadingRole::prose, "Right-click a sound control and choose MIDI Learn, then move a controller. Assigning an occupied CC moves it to the new control.");
    juce::String mappings;
    for (const auto& target : midi::learnTargets)
    {
      const auto cc = processor_.midiControllerForParameter(juce::String(target.parameterId.data()));
      if (cc >= 0) mappings += juce::String(target.displayName.data()) + "  /  CC " + juce::String(cc) + "\n";
    }
    add(ReadingRole::technical, mappings.isEmpty() ? "No controls assigned yet." : mappings.trimEnd());
    heading("Performance");
    add(ReadingRole::technical, juce::String::fromUTF8("Pitch bend: ±2 semitones\nCC7: volume\nCC11: expression\nCC64: sustain"));
    add(ReadingRole::prose, "Mappings are saved with your project. Moving a mapped Release or Reverb control switches its Auto setting to Manual.", "");
  }
  else if (showCredits)
  {
    const auto index = creditChoice_.getSelectedItemIndex();
    if (juce::isPositiveAndBelow(index, static_cast<int>(creditEntries().size())))
    {
      const auto& entry = creditEntries()[static_cast<std::size_t>(index)];
      add(ReadingRole::eyebrow, entry.group);
      add(ReadingRole::title, entry.name);
      add(ReadingRole::prose, entry.description);
      if (entry.notice.isNotEmpty())
      {
        heading("License notice");
        add(ReadingRole::notice, entry.notice, "");
      }
      creditLink_.setEnabled(entry.url.isNotEmpty());
      creditLink_.setTooltip(entry.url + "\nOpens in your browser only when clicked.");
    }
  }
  else if (!showAlchemy)
  {
    add(ReadingRole::title, "Red Corridor MooD-X", "\n");
    add(ReadingRole::eyebrow, "Version " + juce::String(JucePlugin_VersionString) + " / Gehenna2035");
    add(ReadingRole::prose, "A sample instrument and shared SPU-style reverb for user-supplied PlayStation Doom media.");
    add(ReadingRole::prose, "Licensed under the GNU Affero General Public License, version 3. Select Credits & licenses for the complete terms and attributions.");
    heading("Research & trademarks");
    add(ReadingRole::prose, "Red Corridor MooD-X is an independent project and is not affiliated with, sponsored by, or endorsed by Sony Interactive Entertainment or id Software.");
    add(ReadingRole::prose, "PlayStation, Doom and referenced product names are trademarks of their respective owners. "
      "Product names are used solely to identify the systems and games studied.");
    add(ReadingRole::prose, "Public SPU documentation and independent implementations supply research and comparison evidence. "
      "Playback and reverb approximate the documented hardware. See Credits & licenses for the sources and their roles.");
    heading("Artwork & source media");
    add(ReadingRole::prose, "The original artwork shipped with MooD-X follows AGPL-3.0-only. See Credits & licenses for the full terms. "
      "Trademark rights remain with their respective owners. No retail game audio, maps or artwork are bundled.");
    heading("Playing");
    add(ReadingRole::prose, "Right-click a patch to read its History, Map reverb and Evidence without selecting its sound. "
      "The information button opens the playing patch's record; Shift+F10 opens the selected browser row. Escape or an outside click closes it.");
    heading("Loop choices");
    add(ReadingRole::prose, "Native loop follows the source loop points; One-shot plays once. Smooth loop is a modern crossfaded extension, including derived loops for one-shots.");
    heading("Alchemy");
    add(ReadingRole::prose, "Alchemy pairs voices for pitch modulation and noise, reducing polyphony from 24 to 12 notes.");
    heading("Experimental monitoring");
    add(ReadingRole::prose, "Hear modulator adds the modulator itself to the audible output, not just its effect on pitch. "
      "It can become very loud, especially with Shared noise. Lower your monitoring volume before enabling it or changing sources, "
      "then raise it cautiously. No automatic attenuation or hearing-protection limiter is provided. Output and saved sound settings are not changed for you.");
    heading("Automatic settings");
    add(ReadingRole::prose, "Auto Release follows the source C4 release setting. Auto Reverb follows the most frequent recovered map assignment. Other original assignments remain in the story card.", "");
  }
  if (aboutPage && !showCredits)
  {
    repository_.setButtonText(showAlchemy ? "SPU hardware reference" : "Source & documentation");
    reference_.setButtonText(showAlchemy ? "AKAO / JRPG research" : "Preservation reference");
    repository_.setTooltip(showAlchemy ? spuResearchUrl : "Opens the project source and documentation in your browser.");
    reference_.setTooltip(showAlchemy ? akaoResearchUrl : "Opens the preservation reference in your browser.");
  }
  const auto text = showAlchemy ? alchemyHistory() : readingPlainText(blocks);
  // Preserve selection/scroll on refresh; navigation never modifies the sound.
  if (information_.getText() != text)
  {
    if (showAlchemy) setReadingText(information_, text, true);
    else setReadingBlocks(information_, blocks);
  }
}
void OptionsPanel::paint(juce::Graphics& g)
{
  g.fillAll(juce::Colours::black.withAlpha(0.62f));
  auto r = panelBounds();
  drawDoomPanel(g, r.toFloat());
  g.setColour(palette::bone());
  g.setFont(readingFont(ReadingRole::title));
  g.drawText("Options", r.getX() + 26, r.getY() + 20, 220, 44, juce::Justification::centredLeft);
  g.setColour(palette::brass().withAlpha(0.3f));
  g.drawHorizontalLine(r.getY() + 76, static_cast<float>(r.getX() + 26), static_cast<float>(r.getRight() - 26));
}
void OptionsPanel::resized()
{
  auto r = panelBounds().reduced(26);
  auto heading = r.removeFromTop(44);
  close_.setBounds(heading.removeFromRight(70).withSizeKeepingCentre(70, 32));
  r.removeFromTop(18);
  auto tabs = r.removeFromTop(32);
  const auto tabWidth = (tabs.getWidth() - 12) / 3;
  library_.setBounds(tabs.removeFromLeft(tabWidth)); tabs.removeFromLeft(6);
  midi_.setBounds(tabs.removeFromLeft(tabWidth)); tabs.removeFromLeft(6);
  about_.setBounds(tabs);
  r.removeFromTop(22);
  if (page_ == 0)
  {
    cacheLabel_.setBounds(r.removeFromTop(24));
    cache_.setBounds(r.removeFromTop(34));
    r.removeFromTop(14);
    auto actions = r.removeFromTop(32);
    locate_.setBounds(actions.removeFromLeft(140)); actions.removeFromLeft(6);
    rescan_.setBounds(actions.removeFromLeft(90)); actions.removeFromLeft(6);
    folder_.setBounds(actions);
    r.removeFromTop(18);
  }
  else if (page_ == 2)
  {
    helpTopic_.setBounds(r.removeFromTop(34)); r.removeFromTop(16);
    if (creditChoice_.isVisible())
    {
      creditChoice_.setBounds(r.removeFromTop(34)); r.removeFromTop(16);
      creditLink_.setBounds(r.removeFromBottom(34));
    }
    else
    {
      auto links = r.removeFromBottom(34);
      repository_.setBounds(links.removeFromLeft(links.getWidth() / 2).reduced(0, 2));
      links.removeFromLeft(8); reference_.setBounds(links.reduced(0, 2));
    }
    r.removeFromBottom(12);
  }
  information_.setBounds(r);
}
void OptionsPanel::mouseDown(const juce::MouseEvent& event)
{
  if (!panelBounds().contains(event.getPosition()) && onDismiss) onDismiss();
}
bool OptionsPanel::keyPressed(const juce::KeyPress& key)
{
  if (key == juce::KeyPress::escapeKey) { if (onDismiss) onDismiss(); return true; }
  return false;
}
}
