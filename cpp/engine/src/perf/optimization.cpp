#include "b2d/perf/optimization.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <thread>

namespace b2d {

ObjectPool::ObjectPool(std::size_t capacity) : capacity_(capacity < 1u ? 1u : capacity) {}

ObjectPool::~ObjectPool() {
  for (void* pointer : owned_) {
    if (reset_) reset_(pointer);
  }
  free_.clear();
  owned_.clear();
}

void ObjectPool::configure(std::size_t capacity, std::function<void*()> factory, std::function<void(void*)> reset) {
  capacity_ = capacity < 1u ? 1u : capacity;
  factory_ = std::move(factory);
  reset_ = std::move(reset);
  if (free_.size() > capacity_) free_.resize(capacity_);
}

void* ObjectPool::acquire() {
  if (free_.empty() && factory_ && created_ < capacity_) {
    void* created = factory_();
    if (created == nullptr) return nullptr;
    ++created_;
    owned_.insert(created);
    ++live_;
    return created;
  }
  if (free_.empty()) return nullptr;
  void* object = free_.back();
  free_.pop_back();
  ++reused_;
  ++live_;
  return object;
}

bool ObjectPool::release(void* object) {
  if (object == nullptr) return false;
  if (owned_.find(object) == owned_.end()) return false;
  if (std::find(free_.begin(), free_.end(), object) != free_.end()) return false;
  if (live_ > 0u) --live_;
  if (free_.size() >= capacity_) {
    ++discarded_;
    return true;
  }
  free_.push_back(object);
  return true;
}

void ObjectPool::prewarm(std::size_t count) {
  if (!factory_) return;
  const std::size_t target = count < capacity_ ? count : capacity_;
  while (free_.size() < target && created_ < capacity_) {
    void* created = factory_();
    if (created == nullptr) return;
    ++created_;
    owned_.insert(created);
    free_.push_back(created);
  }
}

void ObjectPool::trim(std::size_t keep) {
  while (free_.size() > keep) {
    void* object = free_.back();
    free_.pop_back();
    if (reset_) reset_(object);
    owned_.erase(object);
    if (created_ > 0u) --created_;
  }
}

std::size_t ObjectPool::available() const noexcept { return free_.size(); }

void FrustumCuller::setView(const Aabb& view) {
  view_ = view;
  result_ = CullResult{};
}

void FrustumCuller::setView(const Rect& view) { setView(Aabb::fromRect(view)); }

bool FrustumCuller::visible(const Aabb& bounds) const noexcept {
  if (!enabled_) return true;
  const Aabb padded = padding_ > Scalar{0} ? Aabb{view_.min - Vec2{padding_, padding_}, view_.max + Vec2{padding_, padding_}}
                                           : view_;
  return bounds.overlaps(padded);
}

bool FrustumCuller::visible(const Rect& bounds) const noexcept { return visible(Aabb::fromRect(bounds)); }

bool FrustumCuller::visible(const Vec2& center, const Vec2& size) const noexcept {
  return visible(Aabb::fromCenterSize(center, size));
}

Aabb FrustumCuller::commandBounds(const DrawCommand& command) const {
  Rect area{};
  switch (command.type) {
    case DrawCommandType::Sprite:
      area = command.sprite.destination;
      break;
    case DrawCommandType::TileMap:
      area = command.tile.destination;
      break;
    case DrawCommandType::Text:
      area = Rect{command.text.position.x, command.text.position.y,
                  command.text.style.fontSize * Scalar{8} * Scalar{static_cast<Scalar>(command.text.text.size())},
                  command.text.style.fontSize * command.text.style.lineHeight};
      break;
    case DrawCommandType::Line:
    case DrawCommandType::Polyline:
    case DrawCommandType::Polygon: {
      if (command.line.points.empty()) break;
      Scalar minX = command.line.points.front().x;
      Scalar minY = command.line.points.front().y;
      Scalar maxX = minX;
      Scalar maxY = minY;
      for (const Vec2& point : command.line.points) {
        minX = minOf(minX, point.x);
        minY = minOf(minY, point.y);
        maxX = maxOf(maxX, point.x);
        maxY = maxOf(maxY, point.y);
      }
      area = Rect{minX, minY, maxX - minX + command.line.width, maxY - minY + command.line.width};
      break;
    }
    default:
      area = command.shape.rect;
      break;
  }
  if (area.width < Scalar{0}) area.width = -area.width;
  if (area.height < Scalar{0}) area.height = -area.height;
  return Aabb::fromRect(area);
}

CullResult FrustumCuller::cullDrawList(DrawList& list) const {
  CullResult result;
  for (DrawCommand& command : list.commands()) {
    ++result.tested;
    if (!command.visible) {
      ++result.culled;
      continue;
    }
    if (visible(commandBounds(command))) {
      ++result.visible;
    } else {
      command.visible = false;
      ++result.culled;
    }
  }
  result_ = result;
  return result;
}

std::size_t FrustumCuller::cullCommands(std::vector<DrawCommand>& commands) const {
  std::size_t culled = 0;
  for (DrawCommand& command : commands) {
    if (!command.visible) {
      ++culled;
      continue;
    }
    if (!visible(commandBounds(command))) {
      command.visible = false;
      ++culled;
    }
  }
  return culled;
}

QuadTree::QuadTree(const Aabb& bounds, int depth, std::size_t capacity) { build(bounds, depth, capacity); }

void QuadTree::build(const Aabb& bounds, int depth, std::size_t capacity) {
  bounds_ = bounds;
  maxDepth_ = depth < 1 ? 1 : depth;
  capacity_ = capacity < 1u ? 1u : capacity;
  nodes_.clear();
  entries_.clear();
  Node root;
  root.bounds = bounds_;
  root.depth = 0;
  root.leaf = true;
  nodes_.push_back(root);
  recomputeStats();
}

void QuadTree::clear() {
  nodes_.clear();
  entries_.clear();
  Node root;
  root.bounds = bounds_;
  nodes_.push_back(root);
  recomputeStats();
}

std::size_t QuadTree::depth() const noexcept { return nodes_.size(); }

int QuadTree::childFor(const Aabb& area) const {
  const Vec2 center = bounds_.center();
  if (area.max.x <= center.x) {
    if (area.max.y <= center.y) return 0;
    if (area.min.y >= center.y) return 2;
    return -1;
  }
  if (area.min.x >= center.x) {
    if (area.max.y <= center.y) return 1;
    if (area.min.y >= center.y) return 3;
    return -1;
  }
  return -1;
}

void QuadTree::split(int index) {
  if (index < 0 || static_cast<std::size_t>(index) >= nodes_.size()) return;
  const Aabb bounds = nodes_[static_cast<std::size_t>(index)].bounds;
  const int depth = nodes_[static_cast<std::size_t>(index)].depth;
  if (!nodes_[static_cast<std::size_t>(index)].leaf || depth >= maxDepth_) return;
  const Vec2 center = bounds.center();
  const Vec2 min = bounds.min;
  const Vec2 max = bounds.max;
  const Aabb quadrants[4] = {Aabb{min, center}, Aabb{Vec2{center.x, min.y}, Vec2{max.x, center.y}},
                             Aabb{Vec2{min.x, center.y}, Vec2{center.x, max.y}}, Aabb{center, max}};
  const int base = static_cast<int>(nodes_.size());
  for (int slot = 0; slot < 4; ++slot) {
    Node child;
    child.bounds = quadrants[slot];
    child.depth = depth + 1;
    child.leaf = true;
    nodes_.push_back(child);
    nodes_[static_cast<std::size_t>(index)].children[static_cast<std::size_t>(slot)] = base + slot;
  }
  nodes_[static_cast<std::size_t>(index)].leaf = false;
  std::vector<std::uint32_t> previous;
  previous.swap(nodes_[static_cast<std::size_t>(index)].items);
  for (const std::uint32_t id : previous) {
    const auto found = entries_.find(id);
    if (found == entries_.end()) continue;
    insertInto(base, id, found->second);
  }
}

void QuadTree::place(int index, std::uint32_t id, const Aabb& area) {
  const Node& node = nodes_[static_cast<std::size_t>(index)];
  if (!node.leaf) {
    const int child = childFor(area);
    if (child >= 0) {
      place(node.children[static_cast<std::size_t>(child)], id, area);
      return;
    }
    nodes_[static_cast<std::size_t>(index)].items.push_back(id);
    return;
  }
  nodes_[static_cast<std::size_t>(index)].items.push_back(id);
  if (nodes_[static_cast<std::size_t>(index)].items.size() > capacity_ &&
      nodes_[static_cast<std::size_t>(index)].depth < maxDepth_) {
    split(index);
  }
}

void QuadTree::insertInto(int index, std::uint32_t id, const Aabb& area) {
  const std::size_t nodeIndex = static_cast<std::size_t>(index);
  if (nodeIndex >= nodes_.size()) return;
  if (!nodes_[nodeIndex].leaf) {
    const int child = childFor(area);
    if (child >= 0) {
      insertInto(nodes_[nodeIndex].children[static_cast<std::size_t>(child)], id, area);
      return;
    }
    nodes_[nodeIndex].items.push_back(id);
    return;
  }
  nodes_[nodeIndex].items.push_back(id);
  if (nodes_[nodeIndex].items.size() > capacity_ && nodes_[nodeIndex].depth < maxDepth_) {
    split(index);
  }
}

bool QuadTree::insert(std::uint32_t id, const Aabb& area) {
  if (nodes_.empty()) return false;
  if (!area.overlaps(bounds_)) return false;
  entries_[id] = area;
  insertInto(0, id, area);
  recomputeStats();
  return true;
}

bool QuadTree::remove(std::uint32_t id) {
  const auto found = entries_.find(id);
  if (found == entries_.end()) return false;
  entries_.erase(found);
  for (Node& node : nodes_) {
    const auto iterator = std::find(node.items.begin(), node.items.end(), id);
    if (iterator != node.items.end()) {
      node.items.erase(iterator);
      break;
    }
  }
  recomputeStats();
  return true;
}

bool QuadTree::update(std::uint32_t id, const Aabb& area) {
  if (entries_.find(id) == entries_.end()) return insert(id, area);
  remove(id);
  return insert(id, area);
}

void QuadTree::rebuild(const std::vector<QuadTreeItem>& items) {
  clear();
  for (const QuadTreeItem& item : items) insert(item.id, item.bounds);
}

void QuadTree::queryNode(int index, const Aabb& area, std::vector<std::uint32_t>& out, QuadTreeStats& stats) const {
  const Node& node = nodes_[static_cast<std::size_t>(index)];
  if (!node.bounds.overlaps(area)) return;
  stats.tested += 1u;
  (void)stats;
  if (node.leaf) return;
  for (const int child : node.children) {
    if (child >= 0) queryNode(child, area, out, stats);
  }
}

std::vector<std::uint32_t> QuadTree::query(const Aabb& area) const {
  std::vector<std::uint32_t> out;
  if (nodes_.empty()) return out;
  QuadTreeStats stats = stats_;
  stats.queries += 1u;
  for (const auto& entry : entries_) {
    if (entry.second.overlaps(area)) out.push_back(entry.first);
  }
  queryNode(0, area, out, stats);
  stats_ = stats;
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::vector<std::uint32_t> QuadTree::query(const Vec2& point, Scalar radius) const {
  const Aabb area = Aabb::fromCenterSize(point, Vec2{radius * Scalar{2}, radius * Scalar{2}});
  std::vector<std::uint32_t> out;
  for (const std::uint32_t id : query(area)) {
    const auto found = entries_.find(id);
    if (found == entries_.end()) continue;
    if (found->second.contains(point)) out.push_back(id);
  }
  return out;
}

std::vector<std::uint32_t> QuadTree::all() const {
  std::vector<std::uint32_t> out;
  out.reserve(entries_.size());
  for (const auto& entry : entries_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

bool QuadTree::contains(std::uint32_t id) const { return entries_.find(id) != entries_.end(); }

void QuadTree::recomputeStats() {
  stats_.nodes = nodes_.size();
  stats_.items = entries_.size();
  stats_.maxDepth = 0;
  for (const Node& node : nodes_) {
    stats_.maxDepth = static_cast<std::size_t>(node.depth) > stats_.maxDepth ? static_cast<std::size_t>(node.depth)
                                                                             : stats_.maxDepth;
  }
}

void SpatialGrid::configure(Scalar cellSize, const Aabb& bounds) {
  cellSize_ = cellSize > Scalar{0} ? cellSize : Scalar{64};
  bounds_ = bounds;
  cells_.clear();
  entries_.clear();
}

void SpatialGrid::clear() {
  cells_.clear();
  entries_.clear();
  tested_ = 0;
}

std::int64_t SpatialGrid::keyOf(int x, int y) const noexcept {
  return (static_cast<std::int64_t>(x) << 32) ^ static_cast<std::int64_t>(static_cast<std::uint32_t>(y));
}

void SpatialGrid::cellsFor(const Aabb& area, std::vector<std::int64_t>& out) const {
  out.clear();
  const int minX = static_cast<int>(std::floor(area.min.x / cellSize_));
  const int minY = static_cast<int>(std::floor(area.min.y / cellSize_));
  const int maxX = static_cast<int>(std::floor(area.max.x / cellSize_));
  const int maxY = static_cast<int>(std::floor(area.max.y / cellSize_));
  for (int y = minY; y <= maxY; ++y) {
    for (int x = minX; x <= maxX; ++x) out.push_back(keyOf(x, y));
  }
}

bool SpatialGrid::insert(std::uint32_t id, const Aabb& area) {
  std::vector<std::int64_t> keys;
  cellsFor(area, keys);
  if (keys.empty()) return false;
  auto& stored = entries_[id];
  stored = keys;
  for (const std::int64_t key : keys) cells_[key].push_back(id);
  return true;
}

bool SpatialGrid::remove(std::uint32_t id) {
  const auto found = entries_.find(id);
  if (found == entries_.end()) return false;
  for (const std::int64_t key : found->second) {
    const auto cell = cells_.find(key);
    if (cell == cells_.end()) continue;
    auto& bucket = cell->second;
    bucket.erase(std::remove(bucket.begin(), bucket.end(), id), bucket.end());
    if (bucket.empty()) cells_.erase(cell);
  }
  entries_.erase(found);
  return true;
}

bool SpatialGrid::update(std::uint32_t id, const Aabb& area) {
  remove(id);
  return insert(id, area);
}

std::vector<std::uint32_t> SpatialGrid::query(const Aabb& area) const {
  std::vector<std::int64_t> keys;
  cellsFor(area, keys);
  std::vector<std::uint32_t> out;
  for (const std::int64_t key : keys) {
    const auto cell = cells_.find(key);
    if (cell == cells_.end()) continue;
    for (const std::uint32_t id : cell->second) out.push_back(id);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  tested_ = out.size();
  return out;
}

std::vector<std::uint32_t> SpatialGrid::query(const Vec2& point) const {
  const auto cell = cells_.find(keyOf(static_cast<int>(std::floor(point.x / cellSize_)),
                                      static_cast<int>(std::floor(point.y / cellSize_))));
  if (cell == cells_.end()) return {};
  std::vector<std::uint32_t> out = cell->second;
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  tested_ = out.size();
  return out;
}

std::size_t BatchKeyHash::operator()(const BatchKey& key) const noexcept {
  std::size_t hash = std::hash<std::string>{}(key.texture);
  hash ^= std::hash<std::string>{}(key.frame) + 0x9e3779b97f4a7c15ull + (hash << 6) + (hash >> 2);
  hash ^= static_cast<std::size_t>(key.layer) * 0x85ebca6bull;
  hash ^= static_cast<std::size_t>(key.blend) << 3;
  if (key.useSource) {
    hash ^= static_cast<std::size_t>(key.source.x) * 31u;
    hash ^= static_cast<std::size_t>(key.source.y) * 131u;
    hash ^= static_cast<std::size_t>(key.source.width) * 8191u;
    hash ^= static_cast<std::size_t>(key.source.height) * 131071u;
  }
  return hash;
}

std::vector<BatchGroup> BatchRenderer::batch(const std::vector<DrawCommand>& commands) {
  stats_ = BatchStats{};
  stats_.input = commands.size();
  groups_.clear();
  if (!enabled_) {
    stats_.batches = commands.size();
    return groups_;
  }
  std::unordered_map<BatchKey, std::size_t, BatchKeyHash> open;
  std::vector<BatchKey> keys;
  std::vector<std::size_t> order;
  for (std::size_t index = 0; index < commands.size(); ++index) {
    const DrawCommand& command = commands[index];
    if (!command.visible) continue;
    if (command.type != DrawCommandType::Sprite && command.type != DrawCommandType::TileMap) {
      BatchKey single;
      single.texture = "#" + std::to_string(static_cast<int>(command.type));
      single.layer = command.layer;
      BatchGroup group;
      group.key = single;
      group.first = index;
      group.count = 1;
      groups_.push_back(group);
      continue;
    }
    BatchKey key;
    key.texture = command.type == DrawCommandType::Sprite ? command.sprite.textureId : command.tile.textureId;
    key.frame = command.type == DrawCommandType::Sprite ? command.sprite.frame : std::string{};
    key.layer = command.layer;
    key.blend = static_cast<std::uint32_t>(command.blend);
    key.useSource = command.type == DrawCommandType::Sprite && command.sprite.useSource;
    if (key.useSource) key.source = command.sprite.source;
    const auto found = open.find(key);
    if (found == open.end()) {
      open[key] = groups_.size();
      BatchGroup group;
      group.key = key;
      group.first = index;
      group.count = 1;
      groups_.push_back(group);
      keys.push_back(key);
    } else {
      groups_[found->second].count += 1;
      ++stats_.merged;
    }
  }
  stats_.batches = groups_.size();
  std::vector<std::string> textures;
  for (const BatchGroup& group : groups_) {
    if (std::find(textures.begin(), textures.end(), group.key.texture) == textures.end()) {
      textures.push_back(group.key.texture);
    }
  }
  stats_.textures = textures.size();
  stats_.stateChanges = groups_.size() > 0 ? groups_.size() - 1u : 0u;
  return groups_;
}

std::vector<DrawCommand> BatchRenderer::reorder(const std::vector<DrawCommand>& commands) {
  if (!enabled_) return commands;
  std::vector<DrawCommand> visible;
  visible.reserve(commands.size());
  for (const DrawCommand& command : commands) {
    if (command.visible) visible.push_back(command);
  }
  if (visible.empty()) return visible;
  std::stable_sort(visible.begin(), visible.end(), [this](const DrawCommand& left, const DrawCommand& right) {
    if (left.layer != right.layer) return left.layer < right.layer;
    const std::string& leftTexture = left.type == DrawCommandType::Sprite ? left.sprite.textureId : left.tile.textureId;
    const std::string& rightTexture =
        right.type == DrawCommandType::Sprite ? right.sprite.textureId : right.tile.textureId;
    if (mergeSprites_ && leftTexture != rightTexture) return leftTexture < rightTexture;
    return left.depth < right.depth;
  });
  return visible;
}

void BatchRenderer::apply(DrawList& list) { list.commands() = reorder(list.commands()); }

void TextureAtlas::setTexture(const std::string& textureId, const Vec2& size) {
  textureId_ = textureId;
  size_ = size;
}

bool TextureAtlas::add(const std::string& name, const Rect& rect, const Vec2& pivot) {
  AtlasRegion region;
  region.name = name;
  region.rect = rect;
  region.pivot = pivot;
  return addRegion(region);
}

bool TextureAtlas::addRegion(const AtlasRegion& region) {
  if (region.name.empty()) return false;
  const auto found = index_.find(region.name);
  if (found != index_.end()) {
    regions_[found->second] = region;
    return true;
  }
  index_[region.name] = regions_.size();
  regions_.push_back(region);
  return true;
}

bool TextureAtlas::remove(const std::string& name) {
  const auto found = index_.find(name);
  if (found == index_.end()) return false;
  regions_.erase(regions_.begin() + static_cast<std::ptrdiff_t>(found->second));
  index_.clear();
  for (std::size_t i = 0; i < regions_.size(); ++i) index_[regions_[i].name] = i;
  return true;
}

void TextureAtlas::clear() {
  regions_.clear();
  index_.clear();
}

bool TextureAtlas::has(const std::string& name) const { return index_.find(name) != index_.end(); }

const AtlasRegion* TextureAtlas::region(const std::string& name) const {
  const auto found = index_.find(name);
  return found == index_.end() ? nullptr : &regions_[found->second];
}

AtlasFrame TextureAtlas::frame(const std::string& name) const {
  AtlasFrame out;
  out.textureId = textureId_;
  const AtlasRegion* found = region(name);
  if (found == nullptr) return out;
  out.source = found->rect;
  out.pivot = found->pivot;
  out.size = Vec2{found->rect.width, found->rect.height};
  out.rotated = found->trimmed;
  return out;
}

Rect TextureAtlas::uvRect(const std::string& name) const {
  const AtlasRegion* found = region(name);
  if (found == nullptr || size_.x <= Scalar{0} || size_.y <= Scalar{0}) return Rect{};
  return Rect{found->rect.x / size_.x, found->rect.y / size_.y, found->rect.width / size_.x,
              found->rect.height / size_.y};
}

SaveValue TextureAtlas::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["texture"] = SaveValue::makeString(textureId_);
  out["width"] = SaveValue::makeNumber(size_.x);
  out["height"] = SaveValue::makeNumber(size_.y);
  SaveValue list = SaveValue::makeArray();
  for (const AtlasRegion& entry : regions_) {
    SaveValue item = SaveValue::makeObject();
    item["name"] = SaveValue::makeString(entry.name);
    item["x"] = SaveValue::makeNumber(entry.rect.x);
    item["y"] = SaveValue::makeNumber(entry.rect.y);
    item["w"] = SaveValue::makeNumber(entry.rect.width);
    item["h"] = SaveValue::makeNumber(entry.rect.height);
    item["px"] = SaveValue::makeNumber(entry.pivot.x);
    item["py"] = SaveValue::makeNumber(entry.pivot.y);
    list.push(std::move(item));
  }
  out["regions"] = std::move(list);
  return out;
}

bool TextureAtlas::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  textureId_ = value["texture"].asString();
  size_ = Vec2{static_cast<Scalar>(value["width"].asNumber()), static_cast<Scalar>(value["height"].asNumber())};
  for (const SaveValue& item : value["regions"].array) {
    AtlasRegion entry;
    entry.name = item["name"].asString();
    entry.rect = Rect{static_cast<Scalar>(item["x"].asNumber()), static_cast<Scalar>(item["y"].asNumber()),
                      static_cast<Scalar>(item["w"].asNumber()), static_cast<Scalar>(item["h"].asNumber())};
    entry.pivot = Vec2{static_cast<Scalar>(item["px"].asNumber(0.5)), static_cast<Scalar>(item["py"].asNumber(0.5))};
    addRegion(entry);
  }
  return true;
}

void AtlasBuilder::add(const std::string& name, const Vec2& size) {
  Entry entry;
  entry.name = name;
  entry.size = size;
  entries_.push_back(entry);
}

void AtlasBuilder::clear() {
  entries_.clear();
  regions_.clear();
  pageData_.clear();
  used_ = Vec2{};
  pages_ = 0;
}

std::vector<AtlasRegion> AtlasBuilder::page(std::size_t index) const {
  return index < pageData_.size() ? pageData_[index] : std::vector<AtlasRegion>{};
}

bool AtlasBuilder::pack() {
  regions_.clear();
  pageData_.clear();
  used_ = Vec2{};
  if (entries_.empty()) {
    pages_ = 0;
    return false;
  }
  std::vector<Entry> sorted = entries_;
  if (sortByHeight_) {
    std::stable_sort(sorted.begin(), sorted.end(), [](const Entry& left, const Entry& right) {
      return left.size.y > right.size.y;
    });
  }
  const Scalar padding = static_cast<Scalar>(padding_);
  Scalar cursorX = Scalar{0};
  Scalar cursorY = Scalar{0};
  Scalar shelfHeight = Scalar{0};
  std::vector<AtlasRegion> current;
  Scalar maxWidth = maxWidth_ > Scalar{0} ? maxWidth_ : textureSize_.x;
  if (textureSize_.x < maxWidth) maxWidth = textureSize_.x;
  for (const Entry& entry : sorted) {
    const Scalar width = entry.size.x;
    const Scalar height = entry.size.y;
    if (cursorX + width > maxWidth && cursorX > Scalar{0}) {
      cursorX = Scalar{0};
      cursorY += shelfHeight + padding;
      shelfHeight = Scalar{0};
    }
    if (cursorY + height > textureSize_.y && cursorY > Scalar{0}) {
      pageData_.push_back(current);
      current.clear();
      cursorX = Scalar{0};
      cursorY = Scalar{0};
      shelfHeight = Scalar{0};
    }
    AtlasRegion region;
    region.name = entry.name;
    region.rect = Rect{cursorX, cursorY, width, height};
    region.source = region.rect;
    current.push_back(region);
    regions_.push_back(region);
    used_.x = maxOf(used_.x, cursorX + width);
    used_.y = maxOf(used_.y, cursorY + height);
    cursorX += width + padding;
    shelfHeight = maxOf(shelfHeight, height);
  }
  if (!current.empty()) pageData_.push_back(current);
  pages_ = pageData_.size();
  return !regions_.empty();
}

TextureAtlas AtlasBuilder::build(const std::string& textureId) const {
  TextureAtlas atlas;
  atlas.setTexture(textureId, textureSize_);
  for (const AtlasRegion& entry : regions_) atlas.addRegion(entry);
  return atlas;
}

ThreadPool::ThreadPool(std::size_t workers) {
  if (workers > 0u) start(workers);
}

ThreadPool::~ThreadPool() { stop(false); }

void ThreadPool::start(std::size_t workers) {
  if (running_) return;
  if (workers == 0u) {
    const unsigned hardware = std::thread::hardware_concurrency();
    workers = hardware == 0u ? 2u : static_cast<std::size_t>(hardware);
  }
  running_ = true;
  stats_.workers = workers;
  for (std::size_t index = 0; index < workers; ++index) {
    threads_.emplace_back([this]() { workerLoop(); });
  }
}

void ThreadPool::stop(bool drain) {
  if (!running_) return;
  if (drain) waitIdle();
  running_ = false;
  wake_.notify_all();
  for (std::thread& thread : threads_) {
    if (thread.joinable()) thread.join();
  }
  threads_.clear();
  std::lock_guard<std::mutex> lock(mutex_);
  pending_.clear();
  stats_.queued = 0u;
  stats_.running = 0u;
}

void ThreadPool::waitIdle() {
  std::unique_lock<std::mutex> lock(mutex_);
  idle_.wait(lock, [this]() { return pending_.empty() && active_ == 0u; });
}

std::uint64_t ThreadPool::submit(std::string name, std::function<void()> run, std::function<void()> complete,
                                 std::uint32_t tag) {
  ThreadTask task;
  task.name = std::move(name);
  task.run = std::move(run);
  task.complete = std::move(complete);
  task.tag = tag;
  const std::uint64_t id = nextId_++;
  task.id = id;
  push(std::move(task));
  return id;
}

void ThreadPool::push(ThreadTask task) {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    pending_.push_back(std::move(task));
    stats_.queued = pending_.size();
    stats_.submitted += 1u;
    if (pending_.size() > stats_.peakQueued) stats_.peakQueued = pending_.size();
  }
  wake_.notify_one();
}

void ThreadPool::workerLoop() {
  while (true) {
    ThreadTask task;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      wake_.wait(lock, [this]() { return !running_ || !pending_.empty(); });
      if (!running_ && pending_.empty()) return;
      if (pending_.empty()) continue;
      task = pending_.front();
      pending_.pop_front();
      ++active_;
      stats_.queued = pending_.size();
      stats_.running = active_;
    }
    if (task.run) task.run();
    {
      std::lock_guard<std::mutex> lock(mutex_);
      --active_;
      stats_.running = active_;
      stats_.completed += 1u;
      if (task.complete) finished_.push_back(std::move(task));
      if (pending_.empty() && active_ == 0u) idle_.notify_all();
    }
  }
}

void ThreadPool::completeReady() {
  std::deque<ThreadTask> ready;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    ready.swap(finished_);
  }
  for (ThreadTask& task : ready) {
    if (task.complete) task.complete();
  }
}

bool ThreadPool::cancel(std::uint64_t id) {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto found = std::find_if(pending_.begin(), pending_.end(), [id](const ThreadTask& task) {
    return task.id == id;
  });
  if (found == pending_.end()) return false;
  pending_.erase(found);
  stats_.queued = pending_.size();
  return true;
}

void ThreadPool::cancelTag(std::uint32_t tag) {
  std::lock_guard<std::mutex> lock(mutex_);
  pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [tag](const ThreadTask& task) { return task.tag == tag; }),
                 pending_.end());
  stats_.queued = pending_.size();
}

AsyncAssetLoader::~AsyncAssetLoader() { waitAll(); }

std::uint64_t AsyncAssetLoader::request(AsyncLoadRequest request) {
  std::lock_guard<std::mutex> lock(mutex_);
  request.id = nextId_++;
  stats_.requested += 1u;
  pending_.push_back(std::move(request));
  stats_.pending = pending_.size();
  return pending_.back().id;
}

bool AsyncAssetLoader::cancel(std::uint64_t id) {
  std::lock_guard<std::mutex> lock(mutex_);
  const auto found = std::find_if(pending_.begin(), pending_.end(), [id](const AsyncLoadRequest& entry) {
    return entry.id == id;
  });
  if (found == pending_.end()) return false;
  pending_.erase(found);
  stats_.cancelled += 1u;
  stats_.pending = pending_.size();
  return true;
}

void AsyncAssetLoader::cancelTag(std::uint32_t tag) {
  std::lock_guard<std::mutex> lock(mutex_);
  const std::size_t before = pending_.size();
  pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [tag](const AsyncLoadRequest& entry) {
                   return entry.tag == tag;
                 }),
                 pending_.end());
  stats_.cancelled += before - pending_.size();
  stats_.pending = pending_.size();
}

void AsyncAssetLoader::startNext() {
  std::vector<AsyncLoadRequest> started;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    while (static_cast<int>(inFlight_.size()) < maxConcurrent_ && !pending_.empty()) {
      started.push_back(pending_.front());
      pending_.erase(pending_.begin());
    }
    stats_.pending = pending_.size();
  }
  for (AsyncLoadRequest& request : started) {
    const double startedAt = clock_ ? clock_() : 0.0;
    inFlight_.emplace_back([this, request, startedAt]() {
      void* data = request.loader ? request.loader(request.path) : nullptr;
      std::lock_guard<std::mutex> lock(mutex_);
      const double elapsed = (clock_ ? clock_() : 0.0) - startedAt;
      if (data == nullptr) {
        stats_.failed += 1u;
        if (request.onFailed) request.onFailed(request.id, "load failed");
      } else {
        stats_.completed += 1u;
        if (request.onLoaded) request.onLoaded(request.id, data);
      }
      stats_.totalSeconds += elapsed;
      const std::size_t done = stats_.completed + stats_.failed;
      stats_.averageSeconds = done > 0u ? stats_.totalSeconds / static_cast<double>(done) : 0.0;
    });
  }
  std::lock_guard<std::mutex> lock(mutex_);
  stats_.inFlight = inFlight_.size();
}

void AsyncAssetLoader::pump() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    for (auto iterator = finished_.begin(); iterator != finished_.end();) {
      if (iterator->joinable()) {
        iterator->join();
        iterator = finished_.erase(iterator);
      } else {
        iterator = finished_.erase(iterator);
      }
    }
  }
  startNext();
}

void AsyncAssetLoader::waitAll() {
  std::size_t guard = 0;
  while (guard++ < 100000u) {
    std::size_t pending = 0;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      pending = pending_.size();
    }
    if (inFlight_.empty() && pending == 0u) break;
    for (std::thread& thread : inFlight_) {
      if (thread.joinable()) thread.join();
    }
    inFlight_.clear();
    pump();
  }
  {
    std::lock_guard<std::mutex> lock(mutex_);
    for (std::thread& thread : finished_) {
      if (thread.joinable()) thread.join();
    }
    finished_.clear();
    stats_.inFlight = 0;
  }
}

void GarbageCollector::track(std::uint32_t id, std::size_t bytes, const std::string& category) {
  Entry entry;
  entry.bytes = bytes;
  entry.category = category;
  const auto found = tracked_.find(id);
  if (found != tracked_.end()) trackedBytes_ -= found->second.bytes;
  tracked_[id] = entry;
  trackedBytes_ += bytes;
}

bool GarbageCollector::untrack(std::uint32_t id) {
  const auto found = tracked_.find(id);
  if (found == tracked_.end()) return false;
  trackedBytes_ -= found->second.bytes;
  tracked_.erase(found);
  return true;
}

void GarbageCollector::mark(std::uint32_t id) {
  if (std::find(marked_.begin(), marked_.end(), id) == marked_.end()) marked_.push_back(id);
}

void GarbageCollector::markAll() {
  marked_.clear();
  for (const auto& entry : tracked_) marked_.push_back(entry.first);
}

void GarbageCollector::clearMarks() { marked_.clear(); }

std::size_t GarbageCollector::collect(const Marker& marker, const Sweeper& sweeper) {
  const double started = clock_ ? clock_() : 0.0;
  (void)started;
  if (marker) {
    marked_.clear();
    marker([this](std::uint32_t id) { mark(id); });
  }
  std::vector<std::uint32_t> unreachable;
  for (const auto& entry : tracked_) {
    if (std::find(marked_.begin(), marked_.end(), entry.first) == marked_.end()) unreachable.push_back(entry.first);
  }
  std::size_t freed = 0;
  if (sweeper) {
    freed = sweeper(unreachable);
    for (const std::uint32_t id : unreachable) untrack(id);
  }
  collected_ += freed;
  runs_ += 1u;
  lastDuration_ = (clock_ ? clock_() : 0.0) - started;
  if (budget_ > 0.0 && lastDuration_ > budget_) lastDuration_ = budget_;
  marked_.clear();
  return freed;
}

std::size_t GarbageCollector::collect() { return collect(Marker{}, Sweeper{}); }

std::size_t GarbageCollector::bytesOf(const std::string& category) const {
  std::size_t total = 0;
  for (const auto& entry : tracked_) {
    if (entry.second.category == category) total += entry.second.bytes;
  }
  return total;
}

std::vector<std::uint32_t> GarbageCollector::unmarked() const {
  std::vector<std::uint32_t> out;
  for (const auto& entry : tracked_) {
    if (std::find(marked_.begin(), marked_.end(), entry.first) == marked_.end()) out.push_back(entry.first);
  }
  std::sort(out.begin(), out.end());
  return out;
}

void FrameTimer::reset() {
  stats_ = TimeStepStats{};
  accumulator_ = 0.0;
  deltaSum_ = 0.0;
  deltaCount_ = 0;
}

void FrameTimer::advance(double frameSeconds) {
  stats_.rawDelta = frameSeconds < 0.0 ? 0.0 : frameSeconds;
  double delta = stats_.rawDelta;
  if (settings_.clampDelta && delta > settings_.maxFrameDelta) delta = settings_.maxFrameDelta;
  delta *= settings_.timeScale;
  stats_.delta = delta;
  stats_.elapsed += delta;
  ++stats_.frame;
  deltaSum_ += delta;
  ++deltaCount_;
  stats_.averageDelta = deltaCount_ > 0 ? deltaSum_ / static_cast<double>(deltaCount_) : 0.0;
  stats_.fps = delta > 0.0 ? 1.0 / delta : 0.0;
  accumulator_ += delta;
  stats_.droppedSubSteps = 0;
  if (settings_.maxSubSteps > 0) {
    const double allowed = settings_.fixedDelta * static_cast<double>(settings_.maxSubSteps);
    if (accumulator_ > allowed) {
      stats_.droppedSubSteps = static_cast<int>(std::floor((accumulator_ - allowed) / settings_.fixedDelta));
      accumulator_ = allowed;
    }
  }
  stats_.accumulator = accumulator_;
}

bool FrameTimer::stepFixed() {
  if (settings_.fixedDelta <= 0.0) return false;
  if (accumulator_ < settings_.fixedDelta) {
    stats_.subSteps = 0;
    return false;
  }
  accumulator_ -= settings_.fixedDelta;
  stats_.fixedElapsed += settings_.fixedDelta;
  stats_.subSteps += 1;
  stats_.accumulator = accumulator_;
  return true;
}

void FrameLimiter::setTargetFps(int fps) noexcept {
  settings_.targetFps = fps < 0 ? 0 : fps;
  settings_.uncapped = settings_.targetFps == 0 && !settings_.vsync;
}

double FrameLimiter::targetDelta() const noexcept {
  if (settings_.uncapped) return 0.0;
  if (settings_.targetFps > 0) return 1.0 / static_cast<double>(settings_.targetFps);
  if (settings_.vsync) return 1.0 / static_cast<double>(refreshRate_);
  return 0.0;
}

void FrameLimiter::beginFrame() {
  if (!clock_) return;
  const double now = clock_();
  if (frameStart_ > 0.0) {
    const double frame = now - frameStart_;
    if (frame > 0.0) {
      measuredFps_ = 1.0 / frame;
      fpsSum_ += measuredFps_;
      ++fpsSamples_;
      averageFps_ = fpsSum_ / static_cast<double>(fpsSamples_);
    }
  }
  frameStart_ = now;
}

void FrameLimiter::endFrame() {
  const double target = targetDelta();
  if (target <= 0.0 || !clock_) {
    lastSlept_ = 0.0;
    return;
  }
  const double elapsed = clock_() - frameStart_;
  const double remaining = target - elapsed;
  if (remaining <= 0.0) {
    lastSlept_ = 0.0;
    return;
  }
  lastSlept_ = remaining;
  ++sleptFrames_;
  if (sleeper_) sleeper_(remaining);
}

void PerformanceMonitor::beginFrame() {
  if (clock_) frameStart_ = clock_();
}

void PerformanceMonitor::endFrame() {
  const double frame = clock_ ? clock_() - frameStart_ : 0.0;
  last_ = frame;
  frames_ += 1u;
  if (frame > worst_) worst_ = frame;
  if (budget_ > 0.0 && frame > budget_) ++overBudget_;
  history_.push_back(frame);
  if (history_.size() > window_) history_.erase(history_.begin());
  double total = 0.0;
  for (const double value : history_) total += value;
  average_ = history_.empty() ? 0.0 : total / static_cast<double>(history_.size());
}

void PerformanceMonitor::addSample(const std::string& label, double seconds) {
  for (auto& entry : samples_) {
    if (entry.first == label) {
      entry.second = seconds;
      return;
    }
  }
  samples_.emplace_back(label, seconds);
}

void PerformanceMonitor::recordCulled(std::size_t count) { culled_ += count; }

void PerformanceMonitor::recordBatches(std::size_t count) { batches_ = count; }

void PerformanceMonitor::recordPools(std::size_t live, std::size_t pooled) {
  pooledLive_ = live;
  pooledFree_ = pooled;
}

SaveValue PerformanceMonitor::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["frames"] = SaveValue::makeNumber(static_cast<double>(frames_));
  out["average"] = SaveValue::makeNumber(average_);
  out["worst"] = SaveValue::makeNumber(worst_);
  out["last"] = SaveValue::makeNumber(last_);
  out["overBudget"] = SaveValue::makeNumber(static_cast<double>(overBudget_));
  out["culled"] = SaveValue::makeNumber(static_cast<double>(culled_));
  out["batches"] = SaveValue::makeNumber(static_cast<double>(batches_));
  out["pooledLive"] = SaveValue::makeNumber(static_cast<double>(pooledLive_));
  out["pooledFree"] = SaveValue::makeNumber(static_cast<double>(pooledFree_));
  return out;
}

void PerformanceMonitor::reset() {
  last_ = 0.0;
  average_ = 0.0;
  worst_ = 0.0;
  frames_ = 0;
  overBudget_ = 0;
  history_.clear();
  samples_.clear();
  culled_ = 0;
  batches_ = 0;
  pooledLive_ = 0;
  pooledFree_ = 0;
}

void OptimizationContext::setView(const Rect& view) {
  culler.setView(view);
  quadtree.build(Aabb::fromRect(view));
}

void OptimizationContext::cullAndBatch(DrawList& list) {
  const CullResult result = culler.cullDrawList(list);
  monitor.recordCulled(result.culled);
  if (batcher.enabled()) {
    batcher.apply(list);
    monitor.recordBatches(batcher.stats().batches);
  }
}

SaveValue OptimizationContext::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["culler"] = [&]() {
    SaveValue value = SaveValue::makeObject();
    value["enabled"] = SaveValue::makeBool(culler.enabled());
    value["padding"] = SaveValue::makeNumber(culler.padding());
    value["minX"] = SaveValue::makeNumber(culler.view().min.x);
    value["minY"] = SaveValue::makeNumber(culler.view().min.y);
    value["maxX"] = SaveValue::makeNumber(culler.view().max.x);
    value["maxY"] = SaveValue::makeNumber(culler.view().max.y);
    return value;
  }();
  out["batcher"] = [&]() {
    SaveValue value = SaveValue::makeObject();
    value["enabled"] = SaveValue::makeBool(batcher.enabled());
    value["mergeSprites"] = SaveValue::makeBool(batcher.mergeSprites());
    return value;
  }();
  out["atlas"] = atlas.serialize();
  out["timer"] = [&]() {
    SaveValue value = SaveValue::makeObject();
    value["fixedDelta"] = SaveValue::makeNumber(timer.settings().fixedDelta);
    value["maxFrameDelta"] = SaveValue::makeNumber(timer.settings().maxFrameDelta);
    value["maxSubSteps"] = SaveValue::makeNumber(static_cast<double>(timer.settings().maxSubSteps));
    value["timeScale"] = SaveValue::makeNumber(timer.settings().timeScale);
    return value;
  }();
  out["limiter"] = [&]() {
    SaveValue value = SaveValue::makeObject();
    value["vsync"] = SaveValue::makeBool(limiter.vsync());
    value["targetFps"] = SaveValue::makeNumber(static_cast<double>(limiter.targetFps()));
    value["uncapped"] = SaveValue::makeBool(limiter.uncapped());
    return value;
  }();
  out["monitor"] = monitor.serialize();
  out["garbage"] = [&]() {
    SaveValue value = SaveValue::makeObject();
    value["budget"] = SaveValue::makeNumber(garbage.budget());
    value["threshold"] = SaveValue::makeNumber(static_cast<double>(garbage.threshold()));
    return value;
  }();
  return out;
}

bool OptimizationContext::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  const SaveValue& cullerValue = value["culler"];
  culler.setEnabled(cullerValue["enabled"].asBool(true));
  culler.setPadding(static_cast<Scalar>(cullerValue["padding"].asNumber()));
  culler.setView(Aabb{Vec2{static_cast<Scalar>(cullerValue["minX"].asNumber()),
                           static_cast<Scalar>(cullerValue["minY"].asNumber())},
                      Vec2{static_cast<Scalar>(cullerValue["maxX"].asNumber()),
                           static_cast<Scalar>(cullerValue["maxY"].asNumber())}});
  batcher.setEnabled(value["batcher"]["enabled"].asBool(true));
  batcher.setMergeSprites(value["batcher"]["mergeSprites"].asBool(true));
  (void)atlas.deserialize(value["atlas"]);
  TimeStepSettings timerSettings = timer.settings();
  timerSettings.fixedDelta = value["timer"]["fixedDelta"].asNumber(timerSettings.fixedDelta);
  timerSettings.maxFrameDelta = value["timer"]["maxFrameDelta"].asNumber(timerSettings.maxFrameDelta);
  timerSettings.maxSubSteps = static_cast<int>(value["timer"]["maxSubSteps"].asNumber(timerSettings.maxSubSteps));
  timerSettings.timeScale = value["timer"]["timeScale"].asNumber(timerSettings.timeScale);
  timer.setSettings(timerSettings);
  limiter.setVsync(value["limiter"]["vsync"].asBool(true));
  limiter.setTargetFps(static_cast<int>(value["limiter"]["targetFps"].asNumber()));
  limiter.setUncapped(value["limiter"]["uncapped"].asBool(false));
  garbage.setBudget(value["garbage"]["budget"].asNumber());
  garbage.setThreshold(static_cast<std::size_t>(value["garbage"]["threshold"].asNumber()));
  return true;
}

}
