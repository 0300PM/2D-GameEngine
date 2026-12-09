#include "b2d/core/engine.hpp"
#include "b2d/core/save_system.hpp"
#include "b2d/physics/physics_world.hpp"
#include "b2d/project/project_format.hpp"
#include "b2d/render/particles.hpp"

#include <cstdio>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

void testPhysics() {
  b2d::PhysicsWorld world;
  world.setGravity(b2d::Scalar{0}, b2d::Scalar{900});
  world.setWorldBounds(b2d::Aabb{b2d::Vec2{0, 0}, b2d::Vec2{1000, 600}});

  b2d::BodyDef ground;
  ground.type = b2d::BodyType::Static;
  ground.shape = b2d::Shape::box(1000, 40);
  (void)world.addBody(ground, b2d::Vec2{500, 580});

  b2d::BodyDef crate;
  crate.type = b2d::BodyType::Dynamic;
  crate.shape = b2d::Shape::box(40, 40);
  crate.collideWorldBounds = true;
  const std::uint32_t id = world.addBody(crate, b2d::Vec2{500, 100});

  for (int step = 0; step < 240; ++step) world.step(b2d::Scalar{1.0f / 60.0f});

  b2d::Body* body = world.body(id);
  expect(body != nullptr, "body exists");
  if (body != nullptr) {
    expect(body->position().y > b2d::Scalar{100}, "crate moved down");
    expect(body->position().y < b2d::Scalar{580}, "crate stopped above ground");
  }
  expect(world.bodyCount() == 2, "two bodies");
  expect(!world.raycastAll(b2d::Vec2{500, 0}, b2d::Vec2{0, 1}, b2d::Scalar{800}).empty(), "raycast hits");
}

void testTween() {
  b2d::TweenManager manager;
  b2d::Scalar value = b2d::Scalar{0};
  b2d::TweenOptions options;
  options.duration = 0.5;
  (void)manager.to([&value] { return value; }, [&value](b2d::Scalar next) { value = next; }, b2d::Scalar{10}, options);
  for (int step = 0; step < 40; ++step) manager.update(1.0 / 60.0);
  expect(value > b2d::Scalar{9.9f}, "tween reaches target");
}

void testParticles() {
  b2d::ParticleEmitter emitter(b2d::ParticleEmitter::sparks());
  emitter.setPosition(b2d::Vec2{100, 100});
  emitter.update(b2d::Scalar{0.1f});
  expect(emitter.aliveCount() > 0, "particles spawn");
  b2d::DrawList list;
  emitter.emit(list);
  expect(list.size() > 0, "particles emit draw commands");
}

void testSave() {
  b2d::SaveGame game;
  game.header.scene = "level-1";
  game.setNumber("score", 42.0);
  game.setString("player", "pilot");
  game.setVector("position", b2d::Vec2{12, 34});
  const std::string payload = b2d::SaveSystem::serialize(game);
  b2d::SaveGame loaded;
  expect(b2d::SaveSystem::deserialize(loaded, payload), "save deserializes");
  expect(loaded.number("score") == 42.0, "score round trips");
  expect(loaded.text("player") == "pilot", "string round trips");
  expect(loaded.vector("position").x == b2d::Scalar{12}, "vector round trips");
}

void testProject() {
  b2d::ProjectFormat format;
  b2d::SceneDocument scene = format.createDefault("demo");
  expect(scene.count() >= 4, "default scene has nodes");
  scene.metadata.name = "changed";
  const std::string payload = format.serialize(scene);
  b2d::SceneDocument restored;
  expect(format.deserialize(restored, payload), "scene deserializes");
  expect(restored.metadata.name == "changed", "metadata round trips");
  expect(restored.count() == scene.count(), "node count preserved");
  expect(!format.exportMarkup(scene).empty(), "markup export works");
}

void testEngineFrame() {
  b2d::EngineConfig config;
  config.width = 320;
  config.height = 240;
  b2d::Engine engine(config);
  expect(engine.initialize(), "engine initializes");
  int updates = 0;
  engine.setUpdateHandler([&updates](b2d::Scalar) { ++updates; });
  for (int frame = 0; frame < 10; ++frame) engine.frame(1.0 / 60.0);
  expect(updates > 0, "update handler runs");
  expect(engine.frameCount() == 10, "frame counter advances");
  engine.shutdown();
}

}

int main() {
  testPhysics();
  testTween();
  testParticles();
  testSave();
  testProject();
  testEngineFrame();
  if (failures == 0) std::printf("engine tests passed\n");
  return failures == 0 ? 0 : 1;
}
