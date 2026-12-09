#pragma once

#include "b2d/math/scalar.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class AssetType : std::uint8_t { Unknown = 0, Image = 1, Audio = 2, Json = 3, Text = 4, Font = 5, Atlas = 6, TileMap = 7, Video = 8 };

[[nodiscard]] constexpr const char* assetTypeName(AssetType type) noexcept {
  switch (type) {
    case AssetType::Image: return "image";
    case AssetType::Audio: return "audio";
    case AssetType::Json: return "json";
    case AssetType::Text: return "text";
    case AssetType::Font: return "font";
    case AssetType::Atlas: return "atlas";
    case AssetType::TileMap: return "tilemap";
    case AssetType::Video: return "video";
    default: return "unknown";
  }
}

enum class AssetStatus : std::uint8_t { Queued = 0, Loading = 1, Ready = 2, Failed = 3, Unloaded = 4 };

struct AssetDescriptor {
  std::string id;
  std::string url;
  AssetType type = AssetType::Unknown;
  std::size_t size = 0;
  std::string license;
  std::string author;
  std::vector<std::string> dependencies;
  std::string frameData;
};

struct AssetEntry {
  AssetDescriptor descriptor;
  AssetStatus status = AssetStatus::Queued;
  std::vector<std::uint8_t> data;
  int width = 0;
  int height = 0;
  double duration = 0.0;
  std::string error;
  std::uint32_t revision = 0;
  std::uint32_t refCount = 0;

  std::size_t byteSize = 0;
};

struct AssetProgress {
  std::size_t total = 0;
  std::size_t loaded = 0;
  std::size_t failed = 0;
  std::size_t pending = 0;
  std::size_t bytes = 0;
  std::size_t bytesTotal = 0;

  [[nodiscard]] Scalar ratio() const noexcept {
    return total == 0 ? Scalar{1} : static_cast<Scalar>(loaded + failed) / static_cast<Scalar>(total);
  }
};

class AssetManager {
 public:
  using Loader = std::function<bool(const AssetDescriptor&, AssetEntry&)>;

  AssetManager() = default;
  AssetManager(const AssetManager&) = delete;
  AssetManager& operator=(const AssetManager&) = delete;

  void setLoader(Loader loader) { loader_ = std::move(loader); }

  void registerAsset(const AssetDescriptor& descriptor);
  void registerMany(const std::vector<AssetDescriptor>& descriptors);
  [[nodiscard]] bool unregister(const std::string& id);

  [[nodiscard]] bool load(const std::string& id);
  void loadAll();
  [[nodiscard]] std::size_t loadQueue();
  [[nodiscard]] bool loadFromMemory(const std::string& id, std::vector<std::uint8_t> data);
  [[nodiscard]] bool loadImage(const std::string& id, int width, int height, std::vector<std::uint32_t> pixels);

  void hold(const std::string& owner, const std::vector<std::string>& ids);
  void release(const std::string& owner);
  [[nodiscard]] std::vector<std::string> ownedBy(const std::string& owner) const;
  [[nodiscard]] std::size_t collectGarbage();

  [[nodiscard]] bool isReady(const std::string& id) const;
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] AssetStatus status(const std::string& id) const;
  [[nodiscard]] const AssetEntry* get(const std::string& id) const;
  [[nodiscard]] AssetEntry* get(const std::string& id);
  [[nodiscard]] const std::vector<std::uint8_t>& bytes(const std::string& id) const;
  [[nodiscard]] std::string text(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> ids() const;
  [[nodiscard]] std::size_t count() const noexcept { return assets_.size(); }
  [[nodiscard]] std::size_t readyCount() const noexcept;
  [[nodiscard]] std::size_t memoryUsage() const noexcept;
  [[nodiscard]] AssetProgress progress() const noexcept;

  void setErrorHandler(std::function<void(const std::string&, const std::string&)> handler) { errorHandler_ = std::move(handler); }
  void setCompleteHandler(std::function<void()> handler) { completeHandler_ = std::move(handler); }

  void clear();
  void resetStatus();

  [[nodiscard]] static AssetType inferType(const std::string& url);

 private:
  std::unordered_map<std::string, AssetEntry> assets_;
  std::vector<std::string> queue_;
  std::unordered_map<std::string, std::vector<std::string>> owners_;
  Loader loader_;
  std::function<void(const std::string&, const std::string&)> errorHandler_;
  std::function<void()> completeHandler_;
  std::uint32_t revision_ = 0;
};

}
