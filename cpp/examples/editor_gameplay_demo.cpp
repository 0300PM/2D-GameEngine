#include "b2d/editor/editor_core.hpp"
#include "b2d/gameplay/gameplay_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/scene/game_object.hpp"
#include "b2d/tilemap/tilemap_system.hpp"

#include <cstdio>

namespace {

void print(const char* label, double value) { std::printf("  %-26s %.2f\n", label, value); }

void printInt(const char* label, int value) { std::printf("  %-26s %d\n", label, value); }

void printBool(const char* label, bool value) { std::printf("  %-26s %s\n", label, value ? "yes" : "no"); }

}

int main() {
  std::printf("[editor]\n");

  b2d::Scene scene("demo");
  b2d::SceneEditor editor;
  editor.setScene(&scene);
  b2d::SnapSettings snap;
  snap.grid = 16;
  editor.setSnap(snap);

  b2d::GameObject player = editor.createObject("Player", b2d::Vec2{37, 51});
  b2d::GameObject enemy = editor.createObject("Enemy", b2d::Vec2{120, 64});
  (void)player.addTag("player");
  (void)enemy.addTag("enemy");
  print("snapped x", player.position().x);
  print("snapped y", player.position().y);
  printInt("objects", static_cast<int>(scene.count()));

  (void)editor.select(player.id());
  (void)editor.moveSelected(b2d::Vec2{32, 0});
  print("moved x", player.position().x);
  (void)editor.undo();
  print("undo x", player.position().x);
  (void)editor.redo();
  print("redo x", player.position().x);

  (void)editor.copySelected();
  (void)editor.paste();
  printInt("after paste", static_cast<int>(scene.count()));

  const std::vector<b2d::HierarchyEntry> tree = editor.hierarchy();
  std::printf("  hierarchy\n");
  for (const auto& entry : tree) std::printf("    %s%s\n", entry.depth > 0 ? "  " : "", entry.name.c_str());

  b2d::Gizmos gizmos;
  gizmos.setTransform(player.localTransform());
  gizmos.setTool(b2d::EditorTool::Move);
  printInt("gizmo handles", static_cast<int>(gizmos.handles().size()));
  b2d::DrawList gizmoList;
  gizmos.draw(gizmoList);
  printInt("gizmo draw commands", static_cast<int>(gizmoList.size()));

  b2d::TilemapSettings settings;
  settings.tileWidth = 32;
  settings.tileHeight = 32;
  b2d::Tilemap map(settings);
  map.resize(16, 16);
  (void)map.addLayer("ground");
  b2d::TilemapEditTool tileTool;
  tileTool.setTilemap(&map);
  tileTool.brush().tile = 3;
  (void)tileTool.fillRect(b2d::Vec2{0, 0}, b2d::Vec2{511, 511});
  printInt("painted tiles", static_cast<int>(tileTool.strokeChanges()));
  const b2d::SaveValue region = tileTool.serializeRegion(0, 0, 4, 4);
  printInt("serialized cells", static_cast<int>(region["tiles"].array.size()));

  b2d::ColliderEditor collider;
  collider.setShapeType(b2d::ColliderType::Box);
  collider.setSize(b2d::Vec2{32, 48});
  printInt("collider handles", static_cast<int>(collider.handles().size()));

  std::printf("[gameplay]\n");

  b2d::HealthComponent health(120);
  health.setArmor(20);
  b2d::DamageInfo hit;
  hit.amount = 40;
  const b2d::DamageResult damage = health.apply(hit);
  print("damage applied", damage.applied);
  print("damage mitigated", damage.mitigated);
  print("health left", health.current());

  b2d::StatusEffectSystem effects;
  b2d::StatusEffectDefinition poison;
  poison.id = "poison";
  poison.duration = 3;
  poison.tickInterval = 1;
  poison.damagePerTick = 4;
  poison.damageType = b2d::DamageType::Poison;
  effects.registerEffect(poison);
  (void)effects.apply("poison");
  effects.update(1.0f, &health);
  print("health after poison", health.current());

  b2d::CooldownSystem cooldowns;
  cooldowns.registerCooldown("dash", 2.0f, 1);
  (void)cooldowns.trigger("dash");
  print("dash remaining", cooldowns.remaining("dash"));
  printBool("dash ready", cooldowns.ready("dash"));

  b2d::ItemDatabase items;
  b2d::ItemDefinition potion;
  potion.id = "potion";
  potion.name = "Potion";
  potion.maxStack = 10;
  potion.weight = 0.5f;
  items.registerItem(potion);
  b2d::Inventory bag(4, &items);
  printInt("potions added", static_cast<int>(bag.add("potion", 7)));
  print("bag weight", bag.totalWeight());

  b2d::Equipment equipment;
  b2d::EquipmentItem blade;
  blade.itemId = "blade";
  blade.slot = b2d::EquipmentSlot::MainHand;
  blade.stats.attack = 14;
  (void)equipment.equip(blade);
  print("total attack", equipment.totalStats().attack);

  b2d::LootSystem loot;
  loot.setSeed(99);
  b2d::LootTable table;
  table.id = "chest";
  b2d::LootEntry coins;
  coins.itemId = "coin";
  coins.minimum = 5;
  coins.maximum = 9;
  coins.guaranteed = true;
  table.entries.push_back(coins);
  loot.registerTable(table);
  const b2d::LootResult rolled = loot.roll("chest");
  printInt("loot stacks", static_cast<int>(rolled.items.size()));

  b2d::AchievementSystem achievements;
  b2d::Achievement explorer;
  explorer.id = "explorer";
  explorer.name = "Explorer";
  explorer.target = 5;
  achievements.registerAchievement(explorer);
  (void)achievements.progress("explorer", 5);
  printBool("achievement unlocked", achievements.unlocked("explorer"));

  b2d::DialogueSystem dialogue;
  std::vector<b2d::DialogueNode> nodes;
  b2d::DialogueNode hello;
  hello.id = "hello";
  hello.speaker = "guide";
  hello.text = "Welcome traveller.";
  hello.choices = {"Thanks"};
  hello.next = {"bye"};
  nodes.push_back(hello);
  b2d::DialogueNode bye;
  bye.id = "bye";
  bye.text = "Safe travels.";
  bye.end = true;
  nodes.push_back(bye);
  dialogue.registerDialogue("guide", nodes);
  (void)dialogue.start("guide");
  printInt("dialogue choices", static_cast<int>(dialogue.choices().size()));
  (void)dialogue.choose(0);
  (void)dialogue.advance();
  printBool("dialogue active", dialogue.active());

  b2d::SkillSystem skills(&cooldowns);
  b2d::SkillDefinition fireball;
  fireball.id = "fireball";
  fireball.cost.mana = 15;
  fireball.cost.cooldown = 1;
  (void)skills.learn(fireball);
  skills.setMana(50);
  skills.setMaxMana(50);
  skills.setGlobalCooldown(0);
  const b2d::SkillUseResult cast = skills.use("fireball");
  printBool("skill used", cast.used);
  print("mana left", skills.mana());

  std::printf("done\n");
  return 0;
}
