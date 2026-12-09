#include "b2d/assets/asset_pipeline.hpp"

#include "b2d/math/scalar.hpp"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

namespace b2d {

namespace {

struct Reader {
  const std::uint8_t* data = nullptr;
  std::size_t size = 0;
  std::size_t cursor = 0;

  [[nodiscard]] bool has(std::size_t count) const noexcept { return cursor + count <= size; }
  [[nodiscard]] std::uint8_t u8() { return has(1) ? data[cursor++] : 0u; }
  [[nodiscard]] std::uint16_t u16be() {
    if (!has(2)) return 0;
    const std::uint16_t value = static_cast<std::uint16_t>((data[cursor] << 8u) | data[cursor + 1]);
    cursor += 2;
    return value;
  }
  [[nodiscard]] std::uint32_t u32be() {
    if (!has(4)) return 0;
    const std::uint32_t value = (static_cast<std::uint32_t>(data[cursor]) << 24u) |
                                (static_cast<std::uint32_t>(data[cursor + 1]) << 16u) |
                                (static_cast<std::uint32_t>(data[cursor + 2]) << 8u) | data[cursor + 3];
    cursor += 4;
    return value;
  }
  [[nodiscard]] std::uint16_t u16le() {
    if (!has(2)) return 0;
    const std::uint16_t value = static_cast<std::uint16_t>(data[cursor] | (data[cursor + 1] << 8u));
    cursor += 2;
    return value;
  }
  [[nodiscard]] std::uint32_t u32le() {
    if (!has(4)) return 0;
    const std::uint32_t value = static_cast<std::uint32_t>(data[cursor]) |
                                (static_cast<std::uint32_t>(data[cursor + 1]) << 8u) |
                                (static_cast<std::uint32_t>(data[cursor + 2]) << 16u) |
                                (static_cast<std::uint32_t>(data[cursor + 3]) << 24u);
    cursor += 4;
    return value;
  }
};

std::uint32_t inflate(std::vector<std::uint8_t>& output, const std::uint8_t* input, std::size_t length, std::size_t expected) {
  struct BitReader {
    const std::uint8_t* data;
    std::size_t size;
    std::size_t bit = 0;
    [[nodiscard]] bool read(int count, std::uint32_t& value) {
      value = 0;
      for (int index = 0; index < count; ++index) {
        const std::size_t byteIndex = (bit + static_cast<std::size_t>(index)) >> 3u;
        if (byteIndex >= size) return false;
        const std::uint32_t bitValue = (data[byteIndex] >> ((bit + static_cast<std::size_t>(index)) & 7u)) & 1u;
        value |= bitValue << static_cast<std::uint32_t>(index);
      }
      bit += static_cast<std::size_t>(count);
      return true;
    }
  };

  struct Huffman {
    std::vector<int> counts;
    std::vector<int> symbols;

    [[nodiscard]] bool build(const std::vector<int>& lengths) {
      counts.assign(16, 0);
      for (const int length : lengths) {
        if (length < 0 || length > 15) return false;
        if (length > 0) ++counts[static_cast<std::size_t>(length)];
      }
      if (counts[0] == static_cast<int>(lengths.size())) return true;
      int left = 1;
      for (int length = 1; length < 16; ++length) {
        left <<= 1;
        left -= counts[static_cast<std::size_t>(length)];
        if (left < 0) return false;
      }
      std::vector<int> offsets(16, 0);
      for (int length = 1; length < 15; ++length) {
        offsets[static_cast<std::size_t>(length) + 1] = offsets[static_cast<std::size_t>(length)] + counts[static_cast<std::size_t>(length)];
      }
      symbols.assign(lengths.size(), 0);
      for (std::size_t index = 0; index < lengths.size(); ++index) {
        if (lengths[index] == 0) continue;
        symbols[static_cast<std::size_t>(offsets[static_cast<std::size_t>(lengths[index])]++)] = static_cast<int>(index);
      }
      return true;
    }

    [[nodiscard]] int decode(BitReader& reader) const {
      int code = 0;
      int first = 0;
      int index = 0;
      for (int length = 1; length < 16; ++length) {
        std::uint32_t bit = 0;
        if (!reader.read(1, bit)) return -1;
        code |= static_cast<int>(bit);
        const int count = counts[static_cast<std::size_t>(length)];
        if (code - first < count) return symbols[static_cast<std::size_t>(index + (code - first))];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
      }
      return -1;
    }
  };

  static const int lengthBase[29] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                     31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const int lengthExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const int distanceBase[30] = {1,    2,    3,    4,    5,    7,     9,     13,    17,   25,
                                       33,   49,   65,   97,   129,  193,   257,   385,   513,  769,
                                       1025, 1537, 2049, 3073, 4097, 6145,  8193,  12289, 16385, 24577};
  static const int distanceExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

  BitReader reader{input, length};
  output.clear();
  output.reserve(expected);
  bool final = false;
  while (!final) {
    std::uint32_t header = 0;
    if (!reader.read(1, header)) return 1;
    final = header != 0;
    std::uint32_t type = 0;
    if (!reader.read(2, type)) return 1;
    if (type == 0) {
      reader.bit = (reader.bit + 7u) & ~static_cast<std::size_t>(7u);
      const std::size_t byteIndex = reader.bit >> 3u;
      if (byteIndex + 4 > length) return 1;
      const std::uint16_t blockLength = static_cast<std::uint16_t>(input[byteIndex] | (input[byteIndex + 1] << 8u));
      reader.bit = (byteIndex + 4) * 8u;
      const std::size_t start = reader.bit >> 3u;
      if (start + blockLength > length) return 1;
      output.insert(output.end(), input + start, input + start + blockLength);
      reader.bit += static_cast<std::size_t>(blockLength) * 8u;
      continue;
    }
    Huffman lengthCode;
    Huffman distanceCode;
    if (type == 1) {
      std::vector<int> lengths(288, 8);
      for (int index = 144; index < 256; ++index) lengths[static_cast<std::size_t>(index)] = 9;
      for (int index = 256; index < 280; ++index) lengths[static_cast<std::size_t>(index)] = 7;
      std::vector<int> distances(30, 5);
      if (!lengthCode.build(lengths) || !distanceCode.build(distances)) return 1;
    } else if (type == 2) {
      std::uint32_t literalCount = 0;
      std::uint32_t distanceCount = 0;
      std::uint32_t codeCount = 0;
      if (!reader.read(5, literalCount) || !reader.read(5, distanceCount) || !reader.read(4, codeCount)) return 1;
      const std::uint32_t total = literalCount + 256u;
      const std::uint32_t distanceTotal = distanceCount + 1u;
      const std::uint32_t codeTotal = codeCount + 4u;
      static const int order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      std::vector<int> codeLengths(19, 0);
      for (std::uint32_t index = 0; index < codeTotal; ++index) {
        std::uint32_t value = 0;
        if (!reader.read(3, value)) return 1;
        codeLengths[static_cast<std::size_t>(order[index])] = static_cast<int>(value);
      }
      Huffman codeCode;
      if (!codeCode.build(codeLengths)) return 1;
      std::vector<int> lengths;
      lengths.reserve(total + distanceTotal);
      while (lengths.size() < total + distanceTotal) {
        const int symbol = codeCode.decode(reader);
        if (symbol < 0) return 1;
        if (symbol < 16) {
          lengths.push_back(symbol);
          continue;
        }
        int repeat = 0;
        int value = 0;
        if (symbol == 16) {
          if (lengths.empty()) return 1;
          value = lengths.back();
          std::uint32_t extra = 0;
          if (!reader.read(2, extra)) return 1;
          repeat = 3 + static_cast<int>(extra);
        } else if (symbol == 17) {
          std::uint32_t extra = 0;
          if (!reader.read(3, extra)) return 1;
          repeat = 3 + static_cast<int>(extra);
        } else {
          std::uint32_t extra = 0;
          if (!reader.read(7, extra)) return 1;
          repeat = 11 + static_cast<int>(extra);
        }
        lengths.insert(lengths.end(), static_cast<std::size_t>(repeat), value);
      }
      std::vector<int> literalLengths(lengths.begin(), lengths.begin() + static_cast<std::ptrdiff_t>(total));
      std::vector<int> distanceLengths(lengths.begin() + static_cast<std::ptrdiff_t>(total), lengths.end());
      if (!lengthCode.build(literalLengths) || !distanceCode.build(distanceLengths)) return 1;
    } else {
      return 1;
    }
    while (true) {
      const int symbol = lengthCode.decode(reader);
      if (symbol < 0) return 1;
      if (symbol == 256) break;
      if (symbol < 256) {
        output.push_back(static_cast<std::uint8_t>(symbol));
        continue;
      }
      const int lengthIndex = symbol - 257;
      if (lengthIndex < 0 || lengthIndex >= 29) return 1;
      std::uint32_t extra = 0;
      if (lengthExtra[lengthIndex] > 0 && !reader.read(lengthExtra[lengthIndex], extra)) return 1;
      const int copyLength = lengthBase[lengthIndex] + static_cast<int>(extra);
      const int distanceSymbol = distanceCode.decode(reader);
      if (distanceSymbol < 0 || distanceSymbol >= 30) return 1;
      std::uint32_t distanceExtraBits = 0;
      if (distanceExtra[distanceSymbol] > 0 && !reader.read(distanceExtra[distanceSymbol], distanceExtraBits)) return 1;
      const std::size_t distance = static_cast<std::size_t>(distanceBase[distanceSymbol] + static_cast<int>(distanceExtraBits));
      if (distance == 0 || distance > output.size()) return 1;
      const std::size_t start = output.size() - distance;
      for (int index = 0; index < copyLength; ++index) output.push_back(output[start + static_cast<std::size_t>(index)]);
    }
  }
  return 0;
}

std::uint8_t paeth(int a, int b, int c) {
  const int p = a + b - c;
  const int pa = std::abs(p - a);
  const int pb = std::abs(p - b);
  const int pc = std::abs(p - c);
  if (pa <= pb && pa <= pc) return static_cast<std::uint8_t>(a);
  if (pb <= pc) return static_cast<std::uint8_t>(b);
  return static_cast<std::uint8_t>(c);
}

std::uint32_t crcTable(std::uint32_t value) {
  for (int index = 0; index < 8; ++index) {
    value = (value & 1u) != 0u ? 0xedb88320u ^ (value >> 1u) : value >> 1u;
  }
  return value;
}

std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
  static std::uint32_t table[256];
  static bool ready = false;
  if (!ready) {
    for (std::uint32_t index = 0; index < 256; ++index) table[index] = crcTable(index);
    ready = true;
  }
  std::uint32_t crc = 0xffffffffu;
  for (std::size_t index = 0; index < size; ++index) {
    crc = table[(crc ^ data[index]) & 0xffu] ^ (crc >> 8u);
  }
  return crc ^ 0xffffffffu;
}

void writeU32be(std::vector<std::uint8_t>& out, std::uint32_t value) {
  out.push_back(static_cast<std::uint8_t>((value >> 24u) & 0xffu));
  out.push_back(static_cast<std::uint8_t>((value >> 16u) & 0xffu));
  out.push_back(static_cast<std::uint8_t>((value >> 8u) & 0xffu));
  out.push_back(static_cast<std::uint8_t>(value & 0xffu));
}

}

std::vector<AssetDescriptor> AssetBundle::toDescriptors() const {
  std::vector<AssetDescriptor> out;
  out.reserve(entries.size());
  for (const BundleEntry& entry : entries) {
    AssetDescriptor descriptor;
    descriptor.id = entry.id;
    descriptor.url = entry.url;
    descriptor.type = entry.type;
    descriptor.dependencies = entry.dependsOn;
    descriptor.frameData = entry.atlas.empty() ? entry.frame : entry.atlas + ":" + entry.frame;
    out.push_back(std::move(descriptor));
  }
  return out;
}

std::vector<std::string> AssetBundle::groupIds(const std::string& group) const {
  std::vector<std::string> out;
  for (const BundleEntry& entry : entries) {
    if (entry.group == group) out.push_back(entry.id);
  }
  return out;
}

ImageData ImageCodec::solid(int width, int height, const Color& color) {
  ImageData image;
  image.width = maxOf(width, 0);
  image.height = maxOf(height, 0);
  image.channels = 4;
  image.pixels.assign(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height), Color::packRgba(color));
  return image;
}

ImageData ImageCodec::checkerboard(int width, int height, int cell, const Color& a, const Color& b) {
  ImageData image = solid(width, height, a);
  const int size = maxOf(cell, 1);
  for (int y = 0; y < image.height; ++y) {
    for (int x = 0; x < image.width; ++x) {
      if (((x / size) + (y / size)) % 2 == 0) continue;
      image.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(x)] = Color::packRgba(b);
    }
  }
  return image;
}

ImageData ImageCodec::decode(const std::vector<std::uint8_t>& bytes) {
  if (bytes.size() > 8 && bytes[0] == 0x89 && bytes[1] == 'P' && bytes[2] == 'N' && bytes[3] == 'G') return decodePng(bytes);
  if (bytes.size() > 2 && bytes[0] == 'B' && bytes[1] == 'M') return decodeBmp(bytes);
  if (bytes.size() > 2 && bytes[0] == 'P' && (bytes[1] == '5' || bytes[1] == '6' || bytes[1] == '3')) return decodePpm(bytes);
  if (bytes.size() > 18 && (bytes[2] == 2 || bytes[2] == 3 || bytes[2] == 10 || bytes[2] == 11)) return decodeTga(bytes);
  return ImageData{};
}

ImageData ImageCodec::decodePng(const std::vector<std::uint8_t>& bytes) {
  ImageData image;
  Reader reader{bytes.data(), bytes.size(), 8};
  int width = 0;
  int height = 0;
  int bitDepth = 0;
  int colorType = 0;
  std::vector<std::uint8_t> compressed;
  while (reader.has(8)) {
    const std::uint32_t length = reader.u32be();
    const std::size_t typeStart = reader.cursor;
    if (!reader.has(4 + length + 4)) break;
    reader.cursor += 4;
    const std::uint8_t* payload = bytes.data() + reader.cursor;
    if (std::memcmp(bytes.data() + typeStart, "IHDR", 4) == 0 && length >= 13) {
      Reader header{payload, length, 0};
      width = static_cast<int>(header.u32be());
      height = static_cast<int>(header.u32be());
      bitDepth = header.u8();
      colorType = header.u8();
    } else if (std::memcmp(bytes.data() + typeStart, "IDAT", 4) == 0) {
      compressed.insert(compressed.end(), payload, payload + length);
    } else if (std::memcmp(bytes.data() + typeStart, "IEND", 4) == 0) {
      break;
    }
    reader.cursor += length + 4;
  }
  if (width <= 0 || height <= 0 || bitDepth != 8) return ImageData{};
  int channels = 0;
  switch (colorType) {
    case 0: channels = 1; break;
    case 2: channels = 3; break;
    case 3: channels = 1; break;
    case 4: channels = 2; break;
    case 6: channels = 4; break;
    default: return ImageData{};
  }
  const std::size_t stride = static_cast<std::size_t>(width) * static_cast<std::size_t>(channels);
  std::vector<std::uint8_t> raw;
  if (inflate(raw, compressed.data(), compressed.size(), (stride + 1) * static_cast<std::size_t>(height)) != 0) return ImageData{};
  if (raw.size() < (stride + 1) * static_cast<std::size_t>(height)) return ImageData{};
  std::vector<std::uint8_t> previous(stride, 0);
  std::vector<std::uint8_t> current(stride, 0);
  image.width = width;
  image.height = height;
  image.channels = channels;
  image.pixels.resize(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
  for (int y = 0; y < height; ++y) {
    const std::size_t offset = static_cast<std::size_t>(y) * (stride + 1);
    const int filter = raw[offset];
    std::memcpy(current.data(), raw.data() + offset + 1, stride);
    for (std::size_t index = 0; index < stride; ++index) {
      const int left = index >= static_cast<std::size_t>(channels) ? current[index - static_cast<std::size_t>(channels)] : 0;
      const int up = previous[index];
      const int upLeft = index >= static_cast<std::size_t>(channels) ? previous[index - static_cast<std::size_t>(channels)] : 0;
      int value = current[index];
      switch (filter) {
        case 1: value += left; break;
        case 2: value += up; break;
        case 3: value += (left + up) / 2; break;
        case 4: value += paeth(left, up, upLeft); break;
        default: break;
      }
      current[index] = static_cast<std::uint8_t>(value & 0xff);
    }
    for (int x = 0; x < width; ++x) {
      const std::size_t base = static_cast<std::size_t>(x) * static_cast<std::size_t>(channels);
      std::uint8_t r = 0;
      std::uint8_t g = 0;
      std::uint8_t b = 0;
      std::uint8_t a = 255;
      if (channels == 1) {
        r = g = b = current[base];
      } else if (channels == 2) {
        r = g = b = current[base];
        a = current[base + 1];
      } else if (channels == 3) {
        r = current[base];
        g = current[base + 1];
        b = current[base + 2];
      } else {
        r = current[base];
        g = current[base + 1];
        b = current[base + 2];
        a = current[base + 3];
      }
      image.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] =
          Color::packRgba(Color::fromBytes(r, g, b, a));
    }
    previous.swap(current);
  }
  return image;
}

ImageData ImageCodec::decodePpm(const std::vector<std::uint8_t>& bytes) {
  Reader reader{bytes.data(), bytes.size(), 0};
  auto token = [&reader]() {
    std::string out;
    while (reader.has(1)) {
      const char character = static_cast<char>(reader.u8());
      if (character == '#') {
        while (reader.has(1) && reader.u8() != '\n') {
        }
        continue;
      }
      if (character == ' ' || character == '\n' || character == '\r' || character == '\t') {
        if (!out.empty()) break;
        continue;
      }
      out.push_back(character);
    }
    return out;
  };
  const std::string magic = token();
  const int width = std::atoi(token().c_str());
  const int height = std::atoi(token().c_str());
  token();
  if (width <= 0 || height <= 0) return ImageData{};
  const bool binary = magic == "P6" || magic == "P5";
  const int channels = magic == "P5" ? 1 : 3;
  ImageData image = solid(width, height, Color::black());
  image.channels = channels;
  if (binary) {
    while (reader.has(1) && (reader.data[reader.cursor] == ' ' || reader.data[reader.cursor] == '\n' ||
                             reader.data[reader.cursor] == '\r' || reader.data[reader.cursor] == '\t')) {
      ++reader.cursor;
    }
    for (int index = 0; index < width * height; ++index) {
      if (!reader.has(static_cast<std::size_t>(channels))) break;
      const std::uint8_t r = reader.u8();
      const std::uint8_t g = channels == 1 ? r : reader.u8();
      const std::uint8_t b = channels == 1 ? r : reader.u8();
      image.pixels[static_cast<std::size_t>(index)] = Color::packRgba(Color::fromBytes(r, g, b));
    }
  } else {
    for (int index = 0; index < width * height; ++index) {
      const int r = std::atoi(token().c_str());
      const int g = channels == 1 ? r : std::atoi(token().c_str());
      const int b = channels == 1 ? r : std::atoi(token().c_str());
      image.pixels[static_cast<std::size_t>(index)] =
          Color::packRgba(Color::fromBytes(static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b)));
    }
  }
  return image;
}

ImageData ImageCodec::decodeBmp(const std::vector<std::uint8_t>& bytes) {
  Reader reader{bytes.data(), bytes.size(), 10};
  (void)reader.u32le();
  const std::uint32_t offset = reader.u32le();
  reader.cursor = 14;
  const std::uint32_t headerSize = reader.u32le();
  if (headerSize < 12) return ImageData{};
  int width = static_cast<int>(reader.u32le());
  int height = static_cast<int>(reader.u32le());
  (void)reader.u16le();
  const std::uint16_t bits = reader.u16le();
  if (headerSize >= 40) {
    const std::uint32_t compression = reader.u32le();
    if (compression != 0 && compression != 3) return ImageData{};
  }
  const bool topDown = height < 0;
  height = std::abs(height);
  if (width <= 0 || height <= 0 || bits < 24) return ImageData{};
  const int bytesPerPixel = bits / 8;
  const std::size_t rowSize = (static_cast<std::size_t>(width) * static_cast<std::size_t>(bytesPerPixel) + 3u) & ~static_cast<std::size_t>(3u);
  ImageData image = solid(width, height, Color::black());
  image.channels = 4;
  for (int y = 0; y < height; ++y) {
    const std::size_t rowStart = offset + static_cast<std::size_t>(topDown ? y : height - 1 - y) * rowSize;
    for (int x = 0; x < width; ++x) {
      const std::size_t pixel = rowStart + static_cast<std::size_t>(x) * static_cast<std::size_t>(bytesPerPixel);
      if (pixel + 2 >= bytes.size()) return ImageData{};
      const std::uint8_t b = bytes[pixel];
      const std::uint8_t g = bytes[pixel + 1];
      const std::uint8_t r = bytes[pixel + 2];
      const std::uint8_t a = bytesPerPixel == 4 ? bytes[pixel + 3] : 255;
      image.pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] =
          Color::packRgba(Color::fromBytes(r, g, b, a));
    }
  }
  return image;
}

ImageData ImageCodec::decodeTga(const std::vector<std::uint8_t>& bytes) {
  if (bytes.size() < 18) return ImageData{};
  const int idLength = bytes[0];
  const int colorMapType = bytes[1];
  const int imageType = bytes[2];
  if (colorMapType != 0 || (imageType != 2 && imageType != 3 && imageType != 10 && imageType != 11)) return ImageData{};
  const int width = bytes[12] | (bytes[13] << 8);
  const int height = bytes[14] | (bytes[15] << 8);
  const int depth = bytes[16];
  if (width <= 0 || height <= 0 || (depth != 24 && depth != 32)) return ImageData{};
  const int bytesPerPixel = depth / 8;
  const std::size_t total = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
  std::vector<std::uint8_t> pixels;
  pixels.reserve(total * static_cast<std::size_t>(bytesPerPixel));
  std::size_t cursor = 18 + static_cast<std::size_t>(idLength);
  while (pixels.size() < total * static_cast<std::size_t>(bytesPerPixel) && cursor < bytes.size()) {
    if (imageType == 10) {
      const std::uint8_t header = bytes[cursor++];
      const int count = (header & 0x7fu) + 1;
      if ((header & 0x80u) != 0u) {
        if (cursor + static_cast<std::size_t>(bytesPerPixel) > bytes.size()) break;
        for (int index = 0; index < count; ++index) {
          pixels.insert(pixels.end(), bytes.begin() + static_cast<std::ptrdiff_t>(cursor),
                        bytes.begin() + static_cast<std::ptrdiff_t>(cursor) + bytesPerPixel);
        }
        cursor += static_cast<std::size_t>(bytesPerPixel);
      } else {
        const std::size_t block = static_cast<std::size_t>(count) * static_cast<std::size_t>(bytesPerPixel);
        if (cursor + block > bytes.size()) break;
        pixels.insert(pixels.end(), bytes.begin() + static_cast<std::ptrdiff_t>(cursor), bytes.begin() + static_cast<std::ptrdiff_t>(cursor + block));
        cursor += block;
      }
    } else {
      if (cursor + static_cast<std::size_t>(bytesPerPixel) > bytes.size()) break;
      pixels.insert(pixels.end(), bytes.begin() + static_cast<std::ptrdiff_t>(cursor),
                    bytes.begin() + static_cast<std::ptrdiff_t>(cursor) + bytesPerPixel);
      cursor += static_cast<std::size_t>(bytesPerPixel);
    }
  }
  if (pixels.size() < total * static_cast<std::size_t>(bytesPerPixel)) return ImageData{};
  ImageData image = solid(width, height, Color::black());
  image.channels = 4;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const std::size_t source = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)) *
                                 static_cast<std::size_t>(bytesPerPixel);
      const std::uint8_t b = pixels[source];
      const std::uint8_t g = pixels[source + 1];
      const std::uint8_t r = pixels[source + 2];
      const std::uint8_t a = bytesPerPixel == 4 ? pixels[source + 3] : 255;
      image.pixels[static_cast<std::size_t>(height - 1 - y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] =
          Color::packRgba(Color::fromBytes(r, g, b, a));
    }
  }
  return image;
}

bool AssetPipeline::read(const std::string& url, std::vector<std::uint8_t>& out) const {
  if (reader_) return reader_(resolve(url), out);
  std::ifstream stream(resolve(url), std::ios::binary);
  if (!stream) return false;
  out.assign(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
  return !out.empty();
}

std::string AssetPipeline::resolve(const std::string& url) const {
  if (root_.empty()) return url;
  if (url.empty()) return root_;
  if (url.front() == '/') return root_ + url;
  return root_ + "/" + url;
}

const BundleEntry* AssetPipeline::findEntry(const std::string& id) const {
  for (const BundleEntry& entry : bundle_.entries) {
    if (entry.id == id) return &entry;
  }
  return nullptr;
}

bool AssetPipeline::loadBundle(const std::string& manifestText) {
  bundle_ = AssetBundle{};
  std::string currentGroup;
  std::size_t cursor = 0;
  while (cursor < manifestText.size()) {
    const std::size_t lineEnd = manifestText.find('\n', cursor);
    std::string line = manifestText.substr(cursor, lineEnd == std::string::npos ? std::string::npos : lineEnd - cursor);
    cursor = lineEnd == std::string::npos ? manifestText.size() : lineEnd + 1;
    const std::size_t comment = line.find('#');
    if (comment != std::string::npos) line.resize(comment);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t')) line.pop_back();
    std::size_t start = 0;
    while (start < line.size() && (line[start] == ' ' || line[start] == '\t')) ++start;
    line.erase(0, start);
    if (line.empty()) continue;
    if (line.front() == '[') {
      const std::size_t close = line.find(']');
      if (close == std::string::npos) continue;
      const std::string section = line.substr(1, close - 1);
      if (section == "bundle") {
        bundle_.name = "bundle";
        bundle_.version.clear();
        continue;
      }
      currentGroup = section;
      continue;
    }
    if (currentGroup.empty()) continue;
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos) continue;
    BundleEntry entry;
    entry.id = line.substr(0, equals);
    entry.url = line.substr(equals + 1);
    while (!entry.id.empty() && entry.id.back() == ' ') entry.id.pop_back();
    while (!entry.url.empty() && entry.url.front() == ' ') entry.url.erase(0, 1);
    if (entry.id.empty() || entry.url.empty()) continue;
    entry.group = currentGroup;
    entry.type = AssetManager::inferType(entry.url);
    const std::size_t colon = entry.url.find(':');
    if (colon != std::string::npos && entry.url.find('.') == std::string::npos) {
      entry.atlas = entry.url.substr(0, colon);
      entry.frame = entry.url.substr(colon + 1);
      entry.url = entry.atlas;
      entry.type = AssetType::Atlas;
    }
    bundle_.entries.push_back(std::move(entry));
  }
  return !bundle_.entries.empty();
}

bool AssetPipeline::loadBundleFile(const std::string& path) {
  std::vector<std::uint8_t> bytes;
  if (!read(path, bytes)) return false;
  return loadBundle(std::string(bytes.begin(), bytes.end()));
}

bool AssetPipeline::loadEntry(const BundleEntry& entry) {
  std::vector<std::uint8_t> bytes;
  if (!read(entry.url, bytes)) return false;
  if (manager_ != nullptr && !manager_->has(entry.id)) {
    AssetDescriptor descriptor;
    descriptor.id = entry.id;
    descriptor.url = entry.url;
    descriptor.type = entry.type;
    manager_->registerAsset(descriptor);
  }
  images_.erase(entry.id);
  if (entry.type == AssetType::Image || entry.type == AssetType::Atlas) {
    ImageData image = ImageCodec::decode(bytes);
    if (!image.valid()) return false;
    images_[entry.id] = StoredImage{image, static_cast<std::uint64_t>(bytes.size())};
    if (sink_) sink_(entry.id, image);
  }
  if (manager_ != nullptr) return manager_->loadFromMemory(entry.id, std::move(bytes));
  return true;
}

std::size_t AssetPipeline::loadGroup(const std::string& group) {
  std::size_t loaded = 0;
  for (const BundleEntry& entry : bundle_.entries) {
    if (entry.group != group) continue;
    if (loadEntry(entry)) ++loaded;
  }
  return loaded;
}

std::size_t AssetPipeline::loadAll() {
  std::size_t loaded = 0;
  for (const BundleEntry& entry : bundle_.entries) {
    if (loadEntry(entry)) ++loaded;
  }
  return loaded;
}

bool AssetPipeline::reload(const std::string& id) {
  const BundleEntry* entry = findEntry(id);
  if (entry == nullptr) return false;
  return loadEntry(*entry);
}

std::size_t AssetPipeline::reloadChanged() {
  if (!hotReload_) return 0;
  std::size_t reloaded = 0;
  for (const BundleEntry& entry : bundle_.entries) {
    std::vector<std::uint8_t> bytes;
    if (!read(entry.url, bytes)) continue;
    const auto iterator = images_.find(entry.id);
    if (iterator != images_.end() && iterator->second.stamp == static_cast<std::uint64_t>(bytes.size())) continue;
    if (loadEntry(entry)) ++reloaded;
  }
  return reloaded;
}

const ImageData* AssetPipeline::image(const std::string& id) const {
  const auto iterator = images_.find(id);
  return iterator == images_.end() ? nullptr : &iterator->second.data;
}

void AssetPipeline::clear() {
  bundle_ = AssetBundle{};
  images_.clear();
}

}
