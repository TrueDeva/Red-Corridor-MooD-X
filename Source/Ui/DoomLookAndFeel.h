#pragma once
#include <JuceHeader.h>
namespace redcorridor::ui
{
namespace palette
{
juce::Colour voidBlack() noexcept;
juce::Colour bloodBlack() noexcept;
juce::Colour panelBrown() noexcept;
juce::Colour edgeBrown() noexcept;
juce::Colour rustRed() noexcept;
juce::Colour hotRed() noexcept;
juce::Colour bone() noexcept;
juce::Colour ash() noexcept;
juce::Colour phosphor() noexcept;
juce::Colour brass() noexcept;
}
namespace typeScale
{
inline constexpr float caption = 12.5f, control = 15.0f, value = 17.0f;
inline constexpr float section = 20.0f, body = 17.0f, narrative = 22.0f;
inline constexpr float readingHeading = 28.0f, readingTitle = 34.0f;
}
juce::Font uiFont(float height = typeScale::control, bool emphasis = false);
juce::Font displayFont(float height = typeScale::section);
enum class BrandFont { cinzel, crimsonPro, crimsonProItalic, fraunces, frauncesItalic, shipporiMincho, inscription, readingSemibold };
juce::Font brandFont(BrandFont, float height);
std::unique_ptr<juce::Drawable> createBrandMark();
enum class ReadingRole { title, heading, prose, technical, notice, eyebrow };
struct ReadingBlock { juce::String text; ReadingRole role = ReadingRole::prose; };
juce::Font readingFont(ReadingRole);
juce::String readingPlainText(const std::vector<ReadingBlock>&);
void setReadingBlocks(juce::TextEditor&, const std::vector<ReadingBlock>&);
void setReadingText(juce::TextEditor&, const juce::String&, bool narrative);
juce::Image createDoomSurfaceTexture(int width = 256, int height = 256);
void drawDoomPanel(juce::Graphics&, juce::Rectangle<float>);
class DoomLookAndFeel final : public juce::LookAndFeel_V4
{
public:
  DoomLookAndFeel();
  juce::Font getTextButtonFont(juce::TextButton&, int) override;
  juce::Font getComboBoxFont(juce::ComboBox&) override;
  juce::Font getLabelFont(juce::Label&) override;
  juce::Font getPopupMenuFont() override;
  void drawLabel(juce::Graphics&, juce::Label&) override;
  void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
  void drawButtonText(juce::Graphics&, juce::TextButton&, bool, bool) override;
  void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
  void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
  void drawLinearSlider(juce::Graphics&, int, int, int, int, float, float, float,
                        juce::Slider::SliderStyle, juce::Slider&) override;
  void drawRotarySlider(juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
  juce::Label* createSliderTextBox(juce::Slider&) override;
  void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool, bool) override;
  void drawTableHeaderBackground(juce::Graphics&, juce::TableHeaderComponent&) override;
  void drawTableHeaderColumn(juce::Graphics&, juce::TableHeaderComponent&, const juce::String&,
                             int, int, int, bool, bool, int) override;
  void drawScrollbar(juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
};
}
