#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Ui/DoomLookAndFeel.h"
#include "Ui/InstrumentControls.h"
#include "Ui/PatchBrowser.h"
#include "Ui/OptionsPanel.h"
#include <memory>
#include <vector>

class RedCorridorMoodXAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                  private juce::ChangeListener,
                                                  private juce::Timer
{
public:
  explicit RedCorridorMoodXAudioProcessorEditor(RedCorridorMoodXAudioProcessor&);
  ~RedCorridorMoodXAudioProcessorEditor() override;
  void paint(juce::Graphics&) override;
  void resized() override;
  void mouseDown(const juce::MouseEvent&) override;
  bool keyPressed(const juce::KeyPress&) override;
private:
  using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
  using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
  using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
  void changeListenerCallback(juce::ChangeBroadcaster*) override;
  void timerCallback() override;
  void refreshPresentation();
  void selectPatch(int);
  void applyAutoRelease();
  void applyAutoReverb();
  void showStory(int);
  void positionStory();
  void closeStory();
  void showOptions();
  void openDoomChooser();
  void showMidiMenu(juce::Component&, const juce::String&);
  void setManual(const juce::String&);
  bool expectedAutoRelease() const;
  bool expectedAutoReverb() const;

  RedCorridorMoodXAudioProcessor& processor_;
  redcorridor::ui::DoomLookAndFeel lookAndFeel_;
  juce::Image texture_;
  std::unique_ptr<juce::Drawable> brandMark_;
  redcorridor::ui::PatchBrowser browser_;
  redcorridor::ui::SurfacePanel playbackPanel_ {"Playback"};
  redcorridor::ui::SurfacePanel reverbPanel_ {"Reverb"};
  redcorridor::ui::SurfacePanel alchemyPanel_ {"Alchemy"};
  redcorridor::ui::InstrumentKeyboard keyboard_;
  redcorridor::ui::StoryCard story_;
  redcorridor::ui::OptionsPanel options_;
  juce::TooltipWindow tooltips_ {this, 750};

  juce::TextButton optionsButton_ {"Options"}, infoButton_ {"i"};
  juce::TextButton releaseAuto_ {"Auto"}, reverbAuto_ {"Auto"};
  juce::Label patchTitle_, patchType_, releaseLabel_, crossfadeLabel_, depthLabel_, outputLabel_;
  juce::Label alchemyDepthLabel_, tuneLabel_, shiftLabel_, stepLabel_, voiceBudget_, releaseNote_, reverbNote_, midiNotice_;
  juce::Label monitorWarning_;
  juce::ComboBox playbackMode_, reverbMode_, alchemySource_, noiseStep_;
  juce::ToggleButton alchemyEnabled_ {"Enabled"}, alchemyMonitor_ {"Hear modulator"};
  redcorridor::ui::PerformanceSlider release_, crossfade_, reverbDepth_, output_, modulation_, tune_, noiseShift_;

  std::vector<std::unique_ptr<SliderAttachment>> sliderAttachments_;
  std::vector<std::unique_ptr<ComboAttachment>> comboAttachments_;
  std::vector<std::unique_ptr<ButtonAttachment>> buttonAttachments_;
  std::unique_ptr<juce::FileChooser> chooser_;
  juce::Rectangle<int> keyboardFrame_, outputFrame_, patchFrame_;
  bool applyingAuto_ = false, initialising_ = true;
  juce::uint32 noticeUntil_ = 0;
  juce::String lastMidiNotice_;
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RedCorridorMoodXAudioProcessorEditor)
};
