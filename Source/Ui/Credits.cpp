#include "Credits.h"
#include <MoodXNotices.h>
namespace redcorridor::ui
{
namespace
{
juce::String notice(const char* data, int size)
{
  return juce::String::fromUTF8(data, size);
}
}
const std::vector<CreditEntry>& creditEntries()
{
  static const std::vector<CreditEntry> entries {
    {"This build", "MooD-X / Gehenna2035",
     "MooD-X is licensed under the GNU Affero General Public License, version 3 (AGPL-3.0-only). "
     "Gergely Szalay supplied the original Gehenna2035 brand artwork. The original artwork shipped with MooD-X follows the same license. "
     "Trademark rights remain with their respective owners. See the project repository for corresponding source and build instructions.",
     notice(MoodXNotices::AGPL3_0_txt, MoodXNotices::AGPL3_0_txtSize), projectSourceUrl},
    {"Bundled framework & libraries", "JUCE 8.0.13",
     "The Windows application and plug-in use JUCE under the GNU Affero General Public License, version 3. "
     "JUCE's original notice lists dependencies across the platforms it supports.",
     notice(MoodXNotices::JUCE_txt, MoodXNotices::JUCE_txtSize), "https://github.com/juce-framework/JUCE/tree/8.0.13"},
    {"Bundled framework & libraries", "VST3 SDK / Steinberg",
     "VST3 interface, supplied through JUCE. MIT notice from the pinned JUCE checkout.",
     notice(MoodXNotices::VST3_txt, MoodXNotices::VST3_txtSize), "https://github.com/steinbergmedia/vst3sdk"},
    {"Bundled framework & libraries", "FLAC / Xiph.Org",
     "Audio codec supplied through JUCE.", notice(MoodXNotices::FLAC_txt, MoodXNotices::FLAC_txtSize), "https://xiph.org/flac/"},
    {"Bundled framework & libraries", "Ogg & Vorbis / Xiph.Org",
     "Audio codecs supplied through JUCE. Both the JUCE integration notice and current Vorbis notice follow.",
     notice(MoodXNotices::OggVorbis_txt, MoodXNotices::OggVorbis_txtSize) + "\n\n" + notice(MoodXNotices::Vorbis_txt, MoodXNotices::Vorbis_txtSize), "https://xiph.org/vorbis/"},
    {"Bundled framework & libraries", "Independent JPEG Group",
     "This software is based in part on the work of the Independent JPEG Group. The upstream README includes its license.",
     notice(MoodXNotices::JPEG_txt, MoodXNotices::JPEG_txtSize), "https://www.ijg.org/"},
    {"Bundled framework & libraries", "libpng",
     "PNG image support supplied through JUCE.", notice(MoodXNotices::PNG_txt, MoodXNotices::PNG_txtSize), "https://www.libpng.org/pub/png/libpng.html"},
    {"Bundled framework & libraries", "zlib",
     "Compression supplied through JUCE.", notice(MoodXNotices::zlib_txt, MoodXNotices::zlib_txtSize), "https://zlib.net/"},
    {"Bundled framework & libraries", "HarfBuzz",
     "Text shaping supplied through JUCE.", notice(MoodXNotices::HarfBuzz_txt, MoodXNotices::HarfBuzz_txtSize), "https://harfbuzz.github.io/"},
    {"Bundled framework & libraries", "SheenBidi",
     "Bidirectional text support supplied through JUCE. Copyright (C) 2014-2025 Muhammad Tayyab Akram.", notice(MoodXNotices::SheenBidi_txt, MoodXNotices::SheenBidi_txtSize), "https://github.com/Tehreer/SheenBidi"},
    {"Bundled framework & libraries", "PreSonus plug-in extensions",
     "Public-domain host interface declarations supplied through JUCE.", notice(MoodXNotices::PreSonus_txt, MoodXNotices::PreSonus_txtSize),
     "https://github.com/juce-framework/JUCE/tree/7c9d3783b127263d72bb65fe0a7e2dc8a02a7ac2/modules/juce_audio_processors_headless/format_types/pslextensions"},
    {"Bundled Gehenna fonts", "Cinzel",
     "Gehenna display family. The original variable TTF is preserved unmodified. The wordmark uses a static weight-600 instance, "
     "renamed MooDX Inscription SemiBold, derived with fontTools 4.63.0 under the same SIL Open Font License. "
     "Both are embedded in the app; no system installation. The reproducible transformation is recorded in the project.",
     notice(MoodXNotices::cinzelOFL_txt, MoodXNotices::cinzelOFL_txtSize), "https://github.com/NDISCOVER/Cinzel"},
    {"Bundled Gehenna fonts", "Crimson Pro",
     "Gehenna reading family. The regular and italic variable TTFs are preserved unmodified. "
     "Editorial headings use a static weight-600 instance, renamed MooDX Reading SemiBold, derived with fontTools 4.63.0 "
     "under the same SIL Open Font License. Fonts are embedded; no system installation.",
     notice(MoodXNotices::crimsonproOFL_txt, MoodXNotices::crimsonproOFL_txtSize), "https://github.com/Fonthausen/CrimsonPro"},
    {"Bundled Gehenna fonts", "Fraunces",
     "Gehenna accent family. Regular and italic variable TTFs included, unmodified.",
     notice(MoodXNotices::frauncesOFL_txt, MoodXNotices::frauncesOFL_txtSize), "https://github.com/undercasetype/Fraunces"},
    {"Bundled Gehenna fonts", "Shippori Mincho",
     "Gehenna Japanese family. Regular TTF included, unmodified. Additional static weights are not bundled.",
     notice(MoodXNotices::shipporiminchoOFL_txt, MoodXNotices::shipporiminchoOFL_txtSize), "https://github.com/fontdasu/ShipporiMincho"},
    {"Research credits / not bundled libraries", "Alchemy / Hear modulator",
     "MooD-X's own experimental voice-pair implementation and audition switch, not a third-party library named HEAR. "
     "Public SPU documentation describes the hardware mechanism. VGMTrans's AKAO research provides JRPG sound-driver context. "
     "Neither reference implementation is included. See About / Help > Alchemy for the history and limitations.",
     "", spuResearchUrl},
    {"Research credits / not bundled libraries", "PsxReverb / PlayStation1Vsts",
     "BodbDearg's PsxReverb plug-in is an independent comparison reference, not a bundled plug-in or linked library. "
     "MooD-X has its own Source/Dsp/PsxReverb.cpp. Similar names do not imply shared implementation. "
     "Upstream contains multiple license notices; consult those before reusing any of its code.",
     "", "https://github.com/BodbDearg/PlayStation1Vsts"},
    {"Research credits / not bundled libraries", "PsyDoom",
     "Reconstructed-source evidence for music-sequence and map-reverb assignments; not original-disc proof. "
     "PsyDoom code is not compiled into MooD-X. Its GPLv3 licensing is not a license for Doom's game assets.",
     "", "https://github.com/BodbDearg/PsyDoom"},
    {"Research credits / not bundled libraries", "psxdmh",
     "External preparation/research tool, not linked into the standalone or VST3. GPLv3 reference; its own notices "
     "must accompany any separately distributed copy. Source media remains user-supplied.",
     "", "https://github.com/ben-michell/psxdmh"},
    {"Research credits / not bundled libraries", "VGMTrans / AKAO",
     "Independent sound-driver research for the JRPG connection. No VGMTrans code, sequences or game samples are bundled. "
     "Command decoding supports a driver-level comparison, not a claim about a particular song.",
     "", akaoResearchUrl},
    {"Research credits / not bundled libraries", "ClassicDOOM / Ledmeister",
     "PlayStation map names and outbound map-guide links. The atlas is an external historical reference; "
     "its images and article text are not bundled. Links open only when requested.",
     "", "https://www.classicdoom.com/psxmaps.htm"}
  };
  return entries;
}
juce::String alchemyHistory()
{
  return "ALCHEMY / HEAR MODULATOR\n\n"
    "THE HARDWARE IDEA\n\n"
    "The PlayStation SPU can use the preceding voice's changing amplitude to vary the next voice's playback pitch. "
    "This is the pitch-modulation mechanism usually called PMON. A modulator need not be audible: the public SPU reference "
    "describes muting its left and right output while it still controls the next voice.\n\n"
    "THE JRPG CONNECTION\n\n"
    "VGMTrans's independent AKAO research decodes pitch-modulation on/off, noise on/off and noise-clock commands. "
    "Its scanner identifies AKAO versions for Square titles including Final Fantasy VII, VIII and IX, Chrono Cross and Vagrant Story. "
    "That places these capabilities in the wider JRPG sound-driver tradition. It does not establish that any particular cue used them, "
    "or that Doom's retail score used PMON.\n\n"
    "WHAT MOOD-X ADDS\n\n"
    "Alchemy is MooD-X's own experiment, not a port of AKAO or a library named HEAR. "
    "It uses fixed adjacent voice pairs: a modulator controls a carrier, allowing 12 simultaneous notes from a 24-voice budget. "
    "The source can be a sample or one shared SPU-style noise generator. Tune, continuous modulation depth and the audition switch "
    "are modern controls; host-rate floating-point processing and a deterministic noise seed are not verified hardware equivalence.\n\n"
    "WHY HEAR THE MODULATOR?\n\n"
    "The switch lets you listen to the source that is bending the carrier's pitch. With it off, the source can still modulate the sound. "
    "With it on, that source is also mixed into the output. It is a diagnostic and creative audition control, not a historical Doom effect preset.\n\n"
    "EXPERIMENTAL / LEVEL CAUTION\n\n"
    "Shared noise can be much louder than the patch. Lower monitoring volume before enabling Hear modulator or switching its source, "
    "then raise it cautiously. No automatic gain reduction or hearing-protection limiter is provided. "
    "This explanation does not alter output gain, automation or saved sound settings.\n\n"
    "EVIDENCE BOUNDARY\n\n"
    "SPU documentation describes the mechanism; VGMTrans supplies independently reconstructed driver context. "
    "Neither proves a specific game's musical use. No third-party sound-engine code or game media was imported for this feature.";
}
}
