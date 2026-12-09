#pragma once

#include "b2d/assets/asset_pipeline.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace b2d {

enum class ResourceKind : std::uint8_t { Unknown = 0, Texture = 1, Audio = 2, Font = 3, Animation = 4, Script = 5, Data = 6 };

enum class TextureFormat : std::uint8_t { Rgba8 = 0, Rgb8 = 1, Bgra8 = 2, R8 = 3, Rgba16F = 4 };

enum class CompressionMode : std::uint8_t { None = 0, Rle = 1, Deflate = 2, Quality = 3 };

struct ResourceHandle {
  std::uint32_t id = 0;
  std::uint32_t generation = 0;

  [[nodiscard]] bool valid() const noexcept { return id != 0; }
  [[nodiscard]] static ResourceHandle make(std::uint32_t id, std::uint32_t generation) noexcept { return ResourceHandle{id, generation}; }
  friend bool operator==(const ResourceHandle& left, const ResourceHandle& right) noexcept {
    return left.id == right.id && left.generation == right.generation;
  }
  friend bool operator!=(const ResourceHandle& left, const ResourceHandle& right) noexcept { return !(left == right); }
};

struct ResourceHandleHash {
  std::size_t operator()(const ResourceHandle& handle) const noexcept {
    return (static_cast<std::size_t>(handle.id) << 16) ^ static_cast<std::size_t>(handle.generation);
  }
};

struct TextureResource {
  std::string id;
  int width = 0;
  int height = 0;
  int mipLevels = 1;
  TextureFormat format = TextureFormat::Rgba8;
  CompressionMode compression = CompressionMode::None;
  std::vector<std::uint32_t> pixels;
  std::size_t compressedBytes = 0;
  std::size_t rawBytes = 0;
  bool compressed = false;

  [[nodiscard]] bool valid() const noexcept { return width > 0 && height > 0 && !pixels.empty(); }
  [[nodiscard]] std::size_t memoryUsage() const noexcept { return compressed ? compressedBytes : rawBytes; }
  [[nodiscard]] Color sample(int x, int y) const;
  [[nodiscard]] Color sampleBilinear(Scalar u, Scalar v) const;
  [[nodiscard]] double compressionRatio() const;
  bool compress(CompressionMode mode);
  bool decompress();
};

struct SoundResource {
  std::string id;
  std::string path;
  int sampleRate = 44100;
  int channels = 2;
  double duration = 0.0;
  std::vector<float> samples;
  bool streaming = false;
  bool loopable = false;

  [[nodiscard]] bool valid() const noexcept { return !samples.empty(); }
  [[nodiscard]] std::size_t memoryUsage() const noexcept { return samples.size() * sizeof(float); }
  [[nodiscard]] float sampleAt(double time) const;
};

struct GlyphInfo {
  int codepoint = 0;
  int width = 0;
  int height = 0;
  int advance = 0;
  int bearingX = 0;
  int bearingY = 0;
  int atlasX = 0;
  int atlasY = 0;
};

struct FontResource {
  std::string id;
  std::string family;
  int size = 16;
  int lineHeight = 19;
  int ascent = 13;
  int descent = 4;
  std::unordered_map<int, GlyphInfo> glyphs;
  std::string atlasId;
  bool isBitmap = false;

  [[nodiscard]] bool valid() const noexcept { return !glyphs.empty(); }
  [[nodiscard]] const GlyphInfo* glyph(int codepoint) const;
  [[nodiscard]] int measure(const std::string& text) const;
  [[nodiscard]] int measureUtf8(const std::string& text) const;
  [[nodiscard]] int lineCount(const std::string& text) const;
};

struct AnimationFrameResource {
  std::string textureId;
  Rect source{};
  Scalar duration = Scalar{0.1f};
  Vec2 pivot{0.5f, 0.5f};
};

struct AnimationResource {
  std::string id;
  std::string textureId;
  std::vector<AnimationFrameResource> frames;
  bool loop = true;
  Scalar speed = Scalar{1};
  std::unordered_map<std::string, std::vector<int>> events;

  [[nodiscard]] bool valid() const noexcept { return !frames.empty(); }
  [[nodiscard]] double duration() const;
  [[nodiscard]] int frameAt(double time) const;
  [[nodiscard]] std::vector<std::string> eventsAt(double from, double to) const;
};

struct ResourceStats {
  std::size_t handles = 0;
  std::size_t live = 0;
  std::size_t textures = 0;
  std::size_t sounds = 0;
  std::size_t fonts = 0;
  std::size_t animations = 0;
  std::size_t compressed = 0;
  std::size_t memoryBytes = 0;
  std::size_t peakBytes = 0;
  std::size_t evicted = 0;
  std::size_t reloads = 0;
};

struct ImportSettings {
  CompressionMode compression = CompressionMode::None;
  bool generateMipmaps = true;
  bool streaming = false;
  bool premultiplyAlpha = false;
  int maxSize = 4096;
  Scalar pixelsPerUnit = Scalar{100};
};

struct AssetImportRecord {
  std::string id;
  std::string path;
  ResourceKind kind = ResourceKind::Unknown;
  ImportSettings settings{};
  std::uint64_t stamp = 0;
  std::size_t bytes = 0;
  bool imported = false;
  std::string error;
};

struct AssetBrowserEntry {
  std::string id;
  std::string name;
  std::string folder;
  ResourceKind kind = ResourceKind::Unknown;
  std::size_t bytes = 0;
  bool loaded = false;
  bool dirty = false;
};

class AssetCache {
 public:
  void setCapacity(std::size_t bytes) noexcept { capacity_ = bytes; }
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  [[nodiscard]] std::size_t used() const noexcept { return used_; }
  void touch(ResourceHandle handle, std::size_t bytes);
  bool evict(ResourceHandle& out);
  void release(ResourceHandle handle);
  void clear();
  [[nodiscard]] bool contains(ResourceHandle handle) const;
  [[nodiscard]] std::size_t count() const noexcept { return entries_.size(); }
  [[nodiscard]] std::size_t evictions() const noexcept { return evictions_; }
  void setOnEvict(std::function<void(ResourceHandle)> handler) { onEvict_ = std::move(handler); }

 private:
  struct Entry {
    std::size_t bytes = 0;
    std::uint64_t used = 0;
  };

  std::unordered_map<ResourceHandle, Entry, ResourceHandleHash> entries_;
  std::size_t capacity_ = 64u * 1024u * 1024u;
  std::size_t used_ = 0;
  std::size_t evictions_ = 0;
  std::uint64_t clock_ = 0;
  std::function<void(ResourceHandle)> onEvict_;
};

class ResourceManager {
 public:
  ResourceManager() = default;
  ResourceManager(const ResourceManager&) = delete;
  ResourceManager& operator=(const ResourceManager&) = delete;

  void setCacheCapacity(std::size_t bytes) { cache_.setCapacity(bytes); }
  [[nodiscard]] AssetCache& cache() noexcept { return cache_; }
  [[nodiscard]] const AssetCache& cache() const noexcept { return cache_; }

  ResourceHandle importTexture(const std::string& id, const ImageData& image, const ImportSettings& settings = {});
  ResourceHandle importTextureFile(const std::string& id, const std::string& path);
  ResourceHandle importSound(const std::string& id, const SoundResource& sound);
  ResourceHandle importSoundFile(const std::string& id, const std::string& path);
  ResourceHandle importFont(const std::string& id, const FontResource& font);
  ResourceHandle importAnimation(const std::string& id, const AnimationResource& animation);
  ResourceHandle importAnimationStrip(const std::string& id, const std::string& textureId, int frameWidth, int frameHeight,
                                      int frameCount, Scalar frameDuration);

  [[nodiscard]] TextureResource* texture(ResourceHandle handle);
  [[nodiscard]] SoundResource* sound(ResourceHandle handle);
  [[nodiscard]] FontResource* font(ResourceHandle handle);
  [[nodiscard]] AnimationResource* animation(ResourceHandle handle);
  [[nodiscard]] const TextureResource* texture(ResourceHandle handle) const;
  [[nodiscard]] const SoundResource* sound(ResourceHandle handle) const;
  [[nodiscard]] const FontResource* font(ResourceHandle handle) const;
  [[nodiscard]] const AnimationResource* animation(ResourceHandle handle) const;

  [[nodiscard]] ResourceHandle find(const std::string& id) const;
  [[nodiscard]] ResourceKind kindOf(ResourceHandle handle) const;
  [[nodiscard]] std::string idOf(ResourceHandle handle) const;
  bool release(ResourceHandle handle);
  void unloadUnused();
  void collectGarbage();
  void clear();

  void setFileReader(std::function<bool(const std::string&, std::vector<std::uint8_t>&)> reader) { reader_ = std::move(reader); }
  void setStampProvider(std::function<std::uint64_t(const std::string&)> provider) { stampProvider_ = std::move(provider); }
  void setHotReload(bool enabled) noexcept { hotReload_ = enabled; }
  [[nodiscard]] bool hotReload() const noexcept { return hotReload_; }
  void setOnReload(std::function<void(ResourceHandle, const std::string&)> handler) { onReload_ = std::move(handler); }
  [[nodiscard]] std::size_t pollChanges();
  [[nodiscard]] bool reload(const std::string& id);

  [[nodiscard]] const std::vector<AssetImportRecord>& imports() const noexcept { return imports_; }
  [[nodiscard]] const AssetImportRecord* importRecord(const std::string& id) const;
  [[nodiscard]] std::vector<AssetBrowserEntry> browser(const std::string& folder = "") const;
  [[nodiscard]] std::vector<std::string> folders() const;
  void rescan();

  [[nodiscard]] const ResourceStats& stats() const noexcept { return stats_; }
  void refreshStats();
  [[nodiscard]] std::size_t handleCount() const noexcept { return slots_.size(); }
  [[nodiscard]] bool alive(ResourceHandle handle) const;

 private:
  struct Slot {
    std::string id;
    ResourceKind kind = ResourceKind::Unknown;
    std::uint32_t generation = 1;
    std::uint32_t refCount = 0;
    std::unique_ptr<TextureResource> texture;
    std::unique_ptr<SoundResource> sound;
    std::unique_ptr<FontResource> font;
    std::unique_ptr<AnimationResource> animation;
    std::size_t bytes = 0;
  };

  [[nodiscard]] ResourceHandle allocate(const std::string& id, ResourceKind kind);
  [[nodiscard]] Slot* slot(ResourceHandle handle);
  [[nodiscard]] const Slot* slot(ResourceHandle handle) const;
  void storeImport(const std::string& id, const std::string& path, ResourceKind kind, std::size_t bytes, bool ok,
                   const std::string& error = "");
  void markDirty(ResourceHandle handle);
  [[nodiscard]] static SoundResource loadWav(const std::vector<std::uint8_t>& bytes);

  std::vector<Slot> slots_;
  std::unordered_map<std::string, std::uint32_t> byId_;
  std::unordered_set<std::uint32_t> free_;
  AssetCache cache_{};
  std::vector<AssetImportRecord> imports_;
  std::unordered_map<std::string, std::size_t> importIndex_;
  std::function<bool(const std::string&, std::vector<std::uint8_t>&)> reader_;
  std::function<std::uint64_t(const std::string&)> stampProvider_;
  std::function<void(ResourceHandle, const std::string&)> onReload_;
  std::unordered_set<std::string> dirty_;
  ResourceStats stats_{};
  bool hotReload_ = false;
  bool stampBaseline_ = false;
};

}
