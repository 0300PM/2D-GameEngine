#include "b2d/ecs/components.hpp"
#include "b2d/scene/game_object.hpp"

#include <cstdio>
#include <memory>

int main() {
  b2d::Scene scene("demo-level");

  b2d::GameObject player = scene.create("player", b2d::Transform{b2d::Vec2{120, 240}, b2d::Scalar{0}, b2d::Vec2{1, 1}});
  (void)player.setTexture("hero");
  (void)player.addTag("controllable");
  (void)player.addToGroup("actors");
  std::printf("player name=%s tags=%zu groups=%zu texture=%s\n", player.name().c_str(), player.tags().size(), player.groups().size(), player.texture().c_str());

  b2d::GameObject weapon = scene.create("weapon", b2d::Transform{b2d::Vec2{16, 0}, b2d::Scalar{0}, b2d::Vec2{1, 1}}, player.id());
  (void)weapon.setTexture("sword");
  std::printf("hierarchy parent=%s children=%zu worldPos=%.1f,%.1f\n", weapon.parent().name().c_str(), player.children().size(),
              static_cast<double>(weapon.worldPosition().x), static_cast<double>(weapon.worldPosition().y));

  player.setRotation(b2d::Scalar{1.5707963f});
  std::printf("rotated weapon worldPos=%.1f,%.1f\n", static_cast<double>(weapon.worldPosition().x), static_cast<double>(weapon.worldPosition().y));
  player.setRotation(b2d::Scalar{0});

  player.setScale(b2d::Scalar{2});
  std::printf("scaled weapon worldScale=%.1f,%.1f\n", static_cast<double>(weapon.worldTransform().scale.x), static_cast<double>(weapon.worldTransform().scale.y));

  b2d::PrefabLibrary library = b2d::PrefabLibrary::createDefault();
  b2d::PrefabInstanceOptions options;
  options.name = "coin-1";
  options.position = b2d::Vec2{300, 180};
  b2d::GameObject coin = scene.instantiate("coin", library, options);
  (void)coin.addToGroup("pickups");
  (void)coin.addTag("collectible");
  std::printf("prefab instance=%s texture=%s sceneCount=%zu\n", coin.name().c_str(), coin.texture().c_str(), scene.count());

  for (int index = 0; index < 3; ++index) {
    b2d::GameObject enemy = scene.create("enemy-" + std::to_string(index));
    (void)enemy.setTexture("enemy");
    (void)enemy.addTag("hostile");
    (void)enemy.addToGroup("actors");
    enemy.setPosition(b2d::Vec2{static_cast<b2d::Scalar>(400 + index * 40), b2d::Scalar{200}});
  }
  std::printf("actors=%zu hostile=%zu\n", scene.grouped("actors").size(), scene.tagged("hostile").size());

  std::size_t removed = scene.factory().destroyTagged("hostile");
  std::printf("destroyed hostile=%zu remaining=%zu\n", removed, scene.count());

  b2d::GameObject twin = scene.factory().duplicate(player);
  std::printf("duplicate=%s children=%zu sceneCount=%zu\n", twin.name().c_str(), twin.children().size(), scene.count());

  b2d::SceneStack stack;
  auto menu = std::make_unique<b2d::Scene>("menu");
  (void)menu->create("title");
  auto level = std::make_unique<b2d::Scene>("level");
  (void)level->create("player");
  (void)stack.registerScene(std::move(menu));
  (void)stack.registerScene(std::move(level));
  (void)stack.push("menu");
  std::printf("active scene=%s\n", stack.activeName().c_str());
  (void)stack.replace("level", b2d::Scalar{0.2f});
  stack.update(b2d::Scalar{0.25f});
  std::printf("after transition active=%s objects=%zu\n", stack.activeName().c_str(), stack.active()->count());

  return 0;
}
