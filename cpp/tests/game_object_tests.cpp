#include "b2d/ecs/components.hpp"
#include "b2d/scene/game_object.hpp"

#include <cmath>
#include <cstdio>
#include <memory>
#include <string>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

void testCreateAndDestroy() {
  b2d::Scene scene("level-1");
  expect(scene.name() == "level-1", "scene name");
  expect(scene.count() == 0, "scene starts empty");

  b2d::GameObject player = scene.create("player", b2d::Transform{b2d::Vec2{100, 50}, b2d::Scalar{0}, b2d::Vec2{1, 1}});
  expect(player.valid(), "object created");
  expect(player.name() == "player", "object name");
  expect(std::fabs(static_cast<float>(player.position().x) - 100.0f) < 0.01f, "object position");
  expect(scene.count() == 1, "scene counts object");

  b2d::GameObject enemy = scene.create("enemy");
  expect(enemy.valid() && enemy.name() == "enemy", "second object");
  expect(scene.factory().find("enemy").size() == 1, "find by name");

  expect(scene.factory().destroy(enemy), "destroy object");
  expect(!enemy.valid(), "destroyed object invalid");
  expect(scene.count() == 1, "scene count after destroy");

  b2d::GameObject empty;
  expect(!empty.valid(), "default object invalid");
  expect(!empty.name().empty() == false, "invalid object has no name");
}

void testTransforms() {
  b2d::Scene scene("transforms");
  b2d::GameObject parent = scene.create("parent");
  b2d::GameObject child = scene.create("child", b2d::Transform{}, parent.id());

  parent.setPosition(b2d::Vec2{100, 40});
  child.setPosition(b2d::Vec2{10, 5});
  expect(std::fabs(static_cast<float>(child.worldPosition().x) - 110.0f) < 0.01f, "child inherits parent position");
  expect(std::fabs(static_cast<float>(child.worldPosition().y) - 45.0f) < 0.01f, "child world y");

  parent.setRotation(b2d::Scalar{1.5707963f});
  const b2d::Vec2 rotated = child.worldPosition();
  expect(std::fabs(static_cast<float>(rotated.x) - 95.0f) < 0.1f, "child rotates with parent x");
  expect(std::fabs(static_cast<float>(rotated.y) - 50.0f) < 0.1f, "child rotates with parent y");
  parent.setRotation(b2d::Scalar{0});

  child.setScale(b2d::Vec2{2, 3});
  parent.setScale(b2d::Scalar{2});
  expect(std::fabs(static_cast<float>(child.worldTransform().scale.x) - 4.0f) < 0.01f, "scale multiplies");
  expect(std::fabs(static_cast<float>(child.worldTransform().scale.y) - 6.0f) < 0.01f, "scale multiplies y");

  child.translate(b2d::Vec2{1, 1});
  expect(std::fabs(static_cast<float>(child.position().x) - 11.0f) < 0.01f, "translate");
  child.rotate(b2d::Scalar{0.5f});
  expect(std::fabs(static_cast<float>(child.rotation()) - 0.5f) < 0.01f, "rotate");
}

void testHierarchy() {
  b2d::Scene scene("hierarchy");
  b2d::GameObject root = scene.create("root");
  b2d::GameObject body = scene.create("body", b2d::Transform{}, root.id());
  b2d::GameObject arm = scene.create("arm", b2d::Transform{}, body.id());

  expect(root.children().size() == 1, "root has one child");
  expect(body.children().size() == 1, "body has one child");
  expect(body.parent().sameAs(root), "parent lookup");
  expect(root.child("body").sameAs(body), "child by name");
  expect(arm.isDescendantOf(root), "descendant check");
  expect(!root.isDescendantOf(arm), "descendant check reversed");

  b2d::GameObject other = scene.create("other");
  expect(!body.setParent(arm), "cycle rejected");
  expect(arm.setParent(other), "reparent");
  expect(body.children().empty(), "old parent lost child");
  expect(other.children().size() == 1, "new parent has child");

  expect(arm.detach(), "detach");
  expect(other.children().empty(), "detached child removed");

  expect(scene.factory().destroyChildren(root) == 1, "destroy children");
  expect(scene.count() == 3, "children destroyed");

  root.setActive(false);
  expect(!root.active(), "deactivate root");
  expect(scene.factory().destroyTagged("missing") == 0, "destroy tagged empty");
}

void testComponents() {
  b2d::Scene scene("components");
  b2d::GameObject object = scene.create("sprite");
  expect(!object.hasComponent<b2d::SpriteComponent>(), "no sprite yet");

  b2d::SpriteComponent* sprite = object.addComponent<b2d::SpriteComponent>();
  expect(sprite != nullptr, "sprite component added");
  expect(object.hasComponent<b2d::SpriteComponent>(), "sprite component present");
  sprite->setTexture("hero");
  expect(object.texture() == "hero", "texture set through component");

  b2d::GameObject second = scene.create("second");
  expect(second.setTexture("coin"), "setTexture creates component");
  expect(second.getComponent<b2d::SpriteComponent>() != nullptr, "component auto created");

  expect(object.removeComponent<b2d::SpriteComponent>(), "component removed");
  expect(!object.hasComponent<b2d::SpriteComponent>(), "component gone");

  b2d::TextComponent* text = object.addComponent<b2d::TextComponent>();
  expect(text != nullptr, "text component added");
  if (text != nullptr) text->setText("score: 0");
  expect(object.getComponent<b2d::TextComponent>()->text() == "score: 0", "text component value");

  expect(scene.world().componentCount() >= 2, "world counts components");
}

void testTagsAndGroups() {
  b2d::Scene scene("tags");
  b2d::GameObject player = scene.create("player");
  b2d::GameObject enemy = scene.create("enemy");
  b2d::GameObject bullet = scene.create("bullet");

  expect(player.addTag("controllable"), "add tag");
  expect(player.hasTag("controllable"), "has tag");
  expect(!player.addTag("controllable"), "duplicate tag rejected");
  expect(player.tags().size() == 1, "tag count");
  expect(player.removeTag("controllable"), "remove tag");
  expect(!player.hasTag("controllable"), "tag removed");

  expect(player.addTag("hero"), "hero tag");
  expect(enemy.addTag("hostile"), "hostile tag");
  expect(scene.tagged("hero").size() == 1, "find by tag");
  expect(scene.tagged("hostile").size() == 1, "find second tag");
  expect(scene.factory().destroyTagged("hostile") == 1, "destroy tagged");
  expect(!enemy.valid(), "tagged object destroyed");

  expect(player.addToGroup("actors"), "add to group");
  expect(bullet.addToGroup("actors"), "second group member");
  expect(player.inGroup("actors"), "in group");
  expect(player.groups().size() == 1 && player.groups().front() == "actors", "group names");
  expect(scene.groupSize("actors") == 2, "group size");
  expect(scene.grouped("actors").size() == 2, "grouped objects");
  expect(scene.groups().has("actors"), "group registry has group");
  expect(scene.groups().id("actors") != b2d::nullGroup, "group id assigned");
  expect(scene.groups().name(scene.groups().id("actors")) == "actors", "group name lookup");
  expect(player.removeFromGroup("actors"), "remove from group");
  expect(!player.inGroup("actors"), "group removed");

  expect(scene.factory().destroyGroup("actors") == 1, "destroy group");
  expect(!bullet.valid(), "group member destroyed");
}

void testPrefabs() {
  b2d::PrefabLibrary library = b2d::PrefabLibrary::createDefault();
  expect(library.size() == 4, "default prefab count");
  expect(library.has("player"), "player prefab");
  expect(library.ids().size() == 4, "prefab ids");

  b2d::Prefab custom = b2d::PrefabLibrary::sprite("turret", "turret", b2d::Scalar{48}, b2d::Scalar{48});
  custom.root.children.push_back(b2d::PrefabNode{});
  custom.root.children.back().name = "barrel";
  custom.root.children.back().textureId = "barrel";
  custom.root.children.back().transform.position = b2d::Vec2{0, -24};
  expect(library.add(custom), "custom prefab added");

  b2d::Scene scene("prefabs");
  b2d::PrefabInstanceOptions options;
  options.name = "turret-1";
  options.position = b2d::Vec2{200, 150};
  b2d::GameObject turret = scene.instantiate("turret", library, options);
  expect(turret.valid(), "prefab instantiated");
  expect(turret.name() == "turret-1", "instance name override");
  expect(std::fabs(static_cast<float>(turret.position().x) - 200.0f) < 0.01f, "instance position override");
  expect(turret.texture() == "turret", "prefab texture applied");
  expect(turret.children().size() == 1, "prefab child instantiated");
  expect(turret.children().front().name() == "barrel", "prefab child name");
  const std::size_t afterTurret = scene.count();

  b2d::GameObject coin = scene.instantiate("coin", library);
  expect(coin.valid() && coin.name() == "coin", "prefab default name");
  expect(afterTurret == 2, "scene count with prefab children");

  b2d::PrefabInstanceOptions scaled;
  scaled.scale = b2d::Vec2{3, 3};
  scaled.rotation = b2d::Scalar{0.25f};
  b2d::GameObject big = scene.instantiate(library.find("coin") == nullptr ? b2d::Prefab{} : *library.find("coin"), scaled);
  expect(big.valid(), "prefab instantiated from object");
  expect(std::fabs(static_cast<float>(big.scale().x) - 3.0f) < 0.01f, "prefab scale override");
  expect(std::fabs(static_cast<float>(big.rotation()) - 0.25f) < 0.01f, "prefab rotation override");

  b2d::GameObject missing = scene.instantiate("unknown", library);
  expect(!missing.valid(), "missing prefab rejected");

  b2d::Prefab label = b2d::PrefabLibrary::label("label", "hello", b2d::Scalar{20});
  expect(library.add(label), "label prefab added");
  b2d::GameObject labelObject = scene.instantiate("label", library);
  expect(labelObject.getComponent<b2d::TextComponent>() != nullptr, "label prefab creates text");
  expect(labelObject.getComponent<b2d::TextComponent>()->text() == "hello", "label text applied");
}

void testDuplicate() {
  b2d::Scene scene("duplicate");
  b2d::GameObject source = scene.create("tower", b2d::Transform{b2d::Vec2{10, 20}, b2d::Scalar{0}, b2d::Vec2{1, 1}});
  (void)source.setTexture("tower");
  (void)source.addTag("structure");
  b2d::GameObject child = scene.create("cannon", b2d::Transform{}, source.id());
  (void)child.setTexture("cannon");

  b2d::GameObject copy = scene.factory().duplicate(source);
  expect(copy.valid(), "duplicate created");
  expect(copy.name() == "tower copy", "duplicate name");
  expect(std::fabs(static_cast<float>(copy.position().x) - 10.0f) < 0.01f, "duplicate position");
  expect(copy.texture() == "tower", "duplicate texture");
  expect(copy.hasTag("structure"), "duplicate tags");
  expect(copy.children().size() == 1, "duplicate children");
  expect(copy.children().front().texture() == "cannon", "duplicate child texture");
  expect(scene.count() == 4, "duplicate counted");
}

void testScenes() {
  b2d::SceneStack stack;
  auto menu = std::make_unique<b2d::Scene>("menu");
  auto game = std::make_unique<b2d::Scene>("game");
  (void)menu->create("title");
  (void)game->create("player");
  expect(stack.registerScene(std::move(menu)), "register menu");
  expect(stack.registerScene(std::move(game)), "register game");
  expect(!stack.registerScene(std::make_unique<b2d::Scene>("game")), "duplicate scene rejected");
  expect(stack.size() == 2, "scene count");
  expect(stack.names().size() == 2 && stack.names().front() == "game", "scene names sorted");
  expect(stack.has("menu"), "has scene");

  expect(stack.push("menu"), "push scene");
  expect(stack.activeName() == "menu", "active scene name");
  expect(stack.active() != nullptr && stack.active()->count() == 1, "active scene objects");

  expect(stack.push("game"), "push second scene");
  expect(stack.activeName() == "game", "second scene active");
  expect(stack.pop(), "pop scene");
  expect(stack.activeName() == "menu", "back to menu");

  expect(stack.replace("game", b2d::Scalar{0.2f}), "replace with transition");
  expect(stack.transitioning(), "transition active");
  expect(stack.transitionAlpha() < b2d::Scalar{1}, "transition progress");
  stack.update(b2d::Scalar{0.1f});
  expect(stack.activeName() == "menu", "still old scene during transition");
  stack.update(b2d::Scalar{0.2f});
  expect(!stack.transitioning(), "transition finished");
  expect(stack.activeName() == "game", "replaced scene active");

  expect(stack.push("menu"), "push again");
  expect(stack.popTo("game"), "pop to scene");
  expect(stack.activeName() == "game", "pop to result");
  expect(!stack.popTo("missing"), "pop to unknown scene rejected");

  expect(stack.unregisterScene("menu"), "unregister scene");
  expect(!stack.has("menu"), "unregistered scene gone");
}

}

int main() {
  testCreateAndDestroy();
  testTransforms();
  testHierarchy();
  testComponents();
  testTagsAndGroups();
  testPrefabs();
  testDuplicate();
  testScenes();
  if (failures == 0) {
    std::printf("game object tests passed\n");
    return 0;
  }
  std::printf("%d game object tests failed\n", failures);
  return 1;
}
