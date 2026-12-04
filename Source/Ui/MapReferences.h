#pragma once
#include <array>
namespace redcorridor::ui
{
struct MapReference { int number; const char* name; const char* url; };
// Console Doom numbering, NOT PC Doom/Doom II. Source: ClassicDOOM's PSX atlas.
// Metadata only; no map images or article text are bundled. See docs/ui-brand-credits.md.
inline constexpr std::array<MapReference, 59> doomMapReferences {{
  {1, "Hangar", "https://www.classicdoom.com/psxmaps/d01ud-m.htm"},
  {2, "Plant", "https://www.classicdoom.com/psxmaps/d02ud-m.htm"},
  {3, "Toxin Refinery", "https://www.classicdoom.com/psxmaps/d03ud-m.htm"},
  {4, "Command Control", "https://www.classicdoom.com/psxmaps/d04ud-m.htm"},
  {5, "Phobos Lab", "https://www.classicdoom.com/psxmaps/d05ud-m.htm"},
  {6, "Central Processing", "https://www.classicdoom.com/psxmaps/d06ud-m.htm"},
  {7, "Computer Station", "https://www.classicdoom.com/psxmaps/d07ud-m.htm"},
  {8, "Phobos Anomaly", "https://www.classicdoom.com/psxmaps/d08ud-m.htm"},
  {9, "Deimos Anomaly", "https://www.classicdoom.com/psxmaps/d09ud-m.htm"},
  {10, "Containment Area", "https://www.classicdoom.com/psxmaps/d10ud-m.htm"},
  {11, "Refinery", "https://www.classicdoom.com/psxmaps/d11ud-m.htm"},
  {12, "Deimos Lab", "https://www.classicdoom.com/psxmaps/d12ud-m.htm"},
  {13, "Command Center", "https://www.classicdoom.com/psxmaps/d13ud-m.htm"},
  {14, "Halls of the Damned", "https://www.classicdoom.com/psxmaps/d14ud-m.htm"},
  {15, "Spawning Vats", "https://www.classicdoom.com/psxmaps/d15ud-m.htm"},
  {16, "Hell Gate", "https://www.classicdoom.com/psxmaps/d16ud-m.htm"},
  {17, "Hell Keep", "https://www.classicdoom.com/psxmaps/d17ud-m.htm"},
  {18, "Pandemonium", "https://www.classicdoom.com/psxmaps/d18ud-m.htm"},
  {19, "House of Pain", "https://www.classicdoom.com/psxmaps/d19ud-m.htm"},
  {20, "Unholy Cathedral", "https://www.classicdoom.com/psxmaps/d20ud-m.htm"},
  {21, "Mt. Erebus", "https://www.classicdoom.com/psxmaps/d21ud-m.htm"},
  {22, "Limbo", "https://www.classicdoom.com/psxmaps/d22ud-m.htm"},
  {23, "Tower of Babel", "https://www.classicdoom.com/psxmaps/d23ud-m.htm"},
  {24, "Hell Beneath", "https://www.classicdoom.com/psxmaps/d24ud-m.htm"},
  {25, "Perfect Hatred", "https://www.classicdoom.com/psxmaps/d25ud-m.htm"},
  {26, "Sever the Wicked", "https://www.classicdoom.com/psxmaps/d26ud-m.htm"},
  {27, "Unruly Evil", "https://www.classicdoom.com/psxmaps/d27ud-m.htm"},
  {28, "Unto the Cruel", "https://www.classicdoom.com/psxmaps/d28ud-m.htm"},
  {29, "Twilight Descends", "https://www.classicdoom.com/psxmaps/d29ud-m.htm"},
  {30, "Threshold of Pain", "https://www.classicdoom.com/psxmaps/d30ud-m.htm"},
  {31, "Entryway", "https://www.classicdoom.com/psxmaps/d31d2-m.htm"},
  {32, "Underhalls", "https://www.classicdoom.com/psxmaps/d32d2-m.htm"},
  {33, "The Gantlet", "https://www.classicdoom.com/psxmaps/d33d2-m.htm"},
  {34, "The Focus", "https://www.classicdoom.com/psxmaps/d34d2-m.htm"},
  {35, "The Waste Tunnels", "https://www.classicdoom.com/psxmaps/d35d2-m.htm"},
  {36, "The Crusher", "https://www.classicdoom.com/psxmaps/d36d2-m.htm"},
  {37, "Dead Simple", "https://www.classicdoom.com/psxmaps/d37d2-m.htm"},
  {38, "Tricks and Traps", "https://www.classicdoom.com/psxmaps/d38d2-m.htm"},
  {39, "The Pit", "https://www.classicdoom.com/psxmaps/d39d2-m.htm"},
  {40, "Refueling Base", "https://www.classicdoom.com/psxmaps/d40d2-m.htm"},
  {41, "O of Destruction!", "https://www.classicdoom.com/psxmaps/d41d2-m.htm"},
  {42, "The Factory", "https://www.classicdoom.com/psxmaps/d42d2-m.htm"},
  {43, "The Inmost Dens", "https://www.classicdoom.com/psxmaps/d43d2-m.htm"},
  {44, "Suburbs", "https://www.classicdoom.com/psxmaps/d44d2-m.htm"},
  {45, "Tenements", "https://www.classicdoom.com/psxmaps/d45d2-m.htm"},
  {46, "The Courtyard", "https://www.classicdoom.com/psxmaps/d46d2-m.htm"},
  {47, "The Citadel", "https://www.classicdoom.com/psxmaps/d47d2-m.htm"},
  {48, "Nirvana", "https://www.classicdoom.com/psxmaps/d48d2-m.htm"},
  {49, "The Catacombs", "https://www.classicdoom.com/psxmaps/d49d2-m.htm"},
  {50, "Barrels of Fun", "https://www.classicdoom.com/psxmaps/d50d2-m.htm"},
  {51, "Bloodfalls", "https://www.classicdoom.com/psxmaps/d51d2-m.htm"},
  {52, "The Abandoned Mines", "https://www.classicdoom.com/psxmaps/d52d2-m.htm"},
  {53, "Monster Condo", "https://www.classicdoom.com/psxmaps/d53d2-m.htm"},
  {54, "Redemption Denied", "https://www.classicdoom.com/psxmaps/d54d2-m.htm"},
  {55, "Fortress of Mystery", "https://www.classicdoom.com/psxmaps/d55ud-m.htm"},
  {56, "The Military Base", "https://www.classicdoom.com/psxmaps/d56ud-m.htm"},
  {57, "The Marshes", "https://www.classicdoom.com/psxmaps/d57ud-m.htm"},
  {58, "The Mansion", "https://www.classicdoom.com/psxmaps/d58d2-m.htm"},
  {59, "Club Doom", "https://www.classicdoom.com/psxmaps/d59d2-m.htm"},
}};
inline const MapReference* mapReference(int number) noexcept
{
  return number >= 1 && number <= static_cast<int>(doomMapReferences.size())
    ? &doomMapReferences[static_cast<std::size_t>(number - 1)] : nullptr;
}
}
