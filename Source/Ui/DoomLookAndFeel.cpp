#include "DoomLookAndFeel.h"
#include <MoodXBrand.h>
#include <cmath>
namespace redcorridor::ui
{
namespace palette
{
juce::Colour voidBlack() noexcept { return juce::Colour(0xff101212); }
juce::Colour bloodBlack() noexcept { return juce::Colour(0xff191b1b); }
juce::Colour panelBrown() noexcept { return juce::Colour(0xff222525); }
juce::Colour edgeBrown() noexcept { return juce::Colour(0xff3b3e3b); }
juce::Colour rustRed() noexcept { return juce::Colour(0xff542d25); }
juce::Colour hotRed() noexcept { return juce::Colour(0xffe47b54); }
juce::Colour bone() noexcept { return juce::Colour(0xffeee7d8); }
juce::Colour ash() noexcept { return juce::Colour(0xffa5a79e); }
juce::Colour phosphor() noexcept { return juce::Colour(0xff99b394); }
juce::Colour brass() noexcept { return juce::Colour(0xffbd9b65); }
}
juce::Font uiFont(float height, bool bold)
{
  return juce::Font(juce::FontOptions("Segoe UI", bold ? "Semibold" : "Regular", height));
}
juce::Font displayFont(float height)
{
  return uiFont(height, true);
}
juce::Font brandFont(BrandFont family, float height)
{
  // Retain the actual memory-loaded face: no reliance on installed system fonts.
  static std::array<juce::Typeface::Ptr, 8> faces;
  const auto index = static_cast<std::size_t>(family);
  static constexpr const char* resources[] {"Cinzel_ttf", "CrimsonPro_ttf", "CrimsonProItalic_ttf",
    "Fraunces_ttf", "FrauncesItalic_ttf", "ShipporiMinchoRegular_ttf", "MooDXInscriptionSemibold_ttf",
    "MooDXReadingSemibold_ttf"};
  if (faces[index] == nullptr)
  {
    int size = 0;
    const auto* data = MoodXBrand::getNamedResource(resources[index], size);
    jassert(data != nullptr && size > 0);
    faces[index] = juce::Typeface::createSystemTypefaceFor(data, static_cast<std::size_t>(size));
    jassert(faces[index] != nullptr);
  }
  return juce::Font(juce::FontOptions(faces[index]).withHeight(height));
}
std::unique_ptr<juce::Drawable> createBrandMark()
{
  int size = 0;
  const auto* data = MoodXBrand::getNamedResource("gehennaankh_svg", size);
  auto result = juce::Drawable::createFromImageData(data, static_cast<std::size_t>(size));
  jassert(result != nullptr);
  if (result != nullptr) result->replaceColour(juce::Colours::black, palette::brass());
  return result;
}
juce::Font readingFont(ReadingRole role)
{
  switch (role)
  {
    case ReadingRole::title: return brandFont(BrandFont::readingSemibold, typeScale::readingTitle);
    case ReadingRole::heading: return brandFont(BrandFont::readingSemibold, typeScale::readingHeading);
    case ReadingRole::technical: return uiFont(typeScale::body);
    case ReadingRole::notice: return brandFont(BrandFont::crimsonPro, 20);
    case ReadingRole::eyebrow: return uiFont(14, true);
    case ReadingRole::prose: return brandFont(BrandFont::crimsonPro, typeScale::narrative);
  }
  return uiFont();
}
juce::String readingPlainText(const std::vector<ReadingBlock>& blocks)
{
  juce::String text;
  for (const auto& block : blocks) text += block.text;
  return text;
}
void setReadingBlocks(juce::TextEditor& editor, const std::vector<ReadingBlock>& blocks)
{
  editor.clear();
  editor.setLineSpacing(1.22f);
  for (const auto& block : blocks)
  {
    editor.setFont(readingFont(block.role));
    editor.setColour(juce::TextEditor::textColourId,
      block.role == ReadingRole::eyebrow ? palette::brass() : palette::bone());
    editor.insertTextAtCaret(block.text);
  }
  editor.moveCaretToTop(false);
}
void setReadingText(juce::TextEditor& editor, const juce::String& text, bool narrative)
{
  // Preserve every character of the supplied historical text.
  std::vector<ReadingBlock> blocks;
  int start = 0;
  while (start < text.length())
  {
    const int boundary = text.indexOf(start, "\n\n");
    const int end = boundary < 0 ? text.length() : boundary;
    const auto paragraph = text.substring(start, end);
    const bool heading = paragraph.length() <= 64 && !paragraph.containsChar('\n')
      && paragraph == paragraph.toUpperCase();
    blocks.push_back({paragraph + (boundary < 0 ? "" : "\n\n"), heading ? ReadingRole::heading
      : narrative ? ReadingRole::prose : ReadingRole::technical});
    start = boundary < 0 ? text.length() : boundary + 2;
  }
  setReadingBlocks(editor, blocks);
}
juce::Image createDoomSurfaceTexture(int width, int height)
{
  juce::Image texture(juce::Image::RGB, width, height, false);
  juce::Random random(0x52434d58);
  juce::Image::BitmapData pixels(texture, juce::Image::BitmapData::writeOnly);
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x)
    {
      const auto grain = random.nextInt(5);
      pixels.setPixelColour(x, y, juce::Colour::fromRGB(
        static_cast<juce::uint8>(19 + grain), static_cast<juce::uint8>(21 + grain),
        static_cast<juce::uint8>(21 + grain)));
    }
  return texture;
}
void drawDoomPanel(juce::Graphics& g, juce::Rectangle<float> r)
{
  g.setColour(palette::voidBlack());
  g.fillRoundedRectangle(r.translated(0, 2), 5.0f);
  g.setGradientFill(juce::ColourGradient(palette::panelBrown(), r.getTopLeft(),
    palette::bloodBlack(), r.getBottomLeft(), false));
  g.fillRoundedRectangle(r, 5.0f);
  g.setColour(palette::edgeBrown());
  g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
  g.setColour(palette::brass().withAlpha(0.22f));
  g.drawHorizontalLine(juce::roundToInt(r.getY() + 1), r.getX() + 7, r.getRight() - 7);
}
DoomLookAndFeel::DoomLookAndFeel()
{
  setColour(juce::Label::textColourId, palette::bone());
  setColour(juce::ComboBox::backgroundColourId, palette::voidBlack());
  setColour(juce::ComboBox::textColourId, palette::bone());
  setColour(juce::ComboBox::outlineColourId, palette::edgeBrown());
  setColour(juce::PopupMenu::backgroundColourId, palette::bloodBlack());
  setColour(juce::PopupMenu::textColourId, palette::bone());
  setColour(juce::PopupMenu::highlightedBackgroundColourId, palette::rustRed());
  setColour(juce::PopupMenu::highlightedTextColourId, palette::bone());
  setColour(juce::TextEditor::backgroundColourId, palette::voidBlack());
  setColour(juce::TextEditor::textColourId, palette::bone());
  setColour(juce::TextEditor::outlineColourId, palette::edgeBrown());
  setColour(juce::TextEditor::focusedOutlineColourId, palette::brass());
  setColour(juce::TextEditor::highlightColourId, palette::rustRed());
  setColour(juce::TextEditor::highlightedTextColourId, palette::bone());
  setColour(juce::CaretComponent::caretColourId, palette::brass());
  setColour(juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
  setColour(juce::Slider::textBoxTextColourId, palette::bone());
  setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
  setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
  setColour(juce::TooltipWindow::backgroundColourId, palette::bloodBlack());
  setColour(juce::TooltipWindow::textColourId, palette::bone());
  setColour(juce::TooltipWindow::outlineColourId, palette::brass());
}
juce::Font DoomLookAndFeel::getTextButtonFont(juce::TextButton& button, int)
{ return uiFont(button.getProperties().getWithDefault("editorialNavigation", false) ? 17.0f : typeScale::control, true); }
juce::Font DoomLookAndFeel::getComboBoxFont(juce::ComboBox& box)
{ return uiFont(box.getProperties().getWithDefault("editorialNavigation", false) ? 17.0f : typeScale::control); }
juce::Font DoomLookAndFeel::getLabelFont(juce::Label& label) { return label.getFont(); }
juce::Font DoomLookAndFeel::getPopupMenuFont() { return uiFont(16); }
void DoomLookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
  if (label.isBeingEdited()) { juce::LookAndFeel_V4::drawLabel(g, label); return; }
  g.fillAll(label.findColour(juce::Label::backgroundColourId));
  g.setColour(label.findColour(juce::Label::textColourId)
    .withMultipliedAlpha(label.isEnabled() ? 1.0f : 0.78f));
  const auto font = label.getFont();
  g.setFont(font);
  const auto textBounds = label.getBorderSize().subtractedFrom(label.getLocalBounds());
  const int lines = juce::jmax(1, static_cast<int>(textBounds.getHeight() / font.getHeight()));
  g.drawFittedText(label.getText(), textBounds, label.getJustificationType(), lines,
                  label.getMinimumHorizontalScale());
  g.setColour(label.findColour(juce::Label::outlineColourId));
  g.drawRect(label.getLocalBounds());
}
void DoomLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                           const juce::Colour&, bool hover, bool down)
{
  auto r = button.getLocalBounds().toFloat().reduced(0.5f);
  const auto on = button.getToggleState();
  g.setColour(on ? palette::rustRed() : (hover || down ? palette::edgeBrown() : palette::bloodBlack()));
  g.fillRoundedRectangle(r, 3.0f);
  g.setColour(on ? palette::hotRed().withAlpha(0.7f)
    : button.hasKeyboardFocus(true) ? palette::brass() : palette::edgeBrown());
  g.drawRoundedRectangle(r, 3.0f, 1.0f);
}
void DoomLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool)
{
  g.setColour((button.getToggleState() ? palette::bone() : palette::ash())
                .withMultipliedAlpha(button.isEnabled() ? 1.0f : 0.78f));
  g.setFont(getTextButtonFont(button, button.getHeight()));
  g.drawText(button.getButtonText(), button.getLocalBounds().reduced(6, 1), juce::Justification::centred, true);
}
void DoomLookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool down,
                                  int, int, int, int, juce::ComboBox& box)
{
  auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(w - 1), static_cast<float>(h - 1));
  g.setColour(palette::voidBlack());
  g.fillRoundedRectangle(r, 3.0f);
  g.setColour(down || box.hasKeyboardFocus(true) ? palette::brass() : palette::edgeBrown());
  g.drawRoundedRectangle(r, 3.0f, 1.0f);
  juce::Path arrow;
  arrow.startNewSubPath(static_cast<float>(w - 21), h * 0.45f);
  arrow.lineTo(static_cast<float>(w - 16), h * 0.6f);
  arrow.lineTo(static_cast<float>(w - 11), h * 0.45f);
  g.setColour(palette::brass().withAlpha(box.isEnabled() ? 1.0f : 0.3f));
  g.strokePath(arrow, juce::PathStrokeType(1.4f));
}
void DoomLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
  label.setBounds(10, 1, box.getWidth() - 36, box.getHeight() - 2);
  label.setFont(getComboBoxFont(box));
  label.setMinimumHorizontalScale(1.0f);
}
void DoomLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                                      float value, float start, float end, juce::Slider& slider)
{
  const float diameter = std::max(16.0f, std::min(98.0f, static_cast<float>(juce::jmin(w, h)) - 14.0f));
  const auto cx = x + w * 0.5f, cy = y + h * 0.5f;
  const auto radius = diameter * 0.5f;
  auto face = juce::Rectangle<float>(diameter, diameter).withCentre({cx, cy});
  const auto enabled = slider.isEnabled();
  const auto angle = start + value * (end - start);
  juce::Path track, active;
  track.addCentredArc(cx, cy, radius + 5, radius + 5, 0, start, end, true);
  active.addCentredArc(cx, cy, radius + 5, radius + 5, 0, start, angle, true);
  g.setColour(palette::edgeBrown());
  g.strokePath(track, juce::PathStrokeType(2.0f));
  g.setColour(palette::hotRed().withAlpha(enabled ? 1.0f : 0.18f));
  g.strokePath(active, juce::PathStrokeType(2.4f));
  g.setColour(juce::Colours::black.withAlpha(0.45f));
  g.fillEllipse(face.translated(0, 3).expanded(1));
  g.setGradientFill(juce::ColourGradient(juce::Colour(0xff42443f), cx, face.getY(),
                                       juce::Colour(0xff202321), cx, face.getBottom(), false));
  g.fillEllipse(face);
  g.setColour(palette::brass().withAlpha(enabled ? 0.48f : 0.15f));
  g.drawEllipse(face.reduced(0.5f), 1.0f);
  g.setColour(palette::voidBlack());
  g.drawEllipse(face.reduced(4), 1.0f);
  auto a = juce::Point<float>(cx, cy).getPointOnCircumference(radius * 0.55f, angle);
  auto b = juce::Point<float>(cx, cy).getPointOnCircumference(radius * 0.83f, angle);
  g.setColour(palette::bone().withAlpha(enabled ? 1.0f : 0.22f));
  g.drawLine({a, b}, 2.5f);
  if (slider.hasKeyboardFocus(true))
  {
    g.setColour(palette::brass());
    g.drawEllipse(face.expanded(9), 1.0f);
  }
}
void DoomLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h,
                                      float pos, float, float, juce::Slider::SliderStyle style,
                                      juce::Slider& slider)
{
  const auto vertical = style == juce::Slider::LinearVertical;
  const auto centre = vertical ? x + w * 0.5f : y + h * 0.5f;
  juce::Rectangle<float> track = vertical
    ? juce::Rectangle<float>(centre - 3, static_cast<float>(y), 6, static_cast<float>(h))
    : juce::Rectangle<float>(static_cast<float>(x), centre - 3, static_cast<float>(w), 6);
  g.setColour(palette::voidBlack());
  g.fillRoundedRectangle(track.expanded(1), 2);
  g.setColour(palette::edgeBrown());
  g.drawRoundedRectangle(track.expanded(1), 2, 1);
  if (!vertical && slider.getComponentID() == "alchemyNoiseShift")
  {
    g.setColour(palette::brass().withAlpha(slider.isEnabled() ? 0.5f : 0.2f));
    for (int step = 0; step <= 15; ++step)
    {
      const auto tick = x + static_cast<float>(step) * w / 15.0f;
      g.drawVerticalLine(juce::roundToInt(tick), centre + 8, centre + 11);
    }
  }
  auto fill = track;
  if (vertical) fill.setTop(pos); else fill.setRight(pos);
  if (!vertical && slider.getMinimum() < 0 && slider.getMaximum() > 0)
  {
    const auto zero = x + static_cast<float>(slider.valueToProportionOfLength(0)) * w;
    fill.setX(std::min(zero, pos));
    fill.setRight(std::max(zero, pos));
  }
  g.setColour(palette::hotRed().withAlpha(slider.isEnabled() ? 0.7f : 0.15f));
  g.fillRect(fill);
  const auto thumb = vertical ? juce::Rectangle<float>(centre - 14, pos - 7, 28, 14)
                              : juce::Rectangle<float>(pos - 6, centre - 11, 12, 22);
  g.setColour(slider.isEnabled() ? palette::brass() : palette::edgeBrown());
  g.fillRoundedRectangle(thumb, 2);
  g.setColour(palette::voidBlack());
  if (vertical) g.drawHorizontalLine(juce::roundToInt(pos), thumb.getX() + 3, thumb.getRight() - 3);
  else g.drawVerticalLine(juce::roundToInt(pos), thumb.getY() + 3, thumb.getBottom() - 3);
  if (slider.hasKeyboardFocus(true))
  {
    g.setColour(palette::brass());
    g.drawRoundedRectangle(slider.getLocalBounds().toFloat().reduced(1), 3, 1);
  }
}
juce::Label* DoomLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
  auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);
  label->setFont(uiFont(typeScale::value, true));
  label->setMinimumHorizontalScale(1.0f);
  return label;
}
void DoomLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& button, bool hover, bool)
{
  const auto on = button.getToggleState();
  auto track = juce::Rectangle<float>(0, button.getHeight() * 0.5f - 7, 28, 14);
  g.setColour(on ? palette::rustRed() : palette::voidBlack());
  g.fillRoundedRectangle(track, 7);
  g.setColour(hover || button.hasKeyboardFocus(true) ? palette::brass() : palette::edgeBrown());
  g.drawRoundedRectangle(track, 7, 1);
  g.setColour((on ? palette::hotRed() : palette::ash()).withAlpha(button.isEnabled() ? 1.0f : 0.3f));
  g.fillEllipse(on ? 16.0f : 3.0f, track.getY() + 3, 8, 8);
  g.setColour(palette::bone().withAlpha(button.isEnabled() ? 1.0f : 0.78f));
  g.setFont(uiFont(typeScale::control));
  g.drawText(button.getButtonText(), button.getLocalBounds().withTrimmedLeft(36), juce::Justification::centredLeft, true);
}
void DoomLookAndFeel::drawTableHeaderBackground(juce::Graphics& g, juce::TableHeaderComponent& header)
{
  g.fillAll(palette::edgeBrown());
  g.setColour(palette::brass().withAlpha(0.4f));
  g.drawHorizontalLine(header.getHeight() - 1, 0, static_cast<float>(header.getWidth()));
}
void DoomLookAndFeel::drawTableHeaderColumn(juce::Graphics& g, juce::TableHeaderComponent&,
                                           const juce::String& name, int, int width, int height,
                                           bool, bool, int)
{
  g.setColour(palette::bone());
  g.setFont(uiFont(15, true));
  g.drawText(name, 10, 0, width - 16, height, juce::Justification::centredLeft);
}
void DoomLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h,
                                   bool vertical, int start, int size, bool hover, bool down)
{
  g.setColour((hover || down ? palette::brass() : palette::ash()).withAlpha(0.45f));
  g.fillRoundedRectangle(vertical ? juce::Rectangle<float>(x + 3.0f, static_cast<float>(start), w - 6.0f, static_cast<float>(size))
    : juce::Rectangle<float>(static_cast<float>(start), y + 3.0f, static_cast<float>(size), h - 6.0f), 2);
}
}
