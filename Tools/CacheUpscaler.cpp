#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace
{
constexpr std::uint32_t sourceRate = 11'025;
constexpr std::uint32_t targetRate = 44'100;
constexpr int scale = 4;
constexpr int radius = 32;
constexpr double pi = 3.1415926535897932384626433832795;

std::uint16_t readU16(std::istream& input)
{
  std::array<unsigned char, 2> bytes {};
  input.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
  if (!input)
    throw std::runtime_error("Unexpected end of WAV file");
  return static_cast<std::uint16_t>(bytes[0] | (bytes[1] << 8));
}

std::uint32_t readU32(std::istream& input)
{
  std::array<unsigned char, 4> bytes {};
  input.read(reinterpret_cast<char*>(bytes.data()), bytes.size());
  if (!input)
    throw std::runtime_error("Unexpected end of WAV file");
  return static_cast<std::uint32_t>(bytes[0] | (bytes[1] << 8)
    | (bytes[2] << 16) | (bytes[3] << 24));
}

void writeU16(std::ostream& output, std::uint16_t value)
{
  const std::array<char, 2> bytes {
    static_cast<char>(value & 0xff), static_cast<char>((value >> 8) & 0xff)};
  output.write(bytes.data(), bytes.size());
}

void writeU32(std::ostream& output, std::uint32_t value)
{
  const std::array<char, 4> bytes {
    static_cast<char>(value & 0xff), static_cast<char>((value >> 8) & 0xff),
    static_cast<char>((value >> 16) & 0xff), static_cast<char>((value >> 24) & 0xff)};
  output.write(bytes.data(), bytes.size());
}

std::vector<std::int16_t> readPcm16Mono(const fs::path& path)
{
  std::ifstream input(path, std::ios::binary);
  if (!input)
    throw std::runtime_error("Cannot open source WAV: " + path.string());

  std::array<char, 4> id {};
  input.read(id.data(), id.size());
  if (std::string(id.data(), id.size()) != "RIFF")
    throw std::runtime_error("Source is not RIFF: " + path.string());
  (void) readU32(input);
  input.read(id.data(), id.size());
  if (std::string(id.data(), id.size()) != "WAVE")
    throw std::runtime_error("Source is not WAVE: " + path.string());

  std::uint16_t format = 0;
  std::uint16_t channels = 0;
  std::uint32_t rate = 0;
  std::uint16_t bits = 0;
  std::vector<char> pcm;
  while (input && pcm.empty())
  {
    input.read(id.data(), id.size());
    if (!input)
      break;
    const auto size = readU32(input);
    const auto chunk = std::string(id.data(), id.size());
    if (chunk == "fmt ")
    {
      if (size < 16)
        throw std::runtime_error("Invalid fmt chunk: " + path.string());
      format = readU16(input);
      channels = readU16(input);
      rate = readU32(input);
      (void) readU32(input);
      (void) readU16(input);
      bits = readU16(input);
      input.seekg(static_cast<std::streamoff>(size - 16), std::ios::cur);
    }
    else if (chunk == "data")
    {
      pcm.resize(size);
      input.read(pcm.data(), static_cast<std::streamsize>(pcm.size()));
    }
    else
      input.seekg(static_cast<std::streamoff>(size), std::ios::cur);
    if ((size & 1U) != 0)
      input.seekg(1, std::ios::cur);
  }

  if (format != 1 || channels != 1 || rate != sourceRate || bits != 16
      || pcm.empty() || (pcm.size() & 1U) != 0)
    throw std::runtime_error("Expected mono PCM16 at 11025 Hz: " + path.string());

  std::vector<std::int16_t> samples(pcm.size() / 2);
  for (std::size_t i = 0; i < samples.size(); ++i)
  {
    const auto lo = static_cast<unsigned char>(pcm[i * 2]);
    const auto hi = static_cast<unsigned char>(pcm[i * 2 + 1]);
    samples[i] = static_cast<std::int16_t>(lo | (hi << 8));
  }
  return samples;
}

double sinc(double x)
{
  if (std::abs(x) < 1.0e-12)
    return 1.0;
  const auto angle = pi * x;
  return std::sin(angle) / angle;
}

double blackman(double distance)
{
  const auto normalised = std::abs(distance) / static_cast<double>(radius);
  if (normalised >= 1.0)
    return 0.0;
  return 0.42 + 0.5 * std::cos(pi * normalised)
    + 0.08 * std::cos(2.0 * pi * normalised);
}

std::vector<std::int32_t> upsample(const std::vector<std::int16_t>& input)
{
  std::vector<std::int32_t> output(input.size() * scale);
  for (std::size_t frame = 0; frame < output.size(); ++frame)
  {
    const auto position = static_cast<double>(frame) / scale;
    const auto centre = static_cast<std::int64_t>(std::floor(position));
    double weighted = 0.0;
    double weightSum = 0.0;
    for (auto tap = centre - radius + 1; tap <= centre + radius; ++tap)
    {
      const auto distance = position - static_cast<double>(tap);
      const auto weight = sinc(distance) * blackman(distance);
      const auto sourceIndex = static_cast<std::size_t>(std::clamp<std::int64_t>(
        tap, 0, static_cast<std::int64_t>(input.size() - 1)));
      weighted += static_cast<double>(input[sourceIndex]) * weight;
      weightSum += weight;
    }
    const auto value = weightSum != 0.0 ? weighted / weightSum : 0.0;
    output[frame] = static_cast<std::int32_t>(std::clamp(
      std::llround(value * 256.0), -8'388'608LL, 8'388'607LL));
  }
  return output;
}

void writePcm24Mono(const fs::path& path, const std::vector<std::int32_t>& samples)
{
  const auto dataBytes64 = samples.size() * 3ULL;
  if (dataBytes64 > 0xfffffff0ULL)
    throw std::runtime_error("Derived WAV is too large: " + path.string());
  const auto dataBytes = static_cast<std::uint32_t>(dataBytes64);
  std::ofstream output(path, std::ios::binary | std::ios::trunc);
  if (!output)
    throw std::runtime_error("Cannot create derived WAV: " + path.string());
  output.write("RIFF", 4);
  writeU32(output, 36U + dataBytes);
  output.write("WAVEfmt ", 8);
  writeU32(output, 16);
  writeU16(output, 1);
  writeU16(output, 1);
  writeU32(output, targetRate);
  writeU32(output, targetRate * 3);
  writeU16(output, 3);
  writeU16(output, 24);
  output.write("data", 4);
  writeU32(output, dataBytes);
  for (const auto value : samples)
  {
    const auto unsignedValue = static_cast<std::uint32_t>(value);
    const std::array<char, 3> bytes {
      static_cast<char>(unsignedValue & 0xff),
      static_cast<char>((unsignedValue >> 8) & 0xff),
      static_cast<char>((unsignedValue >> 16) & 0xff)};
    output.write(bytes.data(), bytes.size());
  }
  if (!output)
    throw std::runtime_error("Failed while writing derived WAV: " + path.string());
}

void convertDirectory(const fs::path& source, const fs::path& destination)
{
  if (!fs::is_directory(source))
    throw std::runtime_error("Source patch directory is missing: " + source.string());
  fs::create_directories(destination);
  for (int patch = 0; patch < 122; ++patch)
  {
    std::array<char, 32> name {};
    std::snprintf(name.data(), name.size(), "Patch %03d.wav", patch);
    const auto inputPath = source / name.data();
    const auto outputPath = destination / name.data();
    writePcm24Mono(outputPath, upsample(readPcm16Mono(inputPath)));
    std::cout << "Derived " << name.data() << '\n';
  }
}
} // namespace

int main(int argc, char** argv)
{
  try
  {
    if (argc != 3)
    {
      std::cerr << "Usage: RedCorridorCacheUpscaler <source-patches> <destination-patches>\n";
      return 2;
    }
    convertDirectory(fs::absolute(argv[1]), fs::absolute(argv[2]));
    return 0;
  }
  catch (const std::exception& error)
  {
    std::cerr << "Cache upscaler failed: " << error.what() << '\n';
    return 1;
  }
}
