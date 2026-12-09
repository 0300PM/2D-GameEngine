#include "b2d/tilemap/tilemap_system.hpp"

#include <cstdio>

namespace {

int failures = 0;

void expect(bool condition, const char* label) {
  if (condition) return;
  std::printf("FAIL: %s\n", label);
  ++failures;
}

void testGrid() {
  b2d::TileLayerGrid grid;
  grid.resize(4, 3);
  expect(grid.width == 4 && grid.height == 3, "grid resize");
  expect(grid.cells.size() == 12, "grid cell count");
  grid.setTile(1, 1, 7);
  expect(grid.tileAt(1, 1) == 7, "grid set tile");
  expect(grid.at(9, 9) == nullptr, "grid out of range");
  expect(grid.tileAt(-1, 0) == -1, "grid negative");
  grid.fill(3);
  expect(grid.count(3) == 12, "grid fill");
  grid.clear();
  expect(grid.count(3) == 0, "grid clear");
}

void testTileset() {
  b2d::TilesetRegion region;
  region.firstTileId = 1;
  region.columns = 4;
  region.rows = 4;
  region.tileWidth = 16;
  region.tileHeight = 16;
  region.margin = 2;
  region.spacing = 1;
  b2d::Tileset tileset("terrain", "tiles.png", region);
  expect(tileset.tileCount() == 16, "tileset tile count");
  expect(tileset.contains(1) && tileset.contains(16), "tileset contains");
  expect(!tileset.contains(17), "tileset rejects");
  const b2d::Rect source = tileset.sourceRect(6);
  expect(source.x == b2d::Scalar{19}, "tileset source x");
  expect(source.y == b2d::Scalar{19}, "tileset source y");
  expect(source.width == b2d::Scalar{16}, "tileset source width");
}

void testTilemap() {
  b2d::TilemapSettings settings;
  settings.tileWidth = b2d::Scalar{32};
  settings.tileHeight = b2d::Scalar{32};
  b2d::Tilemap map(settings);
  map.resize(10, 8);
  expect(map.width() == 10 && map.height() == 8, "map resize");

  b2d::TilesetRegion region;
  region.firstTileId = 1;
  region.columns = 8;
  region.rows = 8;
  (void)map.addTileset("terrain", "tiles.png", region);
  expect(map.tilesetFor(5) != nullptr, "map tileset lookup");
  expect(map.tilesetNamed("terrain") != nullptr, "map tileset by name");

  (void)map.addLayer("ground");
  (void)map.addLayer("decor");
  b2d::TileLayerGrid* groundPtr = map.layer("ground");
  b2d::TileLayerGrid* decorPtr = map.layer("decor");
  expect(groundPtr != nullptr && decorPtr != nullptr, "map layers exist");
  b2d::TileLayerGrid& ground = *groundPtr;
  b2d::TileLayerGrid& decor = *decorPtr;
  expect(map.layerCount() == 2, "map layer count");
  expect(map.layer("ground") == &ground, "map layer lookup");
  expect(map.layer("decor") == &decor, "map second layer");

  ground.setTile(2, 3, 5, b2d::TileFlags::Solid);
  expect(ground.tileAt(2, 3) == 5, "map paint");
  expect(ground.at(2, 3)->solid(), "map solid flag");
  expect(map.solidAt(2, 3), "map solid lookup");
  expect(!map.solidAt(0, 0), "map empty not solid");

  const b2d::Vec2 cell = map.worldToCell(b2d::Vec2{80, 112});
  expect(cell.x == b2d::Scalar{2} && cell.y == b2d::Scalar{3}, "map world to cell");
  expect(map.topLayerTileAtWorld(b2d::Vec2{80, 112}) == 5, "map top layer tile");

  decor.setTile(2, 3, 9);
  expect(map.topLayerTileAt(2, 3) == 9, "map top layer overrides");
  decor.visible = false;
  expect(map.topLayerTileAt(2, 3) == 5, "map hidden layer skipped");

  expect(map.bounds().width == b2d::Scalar{320}, "map bounds width");
  expect(map.solidCells().size() == 1, "map solid cells");

  map.moveLayer("decor", 0);
  expect(map.layers().front().name == "decor", "map move layer");
  expect(map.removeLayer("decor"), "map remove layer");
  expect(map.layerCount() == 1, "map layer removed");
}

void testRenderer() {
  b2d::TilemapSettings settings;
  b2d::Tilemap map(settings);
  map.resize(20, 20);
  b2d::TilesetRegion region;
  region.firstTileId = 1;
  (void)map.addTileset("terrain", "tiles.png", region);
  (void)map.addLayer("ground");
  b2d::TileLayerGrid& ground = *map.layer("ground");
  for (int y = 0; y < 20; ++y) {
    for (int x = 0; x < 20; ++x) ground.setTile(x, y, 1 + (x + y) % 4);
  }
  b2d::TilemapRenderer renderer;
  const b2d::Rect view{0, 0, 128, 128};
  const std::vector<b2d::TileDrawCommand> visible = renderer.build(map, view);
  expect(!visible.empty(), "renderer visible tiles");
  expect(renderer.drawnTiles() < 400, "renderer culls");
  expect(renderer.culledTiles() > 0, "renderer culled count");
  expect(visible.front().textureId == "tiles.png", "renderer texture id");
  renderer.setCullingEnabled(false);
  (void)renderer.build(map, view);
  expect(renderer.drawnTiles() == 400, "renderer draws all without culling");
}

void testAutotile() {
  b2d::TileLayerGrid grid;
  grid.resize(5, 5);
  for (int y = 1; y <= 3; ++y) {
    for (int x = 1; x <= 3; ++x) grid.setTile(x, y, 1);
  }
  const b2d::AutotileRule rule = b2d::AutotileRule::blob(100);
  b2d::Autotiler autotiler;
  autotiler.addRule(rule);
  expect(autotiler.ruleCount() == 1, "autotiler rule count");
  const int centerMask = b2d::Autotiler::bitMask(grid, 2, 2, 1);
  expect(centerMask == 255, "autotiler full mask");
  autotiler.apply(grid, rule, 1);
  expect(grid.tileAt(2, 2) == 104, "autotiler center tile");
  expect(grid.tileAt(1, 1) == 100, "autotiler corner tile");
  expect(grid.tileAt(2, 1) == 101, "autotiler top tile");
  expect(grid.tileAt(1, 2) == 103, "autotiler left tile");

  b2d::TileLayerGrid second;
  second.resize(3, 3);
  second.setTile(1, 1, 1);
  autotiler.applyAll(second, 1);
  expect(second.tileAt(1, 1) == 100, "autotiler isolated tile");

  const b2d::AutotileRule simple = b2d::AutotileRule::simple(10, 11, 12);
  expect(simple.center == 10 && simple.top == 11 && simple.topLeft == 12, "autotile simple rule");
}

void testCollision() {
  b2d::TilemapSettings settings;
  b2d::Tilemap map(settings);
  map.resize(10, 3);
  (void)map.addLayer("ground");
  b2d::TileLayerGrid& ground = *map.layer("ground");
  for (int x = 0; x < 10; ++x) ground.setTile(x, 2, 1, b2d::TileFlags::Solid);

  b2d::TileCollisionOptions options;
  options.layerName = "ground";
  b2d::TilemapCollider collider;
  const std::vector<b2d::Rect> merged = collider.collect(map, options);
  expect(merged.size() == 1, "collider merges row");
  expect(merged.front().width == b2d::Scalar{320}, "collider merged width");

  options.mergeHorizontal = false;
  const std::vector<b2d::Rect> unmerged = collider.collect(map, options);
  expect(unmerged.size() == 10, "collider unmerged row");

  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 600});
  const std::size_t bodies = collider.build(map, b2d::TileCollisionOptions{"ground", true, true}, physics);
  expect(bodies == 1, "collider builds bodies");
  const std::uint32_t player = physics.createDynamic(b2d::ColliderShape::box(24, 32), b2d::Vec2{100, 0});
  for (int frame = 0; frame < 180; ++frame) physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.body(player)->position().y < b2d::Scalar{100}, "player lands on tilemap");
  expect(physics.grounded(player), "player grounded on tilemap");
}

void testImport() {
  const std::string json = R"({"width":4,"height":3,"tilewidth":16,"tileheight":16,
    "tilesets":[{"firstgid":1,"name":"terrain","image":"tiles.png","tilewidth":16,"tileheight":16,"columns":4,"tilecount":16}],
    "layers":[{"type":"tilelayer","name":"ground","width":4,"height":3,"visible":true,"opacity":1,
    "data":[1,2,0,0,3,4,0,0,0,0,5,0]}]})";
  b2d::Tilemap map;
  std::string error;
  expect(b2d::TiledImporter::importJson(map, json, &error), "import tiled json");
  expect(map.width() == 4 && map.height() == 3, "import map size");
  expect(map.tilesets().size() == 1, "import tileset");
  expect(map.tilesets().front().textureId() == "tiles.png", "import tileset image");
  expect(map.layerCount() == 1, "import layer");
  const b2d::TileLayerGrid* ground = map.layer("ground");
  expect(ground != nullptr, "import layer name");
  expect(ground->tileAt(0, 0) == 1 && ground->tileAt(1, 1) == 4, "import tile data");
  expect(ground->tileAt(2, 0) == -1, "import empty tile");

  b2d::TileLayerGrid csvLayer;
  expect(b2d::TiledImporter::importCsvLayer(csvLayer, "1,2,3\n4,5,6\n", 1), "import csv");
  expect(csvLayer.width == 3 && csvLayer.height == 2, "import csv size");
  expect(csvLayer.tileAt(2, 1) == 6, "import csv data");
  const std::string exported = b2d::TiledImporter::toCsv(csvLayer);
  expect(exported.find("1,2,3") == 0, "export csv");

  b2d::Tilemap broken;
  expect(!b2d::TiledImporter::importJson(broken, "", &error), "import rejects empty");
}

void testEditor() {
  b2d::TilemapSettings settings;
  b2d::Tilemap map(settings);
  map.resize(16, 16);
  (void)map.addLayer("ground");
  b2d::TilemapEditor editor(map);
  expect(editor.activeLayer() == "ground", "editor active layer");
  expect(editor.setActiveLayer("missing") == false, "editor missing layer");
  expect(editor.addLayer("decor"), "editor add layer");
  expect(editor.setActiveLayer("decor"), "editor switch layer");

  editor.setBrush(7, b2d::TileFlags::Solid);
  expect(editor.paint(b2d::Vec2{40, 40}), "editor paint");
  expect(map.layer("decor")->tileAt(1, 1) == 7, "editor painted tile");
  expect(map.layer("decor")->at(1, 1)->solid(), "editor painted solid");

  editor.beginStroke();
  expect(editor.paintLine(b2d::Vec2{0, 0}, b2d::Vec2{96, 0}) == 4, "editor paint line");
  editor.endStroke();
  expect(map.layer("decor")->tileAt(3, 0) == 7, "editor line tile");

  editor.setBrush(9);
  const std::size_t filled = editor.floodFill(b2d::Vec2{40, 40});
  expect(filled > 0, "editor flood fill");
  expect(map.layer("decor")->tileAt(1, 1) == 9, "editor flood tile");

  expect(editor.canUndo(), "editor undo available");
  expect(editor.undo(), "editor undo works");
  expect(map.layer("decor")->tileAt(1, 1) == 7, "editor undo restores");
  expect(editor.canRedo(), "editor redo available");
  expect(editor.redo(), "editor redo works");
  expect(map.layer("decor")->tileAt(1, 1) == 9, "editor redo restores");

  expect(editor.pick(b2d::Vec2{40, 40}), "editor pick");
  expect(editor.brushTile() == 9, "editor picked brush");

  expect(editor.erase(b2d::Vec2{40, 40}), "editor erase");
  expect(map.layer("decor")->tileAt(1, 1) == -1, "editor erased tile");

  expect(editor.removeLayer("decor"), "editor remove layer");
  expect(editor.activeLayer() == "ground", "editor falls back layer");
}

}

int main() {
  testGrid();
  testTileset();
  testTilemap();
  testRenderer();
  testAutotile();
  testCollision();
  testImport();
  testEditor();
  if (failures == 0) {
    std::printf("tilemap system tests passed\n");
    return 0;
  }
  std::printf("%d tilemap tests failed\n", failures);
  return 1;
}
