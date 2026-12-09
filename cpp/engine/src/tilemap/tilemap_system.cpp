#include "b2d/tilemap/tilemap_system.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <sstream>

namespace b2d {

namespace {

[[nodiscard]] bool rectsOverlap(const Rect& left, const Rect& right) noexcept {
  return left.x < right.x + right.width && right.x < left.x + left.width && left.y < right.y + right.height &&
         right.y < left.y + left.height;
}

[[nodiscard]] std::string trimmed(const std::string& value) {
  std::size_t begin = 0;
  std::size_t end = value.size();
  while (begin < end && std::isspace(static_cast<unsigned char>(value[begin])) != 0) ++begin;
  while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) --end;
  return value.substr(begin, end - begin);
}

[[nodiscard]] std::string stripQuotes(std::string value) {
  value = trimmed(value);
  if (value.size() >= 2 && value.front() == '"' && value.back() == '"') return value.substr(1, value.size() - 2);
  return value;
}

[[nodiscard]] int findKey(const std::string& json, const std::string& key) {
  const std::string pattern = "\"" + key + "\"";
  const std::size_t position = json.find(pattern);
  if (position == std::string::npos) return -1;
  const std::size_t colon = json.find(':', position + pattern.size());
  if (colon == std::string::npos) return -1;
  return static_cast<int>(colon + 1);
}

[[nodiscard]] std::string readValue(const std::string& json, const std::string& key, const std::string& fallback) {
  const int start = findKey(json, key);
  if (start < 0) return fallback;
  std::size_t cursor = static_cast<std::size_t>(start);
  while (cursor < json.size() && std::isspace(static_cast<unsigned char>(json[cursor])) != 0) ++cursor;
  if (cursor >= json.size()) return fallback;
  if (json[cursor] == '"') {
    const std::size_t close = json.find('"', cursor + 1);
    if (close == std::string::npos) return fallback;
    return json.substr(cursor + 1, close - cursor - 1);
  }
  std::size_t end = cursor;
  while (end < json.size() && json[end] != ',' && json[end] != '}' && json[end] != ']') ++end;
  return trimmed(json.substr(cursor, end - cursor));
}

[[nodiscard]] int readInt(const std::string& json, const std::string& key, int fallback) {
  const std::string value = readValue(json, key, "");
  if (value.empty()) return fallback;
  try {
    return std::stoi(value);
  } catch (...) {
    return fallback;
  }
}

[[nodiscard]] Scalar readScalar(const std::string& json, const std::string& key, Scalar fallback) {
  const std::string value = readValue(json, key, "");
  if (value.empty()) return fallback;
  try {
    return static_cast<Scalar>(std::stod(value));
  } catch (...) {
    return fallback;
  }
}

[[nodiscard]] std::vector<std::string> splitObjects(const std::string& arrayBody) {
  std::vector<std::string> objects;
  int depth = 0;
  std::size_t begin = std::string::npos;
  for (std::size_t index = 0; index < arrayBody.size(); ++index) {
    const char character = arrayBody[index];
    if (character == '{') {
      if (depth == 0) begin = index;
      ++depth;
    } else if (character == '}') {
      --depth;
      if (depth == 0 && begin != std::string::npos) {
        objects.push_back(arrayBody.substr(begin, index - begin + 1));
        begin = std::string::npos;
      }
    }
  }
  return objects;
}

[[nodiscard]] std::string arrayBody(const std::string& json, const std::string& key) {
  const int start = findKey(json, key);
  if (start < 0) return {};
  const std::size_t open = json.find('[', static_cast<std::size_t>(start));
  if (open == std::string::npos) return {};
  int depth = 0;
  for (std::size_t index = open; index < json.size(); ++index) {
    if (json[index] == '[') ++depth;
    if (json[index] == ']') {
      --depth;
      if (depth == 0) return json.substr(open + 1, index - open - 1);
    }
  }
  return {};
}

[[nodiscard]] std::vector<int> parseCsvRow(const std::string& row) {
  std::vector<int> values;
  std::stringstream stream(row);
  std::string token;
  while (std::getline(stream, token, ',')) {
    token = trimmed(token);
    if (token.empty()) {
      values.push_back(-1);
      continue;
    }
    try {
      values.push_back(std::stoi(token));
    } catch (...) {
      values.push_back(-1);
    }
  }
  return values;
}

}

Tileset::Tileset(std::string name, std::string textureId, const TilesetRegion& region)
    : name_(std::move(name)), textureId_(std::move(textureId)), region_(region) {}

bool Tileset::contains(int tileId) const noexcept { return tileId >= region_.firstTileId && tileId <= lastTileId(); }

Vec2 Tileset::cellOf(int tileId) const noexcept {
  const int local = tileId - region_.firstTileId;
  if (local < 0 || region_.columns <= 0) return Vec2{Scalar{0}, Scalar{0}};
  const int column = local % region_.columns;
  const int row = local / region_.columns;
  return Vec2{static_cast<Scalar>(column), static_cast<Scalar>(row)};
}

Rect Tileset::sourceRect(int tileId) const noexcept {
  const Vec2 cell = cellOf(tileId);
  const Scalar x = static_cast<Scalar>(region_.margin) + cell.x * (static_cast<Scalar>(region_.tileWidth) + static_cast<Scalar>(region_.spacing));
  const Scalar y = static_cast<Scalar>(region_.margin) + cell.y * (static_cast<Scalar>(region_.tileHeight) + static_cast<Scalar>(region_.spacing));
  return Rect{x, y, static_cast<Scalar>(region_.tileWidth), static_cast<Scalar>(region_.tileHeight)};
}

Rect Tileset::destinationRect(int tileId, const Vec2& origin, Scalar tileWidth, Scalar tileHeight) const noexcept {
  (void)tileId;
  return Rect{origin.x, origin.y, tileWidth, tileHeight};
}

Vec2 Tileset::tileSize() const noexcept {
  return Vec2{static_cast<Scalar>(region_.tileWidth), static_cast<Scalar>(region_.tileHeight)};
}

void TileLayerGrid::resize(int columns, int rows) {
  width = columns < 0 ? 0 : columns;
  height = rows < 0 ? 0 : rows;
  cells.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), TileCell{});
}

bool TileLayerGrid::inside(int x, int y) const noexcept { return x >= 0 && y >= 0 && x < width && y < height; }

TileCell* TileLayerGrid::at(int x, int y) noexcept {
  if (!inside(x, y)) return nullptr;
  return &cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}

const TileCell* TileLayerGrid::at(int x, int y) const noexcept {
  if (!inside(x, y)) return nullptr;
  return &cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}

int TileLayerGrid::tileAt(int x, int y) const noexcept {
  const TileCell* cell = at(x, y);
  return cell == nullptr ? -1 : cell->tileId;
}

void TileLayerGrid::setTile(int x, int y, int tileId, TileFlags flags) {
  TileCell* cell = at(x, y);
  if (cell == nullptr) return;
  cell->tileId = tileId;
  cell->flags = tileId < 0 ? TileFlags::None : flags;
}

void TileLayerGrid::fill(int tileId, TileFlags flags) {
  for (TileCell& cell : cells) {
    cell.tileId = tileId;
    cell.flags = tileId < 0 ? TileFlags::None : flags;
  }
}

void TileLayerGrid::clear() {
  for (TileCell& cell : cells) {
    cell.tileId = -1;
    cell.flags = TileFlags::None;
  }
}

std::size_t TileLayerGrid::count(int tileId) const noexcept {
  std::size_t total = 0;
  for (const TileCell& cell : cells) {
    if (cell.tileId == tileId) ++total;
  }
  return total;
}

Tilemap::Tilemap(TilemapSettings settings) : settings_(settings) {}

void Tilemap::resize(int columns, int rows) {
  width_ = columns < 0 ? 0 : columns;
  height_ = rows < 0 ? 0 : rows;
  for (TileLayerGrid& grid : layers_) grid.resize(width_, height_);
}

Tileset& Tilemap::addTileset(const std::string& name, const std::string& textureId, const TilesetRegion& region) {
  tilesets_.emplace_back(name, textureId, region);
  return tilesets_.back();
}

const Tileset* Tilemap::tilesetFor(int tileId) const noexcept {
  for (const Tileset& tileset : tilesets_) {
    if (tileset.contains(tileId)) return &tileset;
  }
  return nullptr;
}

const Tileset* Tilemap::tilesetNamed(const std::string& name) const noexcept {
  for (const Tileset& tileset : tilesets_) {
    if (tileset.name() == name) return &tileset;
  }
  return nullptr;
}

TileLayerGrid& Tilemap::addLayer(const std::string& name) {
  TileLayerGrid grid;
  grid.name = name;
  grid.resize(width_, height_);
  layers_.push_back(std::move(grid));
  return layers_.back();
}

TileLayerGrid* Tilemap::layer(const std::string& name) noexcept {
  for (TileLayerGrid& grid : layers_) {
    if (grid.name == name) return &grid;
  }
  return nullptr;
}

const TileLayerGrid* Tilemap::layer(const std::string& name) const noexcept {
  for (const TileLayerGrid& grid : layers_) {
    if (grid.name == name) return &grid;
  }
  return nullptr;
}

bool Tilemap::removeLayer(const std::string& name) {
  const auto found = std::find_if(layers_.begin(), layers_.end(), [&name](const TileLayerGrid& grid) { return grid.name == name; });
  if (found == layers_.end()) return false;
  layers_.erase(found);
  return true;
}

void Tilemap::moveLayer(const std::string& name, int newIndex) {
  const auto found = std::find_if(layers_.begin(), layers_.end(), [&name](const TileLayerGrid& grid) { return grid.name == name; });
  if (found == layers_.end()) return;
  TileLayerGrid grid = std::move(*found);
  layers_.erase(found);
  const int clamped = std::clamp(newIndex, 0, static_cast<int>(layers_.size()));
  layers_.insert(layers_.begin() + clamped, std::move(grid));
}

Vec2 Tilemap::tileOrigin(int x, int y) const noexcept {
  const Scalar offsetX = settings_.origin.x + static_cast<Scalar>(x) * settings_.tileWidth;
  const Scalar offsetY = settings_.origin.y + static_cast<Scalar>(y) * settings_.tileHeight;
  return Vec2{offsetX, offsetY};
}

Vec2 Tilemap::cellCenter(int x, int y) const noexcept {
  const Vec2 origin = tileOrigin(x, y);
  return Vec2{origin.x + settings_.tileWidth * Scalar{0.5f}, origin.y + settings_.tileHeight * Scalar{0.5f}};
}

Vec2 Tilemap::worldToCell(const Vec2& point) const noexcept {
  const Scalar localX = point.x - settings_.origin.x;
  const Scalar localY = point.y - settings_.origin.y;
  const Scalar column = settings_.tileWidth > Scalar{0} ? localX / settings_.tileWidth : Scalar{0};
  const Scalar row = settings_.tileHeight > Scalar{0} ? localY / settings_.tileHeight : Scalar{0};
  return Vec2{std::floor(column), std::floor(row)};
}

Rect Tilemap::tileRect(int x, int y) const noexcept {
  const Vec2 origin = tileOrigin(x, y);
  return Rect{origin.x, origin.y, settings_.tileWidth, settings_.tileHeight};
}

Rect Tilemap::bounds() const noexcept {
  return Rect{settings_.origin.x, settings_.origin.y, static_cast<Scalar>(width_) * settings_.tileWidth,
              static_cast<Scalar>(height_) * settings_.tileHeight};
}

Aabb Tilemap::worldBounds() const noexcept {
  const Rect area = bounds();
  return Aabb::fromMinMax(Vec2{area.x, area.y}, Vec2{area.x + area.width, area.y + area.height});
}

int Tilemap::topLayerTileAt(int x, int y) const noexcept {
  for (auto it = layers_.rbegin(); it != layers_.rend(); ++it) {
    if (!it->visible) continue;
    const int tile = it->tileAt(x, y);
    if (tile >= 0) return tile;
  }
  return -1;
}

int Tilemap::topLayerTileAtWorld(const Vec2& point) const noexcept {
  const Vec2 cell = worldToCell(point);
  return topLayerTileAt(static_cast<int>(cell.x), static_cast<int>(cell.y));
}

bool Tilemap::solidAt(int x, int y) const noexcept {
  for (const TileLayerGrid& grid : layers_) {
    if (!grid.visible || !grid.collision) continue;
    const TileCell* cell = grid.at(x, y);
    if (cell != nullptr && cell->solid()) return true;
  }
  return false;
}

bool Tilemap::solidAtWorld(const Vec2& point) const noexcept {
  const Vec2 cell = worldToCell(point);
  return solidAt(static_cast<int>(cell.x), static_cast<int>(cell.y));
}

std::vector<Vec2> Tilemap::solidCells() const {
  std::vector<Vec2> result;
  for (int y = 0; y < height_; ++y) {
    for (int x = 0; x < width_; ++x) {
      if (solidAt(x, y)) result.push_back(Vec2{static_cast<Scalar>(x), static_cast<Scalar>(y)});
    }
  }
  return result;
}

void Tilemap::clear() {
  tilesets_.clear();
  layers_.clear();
  width_ = 0;
  height_ = 0;
}

std::vector<TileDrawCommand> TilemapRenderer::build(const Tilemap& map, const Rect& view) const {
  std::vector<TileDrawCommand> commands;
  drawn_ = 0;
  culled_ = 0;
  const TilemapSettings& settings = map.settings();
  for (std::size_t layerIndex = 0; layerIndex < map.layers().size(); ++layerIndex) {
    const TileLayerGrid& grid = map.layers()[layerIndex];
    if (!grid.visible || grid.opacity <= Scalar{0}) continue;
    for (int y = 0; y < grid.height; ++y) {
      for (int x = 0; x < grid.width; ++x) {
        const TileCell* cell = grid.at(x, y);
        if (cell == nullptr || cell->empty()) continue;
        const Tileset* tileset = map.tilesetFor(cell->tileId);
        if (tileset == nullptr) continue;
        Rect destination = map.tileRect(x, y);
        destination.x += grid.offset.x;
        destination.y += grid.offset.y;
        if (culling_ && !rectsOverlap(destination, view)) {
          ++culled_;
          continue;
        }
        TileDrawCommand command;
        command.textureId = tileset->textureId();
        command.source = tileset->sourceRect(cell->tileId);
        command.destination = destination;
        command.tint = Color{1, 1, 1, grid.opacity};
        command.flags = cell->flags;
        command.layerIndex = static_cast<int>(layerIndex);
        commands.push_back(std::move(command));
        ++drawn_;
      }
    }
  }
  (void)settings;
  return commands;
}

int AutotileRule::pick(bool up, bool down, bool west, bool east, bool northWest, bool northEast, bool southWest, bool southEast) const noexcept {
  const int horizontal = (west ? 1 : 0) + (east ? 2 : 0);
  const int vertical = (up ? 1 : 0) + (down ? 2 : 0);
  if (horizontal == 3 && vertical == 3) {
    if (cornerInner) {
      if (!northWest) return topLeft;
      if (!northEast) return topRight;
      if (!southWest) return bottomLeft;
      if (!southEast) return bottomRight;
    }
    return center;
  }
  if (vertical == 3) {
    if (horizontal == 1) return west ? right : left;
    if (horizontal == 2) return east ? left : right;
    return center;
  }
  if (horizontal == 3) {
    if (vertical == 1) return up ? bottom : top;
    if (vertical == 2) return down ? top : bottom;
    return center;
  }
  if (vertical == 1) {
    if (horizontal == 1) return west ? bottomRight : bottomLeft;
    if (horizontal == 2) return east ? bottomLeft : bottomRight;
    return bottom;
  }
  if (vertical == 2) {
    if (horizontal == 1) return west ? topRight : topLeft;
    if (horizontal == 2) return east ? topLeft : topRight;
    return top;
  }
  if (horizontal == 1) return west ? right : left;
  if (horizontal == 2) return east ? left : right;
  return baseTileId;
}

AutotileRule AutotileRule::simple(int centerTileId, int edgeTileId, int cornerTileId) {
  AutotileRule rule;
  rule.baseTileId = centerTileId;
  rule.center = centerTileId;
  rule.top = edgeTileId;
  rule.bottom = edgeTileId;
  rule.left = edgeTileId;
  rule.right = edgeTileId;
  rule.topLeft = cornerTileId;
  rule.topRight = cornerTileId;
  rule.bottomLeft = cornerTileId;
  rule.bottomRight = cornerTileId;
  return rule;
}

AutotileRule AutotileRule::blob(int firstTileId) {
  AutotileRule rule;
  rule.baseTileId = firstTileId;
  rule.topLeft = firstTileId;
  rule.top = firstTileId + 1;
  rule.topRight = firstTileId + 2;
  rule.left = firstTileId + 3;
  rule.center = firstTileId + 4;
  rule.right = firstTileId + 5;
  rule.bottomLeft = firstTileId + 6;
  rule.bottom = firstTileId + 7;
  rule.bottomRight = firstTileId + 8;
  return rule;
}

void Autotiler::addRule(const AutotileRule& rule) { rules_.push_back(rule); }

void Autotiler::clearRules() { rules_.clear(); }

int Autotiler::bitMask(const TileLayerGrid& layer, int x, int y, int seedTileId) {
  int mask = 0;
  const bool up = layer.tileAt(x, y - 1) == seedTileId;
  const bool down = layer.tileAt(x, y + 1) == seedTileId;
  const bool west = layer.tileAt(x - 1, y) == seedTileId;
  const bool east = layer.tileAt(x + 1, y) == seedTileId;
  const bool northWest = layer.tileAt(x - 1, y - 1) == seedTileId;
  const bool northEast = layer.tileAt(x + 1, y - 1) == seedTileId;
  const bool southWest = layer.tileAt(x - 1, y + 1) == seedTileId;
  const bool southEast = layer.tileAt(x + 1, y + 1) == seedTileId;
  if (up) mask |= 1;
  if (down) mask |= 2;
  if (west) mask |= 4;
  if (east) mask |= 8;
  if (northWest) mask |= 16;
  if (northEast) mask |= 32;
  if (southWest) mask |= 64;
  if (southEast) mask |= 128;
  return mask;
}

void Autotiler::apply(TileLayerGrid& layer, const AutotileRule& rule, int seedTileId) {
  std::vector<int> result(static_cast<std::size_t>(layer.width) * static_cast<std::size_t>(layer.height), -1);
  for (int y = 0; y < layer.height; ++y) {
    for (int x = 0; x < layer.width; ++x) {
      if (layer.tileAt(x, y) != seedTileId) continue;
      const bool up = layer.tileAt(x, y - 1) == seedTileId;
      const bool down = layer.tileAt(x, y + 1) == seedTileId;
      const bool west = layer.tileAt(x - 1, y) == seedTileId;
      const bool east = layer.tileAt(x + 1, y) == seedTileId;
      const bool northWest = layer.tileAt(x - 1, y - 1) == seedTileId;
      const bool northEast = layer.tileAt(x + 1, y - 1) == seedTileId;
      const bool southWest = layer.tileAt(x - 1, y + 1) == seedTileId;
      const bool southEast = layer.tileAt(x + 1, y + 1) == seedTileId;
      result[static_cast<std::size_t>(y) * static_cast<std::size_t>(layer.width) + static_cast<std::size_t>(x)] =
          rule.pick(up, down, west, east, northWest, northEast, southWest, southEast);
    }
  }
  for (int y = 0; y < layer.height; ++y) {
    for (int x = 0; x < layer.width; ++x) {
      const int tile = result[static_cast<std::size_t>(y) * static_cast<std::size_t>(layer.width) + static_cast<std::size_t>(x)];
      if (tile < 0) continue;
      TileCell* cell = layer.at(x, y);
      if (cell == nullptr) continue;
      cell->tileId = tile;
    }
  }
}

void Autotiler::applyAll(TileLayerGrid& layer, int seedTileId) {
  for (const AutotileRule& rule : rules_) apply(layer, rule, seedTileId);
}

std::vector<Rect> TilemapCollider::collect(const Tilemap& map, const TileCollisionOptions& options) const {
  std::vector<Rect> solids;
  const TileLayerGrid* grid = options.layerName.empty() ? nullptr : map.layer(options.layerName);
  std::vector<const TileLayerGrid*> targets;
  if (grid != nullptr) {
    targets.push_back(grid);
  } else {
    for (const TileLayerGrid& layer : map.layers()) {
      if (layer.collision) targets.push_back(&layer);
    }
  }
  for (const TileLayerGrid* layer : targets) {
    for (int y = 0; y < layer->height; ++y) {
      for (int x = 0; x < layer->width; ++x) {
        const TileCell* cell = layer->at(x, y);
        if (cell == nullptr || !cell->solid()) continue;
        const Rect area = map.tileRect(x, y);
        solids.push_back(Rect{area.x + layer->offset.x, area.y + layer->offset.y, area.width, area.height});
      }
    }
  }
  if (options.mergeHorizontal || options.mergeVertical) {
    std::vector<Rect> merged = solids;
    bool changed = true;
    while (changed) {
      changed = false;
      for (std::size_t i = 0; i < merged.size() && !changed; ++i) {
        for (std::size_t j = i + 1; j < merged.size(); ++j) {
          const Rect& a = merged[i];
          const Rect& b = merged[j];
          if (options.mergeHorizontal && a.y == b.y && a.height == b.height) {
            if (a.x + a.width == b.x) {
              merged[i].width += b.width;
              merged.erase(merged.begin() + static_cast<std::ptrdiff_t>(j));
              changed = true;
              break;
            }
            if (b.x + b.width == a.x) {
              merged[i] = Rect{b.x, b.y, a.width + b.width, a.height};
              merged.erase(merged.begin() + static_cast<std::ptrdiff_t>(j));
              changed = true;
              break;
            }
          }
          if (options.mergeVertical && a.x == b.x && a.width == b.width) {
            if (a.y + a.height == b.y) {
              merged[i].height += b.height;
              merged.erase(merged.begin() + static_cast<std::ptrdiff_t>(j));
              changed = true;
              break;
            }
            if (b.y + b.height == a.y) {
              merged[i] = Rect{b.x, b.y, a.width, a.height + b.height};
              merged.erase(merged.begin() + static_cast<std::ptrdiff_t>(j));
              changed = true;
              break;
            }
          }
        }
      }
    }
    solids = std::move(merged);
  }
  return solids;
}

std::size_t TilemapCollider::build(const Tilemap& map, const TileCollisionOptions& options, PhysicsSystem& physics) const {
  bodies_.clear();
  const std::vector<Rect> solids = collect(map, options);
  for (const Rect& area : solids) {
    const Vec2 center{area.x + area.width * Scalar{0.5f}, area.y + area.height * Scalar{0.5f}};
    const std::uint32_t id = physics.createStatic(ColliderShape::box(area.width, area.height), center);
    PhysicsBody* body = physics.body(id);
    if (body != nullptr) body->setLayer(options.collisionLayerValue, options.collisionMask);
    bodies_.push_back(id);
  }
  return bodies_.size();
}

bool TiledImporter::importJson(Tilemap& target, const std::string& json, std::string* error) {
  const std::string mapJson = json.empty() ? std::string{} : json;
  if (mapJson.empty()) {
    if (error != nullptr) *error = "empty map";
    return false;
  }
  if (mapJson.find("\"compressionlevel\"") != std::string::npos && mapJson.find("\"layers\"") == std::string::npos) {
    if (error != nullptr) *error = "tiled json without layers";
    return false;
  }
  target.clear();
  TilemapSettings settings;
  settings.tileWidth = readScalar(mapJson, "tilewidth", Scalar{32});
  settings.tileHeight = readScalar(mapJson, "tileheight", Scalar{32});
  target.setSettings(settings);
  const int columns = readInt(mapJson, "width", 0);
  const int rows = readInt(mapJson, "height", 0);
  target.resize(columns, rows);

  const std::string tilesetBody = arrayBody(mapJson, "tilesets");
  for (const std::string& object : splitObjects(tilesetBody)) {
    TilesetRegion region;
    region.firstTileId = readInt(object, "firstgid", 1);
    region.tileWidth = readInt(object, "tilewidth", static_cast<int>(settings.tileWidth));
    region.tileHeight = readInt(object, "tileheight", static_cast<int>(settings.tileHeight));
    region.columns = readInt(object, "columns", 1);
    region.rows = readInt(object, "tilecount", region.columns) / std::max(region.columns, 1);
    region.margin = readInt(object, "margin", 0);
    region.spacing = readInt(object, "spacing", 0);
    const std::string name = stripQuotes(readValue(object, "name", "tileset"));
    const std::string image = stripQuotes(readValue(object, "image", name));
    (void)target.addTileset(name, image, region);
  }

  const std::string layerBody = arrayBody(mapJson, "layers");
  for (const std::string& object : splitObjects(layerBody)) {
    const std::string type = stripQuotes(readValue(object, "type", "tilelayer"));
    if (type != "tilelayer") continue;
    const std::string name = stripQuotes(readValue(object, "name", "layer"));
    TileLayerGrid& grid = target.addLayer(name);
    grid.width = readInt(object, "width", columns);
    grid.height = readInt(object, "height", rows);
    grid.visible = readInt(object, "visible", 1) != 0;
    grid.opacity = readScalar(object, "opacity", Scalar{1});
    grid.cells.assign(static_cast<std::size_t>(grid.width) * static_cast<std::size_t>(grid.height), TileCell{});
    const std::string data = readValue(object, "data", "");
    if (!data.empty() && data.front() == '[') {
      const std::size_t open = object.find('[', object.find("\"data\""));
      const std::size_t close = object.find(']', open);
      if (open != std::string::npos && close != std::string::npos) {
        const std::string numbers = object.substr(open + 1, close - open - 1);
        std::stringstream stream(numbers);
        std::string token;
        std::size_t index = 0;
        while (std::getline(stream, token, ',') && index < grid.cells.size()) {
          const std::string value = trimmed(token);
          int raw = 0;
          try {
            raw = std::stoi(value);
          } catch (...) {
            raw = 0;
          }
          TileCell& cell = grid.cells[index++];
          if (raw == 0) {
            cell.tileId = -1;
            continue;
          }
          TileFlags flags = TileFlags::None;
          int tileId = raw;
          if ((raw & 0x80000000) != 0) {
            flags = flags | TileFlags::FlipX;
            tileId &= 0x7fffffff;
          }
          if ((raw & 0x40000000) != 0) {
            flags = flags | TileFlags::FlipY;
            tileId &= 0x3fffffff;
          }
          cell.tileId = tileId;
          cell.flags = flags;
        }
      }
    }
  }
  return target.layerCount() > 0;
}

bool TiledImporter::importFile(Tilemap& target, const std::string& path, std::string* error) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    if (error != nullptr) *error = "cannot open " + path;
    return false;
  }
  std::stringstream buffer;
  buffer << file.rdbuf();
  return importJson(target, buffer.str(), error);
}

bool TiledImporter::importCsvLayer(TileLayerGrid& layer, const std::string& csv, int firstTileId) {
  std::vector<std::vector<int>> rows;
  std::stringstream stream(csv);
  std::string line;
  while (std::getline(stream, line)) {
    if (trimmed(line).empty()) continue;
    rows.push_back(parseCsvRow(line));
  }
  if (rows.empty()) return false;
  std::size_t widest = 0;
  for (const std::vector<int>& row : rows) widest = std::max(widest, row.size());
  layer.resize(static_cast<int>(widest), static_cast<int>(rows.size()));
  for (std::size_t y = 0; y < rows.size(); ++y) {
    for (std::size_t x = 0; x < rows[y].size(); ++x) {
      const int raw = rows[y][x];
      layer.setTile(static_cast<int>(x), static_cast<int>(y), raw < 0 ? -1 : raw + firstTileId - 1);
    }
  }
  return true;
}

std::string TiledImporter::toCsv(const TileLayerGrid& layer) {
  std::stringstream stream;
  for (int y = 0; y < layer.height; ++y) {
    for (int x = 0; x < layer.width; ++x) {
      if (x > 0) stream << ',';
      const int tile = layer.tileAt(x, y);
      stream << (tile < 0 ? 0 : tile);
    }
    if (y + 1 < layer.height) stream << '\n';
  }
  return stream.str();
}

TilemapEditor::TilemapEditor(Tilemap& target) : map_(&target), settings_(target.settings()) {
  if (!map_->layers().empty()) activeLayer_ = map_->layers().front().name;
}

bool TilemapEditor::setActiveLayer(const std::string& name) {
  if (map_->layer(name) == nullptr) return false;
  activeLayer_ = name;
  return true;
}

void TilemapEditor::setBrush(int tileId, TileFlags flags) noexcept {
  brushTile_ = tileId;
  brushFlags_ = flags;
}

TileLayerGrid* TilemapEditor::activeGrid() noexcept { return map_->layer(activeLayer_); }

void TilemapEditor::pushUndo() {
  TileLayerGrid* grid = activeGrid();
  if (grid == nullptr) return;
  Snapshot snapshot;
  snapshot.layer = grid->name;
  snapshot.cells = grid->cells;
  snapshot.width = grid->width;
  snapshot.height = grid->height;
  undo_.push_back(std::move(snapshot));
  if (undo_.size() > 128) undo_.erase(undo_.begin());
  redo_.clear();
}

void TilemapEditor::beginStroke() {
  if (strokeOpen_) return;
  pushUndo();
  strokeOpen_ = true;
}

void TilemapEditor::endStroke() { strokeOpen_ = false; }

bool TilemapEditor::paint(const Vec2& worldPoint) {
  TileLayerGrid* grid = activeGrid();
  if (grid == nullptr) return false;
  const Vec2 cell = map_->worldToCell(worldPoint);
  const int x = static_cast<int>(cell.x);
  const int y = static_cast<int>(cell.y);
  if (!grid->inside(x, y)) return false;
  if (!strokeOpen_) pushUndo();
  grid->setTile(x, y, brushTile_, brushFlags_);
  return true;
}

bool TilemapEditor::erase(const Vec2& worldPoint) {
  TileLayerGrid* grid = activeGrid();
  if (grid == nullptr) return false;
  const Vec2 cell = map_->worldToCell(worldPoint);
  const int x = static_cast<int>(cell.x);
  const int y = static_cast<int>(cell.y);
  if (!grid->inside(x, y)) return false;
  if (!strokeOpen_) pushUndo();
  grid->setTile(x, y, -1);
  return true;
}

std::size_t TilemapEditor::paintLine(const Vec2& from, const Vec2& to) {
  TileLayerGrid* grid = activeGrid();
  if (grid == nullptr) return 0;
  const Vec2 start = map_->worldToCell(from);
  const Vec2 end = map_->worldToCell(to);
  int x0 = static_cast<int>(start.x);
  int y0 = static_cast<int>(start.y);
  const int x1 = static_cast<int>(end.x);
  const int y1 = static_cast<int>(end.y);
  const int dx = std::abs(x1 - x0);
  const int dy = -std::abs(y1 - y0);
  const int sx = x0 < x1 ? 1 : -1;
  const int sy = y0 < y1 ? 1 : -1;
  int error = dx + dy;
  if (!strokeOpen_) pushUndo();
  std::size_t painted = 0;
  while (true) {
    if (grid->inside(x0, y0)) {
      grid->setTile(x0, y0, brushTile_, brushFlags_);
      ++painted;
    }
    if (x0 == x1 && y0 == y1) break;
    const int doubled = 2 * error;
    if (doubled >= dy) {
      error += dy;
      x0 += sx;
    }
    if (doubled <= dx) {
      error += dx;
      y0 += sy;
    }
  }
  return painted;
}

std::size_t TilemapEditor::fill(const Vec2& worldPoint, int tileId) {
  TileLayerGrid* grid = activeGrid();
  if (grid == nullptr) return 0;
  const Vec2 cell = map_->worldToCell(worldPoint);
  const int x = static_cast<int>(cell.x);
  const int y = static_cast<int>(cell.y);
  if (!grid->inside(x, y)) return 0;
  pushUndo();
  grid->setTile(x, y, tileId, brushFlags_);
  return 1;
}

std::size_t TilemapEditor::floodFill(const Vec2& worldPoint) {
  TileLayerGrid* grid = activeGrid();
  if (grid == nullptr) return 0;
  const Vec2 cell = map_->worldToCell(worldPoint);
  const int startX = static_cast<int>(cell.x);
  const int startY = static_cast<int>(cell.y);
  if (!grid->inside(startX, startY)) return 0;
  const int target = grid->tileAt(startX, startY);
  if (target == brushTile_) return 0;
  pushUndo();
  std::vector<Vec2> stack{Vec2{static_cast<Scalar>(startX), static_cast<Scalar>(startY)}};
  std::size_t changed = 0;
  while (!stack.empty()) {
    const Vec2 current = stack.back();
    stack.pop_back();
    const int x = static_cast<int>(current.x);
    const int y = static_cast<int>(current.y);
    if (!grid->inside(x, y)) continue;
    if (grid->tileAt(x, y) != target) continue;
    grid->setTile(x, y, brushTile_, brushFlags_);
    ++changed;
    stack.push_back(Vec2{static_cast<Scalar>(x + 1), static_cast<Scalar>(y)});
    stack.push_back(Vec2{static_cast<Scalar>(x - 1), static_cast<Scalar>(y)});
    stack.push_back(Vec2{static_cast<Scalar>(x), static_cast<Scalar>(y + 1)});
    stack.push_back(Vec2{static_cast<Scalar>(x), static_cast<Scalar>(y - 1)});
  }
  return changed;
}

bool TilemapEditor::pick(const Vec2& worldPoint) {
  TileLayerGrid* grid = activeGrid();
  if (grid == nullptr) return false;
  const Vec2 cell = map_->worldToCell(worldPoint);
  const TileCell* target = grid->at(static_cast<int>(cell.x), static_cast<int>(cell.y));
  if (target == nullptr || target->empty()) return false;
  brushTile_ = target->tileId;
  brushFlags_ = target->flags;
  return true;
}

bool TilemapEditor::undo() {
  TileLayerGrid* grid = activeGrid();
  if (undo_.empty() || grid == nullptr) return false;
  Snapshot snapshot;
  snapshot.layer = grid->name;
  snapshot.cells = grid->cells;
  snapshot.width = grid->width;
  snapshot.height = grid->height;
  redo_.push_back(std::move(snapshot));
  const Snapshot& previous = undo_.back();
  TileLayerGrid* target = map_->layer(previous.layer);
  if (target == nullptr) target = grid;
  target->cells = previous.cells;
  target->width = previous.width;
  target->height = previous.height;
  undo_.pop_back();
  return true;
}

bool TilemapEditor::redo() {
  TileLayerGrid* grid = activeGrid();
  if (redo_.empty() || grid == nullptr) return false;
  Snapshot snapshot;
  snapshot.layer = grid->name;
  snapshot.cells = grid->cells;
  snapshot.width = grid->width;
  snapshot.height = grid->height;
  undo_.push_back(std::move(snapshot));
  const Snapshot& next = redo_.back();
  TileLayerGrid* target = map_->layer(next.layer);
  if (target == nullptr) target = grid;
  target->cells = next.cells;
  target->width = next.width;
  target->height = next.height;
  redo_.pop_back();
  return true;
}

bool TilemapEditor::resize(int columns, int rows) {
  if (columns <= 0 || rows <= 0) return false;
  map_->resize(columns, rows);
  settings_ = map_->settings();
  undo_.clear();
  redo_.clear();
  return true;
}

bool TilemapEditor::addLayer(const std::string& name) {
  if (map_->layer(name) != nullptr) return false;
  (void)map_->addLayer(name);
  if (activeLayer_.empty()) activeLayer_ = name;
  return true;
}

bool TilemapEditor::removeLayer(const std::string& name) {
  if (!map_->removeLayer(name)) return false;
  if (activeLayer_ == name) activeLayer_ = map_->layers().empty() ? std::string{} : map_->layers().front().name;
  undo_.clear();
  redo_.clear();
  return true;
}

}
