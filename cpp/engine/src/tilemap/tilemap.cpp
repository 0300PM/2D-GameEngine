#include "b2d/tilemap/tilemap.hpp"

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace b2d {

namespace {

struct JsonCursor {
  const char* data = nullptr;
  std::size_t size = 0;
  std::size_t index = 0;
};

void skipSpace(JsonCursor& cursor) {
  while (cursor.index < cursor.size) {
    const char current = cursor.data[cursor.index];
    if (current != ' ' && current != '\t' && current != '\n' && current != '\r') break;
    ++cursor.index;
  }
}

bool consume(JsonCursor& cursor, char expected) {
  skipSpace(cursor);
  if (cursor.index >= cursor.size || cursor.data[cursor.index] != expected) return false;
  ++cursor.index;
  return true;
}

bool peekIs(JsonCursor& cursor, char expected) {
  skipSpace(cursor);
  return cursor.index < cursor.size && cursor.data[cursor.index] == expected;
}

bool parseString(JsonCursor& cursor, std::string& out) {
  skipSpace(cursor);
  if (!consume(cursor, '"')) return false;
  out.clear();
  while (cursor.index < cursor.size) {
    const char current = cursor.data[cursor.index++];
    if (current == '"') return true;
    if (current != '\\') {
      out.push_back(current);
      continue;
    }
    if (cursor.index >= cursor.size) return false;
    const char escaped = cursor.data[cursor.index++];
    switch (escaped) {
      case 'n': out.push_back('\n'); break;
      case 't': out.push_back('\t'); break;
      case 'r': out.push_back('\r'); break;
      case 'b': out.push_back('\b'); break;
      case 'f': out.push_back('\f'); break;
      case 'u': {
        if (cursor.index + 4 > cursor.size) return false;
        cursor.index += 4;
        out.push_back('?');
        break;
      }
      default: out.push_back(escaped); break;
    }
  }
  return false;
}

bool parseNumber(JsonCursor& cursor, double& out) {
  skipSpace(cursor);
  const char* begin = cursor.data + cursor.index;
  char* end = nullptr;
  const double value = std::strtod(begin, &end);
  if (end == begin) return false;
  cursor.index += static_cast<std::size_t>(end - begin);
  out = value;
  return true;
}

bool skipValue(JsonCursor& cursor) {
  skipSpace(cursor);
  if (cursor.index >= cursor.size) return false;
  const char current = cursor.data[cursor.index];
  if (current == '"') {
    std::string ignored;
    return parseString(cursor, ignored);
  }
  if (current == '{' || current == '[') {
    int depth = 0;
    while (cursor.index < cursor.size) {
      const char next = cursor.data[cursor.index];
      if (next == '"') {
        std::string ignored;
        if (!parseString(cursor, ignored)) return false;
        continue;
      }
      if (next == '{' || next == '[') ++depth;
      if (next == '}' || next == ']') {
        --depth;
        ++cursor.index;
        if (depth == 0) return true;
        continue;
      }
      ++cursor.index;
    }
    return false;
  }
  double ignored = 0.0;
  if (parseNumber(cursor, ignored)) return true;
  while (cursor.index < cursor.size && (std::isalpha(static_cast<unsigned char>(cursor.data[cursor.index])) != 0)) ++cursor.index;
  return true;
}

bool parseKeyValue(JsonCursor& cursor, std::string& key, bool& hasValue) {
  skipSpace(cursor);
  if (peekIs(cursor, '}')) {
    hasValue = false;
    return true;
  }
  if (!parseString(cursor, key)) return false;
  if (!consume(cursor, ':')) return false;
  hasValue = true;
  return true;
}

bool endObject(JsonCursor& cursor) {
  skipSpace(cursor);
  if (consume(cursor, ',')) return true;
  if (consume(cursor, '}')) return false;
  return false;
}

std::vector<int> parseIntArray(JsonCursor& cursor) {
  std::vector<int> values;
  if (!consume(cursor, '[')) return values;
  while (true) {
    skipSpace(cursor);
    if (peekIs(cursor, ']')) {
      consume(cursor, ']');
      break;
    }
    double number = 0.0;
    if (!parseNumber(cursor, number)) break;
    values.push_back(static_cast<int>(number));
    skipSpace(cursor);
    if (consume(cursor, ',')) continue;
    consume(cursor, ']');
    break;
  }
  return values;
}

bool parseTileSets(JsonCursor& cursor, TileMap& map) {
  if (!consume(cursor, '[')) return false;
  while (true) {
    skipSpace(cursor);
    if (peekIs(cursor, ']')) {
      consume(cursor, ']');
      return true;
    }
    if (!consume(cursor, '{')) return false;
    TileSet tileSet;
    std::string key;
    bool hasValue = false;
    while (parseKeyValue(cursor, key, hasValue)) {
      if (!hasValue) break;
      if (key == "name") {
        parseString(cursor, tileSet.name);
      } else if (key == "texture" || key == "image") {
        parseString(cursor, tileSet.textureId);
      } else if (key == "tileWidth") {
        double value = 0.0;
        if (parseNumber(cursor, value)) tileSet.tileWidth = static_cast<int>(value);
      } else if (key == "tileHeight") {
        double value = 0.0;
        if (parseNumber(cursor, value)) tileSet.tileHeight = static_cast<int>(value);
      } else if (key == "columns") {
        double value = 0.0;
        if (parseNumber(cursor, value)) tileSet.columns = static_cast<int>(value);
      } else if (key == "rows") {
        double value = 0.0;
        if (parseNumber(cursor, value)) tileSet.rows = static_cast<int>(value);
      } else if (key == "margin") {
        double value = 0.0;
        if (parseNumber(cursor, value)) tileSet.margin = static_cast<int>(value);
      } else if (key == "spacing") {
        double value = 0.0;
        if (parseNumber(cursor, value)) tileSet.spacing = static_cast<int>(value);
      } else if (!skipValue(cursor)) {
        return false;
      }
      skipSpace(cursor);
      if (consume(cursor, ',')) continue;
      consume(cursor, '}');
      break;
    }
    map.tileSets.push_back(std::move(tileSet));
    skipSpace(cursor);
    if (consume(cursor, ',')) continue;
    consume(cursor, ']');
    return true;
  }
}

bool parseLayers(JsonCursor& cursor, TileMap& map) {
  if (!consume(cursor, '[')) return false;
  while (true) {
    skipSpace(cursor);
    if (peekIs(cursor, ']')) {
      consume(cursor, ']');
      return true;
    }
    if (!consume(cursor, '{')) return false;
    TileLayer layer;
    std::string key;
    bool hasValue = false;
    while (parseKeyValue(cursor, key, hasValue)) {
      if (!hasValue) break;
      if (key == "name") {
        parseString(cursor, layer.name);
      } else if (key == "width") {
        double value = 0.0;
        if (parseNumber(cursor, value)) layer.width = static_cast<int>(value);
      } else if (key == "height") {
        double value = 0.0;
        if (parseNumber(cursor, value)) layer.height = static_cast<int>(value);
      } else if (key == "tileWidth") {
        double value = 0.0;
        if (parseNumber(cursor, value)) layer.tileWidth = static_cast<Scalar>(value);
      } else if (key == "tileHeight") {
        double value = 0.0;
        if (parseNumber(cursor, value)) layer.tileHeight = static_cast<Scalar>(value);
      } else if (key == "offsetX") {
        double value = 0.0;
        if (parseNumber(cursor, value)) layer.offsetX = static_cast<Scalar>(value);
      } else if (key == "offsetY") {
        double value = 0.0;
        if (parseNumber(cursor, value)) layer.offsetY = static_cast<Scalar>(value);
      } else if (key == "opacity") {
        double value = 0.0;
        if (parseNumber(cursor, value)) layer.opacity = static_cast<Scalar>(value);
      } else if (key == "visible") {
        skipSpace(cursor);
        if (cursor.index < cursor.size) layer.visible = cursor.data[cursor.index] != 'f';
        skipValue(cursor);
      } else if (key == "data") {
        const std::vector<int> values = parseIntArray(cursor);
        layer.resize(maxOf(layer.width, 1), maxOf(layer.height, 1));
        for (std::size_t index = 0; index < values.size() && index < layer.tiles.size(); ++index) {
          layer.tiles[index].tileId = values[index] - 1;
        }
      } else if (!skipValue(cursor)) {
        return false;
      }
      skipSpace(cursor);
      if (consume(cursor, ',')) continue;
      consume(cursor, '}');
      break;
    }
    if (layer.width == 0 || layer.height == 0) layer.resize(map.width, map.height);
    map.layers.push_back(std::move(layer));
    skipSpace(cursor);
    if (consume(cursor, ',')) continue;
    consume(cursor, ']');
    return true;
  }
}

bool parseObjects(JsonCursor& cursor, TileMap& map) {
  if (!consume(cursor, '[')) return false;
  while (true) {
    skipSpace(cursor);
    if (peekIs(cursor, ']')) {
      consume(cursor, ']');
      return true;
    }
    if (!consume(cursor, '{')) return false;
    ObjectDefinition object;
    std::string key;
    bool hasValue = false;
    while (parseKeyValue(cursor, key, hasValue)) {
      if (!hasValue) break;
      if (key == "name") {
        parseString(cursor, object.name);
      } else if (key == "type") {
        parseString(cursor, object.type);
      } else if (key == "ellipse") {
        object.ellipse = true;
        skipValue(cursor);
      } else if (key == "x") {
        double value = 0.0;
        if (parseNumber(cursor, value)) object.rect.x = static_cast<Scalar>(value);
      } else if (key == "y") {
        double value = 0.0;
        if (parseNumber(cursor, value)) object.rect.y = static_cast<Scalar>(value);
      } else if (key == "width") {
        double value = 0.0;
        if (parseNumber(cursor, value)) object.rect.width = static_cast<Scalar>(value);
      } else if (key == "height") {
        double value = 0.0;
        if (parseNumber(cursor, value)) object.rect.height = static_cast<Scalar>(value);
      } else if (!skipValue(cursor)) {
        return false;
      }
      skipSpace(cursor);
      if (consume(cursor, ',')) continue;
      consume(cursor, '}');
      break;
    }
    map.objects.push_back(std::move(object));
    skipSpace(cursor);
    if (consume(cursor, ',')) continue;
    consume(cursor, ']');
    return true;
  }
}

void appendEscaped(std::string& out, const std::string& value) {
  out.push_back('"');
  for (const char current : value) {
    if (current == '"' || current == '\\') out.push_back('\\');
    out.push_back(current);
  }
  out.push_back('"');
}

}

Rect TileSet::sourceRect(int tileId) const noexcept {
  if (tileId < 0 || columns <= 0) return Rect{};
  const int column = tileId % columns;
  const int row = tileId / columns;
  return Rect{static_cast<Scalar>(margin + column * (tileWidth + spacing)),
              static_cast<Scalar>(margin + row * (tileHeight + spacing)), static_cast<Scalar>(tileWidth),
              static_cast<Scalar>(tileHeight)};
}

void TileLayer::resize(int columns, int rows) {
  width = maxOf(columns, 0);
  height = maxOf(rows, 0);
  tiles.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), Tile{});
}

Tile* TileLayer::at(int x, int y) noexcept {
  if (x < 0 || y < 0 || x >= width || y >= height) return nullptr;
  return &tiles[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}

const Tile* TileLayer::at(int x, int y) const noexcept {
  if (x < 0 || y < 0 || x >= width || y >= height) return nullptr;
  return &tiles[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}

void TileLayer::set(int x, int y, int tileId) {
  Tile* tile = at(x, y);
  if (tile == nullptr) return;
  tile->tileId = tileId;
}

void TileLayer::fill(int tileId) {
  for (auto& tile : tiles) tile.tileId = tileId;
}

Vec2 TileLayer::tilePosition(int x, int y) const noexcept {
  return Vec2{offsetX + static_cast<Scalar>(x) * tileWidth, offsetY + static_cast<Scalar>(y) * tileHeight};
}

Rect TileLayer::bounds() const noexcept {
  return Rect{offsetX, offsetY, static_cast<Scalar>(width) * tileWidth, static_cast<Scalar>(height) * tileHeight};
}

TileLayer* TileMap::layer(const std::string& layerName) noexcept {
  for (auto& layer : layers) {
    if (layer.name == layerName) return &layer;
  }
  return nullptr;
}

const TileLayer* TileMap::layer(const std::string& layerName) const noexcept {
  for (const auto& layer : layers) {
    if (layer.name == layerName) return &layer;
  }
  return nullptr;
}

TileLayer& TileMap::addLayer(const std::string& layerName, int columns, int rows) {
  TileLayer layer;
  layer.name = layerName;
  layer.tileWidth = tileWidth;
  layer.tileHeight = tileHeight;
  layer.resize(columns, rows);
  layers.push_back(std::move(layer));
  return layers.back();
}

const TileSet* TileMap::tileSetFor(int tileId) const noexcept {
  if (tileId < 0) return nullptr;
  int offset = 0;
  for (const auto& tileSet : tileSets) {
    if (tileId < offset + tileSet.tileCount()) return &tileSet;
    offset += tileSet.tileCount();
  }
  if (tileSets.size() == 1) return &tileSets.front();
  return nullptr;
}

Rect TileMap::sourceRect(int tileId) const noexcept {
  const TileSet* tileSet = tileSetFor(tileId);
  if (tileSet == nullptr) return Rect{};
  int offset = 0;
  for (const auto& candidate : tileSets) {
    if (&candidate == tileSet) break;
    offset += candidate.tileCount();
  }
  return tileSet->sourceRect(tileId - offset);
}

Rect TileMap::bounds() const noexcept {
  return Rect{0, 0, static_cast<Scalar>(width) * tileWidth, static_cast<Scalar>(height) * tileHeight};
}

std::vector<ObjectDefinition> TileMap::objectsNamed(const std::string& objectName) const {
  std::vector<ObjectDefinition> out;
  for (const auto& object : objects) {
    if (object.name == objectName) out.push_back(object);
  }
  return out;
}

void TileMap::clear() {
  layers.clear();
  objects.clear();
  tileSets.clear();
  width = 0;
  height = 0;
}

bool TileMapLoader::parse(TileMap& map, const std::string& json) {
  map.clear();
  JsonCursor cursor{json.data(), json.size(), 0};
  if (!consume(cursor, '{')) return false;
  std::string key;
  bool hasValue = false;
  while (parseKeyValue(cursor, key, hasValue)) {
    if (!hasValue) break;
    if (key == "name") {
      parseString(cursor, map.name);
    } else if (key == "width") {
      double value = 0.0;
      if (parseNumber(cursor, value)) map.width = static_cast<int>(value);
    } else if (key == "height") {
      double value = 0.0;
      if (parseNumber(cursor, value)) map.height = static_cast<int>(value);
    } else if (key == "tileWidth") {
      double value = 0.0;
      if (parseNumber(cursor, value)) map.tileWidth = static_cast<Scalar>(value);
    } else if (key == "tileHeight") {
      double value = 0.0;
      if (parseNumber(cursor, value)) map.tileHeight = static_cast<Scalar>(value);
    } else if (key == "tileSets" || key == "tilesets") {
      if (!parseTileSets(cursor, map)) return false;
    } else if (key == "layers") {
      if (!parseLayers(cursor, map)) return false;
    } else if (key == "objects") {
      if (!parseObjects(cursor, map)) return false;
    } else if (!skipValue(cursor)) {
      return false;
    }
    skipSpace(cursor);
    if (consume(cursor, ',')) continue;
    consume(cursor, '}');
    break;
  }
  return map.width > 0 && map.height > 0;
}

bool TileMapLoader::loadFile(TileMap& map, const std::string& path) {
  std::FILE* file = std::fopen(path.c_str(), "rb");
  if (file == nullptr) return false;
  std::string content;
  char buffer[4096];
  std::size_t read = 0;
  while ((read = std::fread(buffer, 1, sizeof(buffer), file)) > 0) content.append(buffer, read);
  std::fclose(file);
  return parse(map, content);
}

std::string TileMapLoader::serialize(const TileMap& map) {
  std::string out;
  out.reserve(1024);
  out += "{\"name\":";
  appendEscaped(out, map.name);
  out += ",\"width\":" + std::to_string(map.width);
  out += ",\"height\":" + std::to_string(map.height);
  out += ",\"tileWidth\":" + std::to_string(static_cast<int>(map.tileWidth));
  out += ",\"tileHeight\":" + std::to_string(static_cast<int>(map.tileHeight));
  out += ",\"tileSets\":[";
  for (std::size_t index = 0; index < map.tileSets.size(); ++index) {
    const TileSet& tileSet = map.tileSets[index];
    if (index > 0) out.push_back(',');
    out += "{\"name\":";
    appendEscaped(out, tileSet.name);
    out += ",\"texture\":";
    appendEscaped(out, tileSet.textureId);
    out += ",\"tileWidth\":" + std::to_string(tileSet.tileWidth);
    out += ",\"tileHeight\":" + std::to_string(tileSet.tileHeight);
    out += ",\"columns\":" + std::to_string(tileSet.columns);
    out += ",\"rows\":" + std::to_string(tileSet.rows);
    out += ",\"margin\":" + std::to_string(tileSet.margin);
    out += ",\"spacing\":" + std::to_string(tileSet.spacing);
    out += "}";
  }
  out += "],\"layers\":[";
  for (std::size_t index = 0; index < map.layers.size(); ++index) {
    const TileLayer& layer = map.layers[index];
    if (index > 0) out.push_back(',');
    out += "{\"name\":";
    appendEscaped(out, layer.name);
    out += ",\"width\":" + std::to_string(layer.width);
    out += ",\"height\":" + std::to_string(layer.height);
    out += ",\"tileWidth\":" + std::to_string(static_cast<int>(layer.tileWidth));
    out += ",\"tileHeight\":" + std::to_string(static_cast<int>(layer.tileHeight));
    out += ",\"offsetX\":" + std::to_string(static_cast<int>(layer.offsetX));
    out += ",\"offsetY\":" + std::to_string(static_cast<int>(layer.offsetY));
    out += ",\"visible\":";
    out += layer.visible ? "true" : "false";
    out += ",\"data\":[";
    for (std::size_t tile = 0; tile < layer.tiles.size(); ++tile) {
      if (tile > 0) out.push_back(',');
      out += std::to_string(layer.tiles[tile].tileId + 1);
    }
    out += "]}";
  }
  out += "],\"objects\":[";
  for (std::size_t index = 0; index < map.objects.size(); ++index) {
    const ObjectDefinition& object = map.objects[index];
    if (index > 0) out.push_back(',');
    out += "{\"name\":";
    appendEscaped(out, object.name);
    out += ",\"type\":";
    appendEscaped(out, object.type);
    out += ",\"x\":" + std::to_string(static_cast<int>(object.rect.x));
    out += ",\"y\":" + std::to_string(static_cast<int>(object.rect.y));
    out += ",\"width\":" + std::to_string(static_cast<int>(object.rect.width));
    out += ",\"height\":" + std::to_string(static_cast<int>(object.rect.height));
    out += "}";
  }
  out += "]}";
  return out;
}

bool TileMapLoader::loadCsvLayer(TileLayer& layer, const std::string& csv) {
  std::vector<int> values;
  int current = 0;
  bool hasDigits = false;
  for (const char character : csv) {
    if (character >= '0' && character <= '9') {
      current = current * 10 + (character - '0');
      hasDigits = true;
      continue;
    }
    if (hasDigits) {
      values.push_back(current - 1);
      current = 0;
      hasDigits = false;
    }
  }
  if (hasDigits) values.push_back(current - 1);
  if (values.empty() || layer.width <= 0 || layer.height <= 0) return false;
  layer.resize(layer.width, layer.height);
  const std::size_t count = minOf(values.size(), layer.tiles.size());
  for (std::size_t index = 0; index < count; ++index) layer.tiles[index].tileId = values[index];
  return true;
}

std::string TileMapLoader::exportCsvLayer(const TileLayer& layer) {
  std::string out;
  out.reserve(layer.tiles.size() * 2);
  for (int row = 0; row < layer.height; ++row) {
    for (int column = 0; column < layer.width; ++column) {
      const Tile* tile = layer.at(column, row);
      out += std::to_string(tile == nullptr ? 0 : tile->tileId + 1);
      if (column + 1 < layer.width) out.push_back(',');
    }
    out.push_back('\n');
  }
  return out;
}

void TileMapRenderer::render(const TileMap& map, DrawList& list, const Rect& view) const {
  drawn_ = 0;
  culled_ = 0;
  for (const auto& layer : map.layers) {
    if (!layer.visible || layer.opacity <= epsilon) continue;
    renderLayer(map, layer, list, view);
  }
}

void TileMapRenderer::renderLayer(const TileMap& map, const TileLayer& layer, DrawList& list, const Rect& view) const {
  if (layer.tileWidth <= epsilon || layer.tileHeight <= epsilon) return;
  const Scalar left = maxOf(view.x, layer.offsetX);
  const Scalar top = maxOf(view.y, layer.offsetY);
  const Scalar right = minOf(view.x + view.width, layer.offsetX + static_cast<Scalar>(layer.width) * layer.tileWidth);
  const Scalar bottom = minOf(view.y + view.height, layer.offsetY + static_cast<Scalar>(layer.height) * layer.tileHeight);
  if (right <= left || bottom <= top) return;

  const int startColumn = maxOf(static_cast<int>((left - layer.offsetX) / layer.tileWidth), 0);
  const int startRow = maxOf(static_cast<int>((top - layer.offsetY) / layer.tileHeight), 0);
  const int endColumn = minOf(static_cast<int>((right - layer.offsetX) / layer.tileWidth) + 1, layer.width);
  const int endRow = minOf(static_cast<int>((bottom - layer.offsetY) / layer.tileHeight) + 1, layer.height);

  for (int row = startRow; row < endRow; ++row) {
    for (int column = startColumn; column < endColumn; ++column) {
      const Tile* tile = layer.at(column, row);
      if (tile == nullptr || tile->tileId < 0) {
        ++culled_;
        continue;
      }
      const TileSet* tileSet = map.tileSetFor(tile->tileId);
      if (tileSet == nullptr || tileSet->textureId.empty()) {
        ++culled_;
        continue;
      }
      const Vec2 position = layer.tilePosition(column, row);
      DrawCommand& command = list.begin(DrawCommandType::SpriteFrame);
      command.sprite.textureId = tileSet->textureId;
      command.sprite.source = map.sourceRect(tile->tileId);
      command.sprite.destination = Rect{position.x, position.y, layer.tileWidth, layer.tileHeight};
      command.sprite.flipX = tile->flippedX;
      command.sprite.flipY = tile->flippedY;
      command.transform.rotation = tile->rotation;
      command.alpha = layer.opacity;
      ++drawn_;
    }
  }
}

TileMapCollision buildCollision(const TileMap& map, const std::string& layerName, int solidTileIdFrom) {
  TileMapCollision collision;
  const TileLayer* layer = map.layer(layerName);
  if (layer == nullptr) return collision;
  collision.tileWidth = layer->tileWidth;
  collision.tileHeight = layer->tileHeight;
  for (int row = 0; row < layer->height; ++row) {
    for (int column = 0; column < layer->width; ++column) {
      const Tile* tile = layer->at(column, row);
      if (tile == nullptr || tile->tileId < solidTileIdFrom) continue;
      const Vec2 position = layer->tilePosition(column, row);
      collision.solids.push_back(Rect{position.x, position.y, layer->tileWidth, layer->tileHeight});
    }
  }
  return collision;
}

bool pointInCollision(const TileMapCollision& collision, const Vec2& point) {
  for (const auto& solid : collision.solids) {
    if (solid.contains(point)) return true;
  }
  return false;
}

bool aabbInCollision(const TileMapCollision& collision, const Aabb& area) {
  const Rect box{area.min.x, area.min.y, area.max.x - area.min.x, area.max.y - area.min.y};
  for (const auto& solid : collision.solids) {
    if (solid.overlaps(box)) return true;
  }
  return false;
}

}
