#pragma once

#include "b2d/assets/asset_manager.hpp"
#include "b2d/math/color.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct ImageData {
  int width = 0;
  int height = 0;
  int channels = 0;
  std::vector<std::uint32_t> pixels;

  [[nodiscard]] bool valid() const noexcept { return width > 0 && height > 0 && !pixels.empty(); }
};

struct BundleEntry {
  std::string id;
  std::string url;
  AssetType type = AssetType::Unknown;
  std::string group;
  std::string atlas;
  std::string frame;
  std::vector<std::string> dependsOn;
};

struct AssetBundle {
  std::string name;
  std::string version;
  std::vector<BundleEntry> entries;

  [[nodiscard]] std::vector<AssetDescriptor> toDescriptors() const;
  [[nodiscard]] std::vector<std::string> groupIds(const std::string& group) const;
};

class ImageCodec {
 public:
  [[nodiscard]] static ImageData decode(const std::vector<std::uint8_t>& bytes);
  [[nodiscard]] static ImageData decodePng(const std::vector<std::uint8_t>& bytes);
  [[nodiscard]] static ImageData decodePpm(const std::vector<std::uint8_t>& bytes);
  [[nodiscard]] static ImageData decodeBmp(const std::vector<std::uint8_t>& bytes);
  [[nodiscard]] static ImageData decodeTga(const std::vector<std::uint8_t>& bytes);
  [[nodiscard]] static ImageData solid(int width, int height, const Color& color);
  [[nodiscard]] static ImageData checkerboard(int width, int height, int cell, const Color& a, const Color& b);
};

class AssetPipeline {
 public:
  using ReadFile = std::function<bool(const std::string&, std::vector<std::uint8_t>&)>;

  AssetPipeline() = default;
  AssetPipeline(const AssetPipeline&) = delete;
  AssetPipeline& operator=(const AssetPipeline&) = delete;

  void setAssetManager(AssetManager* manager) noexcept { manager_ = manager; }
  [[nodiscard]] AssetManager* assetManager() noexcept { return manager_; }

  void setRoot(const std::string& root) { root_ = root; }
  [[nodiscard]] const std::string& root() const noexcept { return root_; }

  void setReadFile(ReadFile reader) { reader_ = std::move(reader); }
  void setTextureSink(std::function<void(const std::string&, const ImageData&)> sink) { sink_ = std::move(sink); }

  [[nodiscard]] bool loadBundle(const std::string& manifestText);
  [[nodiscard]] bool loadBundleFile(const std::string& path);
  [[nodiscard]] const AssetBundle& bundle() const noexcept { return bundle_; }

  [[nodiscard]] bool loadEntry(const BundleEntry& entry);
  [[nodiscard]] std::size_t loadGroup(const std::string& group);
  [[nodiscard]] std::size_t loadAll();

  [[nodiscard]] bool reload(const std::string& id);
  [[nodiscard]] std::size_t reloadChanged();
  void setHotReload(bool enabled) noexcept { hotReload_ = enabled; }
  [[nodiscard]] bool hotReload() const noexcept { return hotReload_; }

  [[nodiscard]] const ImageData* image(const std::string& id) const;
  [[nodiscard]] std::size_t loadedCount() const noexcept { return images_.size(); }

  void clear();

 private:
  [[nodiscard]] bool read(const std::string& url, std::vector<std::uint8_t>& out) const;
  [[nodiscard]] std::string resolve(const std::string& url) const;
  [[nodiscard]] const BundleEntry* findEntry(const std::string& id) const;

  struct StoredImage {
    ImageData data;
    std::uint64_t stamp = 0;
  };

  AssetManager* manager_ = nullptr;
  AssetBundle bundle_{};
  std::string root_{};
  ReadFile reader_;
  std::function<void(const std::string&, const ImageData&)> sink_;
  std::unordered_map<std::string, StoredImage> images_;
  bool hotReload_ = false;
};

}
