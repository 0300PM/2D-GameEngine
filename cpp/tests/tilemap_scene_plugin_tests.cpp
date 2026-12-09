#include "b2d/plugin/plugin.hpp"
#include "b2d/scene/scene_manager.hpp"
#include "b2d/tilemap/tilemap.hpp"

#include <cstdio>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

const char* mapJson = R"JSON({
  "name": "level-1",
  "width": 8,
  "height": 6,
  "tileWidth": 32,
  "tileHeight": 32,
  "tileSets": [
    { "name": "world", "texture": "tiles", "tileWidth": 32, "tileHeight": 32, "columns": 8, "rows": 8 }
  ],
  "layers": [
    { "name": "ground", "width": 8, "height": 6, "visible": true, "data": [1,1,1,1,1,1,1,1, 1,0,0,0,0,0,0,1, 1,0,0,0,0,0,0,1, 1,0,0,0,0,0,0,1, 1,0,0,0,0,0,0,1, 1,1,1,1,1,1,1,1] }
  ],
  "objects": [
    { "name": "spawn", "type": "player", "x": 64, "y": 96, "width": 32, "height": 32 }
  ]
})JSON";

void testTileMapParsing() {
  b2d::TileMap map;
  expect(b2d::TileMapLoader::parse(map, mapJson), "map parses");
  expect(map.width == 8 && map.height == 6, "map size");
  expect(map.tileSets.size() == 1, "tileset parsed");
  expect(map.layers.size() == 1, "layer parsed");
  b2d::TileLayer* ground = map.layer("ground");
  expect(ground != nullptr, "layer lookup by name");
  if (ground != nullptr) {
    expect(ground->tiles.size() == 48, "tile count");
    const b2d::Tile* corner = ground->at(0, 0);
    expect(corner != nullptr && corner->tileId == 0, "tile id decoded");
    const b2d::Tile* middle = ground->at(3, 3);
    expect(middle != nullptr && middle->tileId == -1, "empty tile decoded");
  }
  expect(map.objects.size() == 1, "object parsed");
  expect(map.objectsNamed("spawn").size() == 1, "object lookup");
  expect(map.sourceRect(0).width == 32, "source rect width");
  expect(map.sourceRect(9).x == 32, "source rect wraps by columns");
}

void testTileMapRoundTrip() {
  b2d::TileMap map;
  (void)b2d::TileMapLoader::parse(map, mapJson);
  const std::string payload = b2d::TileMapLoader::serialize(map);
  b2d::TileMap restored;
  expect(b2d::TileMapLoader::parse(restored, payload), "serialized map parses");
  expect(restored.width == map.width && restored.height == map.height, "size round trips");
  expect(restored.layers.size() == map.layers.size(), "layers round trip");
  if (!restored.layers.empty() && !map.layers.empty()) {
    expect(restored.layers.front().tiles.size() == map.layers.front().tiles.size(), "tiles round trip");
  }
  expect(restored.objects.size() == map.objects.size(), "objects round trip");
}

void testTileMapRenderAndCollision() {
  b2d::TileMap map;
  (void)b2d::TileMapLoader::parse(map, mapJson);
  b2d::TileMapRenderer renderer;
  b2d::DrawList list;
  renderer.render(map, list, b2d::Rect{0, 0, 256, 192});
  expect(renderer.drawnTiles() > 0, "tiles drawn");
  expect(list.size() == renderer.drawnTiles(), "draw commands match tiles");
  renderer.render(map, list, b2d::Rect{10000, 10000, 64, 64});
  expect(renderer.drawnTiles() == 0, "offscreen tiles culled");

  const b2d::TileMapCollision collision = b2d::buildCollision(map, "ground", 0);
  expect(!collision.solids.empty(), "collision built");
  expect(b2d::pointInCollision(collision, b2d::Vec2{16, 16}), "point in solid tile");
  expect(!b2d::pointInCollision(collision, b2d::Vec2{112, 112}), "point in empty tile");
  expect(b2d::aabbInCollision(collision, b2d::Aabb{b2d::Vec2{0, 0}, b2d::Vec2{32, 32}}), "aabb overlaps solid");

  b2d::TileLayer csv;
  csv.width = 3;
  csv.height = 2;
  expect(b2d::TileMapLoader::loadCsvLayer(csv, "1,1,1\n0,0,1\n"), "csv layer loads");
  expect(csv.at(0, 0) != nullptr && csv.at(0, 0)->tileId == 0, "csv tile decoded");
  expect(csv.at(0, 1) != nullptr && csv.at(0, 1)->tileId == -1, "csv empty tile decoded");
  expect(!b2d::TileMapLoader::exportCsvLayer(csv).empty(), "csv export works");
}

void testSceneManager() {
  b2d::EventBus events;
  b2d::Scheduler scheduler;
  b2d::SceneManager scenes;
  scenes.attach(&events, &scheduler);

  struct CountingScene : b2d::FlowScene {
    int entered = 0;
    int exited = 0;
    int updates = 0;
    void onEnter() override { ++entered; }
    void onExit() override { ++exited; }
    void onUpdate(b2d::Scalar) override { ++updates; }
  };

  auto menu = std::make_unique<CountingScene>();
  auto play = std::make_unique<CountingScene>();
  CountingScene* menuRaw = menu.get();
  CountingScene* playRaw = play.get();
  expect(scenes.registerScene("menu", std::move(menu)), "register menu");
  expect(scenes.registerScene("play", std::move(play)), "register play");
  expect(!scenes.registerScene("menu", std::make_unique<CountingScene>()), "duplicate rejected");
  expect(scenes.sceneCount() == 2, "scene count");

  expect(scenes.start("menu"), "start menu");
  expect(menuRaw->entered == 1, "menu entered");
  scenes.update(b2d::Scalar{0.016f});
  expect(menuRaw->updates == 1, "menu updated");

  std::string changedTo;
  events.on<b2d::SceneChangeEvent>("scene.changed", [&changedTo](const b2d::SceneChangeEvent& event) { changedTo = event.to; });

  b2d::TransitionOptions options;
  options.type = b2d::TransitionType::None;
  expect(scenes.change("play", options), "change to play");
  expect(menuRaw->exited == 1, "menu exited");
  expect(playRaw->entered == 1, "play entered");
  expect(scenes.activeName() == "play", "active name is play");
  expect(changedTo == "play", "scene change event emitted");

  b2d::TransitionOptions fade;
  fade.type = b2d::TransitionType::Fade;
  fade.duration = b2d::Scalar{0.2f};
  expect(scenes.change("menu", fade), "change with fade");
  expect(scenes.transitioning(), "transition active");
  scenes.update(b2d::Scalar{0.1f});
  expect(scenes.activeName() == "play", "scene unchanged mid transition");
  b2d::DrawList list;
  scenes.render(list, b2d::Rect{0, 0, 320, 240});
  expect(list.size() > 0, "transition draws overlay");
  scenes.update(b2d::Scalar{0.15f});
  expect(!scenes.transitioning(), "transition finished");
  expect(scenes.activeName() == "menu", "pending scene applied");

  scenes.pause();
  expect(scenes.paused(), "scenes paused");
  const int before = menuRaw->updates;
  scenes.update(b2d::Scalar{0.016f});
  expect(menuRaw->updates == before, "paused scene does not update");
  scenes.resume();
  scenes.restart();
  expect(menuRaw->entered >= 2, "restart re-enters scene");
  expect(scenes.unregisterScene("play"), "unregister play");
  expect(scenes.sceneCount() == 1, "scene count after unregister");
}

void testPluginManager() {
  b2d::World world;
  b2d::EventBus events;
  b2d::PluginManager plugins(world, events);

  struct SamplePlugin : b2d::Plugin {
    b2d::PluginInfo info() const override {
      b2d::PluginInfo value;
      value.id = "sample";
      value.version = "1.2.0";
      value.priority = 10;
      return value;
    }
    bool onInitialize(b2d::PluginContext& context) override {
      context.setService(this);
      return true;
    }
    void onStart(b2d::PluginContext& context) override { started = true; }
    void onUpdate(b2d::PluginContext& context, b2d::Scalar) override { ++updates; }
    bool started = false;
    int updates = 0;
  };

  struct DependentPlugin : b2d::Plugin {
    b2d::PluginInfo info() const override {
      b2d::PluginInfo value;
      value.id = "dependent";
      value.priority = 1;
      value.dependencies = {"sample"};
      return value;
    }
    bool onInitialize(b2d::PluginContext&) override { return true; }
  };

  auto sample = std::make_unique<SamplePlugin>();
  SamplePlugin* raw = sample.get();
  expect(plugins.registerPlugin(std::move(sample)), "register sample plugin");
  expect(plugins.registerPlugin(std::make_unique<DependentPlugin>()), "register dependent plugin");
  expect(!plugins.registerPlugin(std::make_unique<SamplePlugin>()), "duplicate plugin rejected");
  expect(plugins.count() == 2, "plugin count");
  expect(plugins.ids().front() == "sample", "higher priority first");

  expect(plugins.initializeAll(), "plugins initialize");
  plugins.startAll();
  expect(raw->started, "plugin started");
  expect(plugins.state("sample") == b2d::PluginState::Started, "state started");
  expect(plugins.context().service<SamplePlugin>() == raw, "service lookup");
  plugins.updateAll(b2d::Scalar{0.016f});
  expect(raw->updates == 1, "plugin update called");
  plugins.stopAll();
  plugins.shutdownAll();
  expect(plugins.state("sample") == b2d::PluginState::Stopped, "state stopped");
  expect(plugins.unregisterPlugin("sample"), "unregister plugin");
  expect(!plugins.has("sample"), "plugin removed");
}

}

int main() {
  testTileMapParsing();
  testTileMapRoundTrip();
  testTileMapRenderAndCollision();
  testSceneManager();
  testPluginManager();
  if (failures == 0) std::printf("tilemap, scene and plugin tests passed\n");
  return failures == 0 ? 0 : 1;
}
