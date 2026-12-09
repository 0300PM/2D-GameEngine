#pragma once

#include "b2d/math/vec.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct TileSet {
  std::string name;
  std::string textureId;
  int tileWidth = 32;
  int tileHeight = 32;
  int columns = 8;
  int rows = 8;
  int margin = 0;
  int spacing = 0;

  [[nodiscard]] Rect sourceRect(int tileId) const noexcept;
  [[nodiscard]] int tileCount() const noexcept { return columns * rows; }
};

struct Tile {
  int tileId = -1;
  bool flippedX = false;
  bool flippedY = false;
  Scalar rotation = Scalar{0};
};

struct TileLayer {
  std::string name;
  int width = 0;
  int height = 0;
  Scalar tileWidth = Scalar{32};
  Scalar tileHeight = Scalar{32};
  Scalar offsetX = Scalar{0};
  Scalar offsetY = Scalar{0};
  Scalar opacity = Scalar{1};
  bool visible = true;
  std::vector<Tile> tiles;

  void resize(int columns, int rows);
  [[nodiscard]] Tile* at(int x, int y) noexcept;
  [[nodiscard]] const Tile* at(int x, int y) const noexcept;
  void set(int x, int y, int tileId);
  void fill(int tileId);
  [[nodiscard]] Vec2 tilePosition(int x, int y) const noexcept;
  [[nodiscard]] Rect bounds() const noexcept;
};

struct ObjectDefinition {
  std::string name;
  std::string type;
  Rect rect{};
  bool ellipse = false;
  std::unordered_map<std::string, std::string> properties;
};

struct TileMap {
  std::string name;
  int width = 0;
  int height = 0;
  Scalar tileWidth = Scalar{32};
  Scalar tileHeight = Scalar{32};
  std::vector<TileSet> tileSets;
  std::vector<TileLayer> layers;
  std::vector<ObjectDefinition> objects;

  [[nodiscard]] TileLayer* layer(const std::string& layerName) noexcept;
  [[nodiscard]] const TileLayer* layer(const std::string& layerName) const noexcept;
  [[nodiscard]] TileLayer& addLayer(const std::string& layerName, int columns, int rows);
  [[nodiscard]] const TileSet* tileSetFor(int tileId) const noexcept;
  [[nodiscard]] Rect sourceRect(int tileId) const noexcept;
  [[nodiscard]] Rect bounds() const noexcept;
  [[nodiscard]] std::vector<ObjectDefinition> objectsNamed(const std::string& objectName) const;
  void clear();
};

struct TileMapCollision {
  std::vector<Rect> solids;
  Scalar tileWidth = Scalar{32};
  Scalar tileHeight = Scalar{32};
};

class TileMapLoader {
 public:
  [[nodiscard]] static bool loadFile(TileMap& map, const std::string& path);
  [[nodiscard]] static bool parse(TileMap& map, const std::string& json);
  [[nodiscard]] static std::string serialize(const TileMap& map);
  [[nodiscard]] static bool loadCsvLayer(TileLayer& layer, const std::string& csv);
  [[nodiscard]] static std::string exportCsvLayer(const TileLayer& layer);
};

class TileMapRenderer {
 public:
  void render(const TileMap& map, DrawList& list, const Rect& view) const;
  void renderLayer(const TileMap& map, const TileLayer& layer, DrawList& list, const Rect& view) const;
  [[nodiscard]] std::size_t drawnTiles() const noexcept { return drawn_; }
  [[nodiscard]] std::size_t culledTiles() const noexcept { return culled_; }

 private:
  mutable std::size_t drawn_ = 0;
  mutable std::size_t culled_ = 0;
};

[[nodiscard]] TileMapCollision buildCollision(const TileMap& map, const std::string& layerName, int solidTileIdFrom = 0);
[[nodiscard]] bool pointInCollision(const TileMapCollision& collision, const Vec2& point);
[[nodiscard]] bool aabbInCollision(const TileMapCollision& collision, const Aabb& area);

}
