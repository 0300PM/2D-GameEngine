#include "b2d/assets/asset_manager.hpp"

#include <algorithm>
#include <cstring>
#include <exception>

namespace b2d {

void AssetManager::registerAsset(const AssetDescriptor& descriptor) {
  if (descriptor.id.empty()) return;
  AssetEntry& entry = assets_[descriptor.id];
  const bool isNew = entry.status == AssetStatus::Queued && entry.descriptor.id.empty();
  entry.descriptor = descriptor;
  if (entry.descriptor.type == AssetType::Unknown) entry.descriptor.type = AssetManager::inferType(descriptor.url);
  ++entry.revision;
  ++revision_;
  if (!isNew) return;
  queue_.push_back(descriptor.id);
}

void AssetManager::registerMany(const std::vector<AssetDescriptor>& descriptors) {
  for (const auto& descriptor : descriptors) registerAsset(descriptor);
}

bool AssetManager::unregister(const std::string& id) {
  if (assets_.erase(id) == 0u) return false;
  queue_.erase(std::remove(queue_.begin(), queue_.end(), id), queue_.end());
  for (auto& [owner, ids] : owners_) ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
  ++revision_;
  return true;
}

bool AssetManager::load(const std::string& id) {
  auto iterator = assets_.find(id);
  if (iterator == assets_.end()) return false;
  AssetEntry& entry = iterator->second;
  if (entry.status == AssetStatus::Ready) return true;
  if (!loader_) {
    entry.status = AssetStatus::Failed;
    entry.error = "no loader configured";
    if (errorHandler_) errorHandler_(id, entry.error);
    return false;
  }
  entry.status = AssetStatus::Loading;
  ++entry.revision;
  bool success = false;
  try {
    success = loader_(entry.descriptor, entry);
  } catch (const std::exception& error) {
    entry.error = error.what();
    success = false;
  } catch (...) {
    entry.error = "unknown loader error";
    success = false;
  }
  if (success) {
    entry.status = AssetStatus::Ready;
    entry.error.clear();
    entry.byteSize = entry.data.size();
  } else {
    entry.status = AssetStatus::Failed;
    if (entry.error.empty()) entry.error = "failed to load";
    if (errorHandler_) errorHandler_(id, entry.error);
  }
  ++revision_;
  return success;
}

void AssetManager::loadAll() {
  (void)loadQueue();
}

std::size_t AssetManager::loadQueue() {
  std::size_t loaded = 0;
  const std::vector<std::string> pending = queue_;
  queue_.clear();
  for (const auto& id : pending) {
    if (load(id)) ++loaded;
  }
  if (completeHandler_) completeHandler_();
  return loaded;
}

bool AssetManager::loadFromMemory(const std::string& id, std::vector<std::uint8_t> data) {
  auto iterator = assets_.find(id);
  if (iterator == assets_.end()) {
    AssetDescriptor descriptor;
    descriptor.id = id;
    descriptor.type = AssetType::Unknown;
    registerAsset(descriptor);
    iterator = assets_.find(id);
  }
  AssetEntry& entry = iterator->second;
  entry.data = std::move(data);
  entry.byteSize = entry.data.size();
  entry.status = AssetStatus::Ready;
  ++entry.revision;
  ++revision_;
  return true;
}

bool AssetManager::loadImage(const std::string& id, int width, int height, std::vector<std::uint32_t> pixels) {
  auto iterator = assets_.find(id);
  if (iterator == assets_.end()) {
    AssetDescriptor descriptor;
    descriptor.id = id;
    descriptor.type = AssetType::Image;
    registerAsset(descriptor);
    iterator = assets_.find(id);
  }
  AssetEntry& entry = iterator->second;
  entry.descriptor.type = AssetType::Image;
  entry.width = width;
  entry.height = height;
  entry.data.resize(pixels.size() * sizeof(std::uint32_t));
  if (!pixels.empty()) std::memcpy(entry.data.data(), pixels.data(), entry.data.size());
  entry.byteSize = entry.data.size();
  entry.status = AssetStatus::Ready;
  ++entry.revision;
  ++revision_;
  return true;
}

void AssetManager::hold(const std::string& owner, const std::vector<std::string>& ids) {
  auto& list = owners_[owner];
  for (const auto& id : ids) {
    if (std::find(list.begin(), list.end(), id) != list.end()) continue;
    list.push_back(id);
    auto iterator = assets_.find(id);
    if (iterator != assets_.end()) ++iterator->second.refCount;
  }
}

void AssetManager::release(const std::string& owner) {
  const auto iterator = owners_.find(owner);
  if (iterator == owners_.end()) return;
  for (const auto& id : iterator->second) {
    const auto asset = assets_.find(id);
    if (asset == assets_.end()) continue;
    if (asset->second.refCount > 0u) --asset->second.refCount;
  }
  owners_.erase(iterator);
}

std::vector<std::string> AssetManager::ownedBy(const std::string& owner) const {
  const auto iterator = owners_.find(owner);
  return iterator == owners_.end() ? std::vector<std::string>{} : iterator->second;
}

std::size_t AssetManager::collectGarbage() {
  std::vector<std::string> removable;
  for (const auto& [id, entry] : assets_) {
    if (entry.refCount == 0u && entry.status == AssetStatus::Ready) removable.push_back(id);
  }
  for (const auto& id : removable) assets_.erase(id);
  return removable.size();
}

bool AssetManager::isReady(const std::string& id) const {
  const auto iterator = assets_.find(id);
  return iterator != assets_.end() && iterator->second.status == AssetStatus::Ready;
}

bool AssetManager::has(const std::string& id) const { return assets_.find(id) != assets_.end(); }

AssetStatus AssetManager::status(const std::string& id) const {
  const auto iterator = assets_.find(id);
  return iterator == assets_.end() ? AssetStatus::Unloaded : iterator->second.status;
}

const AssetEntry* AssetManager::get(const std::string& id) const {
  const auto iterator = assets_.find(id);
  return iterator == assets_.end() ? nullptr : &iterator->second;
}

AssetEntry* AssetManager::get(const std::string& id) {
  const auto iterator = assets_.find(id);
  return iterator == assets_.end() ? nullptr : &iterator->second;
}

const std::vector<std::uint8_t>& AssetManager::bytes(const std::string& id) const {
  static const std::vector<std::uint8_t> empty;
  const AssetEntry* entry = get(id);
  return entry == nullptr ? empty : entry->data;
}

std::string AssetManager::text(const std::string& id) const {
  const auto& data = bytes(id);
  return std::string(data.begin(), data.end());
}

std::vector<std::string> AssetManager::ids() const {
  std::vector<std::string> out;
  out.reserve(assets_.size());
  for (const auto& [id, entry] : assets_) out.push_back(id);
  std::sort(out.begin(), out.end());
  return out;
}

std::size_t AssetManager::readyCount() const noexcept {
  std::size_t total = 0;
  for (const auto& [id, entry] : assets_) {
    if (entry.status == AssetStatus::Ready) ++total;
  }
  return total;
}

std::size_t AssetManager::memoryUsage() const noexcept {
  std::size_t total = 0;
  for (const auto& [id, entry] : assets_) total += entry.data.size();
  return total;
}

AssetProgress AssetManager::progress() const noexcept {
  AssetProgress report;
  report.total = assets_.size();
  for (const auto& [id, entry] : assets_) {
    switch (entry.status) {
      case AssetStatus::Ready:
        ++report.loaded;
        report.bytes += entry.data.size();
        break;
      case AssetStatus::Failed: ++report.failed; break;
      case AssetStatus::Queued:
      case AssetStatus::Loading: ++report.pending; break;
      default: break;
    }
    report.bytesTotal += entry.descriptor.size;
  }
  return report;
}

void AssetManager::clear() {
  assets_.clear();
  queue_.clear();
  owners_.clear();
  ++revision_;
}

void AssetManager::resetStatus() {
  queue_.clear();
  for (auto& [id, entry] : assets_) {
    entry.status = AssetStatus::Queued;
    entry.error.clear();
    queue_.push_back(id);
  }
}

AssetType AssetManager::inferType(const std::string& url) {
  const auto position = url.find_last_of('.');
  if (position == std::string::npos) return AssetType::Unknown;
  const std::string extension = url.substr(position + 1);
  if (extension == "png" || extension == "jpg" || extension == "jpeg" || extension == "webp" || extension == "gif" ||
      extension == "bmp" || extension == "tga" || extension == "ppm" || extension == "pgm" || extension == "pbm")
    return AssetType::Image;
  if (extension == "wav" || extension == "mp3" || extension == "ogg" || extension == "m4a" || extension == "flac") return AssetType::Audio;
  if (extension == "json" || extension == "tmj" || extension == "ldtk") return AssetType::Json;
  if (extension == "txt" || extension == "csv" || extension == "md") return AssetType::Text;
  if (extension == "ttf" || extension == "otf" || extension == "woff" || extension == "woff2") return AssetType::Font;
  if (extension == "atlas") return AssetType::Atlas;
  if (extension == "tmx") return AssetType::TileMap;
  if (extension == "mp4" || extension == "webm") return AssetType::Video;
  return AssetType::Unknown;
}

}
