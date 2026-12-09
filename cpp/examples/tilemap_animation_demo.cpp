#include "b2d/animation/animation_controller.hpp"
#include "b2d/tilemap/tilemap_system.hpp"

#include <cstdio>
#include <string>

namespace {

b2d::Tilemap buildWorld() {
  b2d::TilemapSettings settings;
  settings.tileWidth = b2d::Scalar{16};
  settings.tileHeight = b2d::Scalar{16};
  b2d::Tilemap map(settings);
  map.resize(24, 10);

  b2d::TilesetRegion region;
  region.firstTileId = 1;
  region.columns = 8;
  region.rows = 8;
  region.tileWidth = 16;
  region.tileHeight = 16;
  (void)map.addTileset("terrain", "terrain.png", region);

  (void)map.addLayer("ground");
  (void)map.addLayer("decor");
  b2d::TileLayerGrid* ground = map.layer("ground");
  b2d::TileLayerGrid* decor = map.layer("decor");
  if (ground == nullptr || decor == nullptr) return map;

  for (int x = 0; x < 24; ++x) {
    ground->setTile(x, 8, 1, b2d::TileFlags::Solid);
    ground->setTile(x, 9, 1, b2d::TileFlags::Solid);
  }
  for (int x = 6; x <= 10; ++x) {
    ground->setTile(x, 6, 1, b2d::TileFlags::Solid);
    ground->setTile(x, 7, 1, b2d::TileFlags::Solid);
  }
  for (int x = 14; x <= 17; ++x) ground->setTile(x, 5, 1, b2d::TileFlags::Solid);
  decor->setTile(2, 7, 9);
  decor->setTile(20, 7, 10);
  return map;
}

void reportMap(const b2d::Tilemap& map) {
  std::printf("%-24s %dx%d tiles, %.0fx%.0f px\n", "map", map.width(), map.height(), static_cast<double>(map.settings().tileWidth),
              static_cast<double>(map.settings().tileHeight));
  std::printf("%-24s %zu layers, %zu tilesets\n", "structure", map.layerCount(), map.tilesets().size());
  std::printf("%-24s %zu cells\n", "solid cells", map.solidCells().size());
  for (const b2d::TileLayerGrid& layer : map.layers()) {
    std::printf("%-24s %-8s %dx%d\n", "layer", layer.name.c_str(), layer.width, layer.height);
  }
}

void reportEditor(b2d::Tilemap& map) {
  b2d::TilemapEditor editor(map);
  (void)editor.addLayer("brush");
  (void)editor.setActiveLayer("brush");
  editor.setBrush(4, b2d::TileFlags::Solid);
  editor.beginStroke();
  const std::size_t painted = editor.paintLine(b2d::Vec2{40, 40}, b2d::Vec2{200, 40});
  editor.endStroke();
  const std::size_t filled = editor.floodFill(b2d::Vec2{100, 100});
  std::printf("%-24s painted=%zu filled=%zu undo=%d\n", "editor", painted, filled, static_cast<int>(editor.undoDepth()));
  (void)editor.undo();
  std::printf("%-24s after undo tiles=%zu\n", "editor", map.layer("brush")->count(4));
}

void reportCollision(const b2d::Tilemap& map) {
  b2d::TileCollisionOptions options;
  options.layerName = "ground";
  b2d::TilemapCollider collider;
  const std::vector<b2d::Rect> merged = collider.collect(map, options);
  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 700});
  const std::size_t bodies = collider.build(map, options, physics);
  const std::uint32_t player = physics.createDynamic(b2d::ColliderShape::box(12, 24), b2d::Vec2{60, 20});
  for (int frame = 0; frame < 240; ++frame) physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  std::printf("%-24s solids=%zu bodies=%zu\n", "collision", merged.size(), bodies);
  std::printf("%-24s y=%.1f grounded=%d\n", "player", static_cast<double>(physics.body(player)->position().y),
              static_cast<int>(physics.grounded(player)));
}

void reportImport() {
  const std::string json = R"({"width":3,"height":2,"tilewidth":16,"tileheight":16,
    "tilesets":[{"firstgid":1,"name":"t","image":"t.png","tilewidth":16,"tileheight":16,"columns":2,"tilecount":4}],
    "layers":[{"type":"tilelayer","name":"main","width":3,"height":2,"data":[1,2,0,3,4,0]}]})";
  b2d::Tilemap imported;
  std::string error;
  const bool ok = b2d::TiledImporter::importJson(imported, json, &error);
  std::printf("%-24s ok=%d size=%dx%d layers=%zu\n", "tiled import", static_cast<int>(ok), imported.width(), imported.height(),
              imported.layerCount());
  const b2d::TileLayerGrid* main = imported.layer("main");
  std::printf("%-24s tile(1,1)=%d\n", "tiled import", main == nullptr ? -1 : main->tileAt(1, 1));
}

void reportAnimation() {
  b2d::AnimationController controller;
  controller.addClip(b2d::AnimationClipDefinition::sequence("idle", 0, 3, 0.12, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("run", 4, 9, 0.08, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("jump", 10, 12, 0.1, false));

  b2d::AnimationTransition toRun;
  toRun.from = "idle";
  toRun.to = "run";
  toRun.condition = [&controller]() { return controller.getBool("moving"); };
  controller.addTransition(toRun);

  b2d::AnimationTransition toJump;
  toJump.from = "run";
  toJump.to = "jump";
  toJump.condition = [&controller]() { return controller.hasTrigger("jump"); };
  toJump.interrupt = true;
  controller.addTransition(toJump);

  controller.addLayer("base", 0);
  controller.addLayer("upper", 1);
  (void)controller.setLayerClip("upper", "idle");
  controller.setLayerWeight("upper", 0.4);
  controller.addEvent("jump", "takeoff", 10);

  std::string eventName;
  controller.setEventHandler([&eventName](const b2d::AnimationEvent& event) { eventName = event.name; });

  (void)controller.play("idle");
  for (int step = 0; step < 5; ++step) controller.update(0.1);
  std::printf("%-24s clip=%s frame=%d\n", "anim idle", controller.currentClip().c_str(), controller.currentFrame());
  controller.setBool("moving", true);
  controller.update(0.1);
  std::printf("%-24s clip=%s frame=%d\n", "anim transition", controller.currentClip().c_str(), controller.currentFrame());
  controller.setTrigger("jump");
  controller.update(0.05);
  std::printf("%-24s clip=%s event=%s\n", "anim jump", controller.currentClip().c_str(), eventName.c_str());
  std::printf("%-24s layers=%zu upperWeight=%.1f\n", "anim layers", controller.layerCount(),
              controller.layerState("upper")->weight);

  b2d::FrameAnimation frames;
  frames.name = "coin";
  frames.fromFrame = 0;
  frames.toFrame = 5;
  frames.frameDuration = 0.1;
  frames.pingPong = true;
  frames.play();
  for (int step = 0; step < 7; ++step) frames.update(0.1);
  std::printf("%-24s frame=%d direction=%d\n", "frame animation", frames.frame, frames.direction);

  b2d::AnimationStateMachine machine;
  machine.addState("idle", "idle");
  machine.addState("run", "run");
  machine.controller().addClip(b2d::AnimationClipDefinition::sequence("idle", 0, 3, 0.12, true));
  machine.controller().addClip(b2d::AnimationClipDefinition::sequence("run", 4, 9, 0.08, true));
  machine.addTransition("idle", "run", [&machine]() { return machine.controller().getBool("moving"); });
  (void)machine.setState("idle");
  machine.update(0.1);
  std::printf("%-24s state=%s\n", "state machine", machine.state().c_str());
}

}

int main() {
  b2d::Tilemap map = buildWorld();
  reportMap(map);
  reportEditor(map);
  reportCollision(map);
  reportImport();
  reportAnimation();
  return 0;
}
