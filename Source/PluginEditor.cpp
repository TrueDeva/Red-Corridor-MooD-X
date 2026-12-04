#include "PluginEditor.h"
#include "Research/DoomReverbEvidence.h"
#include "Research/ReverbTailEvidence.h"
#include <MoodXBrand.h>
#include <array>
#include <cmath>
using namespace redcorridor::ui;

namespace
{
void label(juce::Label& target, const juce::String& text, float size = typeScale::control)
{
  target.setText(text, juce::dontSendNotification);
  target.setFont(uiFont(size));
  target.setMinimumHorizontalScale(1.0f);
  target.setColour(juce::Label::textColourId, palette::ash());
  target.setJustificationType(juce::Justification::centred);
  target.setInterceptsMouseClicks(false, false);
}
void configureSlider(PerformanceSlider& slider, const char* id, juce::Slider::SliderStyle style,
                     double reset, const juce::String& suffix, int decimals)
{
  slider.setComponentID(id);
  slider.setName(id);
  slider.setTitle(id);
  slider.setSliderStyle(style);
  slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 86, 24);
  slider.setTextValueSuffix(suffix);
  slider.setNumDecimalPlacesToDisplay(decimals);
  slider.setMouseDragSensitivity(260);
  slider.setDoubleClickReturnValue(true, reset);
  slider.setWantsKeyboardFocus(true);
  slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.22f,
                            juce::MathConstants<float>::pi * 2.78f, true);
}
void percent(juce::Slider& slider)
{
  slider.textFromValueFunction = [](double value) { return juce::String(juce::roundToInt(value * 100)) + " %"; };
  slider.valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue() / 100.0; };
  slider.updateText();
}
void drawWordmark(juce::Graphics& g)
{
  // Gehenna's Cinzel lettering and warm, symmetric gold glow. Embedded OFL font;
  // no website bitmap, Doom logo or game artwork is copied.
  juce::GlyphArrangement glyphs;
  auto font = brandFont(BrandFont::inscription, 46);
  font.setExtraKerningFactor(-0.008f);
  glyphs.addLineOfText(font, "MooD-X", 0, 0);
  juce::Path face;
  glyphs.createPath(face);
  face.applyTransform(face.getTransformToScaleToFit(juce::Rectangle<float>(34, 27, 238, 35),
                                                  true, juce::Justification::centredLeft));
  juce::DropShadow(juce::Colour(0xfff1d252).withAlpha(0.26f), 7, {}).drawForPath(g, face);
  juce::DropShadow(juce::Colours::black.withAlpha(0.30f), 1, {0, 1}).drawForPath(g, face);
  const auto bounds = face.getBounds();
  juce::ColourGradient gold(juce::Colour(0xffe2c05a), bounds.getTopLeft(),
                            juce::Colour(0xffe2c05a), bounds.getTopRight(), false);
  gold.addColour(0.25, juce::Colour(0xffead684));
  gold.addColour(0.50, juce::Colour(0xfffff2bf));
  gold.addColour(0.75, juce::Colour(0xffead684));
  g.setGradientFill(gold);
  g.fillPath(face);
}
void placeKnob(juce::Rectangle<int> bounds, juce::Label& name, juce::Slider& slider)
{
  bounds = bounds.withSizeKeepingCentre(bounds.getWidth(), juce::jmin(172, bounds.getHeight()));
  name.setBounds(bounds.removeFromBottom(22));
  slider.setBounds(bounds);
}
}
RedCorridorMoodXAudioProcessorEditor::RedCorridorMoodXAudioProcessorEditor(RedCorridorMoodXAudioProcessor& processor)
  : AudioProcessorEditor(&processor), processor_(processor), texture_(createDoomSurfaceTexture()),
    brandMark_(createBrandMark()),
    browser_(processor), keyboard_(processor.keyboardState()), options_(processor)
{
  setComponentID("moodxEditor");
  setLookAndFeel(&lookAndFeel_);
  setOpaque(true);
  setResizable(true, true);
  setResizeLimits(960, 640, 1600, 1000);
  for (juce::Component* c : std::array<juce::Component*, 7>{
    &browser_, &playbackPanel_, &reverbPanel_, &alchemyPanel_, &keyboard_, &optionsButton_, &infoButton_})
    addAndMakeVisible(*c);
  addChildComponent(story_);
  addChildComponent(options_);
  story_.onDismiss = [this] { closeStory(); };
  options_.onDismiss = [this] { options_.setVisible(false); optionsButton_.grabKeyboardFocus(); };
  options_.onLocate = [this] { openDoomChooser(); };
  optionsButton_.setComponentID("openOptions");
  optionsButton_.onClick = [this] { showOptions(); };
  infoButton_.setComponentID("patchInfo");
  infoButton_.setTitle("Patch story");
  infoButton_.setTooltip("Read the playing patch's history, original map reverb and evidence.");
  infoButton_.onClick = [this] { showStory(processor_.selectedSampleIndex()); };
  browser_.onSelect = [this](int index) { selectPatch(index); };
  browser_.onStory = [this](int index) { showStory(index); };

  label(patchTitle_, "", 20);
  patchTitle_.setFont(displayFont(27));
  patchTitle_.setJustificationType(juce::Justification::centredLeft);
  patchTitle_.setColour(juce::Label::textColourId, palette::bone());
  patchTitle_.setComponentID("selectedPatchName");
  label(patchType_, "", typeScale::caption);
  patchType_.setJustificationType(juce::Justification::centredLeft);
  patchType_.setColour(juce::Label::textColourId, palette::brass());
  label(releaseLabel_, "Release");
  label(crossfadeLabel_, "Crossfade");
  label(depthLabel_, "Amount");
  label(outputLabel_, "Output");
  label(alchemyDepthLabel_, "Pitch modulation");
  label(tuneLabel_, "Modulator tune");
  label(shiftLabel_, "Noise shift");
  label(stepLabel_, "Noise step");
  label(voiceBudget_, "", typeScale::caption);
  voiceBudget_.setJustificationType(juce::Justification::centredRight);
  label(releaseNote_, "", typeScale::caption);
  label(reverbNote_, "", typeScale::caption);
  label(midiNotice_, "", typeScale::caption);
  label(monitorWarning_, "", 13);
  monitorWarning_.setFont(uiFont(14, true));
  monitorWarning_.setMinimumHorizontalScale(1.0f);
  monitorWarning_.setComponentID("modulatorWarning");
  monitorWarning_.setJustificationType(juce::Justification::centredLeft);
  monitorWarning_.setInterceptsMouseClicks(true, false);
  const juce::String monitorCaution = "Experimental monitoring: this adds the modulator itself to the audible output, "
    "not just its effect on pitch. Levels can rise suddenly and become very loud, especially with Shared noise. "
    "Lower your monitoring volume before enabling or changing sources; raise it cautiously. "
    "MooD-X does not automatically attenuate this signal or provide hearing protection. "
    "Read its history in Options > About / Help > Alchemy.";
  monitorWarning_.setTooltip(monitorCaution);
  alchemyMonitor_.setTooltip(monitorCaution);
  midiNotice_.setColour(juce::Label::textColourId, palette::brass());
  midiNotice_.setJustificationType(juce::Justification::centredRight);
  for (auto* c : {&patchTitle_, &patchType_, &releaseLabel_, &crossfadeLabel_, &depthLabel_,
       &outputLabel_, &alchemyDepthLabel_, &tuneLabel_, &shiftLabel_, &stepLabel_, &voiceBudget_,
       &releaseNote_, &reverbNote_, &midiNotice_, &monitorWarning_}) addAndMakeVisible(*c);

  playbackMode_.setComponentID("playbackMode");
  playbackMode_.addItemList({"Native loop", "Smooth loop", "One-shot"}, 1);
  playbackMode_.setTooltip("Native uses the encoded loop. Smooth adds a modern crossfade and can loop one-shot sources.");
  reverbMode_.setComponentID("reverbMode");
  for (std::size_t i = 0; i < redcorridor::dsp::PsxReverb::modeCount(); ++i)
    reverbMode_.addItem(redcorridor::dsp::PsxReverb::modeName(static_cast<redcorridor::dsp::ReverbMode>(i)), static_cast<int>(i) + 1);
  reverbMode_.setTooltip("One shared reverb. Changing the program clears its previous tail.");
  alchemySource_.setComponentID("alchemySource");
  alchemySource_.addItemList({"Source loop", "Shared noise"}, 1);
  noiseStep_.setComponentID("alchemyNoiseStep");
  noiseStep_.addItemList({"4", "5", "6", "7"}, 1);
  for (auto* c : {&playbackMode_, &reverbMode_, &alchemySource_, &noiseStep_}) addAndMakeVisible(*c);
  alchemyEnabled_.setComponentID("alchemyEnabled");
  alchemyMonitor_.setComponentID("alchemyMonitor");
  alchemyEnabled_.setTooltip("Pair adjacent voices for pitch modulation: 12 playable notes.");
  addAndMakeVisible(alchemyEnabled_); addAndMakeVisible(alchemyMonitor_);
  releaseAuto_.setComponentID("releaseAuto");
  reverbAuto_.setComponentID("reverbAuto");
  for (auto* c : {&releaseAuto_, &reverbAuto_})
  {
    c->setClickingTogglesState(true);
    addAndMakeVisible(*c);
  }
  releaseAuto_.setTooltip("Auto follows this patch's C4 release setting. Adjust Release to switch to Manual.");
  reverbAuto_.setTooltip("Auto follows the most frequent original map reverb. Adjust Reverb to switch to Manual.");

  configureSlider(release_, "releaseSeconds", juce::Slider::RotaryHorizontalVerticalDrag, 0.8, " s", 2);
  configureSlider(crossfade_, "loopCrossfadeMs", juce::Slider::RotaryHorizontalVerticalDrag, 25, " ms", 1);
  configureSlider(reverbDepth_, "reverbDepth", juce::Slider::RotaryHorizontalVerticalDrag, 0.3, "", 0);
  configureSlider(output_, "outputGain", juce::Slider::LinearVertical, 0, " dB", 1);
  configureSlider(modulation_, "alchemyDepth", juce::Slider::RotaryHorizontalVerticalDrag, 0.35, "", 0);
  configureSlider(tune_, "alchemyTune", juce::Slider::LinearHorizontal, -12, " st", 0);
  configureSlider(noiseShift_, "alchemyNoiseShift", juce::Slider::LinearHorizontal, 8, "", 0);
  percent(reverbDepth_); percent(modulation_);
  for (auto* c : {&release_, &crossfade_, &reverbDepth_, &output_, &modulation_, &tune_, &noiseShift_})
  {
    addAndMakeVisible(*c);
    // Their first value labels were created before inheriting this editor's
    // look-and-feel. Recreate them now with the shared readable value style.
    c->sendLookAndFeelChange();
  }
  release_.setTitle("Release"); crossfade_.setTitle("Crossfade"); reverbDepth_.setTitle("Reverb amount");
  output_.setTitle("Output"); modulation_.setTitle("Pitch modulation"); tune_.setTitle("Modulator tune"); noiseShift_.setTitle("Noise shift");
  tune_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 24);
  noiseShift_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 48, 24);

  auto& state = processor_.parameters();
  for (auto* c : {&release_, &crossfade_, &reverbDepth_, &output_, &modulation_, &tune_, &noiseShift_})
    sliderAttachments_.push_back(std::make_unique<SliderAttachment>(state, c->getComponentID(), *c));
  // Attachments install parameter-format callbacks; presentation overrides follow.
  percent(reverbDepth_); percent(modulation_);
  tune_.setNormalisableRange(juce::NormalisableRange<double>(-48, 24,
    [](double, double, double p) { return p <= 0.5 ? -48.0 + p * 96.0 : (p - 0.5) * 48.0; },
    [](double, double, double v) { return v <= 0 ? (v + 48.0) / 96.0 : 0.5 + v / 48.0; },
    [](double, double, double v) { return std::round(v); }));
  for (auto* c : {&playbackMode_, &reverbMode_, &alchemySource_, &noiseStep_})
    comboAttachments_.push_back(std::make_unique<ComboAttachment>(state, c->getComponentID(), *c));
  buttonAttachments_.push_back(std::make_unique<ButtonAttachment>(state, "releaseFollowEvidence", releaseAuto_));
  buttonAttachments_.push_back(std::make_unique<ButtonAttachment>(state, "reverbFollowEvidence", reverbAuto_));
  buttonAttachments_.push_back(std::make_unique<ButtonAttachment>(state, "alchemyEnabled", alchemyEnabled_));
  buttonAttachments_.push_back(std::make_unique<ButtonAttachment>(state, "alchemyMonitor", alchemyMonitor_));

  releaseAuto_.onClick = [this] { if (releaseAuto_.getToggleState()) applyAutoRelease(); refreshPresentation(); };
  reverbAuto_.onClick = [this] { if (reverbAuto_.getToggleState()) applyAutoReverb(); refreshPresentation(); };
  release_.onValueChange = [this]
  {
    if (!initialising_ && !applyingAuto_ && releaseAuto_.getToggleState() && !expectedAutoRelease())
      setManual("releaseFollowEvidence");
  };
  reverbDepth_.onValueChange = [this]
  {
    if (!initialising_ && !applyingAuto_ && reverbAuto_.getToggleState() && !expectedAutoReverb())
      setManual("reverbFollowEvidence");
  };
  reverbMode_.onChange = [this]
  {
    if (!initialising_ && !applyingAuto_ && reverbAuto_.getToggleState() && !expectedAutoReverb())
      setManual("reverbFollowEvidence");
    refreshPresentation();
  };
  release_.onDragStart = [this] { if (!applyingAuto_) setManual("releaseFollowEvidence"); };
  reverbDepth_.onDragStart = [this] { if (!applyingAuto_) setManual("reverbFollowEvidence"); };
  playbackMode_.onChange = [this] { refreshPresentation(); };
  alchemySource_.onChange = [this] { refreshPresentation(); };
  alchemyEnabled_.onClick = [this] { refreshPresentation(); };
  alchemyMonitor_.onClick = [this] { refreshPresentation(); };

  processor_.addChangeListener(this);
  addMouseListener(this, true);
  setSize(1120, 720);
  refreshPresentation();
  initialising_ = false;
  startTimerHz(20);
}
RedCorridorMoodXAudioProcessorEditor::~RedCorridorMoodXAudioProcessorEditor()
{
  stopTimer();
  processor_.removeChangeListener(this);
  removeMouseListener(this);
  setLookAndFeel(nullptr);
}
void RedCorridorMoodXAudioProcessorEditor::paint(juce::Graphics& g)
{
  g.setTiledImageFill(texture_, 0, 0, 1);
  g.fillAll();
  g.setColour(palette::brass().withAlpha(0.32f));
  g.drawHorizontalLine(71, 20, static_cast<float>(getWidth() - 20));
  g.setColour(palette::brass());
  g.setFont(brandFont(BrandFont::crimsonProItalic, 18));
  g.drawText("Red Corridor", 36, 8, 240, 20, juce::Justification::centredLeft);
  drawWordmark(g);
  if (brandMark_ != nullptr)
    brandMark_->drawWithin(g, {static_cast<float>(getWidth() - 338), 16, 36, 40}, juce::RectanglePlacement::centred, 1);
  g.setColour(palette::brass());
  g.setFont(brandFont(BrandFont::cinzel, 18));
  g.drawText("Gehenna2035", getWidth() - 288, 24, 158, 28, juce::Justification::centredLeft);

  drawDoomPanel(g, outputFrame_.toFloat());
  g.setColour(palette::brass().withAlpha(0.45f));
  for (int value : {-24, -12, 0, 6})
  {
    const auto y = output_.getY() + 9 + juce::roundToInt((6.0f - value) / 30.0f * (output_.getHeight() - 42));
    g.drawHorizontalLine(y, static_cast<float>(outputFrame_.getX() + 13), static_cast<float>(outputFrame_.getX() + 20));
  }
  drawDoomPanel(g, keyboardFrame_.toFloat());
  g.setColour(palette::ash());
  g.setFont(uiFont(typeScale::caption));
  g.drawText("C4 / Root", keyboardFrame_.getRight() - 109, keyboardFrame_.getY() + 3, 95, 16, juce::Justification::centredRight);
  g.setColour(palette::brass().withAlpha(0.4f));
  g.fillEllipse(keyboardFrame_.getX() + 4.0f, keyboardFrame_.getCentreY() - 1.5f, 3, 3);
  g.fillEllipse(keyboardFrame_.getRight() - 7.0f, keyboardFrame_.getCentreY() - 1.5f, 3, 3);
}
void RedCorridorMoodXAudioProcessorEditor::resized()
{
  auto bounds = getLocalBounds().reduced(20, 16);
  optionsButton_.setBounds(getWidth() - 112, 24, 92, 30);
  bounds.removeFromTop(68);
  const auto footerHeight = 104 + juce::jlimit(0, 20, (getHeight() - 720) / 14);
  keyboardFrame_ = bounds.removeFromBottom(footerHeight);
  keyboard_.setBounds(keyboardFrame_.reduced(32, 0).withTrimmedTop(23).withTrimmedBottom(7));
  bounds.removeFromBottom(14);
  const auto browserWidth = juce::roundToInt(bounds.getWidth() * 0.33f);
  browser_.setBounds(bounds.removeFromLeft(browserWidth));
  bounds.removeFromLeft(14);
  patchFrame_ = bounds.removeFromTop(52);
  auto patch = patchFrame_;
  infoButton_.setBounds(patch.removeFromRight(30).withHeight(30).translated(0, 9));
  patch.removeFromRight(8);
  patchTitle_.setBounds(patch.removeFromTop(32));
  patchType_.setBounds(patch.removeFromTop(19));

  outputFrame_ = bounds.removeFromRight(84);
  bounds.removeFromRight(12);
  outputLabel_.setBounds(outputFrame_.withHeight(35).reduced(2));
  output_.setBounds(outputFrame_.reduced(6, 0).withTrimmedTop(47).withTrimmedBottom(14));
  const auto topHeight = juce::jmax(202, juce::roundToInt(bounds.getHeight() * 0.52f));
  auto top = bounds.removeFromTop(topHeight);
  bounds.removeFromTop(10);
  auto source = top.removeFromLeft((top.getWidth() - 12) / 2);
  top.removeFromLeft(12);
  playbackPanel_.setBounds(source);
  reverbPanel_.setBounds(top);
  alchemyPanel_.setBounds(bounds);

  auto playback = source.reduced(12);
  playback.removeFromTop(29);
  playbackMode_.setBounds(playback.removeFromTop(30));
  playback.removeFromTop(5);
  releaseNote_.setBounds(playback.removeFromBottom(18));
  auto knobs = playback;
  const auto half = knobs.getWidth() / 2;
  placeKnob(knobs.removeFromLeft(half), releaseLabel_, release_);
  placeKnob(knobs, crossfadeLabel_, crossfade_);
  releaseAuto_.setBounds(source.getRight() - 78, source.getY() + 12, 64, 23);

  auto reverb = top.reduced(12);
  reverb.removeFromTop(29);
  reverbMode_.setBounds(reverb.removeFromTop(30));
  reverb.removeFromTop(5);
  reverbNote_.setBounds(reverb.removeFromBottom(18));
  reverbAuto_.setBounds(top.getRight() - 78, top.getY() + 12, 64, 23);
  placeKnob(reverb, depthLabel_, reverbDepth_);

  auto alchemy = bounds.reduced(12);
  auto heading = alchemy.removeFromTop(26);
  alchemyEnabled_.setBounds(heading.getX() + 108, heading.getY(), 112, 26);
  alchemySource_.setBounds(heading.removeFromRight(juce::jmin(164, heading.getWidth() - 228)));
  alchemy.removeFromTop(5);
  const auto dialWidth = juce::jlimit(136, 170, alchemy.getWidth() / 3);
  placeKnob(alchemy.removeFromLeft(dialWidth), alchemyDepthLabel_, modulation_);
  alchemy.removeFromLeft(12);
  monitorWarning_.setBounds(alchemy.removeFromBottom(18));
  auto monitor = alchemy.removeFromBottom(24);
  voiceBudget_.setBounds(monitor.removeFromRight(58));
  alchemyMonitor_.setBounds(monitor);
  auto tune = alchemy.withSizeKeepingCentre(alchemy.getWidth(), juce::jmin(62, alchemy.getHeight()));
  const auto controlLabelHeight = juce::jmin(22, tune.getHeight() - 28);
  tuneLabel_.setBounds(tune.removeFromTop(controlLabelHeight));
  tune_.setBounds(tune);
  auto noise = alchemy.withSizeKeepingCentre(alchemy.getWidth(), juce::jmin(62, alchemy.getHeight()));
  auto shift = noise.removeFromLeft(juce::jmax(80, noise.getWidth() - 77));
  shiftLabel_.setBounds(shift.removeFromTop(controlLabelHeight));
  noiseShift_.setBounds(shift);
  noise.removeFromLeft(9);
  stepLabel_.setBounds(noise.removeFromTop(controlLabelHeight));
  noiseStep_.setBounds(noise);
  midiNotice_.setBounds(getWidth() / 2, 53, getWidth() / 2 - 20, 17);
  options_.setBounds(getLocalBounds());
  if (story_.isVisible()) positionStory();
}
void RedCorridorMoodXAudioProcessorEditor::setManual(const juce::String& parameterId)
{
  if (auto* parameter = processor_.parameters().getParameter(parameterId))
    parameter->setValueNotifyingHost(0);
  refreshPresentation();
}
bool RedCorridorMoodXAudioProcessorEditor::expectedAutoRelease() const
{
  const auto item = processor_.sampleListItem(processor_.selectedSampleIndex());
  return item.hasReleaseEvidence && std::abs(release_.getValue() - item.evidencedReleaseSeconds) <= 0.011;
}
bool RedCorridorMoodXAudioProcessorEditor::expectedAutoReverb() const
{
  const auto item = processor_.sampleListItem(processor_.selectedSampleIndex());
  const auto evidence = redcorridor::research::evidenceForSequence(item.sequence);
  if (!evidence) return false;
  const auto& original = evidence->assignments[evidence->auditionDefaultIndex];
  return reverbMode_.getSelectedId() == static_cast<int>(original.mode) + 1
    && std::abs(reverbDepth_.getValue() - redcorridor::research::normalisedDepth(original.depth)) <= 0.0011;
}
void RedCorridorMoodXAudioProcessorEditor::applyAutoRelease()
{
  const juce::ScopedValueSetter<bool> guard(applyingAuto_, true);
  processor_.applyReleaseEvidenceForSample(processor_.selectedSampleIndex());
  release_.setValue(processor_.parameters().getRawParameterValue("releaseSeconds")->load(), juce::dontSendNotification);
}
void RedCorridorMoodXAudioProcessorEditor::applyAutoReverb()
{
  const auto item = processor_.sampleListItem(processor_.selectedSampleIndex());
  const auto evidence = redcorridor::research::evidenceForSequence(item.sequence);
  if (!evidence) return;
  const juce::ScopedValueSetter<bool> guard(applyingAuto_, true);
  const auto& original = evidence->assignments[evidence->auditionDefaultIndex];
  reverbMode_.setSelectedId(static_cast<int>(original.mode) + 1, juce::sendNotificationSync);
  reverbDepth_.setValue(redcorridor::research::normalisedDepth(original.depth), juce::sendNotificationSync);
}
void RedCorridorMoodXAudioProcessorEditor::selectPatch(int index)
{
  if (index < 0 || index == processor_.selectedSampleIndex()) return;
  const juce::ScopedValueSetter<bool> guard(applyingAuto_, true);
  processor_.selectSample(index);
  if (releaseAuto_.getToggleState()) applyAutoRelease();
  if (reverbAuto_.getToggleState()) applyAutoReverb();
  refreshPresentation();
}
void RedCorridorMoodXAudioProcessorEditor::refreshPresentation()
{
  const auto item = processor_.sampleListItem(processor_.selectedSampleIndex());
  patchTitle_.setText(item.displayName.isEmpty() ? "Choose a patch" : patchName(item), juce::dontSendNotification);
  patchType_.setText(item.patchId < 0 ? "" : juce::String::formatted("%03d", item.patchId)
    + "   /   " + (item.nativeLoop ? "Loop" : "One-shot") + "   /   " + item.category, juce::dontSendNotification);
  infoButton_.setEnabled(item.patchId >= 0);
  const auto& state = processor_.parameters();
  const auto smooth = juce::roundToInt(state.getRawParameterValue("playbackMode")->load()) == 1;
  const auto alchemy = state.getRawParameterValue("alchemyEnabled")->load() >= 0.5f;
  const auto noise = state.getRawParameterValue("alchemySource")->load() >= 0.5f;
  const auto monitoring = alchemy && state.getRawParameterValue("alchemyMonitor")->load() >= 0.5f;
  monitorWarning_.setText(juce::String::fromUTF8(monitoring && noise ? "LOUD NOISE MONITOR · lower volume"
    : "Experimental · lower volume first"), juce::dontSendNotification);
  monitorWarning_.setColour(juce::Label::textColourId, monitoring ? palette::hotRed() : palette::brass());
  crossfade_.setEnabled(smooth); crossfadeLabel_.setEnabled(smooth);
  modulation_.setEnabled(alchemy); alchemyDepthLabel_.setEnabled(alchemy);
  alchemySource_.setEnabled(alchemy); alchemyMonitor_.setEnabled(alchemy);
  tune_.setVisible(!noise); tuneLabel_.setVisible(!noise); tune_.setEnabled(alchemy); tuneLabel_.setEnabled(alchemy);
  for (juce::Component* c : std::array<juce::Component*, 4>{&noiseShift_, &shiftLabel_, &noiseStep_, &stepLabel_})
  { c->setVisible(noise); c->setEnabled(alchemy); }
  voiceBudget_.setText(alchemy ? "12 notes" : "24 notes", juce::dontSendNotification);
  const auto releaseAuto = state.getRawParameterValue("releaseFollowEvidence")->load() >= 0.5f;
  const auto reverbAuto = state.getRawParameterValue("reverbFollowEvidence")->load() >= 0.5f;
  releaseAuto_.setButtonText(releaseAuto ? "Auto" : "Manual");
  reverbAuto_.setButtonText(reverbAuto ? "Auto" : "Manual");
  releaseNote_.setText(releaseAuto && !item.hasReleaseEvidence ? juce::String::fromUTF8("No source release · unchanged")
    : !smooth && playbackMode_.getSelectedId() == 1 && item.patchId >= 0 && !item.nativeLoop
      ? "No native loop; plays once" : "", juce::dontSendNotification);
  const auto evidence = redcorridor::research::evidenceForSequence(item.sequence);
  juce::String note;
  if (reverbAuto && !evidence) note = juce::String::fromUTF8("No map setting · unchanged");
  else
  {
    const auto mode = static_cast<redcorridor::dsp::ReverbMode>(juce::jlimit(0, 9, reverbMode_.getSelectedId() - 1));
    const auto& tail = redcorridor::research::reverbTailEvidence(mode);
    if (tail.display == redcorridor::research::ReverbTailDisplay::t30) note = "Decay ~ " + juce::String(tail.t30Seconds, 1) + " s";
    else if (tail.display == redcorridor::research::ReverbTailDisplay::sustained) note = "Long sustained tail";
    else if (tail.display == redcorridor::research::ReverbTailDisplay::noiseFloorTail) note = "Repeats ~ " + juce::String(tail.noiseFloorTailSeconds, 1) + " s";
  }
  reverbNote_.setText(note, juce::dontSendNotification);
}
void RedCorridorMoodXAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster*)
{
  browser_.refresh();
  refreshPresentation();
  if (options_.isVisible()) options_.refresh();
}
void RedCorridorMoodXAudioProcessorEditor::timerCallback()
{
  refreshPresentation();
  const auto now = juce::Time::getMillisecondCounter();
  const auto status = processor_.midiLearnStatus();
  const auto midiText = status.event == redcorridor::midi::LearnEvent::idle ? juce::String()
    : status.event == redcorridor::midi::LearnEvent::waiting ? "MIDI Learn: move a controller"
    : status.event == redcorridor::midi::LearnEvent::reservedController ? "Reserved controller. Choose another."
    : status.event == redcorridor::midi::LearnEvent::cleared ? "MIDI mapping removed"
    : status.event == redcorridor::midi::LearnEvent::conflict ? "CC " + juce::String(status.controller) + " moved to this control"
    : "CC " + juce::String(status.controller) + " assigned";
  if (midiText != lastMidiNotice_) { lastMidiNotice_ = midiText; noticeUntil_ = now + 5000; }
  midiNotice_.setText(status.event == redcorridor::midi::LearnEvent::waiting || now < noticeUntil_ ? midiText : "", juce::dontSendNotification);
}
void RedCorridorMoodXAudioProcessorEditor::showStory(int index)
{
  if (!juce::isPositiveAndBelow(index, processor_.sampleCount()) || options_.isVisible()) return;
  const auto item = processor_.sampleListItem(index);
  PatchStory story;
  story.title = patchName(item);
  story.subtitle = juce::String::formatted("PATCH %03d  /  ", item.patchId)
    + (item.nativeLoop ? "NATIVE LOOP" : "ONE-SHOT") + "  /  " + item.category.toUpperCase();
  story.history.push_back({"In the game", item.usage.isNotEmpty() ? item.usage : "No source usage is recorded for this patch."});
  story.history.push_back({"Sound and role", item.role.isNotEmpty() ? item.role : "No descriptive role is recorded in the catalogue."});
  story.maps = mapReverbRows(item.sequence);
  if (!story.maps.empty())
  {
    story.history.push_back({"A space chosen by the map", "This patch is linked to WMD sequence "
      + juce::String(item.sequence) + ", with assignments on " + juce::String(static_cast<int>(story.maps.size()))
      + " recovered maps. The game selected a reverb program and depth at map load. "
        "Reusing a sequence did not necessarily mean reusing its room: the same source could be placed in a different space. "
        "Open Map reverb to compare every recovered assignment."});
    story.mapIntroduction = "One row per original map, ordered by map number. These settings belong to the sequence, "
      "not your current sound. Auto chooses the most frequent program/depth pair; ties use the earliest map.";
  }
  else
  {
    const juce::String missing = item.category == "SFX"
      ? "There is no single recovered map-reverb preset for this sound effect. Positional SFX could have reverb routing "
        "disabled by sector flags. Assigning one global historical setting to every use would be misleading."
      : "No original map-reverb assignment is linked to this patch in the current catalogue. This is a gap in the "
        "available evidence, not a claim that the sound was always dry.";
    story.history.push_back({"Original ambience", missing});
    story.mapIntroduction = missing;
  }
  story.history.push_back({"The PlayStation sound world", "The SPU had 24 sample voices but one shared stereo reverb network. "
    "Studio, Hall and Space were register programs running in sound RAM, not stored impulse responses. "
    "That shared effect helped turn short source material into a larger, evolving atmosphere. "
    "A patch here is an individual playable source, not a rendering of the complete original score."});
  story.history.push_back({"Playing it in MooD-X", juce::String(item.nativeLoop
    ? "The source contains native loop metadata. Native loop follows those encoded boundaries. "
    : "The source has no native loop. Native loop therefore plays one source pass. ")
    + "One-shot plays once; Smooth loop is a modern crossfaded extension, including derived loops for one-shots. "
      "These creative choices are separate from the historical map assignments."});
  story.evidence.push_back({"Catalogue record", item.evidence.isNotEmpty() ? item.evidence : "No catalogue provenance is available for this patch."});
  story.evidence.push_back({"How the map table is recovered", item.sequence >= 0
    ? "The catalogue links this patch to WMD sequence " + juce::String(item.sequence)
      + ". MooD-X joins that sequence to the retail-compatible music definitions and map assignments reconstructed "
        "in PsyDoom's game/Old/Doom/Base/Old_s_sound.cpp (gMusicSeqDefs_Doom and gMapAudioDefs_Doom). "
        "Table entries 01-60 are considered; the trailing sentinel is excluded. "
        "The external retail map atlas names levels 01-59; no map guide is invented for entry 60. "
        "These are reconstructed source tables, not direct hardware measurements."
    : "This catalogue record does not identify a WMD music sequence. No sequence-to-map reverb relationship is inferred."});
  story.evidence.push_back({"Reading depth and Auto", "Depth is the original global wet-output setting, shown as a percentage "
    "of the positive register range (raw value / 32767). It is not a modern per-voice send percentage or an acoustic decay time. "
    "The table preserves the raw register beside each map. Auto's most-frequent assignment is an audition starting point, "
    "not a claim about the composer's preferred setting. Reading or selecting table rows never applies it."});
  if (item.hasReleaseEvidence)
    story.evidence.push_back({"Source release at C4", juce::String(item.evidencedReleaseSeconds, 2) + " seconds / SR register 0x"
      + juce::String::toHexString(static_cast<int>(item.releaseSrRegister)).toUpperCase()
      + (item.releaseEvidenceClamped ? ". The displayed duration is limited to the host parameter range." : ".")
      + " Auto Release uses this evidenced C4 duration. Your current Release control may differ in Manual mode."});
  else story.evidence.push_back({"Source release at C4", "No source release value is available. Auto retains the current control value."});
  story.evidence.push_back({"Reconstruction boundaries", "MooD-X is a playable reconstruction, not bit-exact SPU emulation. "
    "Map usage, catalogue descriptions and release evidence do not establish an exact full-song rendering. "
    "The map data above does not describe the current Reverb controls. See Options > About / Help for research links; "
    "the local research papers document the sound architecture and reverb evidence in more depth."});
  story_.setStory(std::move(story));
  positionStory();
  story_.setVisible(true);
  story_.toFront(false);
  if (isShowing()) story_.grabKeyboardFocus();
}
void RedCorridorMoodXAudioProcessorEditor::positionStory()
{
  story_.setBounds(getLocalBounds().withSizeKeepingCentre(juce::jmin(860, getWidth() - 80),
                                                        juce::jmin(610, getHeight() - 70)));
}
void RedCorridorMoodXAudioProcessorEditor::closeStory()
{
  const auto hadFocus = story_.hasKeyboardFocus(true);
  story_.setVisible(false);
  if (hadFocus && isShowing()) infoButton_.grabKeyboardFocus();
}
void RedCorridorMoodXAudioProcessorEditor::showOptions()
{
  closeStory();
  options_.refresh();
  options_.setVisible(true);
  options_.toFront(true);
}
void RedCorridorMoodXAudioProcessorEditor::openDoomChooser()
{
  const auto status = processor_.assetStatus();
  chooser_ = std::make_unique<juce::FileChooser>("Locate your PlayStation Doom CHD",
    status.doomImagePath.isEmpty() ? juce::File() : juce::File(status.doomImagePath).getParentDirectory(), "*.chd");
  const juce::Component::SafePointer<RedCorridorMoodXAudioProcessorEditor> safe(this);
  chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
    [safe](const juce::FileChooser& chooser)
    {
      if (safe == nullptr) return;
      const auto file = chooser.getResult();
      if (file.existsAsFile() && !safe->processor_.attachDoomImage(file))
        juce::NativeMessageBox::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon,
          "Could not read CHD", "Choose a readable .chd image.", safe.getComponent());
      safe->options_.refresh();
      safe->chooser_.reset();
    });
}
bool RedCorridorMoodXAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
  if (key == juce::KeyPress::escapeKey)
  {
    if (options_.isVisible()) { options_.setVisible(false); optionsButton_.grabKeyboardFocus(); return true; }
    if (story_.isVisible()) { closeStory(); return true; }
  }
  return false;
}
void RedCorridorMoodXAudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
  if (story_.isVisible() && event.eventComponent != &story_
      && !story_.isParentOf(event.eventComponent)) closeStory();
  if (!event.mods.isPopupMenu()) return;
  for (auto* component = event.eventComponent; component != nullptr && component != this; component = component->getParentComponent())
    if (redcorridor::midi::MidiMappingState::targetForParameter(component->getComponentID().toStdString()) >= 0)
    { showMidiMenu(*component, component->getComponentID()); return; }
}
void RedCorridorMoodXAudioProcessorEditor::showMidiMenu(juce::Component& component, const juce::String& parameterId)
{
  const auto cc = processor_.midiControllerForParameter(parameterId);
  juce::PopupMenu menu;
  menu.addItem(1, "MIDI Learn...");
  if (cc >= 0) menu.addItem(2, "Remove CC " + juce::String(cc));
  const juce::Component::SafePointer<RedCorridorMoodXAudioProcessorEditor> safe(this);
  menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&component),
    [safe, parameterId](int result)
    {
      if (safe == nullptr) return;
      if (result == 1) safe->processor_.beginMidiLearn(parameterId);
      if (result == 2) safe->processor_.clearMidiMapping(parameterId);
    });
}
