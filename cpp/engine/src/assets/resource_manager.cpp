#include "b2d/assets/resource_manager.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>

namespace b2d {

namespace {

[[nodiscard]] std::string folderOf(const std::string& path) {
  const std::size_t slash = path.find_last_of("/\\");
  return slash == std::string::npos ? std::string{} : path.substr(0, slash);
}

[[nodiscard]] std::string nameOf(const std::string& path) {
  const std::size_t slash = path.find_last_of("/\\");
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

[[nodiscard]] std::size_t utf8Next(const std::string& text, std::size_t index, int& codepoint) {
  const unsigned char lead = static_cast<unsigned char>(text[index]);
  if (lead < 0x80) {
    codepoint = static_cast<int>(lead);
    return index + 1;
  }
  int extra = 0;
  if ((lead & 0xE0) == 0xC0) {
    codepoint = lead & 0x1F;
    extra = 1;
  } else if ((lead & 0xF0) == 0xE0) {
    codepoint = lead & 0x0F;
    extra = 2;
  } else if ((lead & 0xF8) == 0xF0) {
    codepoint = lead & 0x07;
    extra = 3;
  } else {
    codepoint = 0xFFFD;
    return index + 1;
  }
  for (int offset = 1; offset <= extra; ++offset) {
    if (index + static_cast<std::size_t>(offset) >= text.size()) return text.size();
    const unsigned char continuation = static_cast<unsigned char>(text[index + static_cast<std::size_t>(offset)]);
    if ((continuation & 0xC0) != 0x80) return index + 1;
    codepoint = (codepoint << 6) | (continuation & 0x3F);
  }
  return index + static_cast<std::size_t>(extra) + 1;
}

[[nodiscard]] int nextPowerOfTwo(int value) {
  int result = 1;
  while (result < value) result <<= 1;
  return result;
}

}

Color TextureResource::sample(int x, int y) const {
  if (!valid()) return Color::transparent();
  const int clampedX = x < 0 ? 0 : (x > width - 1 ? width - 1 : x);
  const int clampedY = y < 0 ? 0 : (y > height - 1 ? height - 1 : y);
  const std::uint32_t pixel = pixels[static_cast<std::size_t>(clampedY) * static_cast<std::size_t>(width) +
                                    static_cast<std::size_t>(clampedX)];
  const Scalar a = static_cast<Scalar>((pixel >> 24) & 0xFF) / Scalar{255};
  const Scalar r = static_cast<Scalar>((pixel >> 16) & 0xFF) / Scalar{255};
  const Scalar g = static_cast<Scalar>((pixel >> 8) & 0xFF) / Scalar{255};
  const Scalar b = static_cast<Scalar>(pixel & 0xFF) / Scalar{255};
  return Color{r, g, b, a};
}

Color TextureResource::sampleBilinear(Scalar u, Scalar v) const {
  if (!valid()) return Color::transparent();
  const Scalar px = clamp01(u) * static_cast<Scalar>(width - 1);
  const Scalar py = clamp01(v) * static_cast<Scalar>(height - 1);
  const int x0 = static_cast<int>(px);
  const int y0 = static_cast<int>(py);
  const int x1 = minOf(x0 + 1, width - 1);
  const int y1 = minOf(y0 + 1, height - 1);
  const Scalar fx = px - static_cast<Scalar>(x0);
  const Scalar fy = py - static_cast<Scalar>(y0);
  const Color c00 = sample(x0, y0);
  const Color c10 = sample(x1, y0);
  const Color c01 = sample(x0, y1);
  const Color c11 = sample(x1, y1);
  const auto blend = [fx, fy](Scalar a, Scalar b, Scalar c, Scalar d) {
    return lerp(lerp(a, b, fx), lerp(c, d, fx), fy);
  };
  return Color{blend(c00.r, c10.r, c01.r, c11.r), blend(c00.g, c10.g, c01.g, c11.g), blend(c00.b, c10.b, c01.b, c11.b),
               blend(c00.a, c10.a, c01.a, c11.a)};
}

double TextureResource::compressionRatio() const {
  if (rawBytes == 0) return 0.0;
  const std::size_t current = compressed ? compressedBytes : rawBytes;
  return static_cast<double>(current) / static_cast<double>(rawBytes);
}

bool TextureResource::compress(CompressionMode mode) {
  if (!valid() || compressed) return false;
  rawBytes = pixels.size() * sizeof(std::uint32_t);
  switch (mode) {
    case CompressionMode::None:
      compressedBytes = rawBytes;
      compressed = false;
      return false;
    case CompressionMode::Rle: {
      std::vector<std::uint32_t> encoded;
      encoded.reserve(pixels.size());
      std::size_t index = 0;
      while (index < pixels.size()) {
        const std::uint32_t value = pixels[index];
        std::size_t run = 1;
        while (index + run < pixels.size() && pixels[index + run] == value && run < 255) ++run;
        encoded.push_back(value);
        encoded.push_back(static_cast<std::uint32_t>(run));
        index += run;
      }
      compressedBytes = encoded.size() * sizeof(std::uint32_t);
      break;
    }
    case CompressionMode::Deflate: {
      std::size_t estimate = 0;
      std::size_t index = 0;
      while (index < pixels.size()) {
        const std::uint32_t value = pixels[index];
        std::size_t run = 1;
        while (index + run < pixels.size() && pixels[index + run] == value) ++run;
        estimate += run > 2 ? sizeof(std::uint32_t) * 2 : run * sizeof(std::uint32_t);
        index += run;
      }
      compressedBytes = estimate;
      break;
    }
    case CompressionMode::Quality: {
      std::vector<std::uint16_t> quantized;
      quantized.reserve(pixels.size() * 2);
      for (std::uint32_t pixel : pixels) {
        const std::uint32_t r = (pixel >> 16) & 0xFF;
        const std::uint32_t g = (pixel >> 8) & 0xFF;
        const std::uint32_t b = pixel & 0xFF;
        const std::uint32_t a = (pixel >> 24) & 0xFF;
        quantized.push_back(static_cast<std::uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
        quantized.push_back(static_cast<std::uint16_t>(a >> 3));
      }
      compressedBytes = quantized.size() * sizeof(std::uint16_t);
      break;
    }
  }
  compression = mode;
  compressed = true;
  return true;
}

bool TextureResource::decompress() {
  if (!compressed) return false;
  compressed = false;
  return true;
}

float SoundResource::sampleAt(double time) const {
  if (samples.empty() || sampleRate <= 0) return 0.0f;
  const double durationSeconds = duration > 0.0 ? duration : static_cast<double>(samples.size()) / (sampleRate * channels);
  double position = time;
  if (loopable && durationSeconds > 0.0) {
    position = std::fmod(position, durationSeconds);
    if (position < 0.0) position += durationSeconds;
  }
  const std::size_t frame = static_cast<std::size_t>(position * sampleRate);
  const std::size_t index = frame * static_cast<std::size_t>(channels);
  return index < samples.size() ? samples[index] : 0.0f;
}

const GlyphInfo* FontResource::glyph(int codepoint) const {
  const auto found = glyphs.find(codepoint);
  return found == glyphs.end() ? nullptr : &found->second;
}

int FontResource::measure(const std::string& text) const {
  int total = 0;
  for (char character : text) {
    const GlyphInfo* info = glyph(static_cast<unsigned char>(character));
    total += info == nullptr ? size / 2 : info->advance;
  }
  return total;
}

int FontResource::measureUtf8(const std::string& text) const {
  int total = 0;
  std::size_t index = 0;
  while (index < text.size()) {
    int codepoint = 0;
    index = utf8Next(text, index, codepoint);
    const GlyphInfo* info = glyph(codepoint);
    total += info == nullptr ? size / 2 : info->advance;
  }
  return total;
}

int FontResource::lineCount(const std::string& text) const {
  int lines = 1;
  for (char character : text) {
    if (character == '\n') ++lines;
  }
  return lines;
}

double AnimationResource::duration() const {
  double total = 0.0;
  for (const AnimationFrameResource& frame : frames) total += static_cast<double>(frame.duration);
  return total;
}

int AnimationResource::frameAt(double time) const {
  if (frames.empty()) return -1;
  const double total = duration();
  if (total <= 0.0) return 0;
  double position = time;
  if (loop) {
    position = std::fmod(position, total);
    if (position < 0.0) position += total;
  } else if (position >= total) {
    return static_cast<int>(frames.size()) - 1;
  }
  double accumulated = 0.0;
  for (std::size_t index = 0; index < frames.size(); ++index) {
    accumulated += static_cast<double>(frames[index].duration);
    if (position < accumulated) return static_cast<int>(index);
  }
  return static_cast<int>(frames.size()) - 1;
}

std::vector<std::string> AnimationResource::eventsAt(double from, double to) const {
  std::vector<std::string> result;
  for (const auto& entry : events) {
    for (int frame : entry.second) {
      if (frame < 0 || frame >= static_cast<int>(frames.size())) continue;
      double start = 0.0;
      for (int index = 0; index < frame; ++index) start += static_cast<double>(frames[static_cast<std::size_t>(index)].duration);
      const double end = start + static_cast<double>(frames[static_cast<std::size_t>(frame)].duration);
      if (end >= from && start <= to) {
        result.push_back(entry.first);
        break;
      }
    }
  }
  return result;
}

void AssetCache::touch(ResourceHandle handle, std::size_t bytes) {
  ++clock_;
  Entry& entry = entries_[handle];
  if (entry.bytes == 0) {
    used_ += bytes;
    entry.bytes = bytes;
  }
  entry.used = clock_;
  if (capacity_ == 0) return;
  while (used_ > capacity_ && !entries_.empty()) {
    ResourceHandle victim;
    if (!evict(victim)) break;
  }
}

bool AssetCache::evict(ResourceHandle& out) {
  if (entries_.empty()) return false;
  auto victim = entries_.begin();
  for (auto entry = entries_.begin(); entry != entries_.end(); ++entry) {
    if (entry->second.used < victim->second.used) victim = entry;
  }
  out = victim->first;
  used_ = used_ > victim->second.bytes ? used_ - victim->second.bytes : 0;
  entries_.erase(victim);
  ++evictions_;
  if (onEvict_) onEvict_(out);
  return true;
}

void AssetCache::release(ResourceHandle handle) {
  const auto found = entries_.find(handle);
  if (found == entries_.end()) return;
  used_ = used_ > found->second.bytes ? used_ - found->second.bytes : 0;
  entries_.erase(found);
}

void AssetCache::clear() {
  entries_.clear();
  used_ = 0;
}

bool AssetCache::contains(ResourceHandle handle) const { return entries_.find(handle) != entries_.end(); }

ResourceHandle ResourceManager::allocate(const std::string& id, ResourceKind kind) {
  if (id.empty()) return {};
  std::uint32_t index = 0;
  if (!free_.empty()) {
    index = *free_.begin();
    free_.erase(free_.begin());
  } else {
    slots_.push_back(Slot{});
    index = static_cast<std::uint32_t>(slots_.size() - 1);
  }
  Slot& entry = slots_[index];
  entry.id = id;
  entry.kind = kind;
  entry.refCount = 1;
  entry.bytes = 0;
  entry.texture.reset();
  entry.sound.reset();
  entry.font.reset();
  entry.animation.reset();
  byId_[id] = index;
  return ResourceHandle::make(index + 1, entry.generation);
}

ResourceManager::Slot* ResourceManager::slot(ResourceHandle handle) {
  if (!handle.valid()) return nullptr;
  const std::size_t index = static_cast<std::size_t>(handle.id - 1);
  if (index >= slots_.size()) return nullptr;
  Slot& entry = slots_[index];
  if (entry.generation != handle.generation || entry.id.empty()) return nullptr;
  return &entry;
}

const ResourceManager::Slot* ResourceManager::slot(ResourceHandle handle) const {
  if (!handle.valid()) return nullptr;
  const std::size_t index = static_cast<std::size_t>(handle.id - 1);
  if (index >= slots_.size()) return nullptr;
  const Slot& entry = slots_[index];
  if (entry.generation != handle.generation || entry.id.empty()) return nullptr;
  return &entry;
}

void ResourceManager::storeImport(const std::string& id, const std::string& path, ResourceKind kind, std::size_t bytes, bool ok,
                                  const std::string& error) {
  if (id.empty()) return;
  AssetImportRecord record;
  record.id = id;
  record.path = path;
  record.kind = kind;
  record.bytes = bytes;
  record.imported = ok;
  record.error = error;
  record.stamp = stampProvider_ != nullptr ? stampProvider_(path) : 0;
  const auto found = importIndex_.find(id);
  if (found == importIndex_.end()) {
    importIndex_[id] = imports_.size();
    imports_.push_back(record);
  } else {
    imports_[found->second] = record;
  }
}

ResourceHandle ResourceManager::importTexture(const std::string& id, const ImageData& image, const ImportSettings& settings) {
  if (!image.valid()) {
    storeImport(id, {}, ResourceKind::Texture, 0, false, "invalid image");
    return {};
  }
  const ResourceHandle handle = allocate(id, ResourceKind::Texture);
  if (!handle.valid()) return {};
  Slot& entry = slots_[static_cast<std::size_t>(handle.id - 1)];
  entry.texture = std::make_unique<TextureResource>();
  entry.texture->id = id;
  entry.texture->width = image.width;
  entry.texture->height = image.height;
  entry.texture->pixels = image.pixels;
  entry.texture->rawBytes = image.pixels.size() * sizeof(std::uint32_t);
  entry.texture->compressedBytes = entry.texture->rawBytes;
  entry.texture->mipLevels = settings.generateMipmaps ? 1 + static_cast<int>(std::floor(std::log2(static_cast<double>(nextPowerOfTwo(
                                                      maxOf(image.width, image.height))))))
                                                      : 1;
  if (settings.compression != CompressionMode::None) entry.texture->compress(settings.compression);
  entry.bytes = entry.texture->memoryUsage();
  cache_.touch(handle, entry.bytes);
  storeImport(id, {}, ResourceKind::Texture, entry.bytes, true);
  refreshStats();
  return handle;
}

ResourceHandle ResourceManager::importTextureFile(const std::string& id, const std::string& path) {
  std::vector<std::uint8_t> bytes;
  if (reader_ == nullptr || !reader_(path, bytes)) {
    storeImport(id, path, ResourceKind::Texture, 0, false, "read failed");
    return {};
  }
  const ImageData image = ImageCodec::decode(bytes);
  ResourceHandle handle = importTexture(id, image);
  if (!handle.valid()) {
    storeImport(id, path, ResourceKind::Texture, 0, false, "decode failed");
    return handle;
  }
  storeImport(id, path, ResourceKind::Texture, bytes.size(), true);
  return handle;
}

ResourceHandle ResourceManager::importSound(const std::string& id, const SoundResource& sound) {
  if (!sound.valid()) {
    storeImport(id, sound.path, ResourceKind::Audio, 0, false, "empty sound");
    return {};
  }
  const ResourceHandle handle = allocate(id, ResourceKind::Audio);
  if (!handle.valid()) return {};
  Slot& entry = slots_[static_cast<std::size_t>(handle.id - 1)];
  entry.sound = std::make_unique<SoundResource>(sound);
  entry.sound->id = id;
  if (entry.sound->duration <= 0.0 && entry.sound->sampleRate > 0 && entry.sound->channels > 0) {
    entry.sound->duration = static_cast<double>(entry.sound->samples.size()) /
                            (static_cast<double>(entry.sound->sampleRate) * static_cast<double>(entry.sound->channels));
  }
  entry.bytes = entry.sound->memoryUsage();
  cache_.touch(handle, entry.bytes);
  storeImport(id, sound.path, ResourceKind::Audio, entry.bytes, true);
  refreshStats();
  return handle;
}

SoundResource ResourceManager::loadWav(const std::vector<std::uint8_t>& bytes) {
  SoundResource sound;
  if (bytes.size() < 44) return sound;
  const bool riff = bytes[0] == 'R' && bytes[1] == 'I' && bytes[2] == 'F' && bytes[3] == 'F';
  if (riff) {
    std::uint16_t channels = 1;
    std::uint32_t rate = 44100;
    std::uint16_t bits = 16;
    std::size_t dataOffset = 0;
    std::size_t dataSize = 0;
    std::size_t cursor = 12;
    while (cursor + 8 <= bytes.size()) {
      const std::uint32_t chunkSize = static_cast<std::uint32_t>(bytes[cursor + 4]) |
                                      (static_cast<std::uint32_t>(bytes[cursor + 5]) << 8) |
                                      (static_cast<std::uint32_t>(bytes[cursor + 6]) << 16) |
                                      (static_cast<std::uint32_t>(bytes[cursor + 7]) << 24);
      const bool isFmt = bytes[cursor] == 'f' && bytes[cursor + 1] == 'm' && bytes[cursor + 2] == 't';
      const bool isData = bytes[cursor] == 'd' && bytes[cursor + 1] == 'a' && bytes[cursor + 2] == 't';
      if (isFmt && cursor + 24 <= bytes.size()) {
        channels = static_cast<std::uint16_t>(bytes[cursor + 10] | (bytes[cursor + 11] << 8));
        rate = static_cast<std::uint32_t>(bytes[cursor + 12]) | (static_cast<std::uint32_t>(bytes[cursor + 13]) << 8) |
               (static_cast<std::uint32_t>(bytes[cursor + 14]) << 16) |
               (static_cast<std::uint32_t>(bytes[cursor + 15]) << 24);
        bits = static_cast<std::uint16_t>(bytes[cursor + 22] | (bytes[cursor + 23] << 8));
      } else if (isData) {
        dataOffset = cursor + 8;
        dataSize = minOf<std::size_t>(chunkSize, bytes.size() - dataOffset);
        break;
      }
      cursor += 8 + chunkSize + (chunkSize & 1);
    }
    if (dataOffset != 0 && dataSize > 0) {
      sound.channels = channels == 0 ? 1 : static_cast<int>(channels);
      sound.sampleRate = static_cast<int>(rate == 0 ? 44100 : rate);
      const int bytesPerSample = bits / 8;
      if (bytesPerSample == 2) {
        const std::size_t count = dataSize / 2;
        sound.samples.resize(count);
        for (std::size_t index = 0; index < count; ++index) {
          const std::int16_t value = static_cast<std::int16_t>(bytes[dataOffset + index * 2] |
                                                               (bytes[dataOffset + index * 2 + 1] << 8));
          sound.samples[index] = static_cast<float>(value) / 32768.0f;
        }
      } else if (bytesPerSample == 1) {
        sound.samples.resize(dataSize);
        for (std::size_t index = 0; index < dataSize; ++index) {
          sound.samples[index] = (static_cast<float>(bytes[dataOffset + index]) - 128.0f) / 128.0f;
        }
      }
    }
  }
  return sound;
}

ResourceHandle ResourceManager::importSoundFile(const std::string& id, const std::string& path) {
  std::vector<std::uint8_t> bytes;
  if (reader_ == nullptr || !reader_(path, bytes)) {
    storeImport(id, path, ResourceKind::Audio, 0, false, "read failed");
    return {};
  }
  SoundResource sound = loadWav(bytes);
  sound.path = path;
  const ResourceHandle handle = importSound(id, sound);
  if (handle.valid()) storeImport(id, path, ResourceKind::Audio, bytes.size(), true);
  return handle;
}

ResourceHandle ResourceManager::importFont(const std::string& id, const FontResource& font) {
  const ResourceHandle handle = allocate(id, ResourceKind::Font);
  if (!handle.valid()) return {};
  Slot& entry = slots_[static_cast<std::size_t>(handle.id - 1)];
  entry.font = std::make_unique<FontResource>(font);
  entry.font->id = id;
  entry.bytes = sizeof(FontResource) + font.glyphs.size() * sizeof(GlyphInfo);
  cache_.touch(handle, entry.bytes);
  storeImport(id, {}, ResourceKind::Font, entry.bytes, true);
  refreshStats();
  return handle;
}

ResourceHandle ResourceManager::importAnimation(const std::string& id, const AnimationResource& animation) {
  const ResourceHandle handle = allocate(id, ResourceKind::Animation);
  if (!handle.valid()) return {};
  Slot& entry = slots_[static_cast<std::size_t>(handle.id - 1)];
  entry.animation = std::make_unique<AnimationResource>(animation);
  entry.animation->id = id;
  entry.bytes = sizeof(AnimationResource) + animation.frames.size() * sizeof(AnimationFrameResource);
  cache_.touch(handle, entry.bytes);
  storeImport(id, {}, ResourceKind::Animation, entry.bytes, true);
  refreshStats();
  return handle;
}

ResourceHandle ResourceManager::importAnimationStrip(const std::string& id, const std::string& textureId, int frameWidth,
                                                     int frameHeight, int frameCount, Scalar frameDuration) {
  AnimationResource animation;
  animation.id = id;
  animation.textureId = textureId;
  if (frameWidth <= 0 || frameHeight <= 0 || frameCount <= 0) {
    storeImport(id, {}, ResourceKind::Animation, 0, false, "invalid strip");
    return {};
  }
  animation.frames.reserve(static_cast<std::size_t>(frameCount));
  for (int index = 0; index < frameCount; ++index) {
    AnimationFrameResource frame;
    frame.textureId = textureId;
    frame.source = Rect{static_cast<Scalar>(index * frameWidth), Scalar{0}, static_cast<Scalar>(frameWidth),
                        static_cast<Scalar>(frameHeight)};
    frame.duration = frameDuration;
    animation.frames.push_back(frame);
  }
  return importAnimation(id, animation);
}

TextureResource* ResourceManager::texture(ResourceHandle handle) {
  Slot* entry = slot(handle);
  if (entry == nullptr || entry->kind != ResourceKind::Texture) return nullptr;
  cache_.touch(handle, entry->bytes);
  return entry->texture.get();
}

SoundResource* ResourceManager::sound(ResourceHandle handle) {
  Slot* entry = slot(handle);
  if (entry == nullptr || entry->kind != ResourceKind::Audio) return nullptr;
  cache_.touch(handle, entry->bytes);
  return entry->sound.get();
}

FontResource* ResourceManager::font(ResourceHandle handle) {
  Slot* entry = slot(handle);
  if (entry == nullptr || entry->kind != ResourceKind::Font) return nullptr;
  cache_.touch(handle, entry->bytes);
  return entry->font.get();
}

AnimationResource* ResourceManager::animation(ResourceHandle handle) {
  Slot* entry = slot(handle);
  if (entry == nullptr || entry->kind != ResourceKind::Animation) return nullptr;
  cache_.touch(handle, entry->bytes);
  return entry->animation.get();
}

const TextureResource* ResourceManager::texture(ResourceHandle handle) const {
  const Slot* entry = slot(handle);
  return entry == nullptr || entry->kind != ResourceKind::Texture ? nullptr : entry->texture.get();
}

const SoundResource* ResourceManager::sound(ResourceHandle handle) const {
  const Slot* entry = slot(handle);
  return entry == nullptr || entry->kind != ResourceKind::Audio ? nullptr : entry->sound.get();
}

const FontResource* ResourceManager::font(ResourceHandle handle) const {
  const Slot* entry = slot(handle);
  return entry == nullptr || entry->kind != ResourceKind::Font ? nullptr : entry->font.get();
}

const AnimationResource* ResourceManager::animation(ResourceHandle handle) const {
  const Slot* entry = slot(handle);
  return entry == nullptr || entry->kind != ResourceKind::Animation ? nullptr : entry->animation.get();
}

ResourceHandle ResourceManager::find(const std::string& id) const {
  const auto found = byId_.find(id);
  if (found == byId_.end()) return {};
  const Slot& entry = slots_[found->second];
  return ResourceHandle::make(found->second + 1, entry.generation);
}

ResourceKind ResourceManager::kindOf(ResourceHandle handle) const {
  const Slot* entry = slot(handle);
  return entry == nullptr ? ResourceKind::Unknown : entry->kind;
}

std::string ResourceManager::idOf(ResourceHandle handle) const {
  const Slot* entry = slot(handle);
  return entry == nullptr ? std::string{} : entry->id;
}

bool ResourceManager::alive(ResourceHandle handle) const { return slot(handle) != nullptr; }

bool ResourceManager::release(ResourceHandle handle) {
  Slot* entry = slot(handle);
  if (entry == nullptr) return false;
  if (entry->refCount > 1) {
    --entry->refCount;
    return true;
  }
  cache_.release(handle);
  entry->refCount = 0;
  entry->id.clear();
  entry->kind = ResourceKind::Unknown;
  entry->texture.reset();
  entry->sound.reset();
  entry->font.reset();
  entry->animation.reset();
  entry->bytes = 0;
  ++entry->generation;
  const std::size_t index = static_cast<std::size_t>(handle.id - 1);
  byId_.erase(std::string{});
  for (auto iterator = byId_.begin(); iterator != byId_.end();) {
    if (iterator->second == index) {
      iterator = byId_.erase(iterator);
    } else {
      ++iterator;
    }
  }
  free_.insert(static_cast<std::uint32_t>(index));
  refreshStats();
  return true;
}

void ResourceManager::unloadUnused() {
  for (std::size_t index = 0; index < slots_.size(); ++index) {
    Slot& entry = slots_[index];
    if (entry.id.empty() || entry.refCount > 1) continue;
    const ResourceHandle handle = ResourceHandle::make(static_cast<std::uint32_t>(index + 1), entry.generation);
    cache_.release(handle);
    entry.id.clear();
    entry.kind = ResourceKind::Unknown;
    entry.texture.reset();
    entry.sound.reset();
    entry.font.reset();
    entry.animation.reset();
    entry.bytes = 0;
    ++entry.generation;
    free_.insert(static_cast<std::uint32_t>(index));
  }
  byId_.clear();
  refreshStats();
}

void ResourceManager::collectGarbage() {
  std::unordered_map<std::string, std::uint32_t> rebuilt;
  for (std::size_t index = 0; index < slots_.size(); ++index) {
    if (!slots_[index].id.empty()) rebuilt[slots_[index].id] = static_cast<std::uint32_t>(index);
  }
  byId_ = std::move(rebuilt);
  refreshStats();
}

void ResourceManager::clear() {
  slots_.clear();
  byId_.clear();
  free_.clear();
  cache_.clear();
  imports_.clear();
  importIndex_.clear();
  dirty_.clear();
  stats_ = ResourceStats{};
}

void ResourceManager::markDirty(ResourceHandle handle) { dirty_.insert(idOf(handle)); }

std::size_t ResourceManager::pollChanges() {
  if (!hotReload_ || stampProvider_ == nullptr) return 0;
  if (!stampBaseline_) {
    for (AssetImportRecord& record : imports_) {
      if (record.path.empty() || !record.imported) continue;
      record.stamp = stampProvider_(record.path);
    }
    stampBaseline_ = true;
    return 0;
  }
  std::vector<std::string> changed;
  changed.reserve(imports_.size());
  for (const AssetImportRecord& record : imports_) {
    if (record.path.empty() || !record.imported) continue;
    const std::uint64_t stamp = stampProvider_(record.path);
    if (stamp == 0 || stamp == record.stamp) continue;
    changed.push_back(record.id);
  }
  std::size_t reloaded = 0;
  for (const std::string& id : changed) {
    const auto found = importIndex_.find(id);
    if (found != importIndex_.end()) imports_[found->second].stamp = stampProvider_(imports_[found->second].path);
    if (reload(id)) ++reloaded;
  }
  return reloaded;
}

bool ResourceManager::reload(const std::string& id) {
  const auto found = importIndex_.find(id);
  if (found == importIndex_.end()) return false;
  AssetImportRecord& record = imports_[found->second];
  if (record.path.empty()) return false;
  std::vector<std::uint8_t> bytes;
  if (reader_ == nullptr || !reader_(record.path, bytes)) {
    record.error = "read failed";
    return false;
  }
  const std::size_t slotIndex = found->second;
  if (slotIndex >= slots_.size() || slots_[slotIndex].id != id) return false;
  Slot& entry = slots_[slotIndex];
  const ResourceHandle handle = ResourceHandle::make(static_cast<std::uint32_t>(slotIndex + 1), entry.generation);
  if (record.kind == ResourceKind::Texture) {
    const ImageData image = ImageCodec::decode(bytes);
    if (!image.valid()) {
      record.error = "decode failed";
      return false;
    }
    entry.texture->width = image.width;
    entry.texture->height = image.height;
    entry.texture->pixels = image.pixels;
    entry.texture->rawBytes = image.pixels.size() * sizeof(std::uint32_t);
    entry.texture->compressed = false;
    entry.bytes = entry.texture->rawBytes;
    entry.generation += 1;
  } else if (record.kind == ResourceKind::Audio) {
    SoundResource replacement = loadWav(bytes);
    replacement.path = record.path;
    if (!replacement.valid()) {
      record.error = "audio reload failed";
      return false;
    }
    entry.sound->samples = std::move(replacement.samples);
    entry.sound->sampleRate = replacement.sampleRate;
    entry.sound->channels = replacement.channels;
    entry.sound->duration = replacement.duration;
    entry.bytes = entry.sound->memoryUsage();
    entry.generation += 1;
  }
  record.imported = true;
  record.bytes = bytes.size();
  record.error.clear();
  if (stampProvider_ != nullptr) record.stamp = stampProvider_(record.path);
  ++stats_.reloads;
  cache_.touch(handle, entry.bytes);
  if (onReload_ != nullptr) onReload_(handle, id);
  return true;
}

const AssetImportRecord* ResourceManager::importRecord(const std::string& id) const {
  const auto found = importIndex_.find(id);
  return found == importIndex_.end() ? nullptr : &imports_[found->second];
}

std::vector<AssetBrowserEntry> ResourceManager::browser(const std::string& folder) const {
  std::vector<AssetBrowserEntry> result;
  for (const AssetImportRecord& record : imports_) {
    const std::string parent = folderOf(record.path);
    if (!folder.empty() && parent != folder) continue;
    AssetBrowserEntry entry;
    entry.id = record.id;
    entry.name = record.path.empty() ? record.id : nameOf(record.path);
    entry.folder = parent;
    entry.kind = record.kind;
    entry.bytes = record.bytes;
    entry.loaded = byId_.find(record.id) != byId_.end();
    entry.dirty = dirty_.find(record.id) != dirty_.end();
    result.push_back(entry);
  }
  std::sort(result.begin(), result.end(), [](const AssetBrowserEntry& left, const AssetBrowserEntry& right) {
    return left.name < right.name;
  });
  return result;
}

std::vector<std::string> ResourceManager::folders() const {
  std::vector<std::string> result;
  for (const AssetImportRecord& record : imports_) {
    const std::string parent = folderOf(record.path);
    if (parent.empty()) continue;
    if (std::find(result.begin(), result.end(), parent) == result.end()) result.push_back(parent);
  }
  std::sort(result.begin(), result.end());
  return result;
}

void ResourceManager::rescan() {
  if (stampProvider_ == nullptr) return;
  for (AssetImportRecord& record : imports_) {
    if (record.path.empty() || !record.imported) continue;
    const std::uint64_t stamp = stampProvider_(record.path);
    if (stamp != record.stamp) dirty_.insert(record.id);
  }
}

void ResourceManager::refreshStats() {
  ResourceStats stats;
  for (const Slot& entry : slots_) {
    if (entry.id.empty()) continue;
    ++stats.live;
    stats.memoryBytes += entry.bytes;
    switch (entry.kind) {
      case ResourceKind::Texture:
        ++stats.textures;
        if (entry.texture != nullptr && entry.texture->compressed) ++stats.compressed;
        break;
      case ResourceKind::Audio: ++stats.sounds; break;
      case ResourceKind::Font: ++stats.fonts; break;
      case ResourceKind::Animation: ++stats.animations; break;
      default: break;
    }
  }
  stats.handles = stats.live;
  stats.evicted = cache_.evictions();
  stats.reloads = stats_.reloads;
  stats.peakBytes = maxOf(stats_.peakBytes, stats.memoryBytes);
  stats_ = stats;
}

}
