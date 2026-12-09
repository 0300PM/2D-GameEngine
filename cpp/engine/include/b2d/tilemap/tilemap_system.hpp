#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/physics/physics_system.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class TileFlags : std::uint8_t {
  None = 0,
  FlipX = 1,
  FlipY = 2,
  Rotate90 = 4,
  Rotate180 = 8,
  Rotate270 = 16,
  Solid = 32,
  OneWay = 64,
  Trigger = 128
};

[[nodiscard]] constexpr TileFlags operator|(TileFlags left, TileFlags right) noexcept {
  return static_cast<TileFlags>(static_cast<std::uint8_t>(left) | static_cast<std::uint8_t>(right));
}

[[nodiscard]] constexpr TileFlags operator&(TileFlags left, TileFlags right) noexcept {
  return static_cast<TileFlags>(static_cast<std::uint8_t>(left) & static_cast<std::uint8_t>(right));
}

[[nodiscard]] constexpr bool hasFlag(TileFlags value, TileFlags flag) noexcept {
  return (value & flag) != TileFlags::None;
}

struct TileCell {
  int tileId = -1;
  TileFlags flags = TileFlags::None;

  [[nodiscard]] bool empty() const noexcept { return tileId < 0; }
  [[nodiscard]] bool solid() const noexcept { return !empty() && hasFlag(flags, TileFlags::Solid); }
};

struct TilesetRegion {
  int firstTileId = 1;
  int columns = 8;
  int rows = 8;
  int tileWidth = 32;
  int tileHeight = 32;
  int margin = 0;
  int spacing = 0;
};

class Tileset {
 public:
  Tileset() = default;
  Tileset(std::string name, std::string textureId, const TilesetRegion& region);

  [[nodiscard]] const std::string& name() const noexcept { return name_; }
  [[nodiscard]] const std::string& textureId() const noexcept { return textureId_; }
  [[nodiscard]] const TilesetRegion& region() const noexcept { return region_; }
  void setRegion(const TilesetRegion& region) noexcept { region_ = region; }

  [[nodiscard]] int tileCount() const noexcept { return region_.columns * region_.rows; }
  [[nodiscard]] int lastTileId() const noexcept { return region_.firstTileId + tileCount() - 1; }
  [[nodiscard]] bool contains(int tileId) const noexcept;
  [[nodiscard]] Vec2 cellOf(int tileId) const noexcept;
  [[nodiscard]] Rect sourceRect(int tileId) const noexcept;
  [[nodiscard]] Rect destinationRect(int tileId, const Vec2& origin, Scalar tileWidth, Scalar tileHeight) const noexcept;
  [[nodiscard]] Vec2 tileSize() const noexcept;

 private:
  std::string name_;
  std::string textureId_;
  TilesetRegion region_{};
};

struct TileLayerGrid {
  std::string name;
  int width = 0;
  int height = 0;
  Scalar opacity = Scalar{1};
  bool visible = true;
  bool collision = true;
  Vec2 offset{};
  std::vector<TileCell> cells;

  void resize(int columns, int rows);
  [[nodiscard]] bool inside(int x, int y) const noexcept;
  [[nodiscard]] TileCell* at(int x, int y) noexcept;
  [[nodiscard]] const TileCell* at(int x, int y) const noexcept;
  [[nodiscard]] int tileAt(int x, int y) const noexcept;
  void setTile(int x, int y, int tileId, TileFlags flags = TileFlags::None);
  void fill(int tileId, TileFlags flags = TileFlags::None);
  void clear();
  [[nodiscard]] std::size_t count(int tileId) const noexcept;
};

struct TilemapSettings {
  Scalar tileWidth = Scalar{32};
  Scalar tileHeight = Scalar{32};
  Vec2 origin{};
  bool yDown = true;
};

class Tilemap {
 public:
  Tilemap() = default;
  explicit Tilemap(TilemapSettings settings);

  [[nodiscard]] const TilemapSettings& settings() const noexcept { return settings_; }
  void setSettings(const TilemapSettings& settings) noexcept { settings_ = settings; }

  [[nodiscard]] int width() const noexcept { return width_; }
  [[nodiscard]] int height() const noexcept { return height_; }
  void resize(int columns, int rows);

  [[nodiscard]] Tileset& addTileset(const std::string& name, const std::string& textureId, const TilesetRegion& region);
  [[nodiscard]] const std::vector<Tileset>& tilesets() const noexcept { return tilesets_; }
  [[nodiscard]] const Tileset* tilesetFor(int tileId) const noexcept;
  [[nodiscard]] const Tileset* tilesetNamed(const std::string& name) const noexcept;

  [[nodiscard]] TileLayerGrid& addLayer(const std::string& name);
  [[nodiscard]] TileLayerGrid* layer(const std::string& name) noexcept;
  [[nodiscard]] const TileLayerGrid* layer(const std::string& name) const noexcept;
  [[nodiscard]] std::vector<TileLayerGrid>& layers() noexcept { return layers_; }
  [[nodiscard]] const std::vector<TileLayerGrid>& layers() const noexcept { return layers_; }
  [[nodiscard]] std::size_t layerCount() const noexcept { return layers_.size(); }
  [[nodiscard]] bool removeLayer(const std::string& name);
  void moveLayer(const std::string& name, int newIndex);

  [[nodiscard]] Vec2 tileOrigin(int x, int y) const noexcept;
  [[nodiscard]] Vec2 cellCenter(int x, int y) const noexcept;
  [[nodiscard]] Vec2 worldToCell(const Vec2& point) const noexcept;
  [[nodiscard]] Rect tileRect(int x, int y) const noexcept;
  [[nodiscard]] Rect bounds() const noexcept;
  [[nodiscard]] Aabb worldBounds() const noexcept;

  [[nodiscard]] int topLayerTileAt(int x, int y) const noexcept;
  [[nodiscard]] int topLayerTileAtWorld(const Vec2& point) const noexcept;
  [[nodiscard]] bool solidAt(int x, int y) const noexcept;
  [[nodiscard]] bool solidAtWorld(const Vec2& point) const noexcept;
  [[nodiscard]] std::vector<Vec2> solidCells() const;

  void clear();

 private:
  TilemapSettings settings_{};
  int width_ = 0;
  int height_ = 0;
  std::vector<Tileset> tilesets_;
  std::vector<TileLayerGrid> layers_;
};

struct TileDrawCommand {
  std::string textureId;
  Rect source{};
  Rect destination{};
  Color tint = Color::white();
  TileFlags flags = TileFlags::None;
  int layerIndex = 0;
};

class TilemapRenderer {
 public:
  void setCullingEnabled(bool value) noexcept { culling_ = value; }
  [[nodiscard]] bool cullingEnabled() const noexcept { return culling_; }
  [[nodiscard]] std::vector<TileDrawCommand> build(const Tilemap& map, const Rect& view) const;
  [[nodiscard]] std::size_t drawnTiles() const noexcept { return drawn_; }
  [[nodiscard]] std::size_t culledTiles() const noexcept { return culled_; }

 private:
  bool culling_ = true;
  mutable std::size_t drawn_ = 0;
  mutable std::size_t culled_ = 0;
};

struct AutotileRule {
  int baseTileId = 0;
  int topLeft = -1;
  int top = -1;
  int topRight = -1;
  int left = -1;
  int center = -1;
  int right = -1;
  int bottomLeft = -1;
  int bottom = -1;
  int bottomRight = -1;
  bool cornerInner = true;

  [[nodiscard]] int pick(bool up, bool down, bool west, bool east, bool northWest, bool northEast, bool southWest, bool southEast) const noexcept;
  [[nodiscard]] static AutotileRule simple(int centerTileId, int edgeTileId, int cornerTileId);
  [[nodiscard]] static AutotileRule blob(int firstTileId);
};

class Autotiler {
 public:
  void addRule(const AutotileRule& rule);
  void clearRules();
  [[nodiscard]] std::size_t ruleCount() const noexcept { return rules_.size(); }

  void apply(TileLayerGrid& layer, const AutotileRule& rule, int seedTileId);
  void applyAll(TileLayerGrid& layer, int seedTileId);
  [[nodiscard]] static int bitMask(const TileLayerGrid& layer, int x, int y, int seedTileId);

 private:
  std::vector<AutotileRule> rules_;
};

struct TileCollisionOptions {
  std::string layerName;
  bool mergeHorizontal = true;
  bool mergeVertical = true;
  CollisionLayer collisionLayerValue = collisionLayer(0);
  CollisionLayer collisionMask = 0xffffffffu;
};

class TilemapCollider {
 public:
  [[nodiscard]] std::vector<Rect> collect(const Tilemap& map, const TileCollisionOptions& options) const;
  [[nodiscard]] std::size_t build(const Tilemap& map, const TileCollisionOptions& options, PhysicsSystem& physics) const;
  [[nodiscard]] std::vector<std::uint32_t> createdBodies() const noexcept { return bodies_; }

 private:
  mutable std::vector<std::uint32_t> bodies_;
};

struct TiledMapData {
  std::string name;
  TilemapSettings settings{};
  int width = 0;
  int height = 0;
  std::vector<Tileset> tilesets;
  std::vector<TileLayerGrid> layers;
  std::unordered_map<std::string, std::string> properties;
};

class TiledImporter {
 public:
  [[nodiscard]] static bool importJson(Tilemap& target, const std::string& json, std::string* error = nullptr);
  [[nodiscard]] static bool importFile(Tilemap& target, const std::string& path, std::string* error = nullptr);
  [[nodiscard]] static bool importCsvLayer(TileLayerGrid& layer, const std::string& csv, int firstTileId = 1);
  [[nodiscard]] static std::string toCsv(const TileLayerGrid& layer);
};

struct MapEditorSettings {
  Scalar gridOpacity = Scalar{0.35f};
  Color gridColor = Color{1, 1, 1, 1};
  bool snapToGrid = true;
  bool autoLayerCreate = true;
};

class TilemapEditor {
 public:
  explicit TilemapEditor(Tilemap& target);

  [[nodiscard]] const Tilemap& map() const noexcept { return *map_; }
  [[nodiscard]] Tilemap& map() noexcept { return *map_; }
  [[nodiscard]] const TilemapSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] MapEditorSettings& editorSettings() noexcept { return editor_; }

  [[nodiscard]] const std::string& activeLayer() const noexcept { return activeLayer_; }
  bool setActiveLayer(const std::string& name);
  void setBrush(int tileId, TileFlags flags = TileFlags::None) noexcept;
  [[nodiscard]] int brushTile() const noexcept { return brushTile_; }
  [[nodiscard]] TileFlags brushFlags() const noexcept { return brushFlags_; }

  bool paint(const Vec2& worldPoint);
  bool erase(const Vec2& worldPoint);
  std::size_t paintLine(const Vec2& from, const Vec2& to);
  std::size_t fill(const Vec2& worldPoint, int tileId);
  std::size_t floodFill(const Vec2& worldPoint);
  bool pick(const Vec2& worldPoint);

  void beginStroke();
  void endStroke();
  [[nodiscard]] bool canUndo() const noexcept { return !undo_.empty(); }
  [[nodiscard]] bool canRedo() const noexcept { return !redo_.empty(); }
  [[nodiscard]] bool undo();
  [[nodiscard]] bool redo();
  [[nodiscard]] std::size_t undoDepth() const noexcept { return undo_.size(); }

  [[nodiscard]] bool resize(int columns, int rows);
  [[nodiscard]] bool addLayer(const std::string& name);
  [[nodiscard]] bool removeLayer(const std::string& name);
  void setGridVisible(bool value) noexcept { gridVisible_ = value; }
  [[nodiscard]] bool gridVisible() const noexcept { return gridVisible_; }

 private:
  struct Snapshot {
    std::string layer;
    std::vector<TileCell> cells;
    int width = 0;
    int height = 0;
  };

  void pushUndo();
  [[nodiscard]] TileLayerGrid* activeGrid() noexcept;

  Tilemap* map_ = nullptr;
  TilemapSettings settings_{};
  MapEditorSettings editor_{};
  std::string activeLayer_;
  int brushTile_ = 0;
  TileFlags brushFlags_ = TileFlags::None;
  bool gridVisible_ = true;
  bool strokeOpen_ = false;
  std::vector<Snapshot> undo_;
  std::vector<Snapshot> redo_;
};

}
