cmake_minimum_required(VERSION 3.22)

project(RedCorridorMoodX VERSION 1.0.0 LANGUAGES CXX)

set(MOODX_PRODUCT_NAME "Red Corridor MooD-X v${PROJECT_VERSION}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(RED_CORRIDOR_JUCE_DIR "" CACHE PATH "Path to a JUCE source checkout")

if(NOT RED_CORRIDOR_JUCE_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/frameworks/JUCE/CMakeLists.txt")
  set(RED_CORRIDOR_JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/frameworks/JUCE")
endif()

if(NOT EXISTS "${RED_CORRIDOR_JUCE_DIR}/CMakeLists.txt")
  message(FATAL_ERROR
    "JUCE was not found. Configure with "
    "-DRED_CORRIDOR_JUCE_DIR=<path-to-JUCE>. JUCE 8.0.13 is the validated version.")
endif()

add_subdirectory("${RED_CORRIDOR_JUCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)

add_executable(RedCorridorCacheUpscaler
  Tools/CacheUpscaler.cpp)
target_compile_features(RedCorridorCacheUpscaler PRIVATE cxx_std_17)
if(MSVC)
  target_compile_options(RedCorridorCacheUpscaler PRIVATE /W4 /permissive- /Zc:__cplusplus)
else()
  target_compile_options(RedCorridorCacheUpscaler PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(RedCorridorReverbMeasure
  Source/Dsp/PsxReverb.cpp
  Source/Dsp/PsxReverb.h
  Tools/ReverbTailMeasure.cpp)
target_compile_features(RedCorridorReverbMeasure PRIVATE cxx_std_17)
target_include_directories(RedCorridorReverbMeasure PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
if(MSVC)
  target_compile_options(RedCorridorReverbMeasure PRIVATE /W4 /permissive- /Zc:__cplusplus)
else()
  target_compile_options(RedCorridorReverbMeasure PRIVATE -Wall -Wextra -Wpedantic)
endif()

juce_add_plugin(RedCorridorMoodX
  COMPANY_NAME "Gehenna2035"
  BUNDLE_ID "com.gehenna2035.redcorridormoodx"
  PLUGIN_MANUFACTURER_CODE Ghna
  PLUGIN_CODE Rcmx
  FORMATS VST3 Standalone
  PRODUCT_NAME "${MOODX_PRODUCT_NAME}"
  DESCRIPTION "A small PSX-style sample and algorithmic reverb research instrument"
  ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/RedCorridorMoodX-AppIcon.png"
  ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/branding/RedCorridorMoodX-AppIcon-Small.png"
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT FALSE
  IS_MIDI_EFFECT FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  COPY_PLUGIN_AFTER_BUILD FALSE
  VST3_CATEGORIES Instrument Sampler)

juce_generate_juce_header(RedCorridorMoodX)

juce_add_binary_data(MoodXBrand
  HEADER_NAME MoodXBrand.h
  NAMESPACE MoodXBrand
  SOURCES assets/branding/gehenna_coin.png
    assets/branding/gehenna-ankh.svg
    assets/fonts/Cinzel.ttf
    assets/fonts/MooDXInscription-Semibold.ttf
    assets/fonts/CrimsonPro.ttf
    assets/fonts/MooDXReading-Semibold.ttf
    assets/fonts/CrimsonPro-Italic.ttf
    assets/fonts/Fraunces.ttf
    assets/fonts/Fraunces-Italic.ttf
    assets/fonts/ShipporiMincho-Regular.ttf)

juce_add_binary_data(MoodXNotices
  HEADER_NAME MoodXNotices.h
  NAMESPACE MoodXNotices
  SOURCES assets/licenses/JUCE.txt assets/licenses/AGPL-3.0.txt assets/licenses/VST3.txt
    assets/licenses/FLAC.txt assets/licenses/OggVorbis.txt assets/licenses/Vorbis.txt
    assets/licenses/JPEG.txt assets/licenses/PNG.txt assets/licenses/zlib.txt
    assets/licenses/HarfBuzz.txt assets/licenses/SheenBidi.txt assets/licenses/PreSonus.txt
    assets/licenses/cinzel-OFL.txt assets/licenses/crimsonpro-OFL.txt
    assets/licenses/fraunces-OFL.txt assets/licenses/shipporimincho-OFL.txt)

target_sources(RedCorridorMoodX PRIVATE
  Source/Dsp/PsxReverb.cpp
  Source/Dsp/PsxReverb.h
  Source/Midi/MidiMappingState.cpp
  Source/Midi/MidiMappingState.h
  Source/PluginEditor.cpp
  Source/PluginEditor.h
  Source/PluginProcessor.cpp
  Source/PluginProcessor.h
  Source/Research/DoomReverbEvidence.cpp
  Source/Research/DoomReverbEvidence.h
  Source/Research/ReverbTailEvidence.cpp
  Source/Research/ReverbTailEvidence.h
  Source/Research/SpuReleaseEvidence.cpp
  Source/Research/SpuReleaseEvidence.h
  Source/Sampler/PsxPitch.h
  Source/Sampler/PsxSampler.cpp
  Source/Sampler/PsxSampler.h
  Source/Sampler/SpuVoiceAlchemy.cpp
  Source/Sampler/SpuVoiceAlchemy.h
  Source/State/LegacyStateMigration.cpp
  Source/State/LegacyStateMigration.h
  Source/Ui/DoomLookAndFeel.cpp
  Source/Ui/DoomLookAndFeel.h)

target_sources(RedCorridorMoodX PRIVATE
  Source/Ui/InstrumentControls.cpp
  Source/Ui/PatchBrowser.cpp
  Source/Ui/Credits.cpp
  Source/Ui/OptionsPanel.cpp)

target_compile_features(RedCorridorMoodX PRIVATE cxx_std_17)

target_compile_definitions(RedCorridorMoodX PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(RedCorridorMoodX
  PRIVATE
    MoodXBrand
    MoodXNotices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

if(MSVC)
  target_compile_options(RedCorridorMoodX PRIVATE /permissive- /Zc:__cplusplus)
  # UI copy contains Unicode punctuation. Do not depend on the Windows codepage.
  set_source_files_properties(Source/PluginEditor.cpp Source/Ui/OptionsPanel.cpp
    PROPERTIES COMPILE_OPTIONS /utf-8)
endif()

include(CTest)

if(BUILD_TESTING)
  juce_add_console_app(RedCorridorMoodXAudioComparison
    PRODUCT_NAME "MooD-X Local Audio Comparison")
  juce_generate_juce_header(RedCorridorMoodXAudioComparison)
  target_sources(RedCorridorMoodXAudioComparison PRIVATE tests/AudioComparison.cpp)
  target_compile_definitions(RedCorridorMoodXAudioComparison PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1)
  target_link_libraries(RedCorridorMoodXAudioComparison PRIVATE juce::juce_audio_processors)

  add_executable(RedCorridorMoodXTests
    Source/Dsp/PsxReverb.cpp
    Source/Dsp/PsxReverb.h
    Source/Midi/MidiMappingState.cpp
    Source/Midi/MidiMappingState.h
    Source/Research/DoomReverbEvidence.cpp
    Source/Research/DoomReverbEvidence.h
    Source/Research/ReverbTailEvidence.cpp
    Source/Research/ReverbTailEvidence.h
    Source/Research/SpuReleaseEvidence.cpp
    Source/Research/SpuReleaseEvidence.h
    Source/Sampler/PsxPitch.h
    tests/PsxReverbTests.cpp)
  target_compile_features(RedCorridorMoodXTests PRIVATE cxx_std_17)
  target_include_directories(RedCorridorMoodXTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
  if(MSVC)
    target_compile_options(RedCorridorMoodXTests PRIVATE /W4 /permissive- /Zc:__cplusplus)
  else()
    target_compile_options(RedCorridorMoodXTests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME RedCorridorMoodX.Core COMMAND RedCorridorMoodXTests)

  juce_add_console_app(RedCorridorMoodXSamplerTests
    PRODUCT_NAME "Red Corridor MooD-X Sampler Tests")
  target_sources(RedCorridorMoodXSamplerTests PRIVATE
    Source/Sampler/PsxPitch.h
    Source/Sampler/PsxSampler.cpp
    Source/Sampler/PsxSampler.h
    Source/Sampler/SpuVoiceAlchemy.cpp
    Source/Sampler/SpuVoiceAlchemy.h
    Source/State/LegacyStateMigration.cpp
    Source/State/LegacyStateMigration.h
    tests/SamplerTests.cpp)
  juce_generate_juce_header(RedCorridorMoodXSamplerTests)
  target_compile_features(RedCorridorMoodXSamplerTests PRIVATE cxx_std_17)
  target_include_directories(RedCorridorMoodXSamplerTests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source")
  target_compile_definitions(RedCorridorMoodXSamplerTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
  target_link_libraries(RedCorridorMoodXSamplerTests PRIVATE
    juce::juce_audio_formats
    juce::juce_data_structures)
  if(MSVC)
    target_compile_options(RedCorridorMoodXSamplerTests PRIVATE
      /W4 /permissive- /Zc:__cplusplus)
  else()
    target_compile_options(RedCorridorMoodXSamplerTests PRIVATE
      -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME RedCorridorMoodX.Sampler COMMAND RedCorridorMoodXSamplerTests)

  juce_add_console_app(RedCorridorMoodXProcessorTests
    PRODUCT_NAME "Red Corridor MooD-X Processor Tests")
  target_sources(RedCorridorMoodXProcessorTests PRIVATE tests/ProcessorTests.cpp tests/UiTests.cpp)
  juce_generate_juce_header(RedCorridorMoodXProcessorTests)
  target_compile_features(RedCorridorMoodXProcessorTests PRIVATE cxx_std_17)
  target_include_directories(RedCorridorMoodXProcessorTests PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/Source")
  target_compile_definitions(RedCorridorMoodXProcessorTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
  target_link_libraries(RedCorridorMoodXProcessorTests PRIVATE
    RedCorridorMoodX
    juce::juce_audio_plugin_client)
  if(MSVC)
    target_compile_options(RedCorridorMoodXProcessorTests PRIVATE
      /W4 /permissive- /Zc:__cplusplus)
  else()
    target_compile_options(RedCorridorMoodXProcessorTests PRIVATE
      -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME RedCorridorMoodX.Processor COMMAND RedCorridorMoodXProcessorTests)
endif()
