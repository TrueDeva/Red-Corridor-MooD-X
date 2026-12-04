#pragma once
#include "DoomLookAndFeel.h"
#include "MapReferences.h"
#include "../Research/DoomReverbEvidence.h"
#include <array>
#include <atomic>

namespace redcorridor::ui
{
class PerformanceSlider final : public juce::Slider
{
public:
  void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
  {
    if (hasKeyboardFocus(true))
      juce::Slider::mouseWheelMove(event, wheel);
  }
};

class SurfacePanel final : public juce::Component
{
public:
  explicit SurfacePanel(juce::String title);
  void paint(juce::Graphics&) override;
private:
  juce::String title_;
};

struct KeyboardGeometry
{
  int firstNote = 24, lastNote = 96, whiteKeys = 43;
  float keyWidth = 18;
  static KeyboardGeometry forWidth(int width) noexcept;
};

// UI notes have their own ownership. Releasing an editor gesture must not send
// note-off for the same pitch held by an external MIDI source.
class KeyboardInputBridge : private juce::MidiKeyboardState::Listener,
                            private juce::AsyncUpdater
{
protected:
  explicit KeyboardInputBridge(juce::MidiKeyboardState&);
  ~KeyboardInputBridge() override;
  juce::MidiKeyboardState inputState_;
  juce::MidiKeyboardState& sharedState_;
  std::function<void()> onIncomingChange;
private:
  void handleNoteOn(juce::MidiKeyboardState*, int, int, float) override;
  void handleNoteOff(juce::MidiKeyboardState*, int, int, float) override;
  void handleAsyncUpdate() override;
  std::array<std::atomic<unsigned>, 128> external_, owned_;
  inline static thread_local KeyboardInputBridge* sending_ = nullptr;
};

class InstrumentKeyboard final : private KeyboardInputBridge, public juce::MidiKeyboardComponent
{
public:
  explicit InstrumentKeyboard(juce::MidiKeyboardState&);
  ~InstrumentKeyboard() override;
  void resized() override;
  void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override {}
  void drawWhiteNote(int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour, juce::Colour) override;
  void drawBlackNote(int, juce::Graphics&, juce::Rectangle<float>, bool, bool, juce::Colour) override;
private:
  bool sizing_ = false;
};

struct MapReverbRow
{
  int map = 0;
  dsp::ReverbMode mode = dsp::ReverbMode::off;
  std::uint16_t depth = 0;
  bool autoChoice = false;
};
std::vector<MapReverbRow> mapReverbRows(int sequence);
struct StorySection { juce::String heading, text; };
struct PatchStory
{
  juce::String title, subtitle, mapIntroduction;
  std::vector<StorySection> history, evidence;
  std::vector<MapReverbRow> maps;
};
class StoryCard final : public juce::Component, private juce::TableListBoxModel
{
public:
  StoryCard();
  void setStory(PatchStory);
  void paint(juce::Graphics&) override;
  void resized() override;
  bool keyPressed(const juce::KeyPress&) override;
  std::function<void()> onDismiss;
  std::function<void(const juce::String&)> onOpenLink;
private:
  void setPage(int);
  int getNumRows() override;
  void paintRowBackground(juce::Graphics&, int, int, int, bool) override;
  void paintCell(juce::Graphics&, int, int, int, int, bool) override;
  juce::String getCellTooltip(int, int) override;
  juce::String cellText(int, int) const;
  void selectedRowsChanged(int) override;
  juce::Label title_, subtitle_, mapIntroduction_, footer_, empty_;
  juce::TextEditor body_;
  juce::TextButton history_ {"History"}, maps_ {"Map reverb"}, details_ {"Evidence"}, close_ {"Close"};
  juce::ComboBox mapChoice_;
  juce::TextButton mapLink_ {"Open map guide"};
  juce::Label linkCaption_;
  juce::TableListBox table_ {"Original map reverb", this};
  PatchStory story_;
  int page_ = 0;
};
}
