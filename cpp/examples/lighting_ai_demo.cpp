#include "b2d/ai/behavior_tree.hpp"
#include "b2d/ai/dialogue.hpp"
#include "b2d/ai/navigation.hpp"
#include "b2d/render/lighting_system.hpp"

#include <iostream>

int main() {
  b2d::Lighting2D lighting;
  b2d::LightingSettings lightingSettings;
  lightingSettings.ambientIntensity = b2d::Scalar{0.12f};
  lighting.configure(lightingSettings);
  (void)lighting.addLight(b2d::Light2D::torch(b2d::Vec2{160, 200}));
  (void)lighting.addLight(b2d::Light2D::campfire(b2d::Vec2{420, 260}));
  (void)lighting.addLight(b2d::Light2D::spot(b2d::Vec2{300, 120}, b2d::Vec2{0, 1}, b2d::Scalar{420}, b2d::Color::white()));
  (void)lighting.addLight(b2d::Light2D::directional(b2d::Vec2{0.2f, 1.0f}, b2d::Color{1.0f, 0.95f, 0.85f, 1.0f}, b2d::Scalar{0.35f}));
  (void)lighting.addOccluder(b2d::Occluder2D::box(b2d::Vec2{320, 240}, b2d::Vec2{48, 160}, "wall"));
  (void)lighting.addOccluder(b2d::Occluder2D::polygon({b2d::Vec2{520, 160}, b2d::Vec2{600, 220}, b2d::Vec2{560, 320}}, "rock"));
  lighting.dayNight().setTimeOfDay(19.5);
  lighting.applyDayNight();
  for (int step = 0; step < 60; ++step) lighting.update(1.0 / 60.0);
  const b2d::LightingStats lightStats = lighting.stats();
  const std::size_t occluderCount = lighting.occluderCount();

  b2d::NavGridSettings navSettings;
  navSettings.width = 24;
  navSettings.height = 18;
  navSettings.cellSize = b2d::Scalar{32};
  b2d::NavGrid grid(navSettings);
  grid.blockRect(b2d::Rect::fromMinMax(b2d::Scalar{288}, b2d::Scalar{0}, b2d::Scalar{320}, b2d::Scalar{384}));
  grid.blockRect(b2d::Rect::fromMinMax(b2d::Scalar{448}, b2d::Scalar{256}, b2d::Scalar{512}, b2d::Scalar{576}));
  grid.computeComponents();
  const b2d::NavPath raw = grid.findPath(grid.cellCenter(1, 1), grid.cellCenter(22, 16));
  const b2d::NavPath path = grid.smooth(raw);
  const b2d::NavGridStats navStats = grid.stats();

  b2d::ObstacleAvoidance avoidance;
  avoidance.setObstacles({b2d::Rect::fromMinMax(b2d::Scalar{288}, b2d::Scalar{0}, b2d::Scalar{320}, b2d::Scalar{384})});
  b2d::AvoidanceAgent walker;
  walker.position = b2d::Vec2{64, 64};
  walker.target = b2d::Vec2{600, 400};
  const int walkerId = avoidance.addAgent(walker);
  for (int step = 0; step < 300; ++step) avoidance.update(1.0 / 60.0);
  const b2d::AvoidanceAgent* moved = avoidance.agent(walkerId);

  b2d::BehaviorTree tree(b2d::BehaviorTree::selector("root"));
  auto patrolBranch = b2d::BehaviorTree::sequence("patrol");
  patrolBranch->addChild(b2d::BehaviorTree::condition([](const b2d::AiContext& value) { return !value.flag("sawTarget"); }, "calm"));
  patrolBranch->addChild(b2d::BehaviorTree::action([](b2d::AiContext&) { return b2d::BehaviorStatus::Running; }, "walk"));
  auto chaseBranch = b2d::BehaviorTree::sequence("chase");
  chaseBranch->addChild(b2d::BehaviorTree::condition([](const b2d::AiContext& value) { return value.flag("sawTarget"); }, "alert"));
  chaseBranch->addChild(b2d::BehaviorTree::action([](b2d::AiContext& value) {
    value.position = value.position + b2d::Vec2{b2d::Scalar{4}, b2d::Scalar{0}};
    return b2d::BehaviorStatus::Success;
  }, "run"));
  tree.root()->addChild(std::move(patrolBranch));
  tree.root()->addChild(std::move(chaseBranch));

  b2d::AiContext context;
  context.deltaTime = 1.0 / 60.0;
  b2d::BehaviorStatus treeStatus = tree.tick(context);
  context.setFlag("sawTarget", true);
  treeStatus = tree.tick(context);

  b2d::StateMachine machine;
  (void)machine.addState("idle");
  (void)machine.addState("alert");
  (void)machine.addState("attack");
  machine.addTransition("idle", "alert", [](const b2d::AiContext& value) { return value.flag("sawTarget"); });
  machine.addTransition("alert", "attack", [](const b2d::AiContext& value) { return value.distanceToTarget() < b2d::Scalar{64}; });
  (void)machine.setState("idle");
  (void)machine.update(context);
  context.target = context.position + b2d::Vec2{b2d::Scalar{32}, b2d::Scalar{0}};
  (void)machine.update(context);

  b2d::PerceptionState perception;
  perception.position = b2d::Vec2{100, 100};
  perception.facing = b2d::Vec2{1, 0};
  perception.observe("player", b2d::Vec2{220, 130});
  perception.observe("noise", b2d::Vec2{-160, 40});
  perception.hear("noise", b2d::Vec2{-150, 60});
  perception.update(1.0 / 60.0);

  b2d::FieldOfView fov;
  b2d::FieldOfViewSettings fovSettings;
  fovSettings.radius = b2d::Scalar{260};
  fovSettings.angle = b2d::Scalar{1.6f};
  fovSettings.rays = 32;
  fov.configure(fovSettings);
  const std::vector<b2d::Vec2> cone = fov.polygon(b2d::Vec2{100, 100}, b2d::Vec2{1, 0},
                                                 {{b2d::Vec2{220, 60}, b2d::Vec2{260, 60}, b2d::Vec2{260, 160}, b2d::Vec2{220, 160}}});

  b2d::DialogueSystem dialogue;
  (void)dialogue.addConversation("elder");
  b2d::DialogueNode intro;
  intro.id = "intro";
  intro.lines.push_back({"Elder", "The road north is closed.", "elder_portrait", "", b2d::Scalar{0}, "calm", nullptr});
  intro.lines.push_back({"Elder", "Will you clear it?", "elder_portrait", "", b2d::Scalar{0}, "calm", nullptr});
  (void)dialogue.addNode("elder", intro);
  b2d::DialogueNode accept;
  accept.id = "accept";
  accept.lines.push_back({"Elder", "Take this lantern.", "elder_portrait", "", b2d::Scalar{0}, "happy", nullptr});
  (void)dialogue.addNode("elder", accept);
  b2d::DialogueChoice choice;
  choice.text = "I will go.";
  choice.next = "accept";
  choice.setsFlag = "questAccepted";
  (void)dialogue.addChoice("elder", "intro", choice);
  (void)dialogue.start("elder", "intro");
  (void)dialogue.advance();
  const std::size_t choiceCount = dialogue.availableChoices().size();
  (void)dialogue.choose(0);

  b2d::InteractionSystem interactions;
  b2d::Interactable chest;
  chest.name = "chest";
  chest.kind = b2d::InteractionKind::Pickup;
  chest.position = b2d::Vec2{120, 120};
  chest.radius = b2d::Scalar{36};
  chest.prompt = "Open";
  (void)interactions.add(chest);
  interactions.setProbe(b2d::Vec2{130, 130});
  const bool opened = interactions.interact();

  b2d::NpcBrain brain;
  brain.setRoute(b2d::PatrolRoute::linear({b2d::Vec2{200, 200}, b2d::Vec2{400, 200}, b2d::Vec2{400, 400}}, true));
  b2d::AiContext npcContext;
  npcContext.position = b2d::Vec2{200, 200};
  npcContext.target = b2d::Vec2{600, 600};
  npcContext.deltaTime = 1.0 / 60.0;
  for (int step = 0; step < 30; ++step) brain.update(npcContext);

  std::cout << "lighting: lights=" << lighting.lightCount() << " occluders=" << occluderCount
            << " ambient=" << lighting.settings().ambientIntensity << " phase=" << lighting.dayNight().phaseName() << "\n";
  std::cout << "navgrid: path=" << path.size() << " raw=" << raw.size() << " cost=" << path.cost
            << " walkable=" << navStats.walkable << " components=" << navStats.components << "\n";
  std::cout << "avoidance: pos=(" << (moved == nullptr ? b2d::Scalar{0} : moved->position.x) << ","
            << (moved == nullptr ? b2d::Scalar{0} : moved->position.y) << ")\n";
  std::cout << "behavior: status=" << static_cast<int>(treeStatus) << " tree=\"" << tree.describe().substr(0, 24)
            << "\" state=" << machine.current() << " transitions=" << machine.transitionCountSeen() << "\n";
  std::cout << "perception: visible=" << perception.visibleCount() << " target=" << perception.primaryTarget
            << " fov=" << cone.size() << "\n";
  std::cout << "dialogue: node=" << dialogue.currentNodeId() << " choices=" << choiceCount
            << " flag=" << (dialogue.flag("questAccepted") ? 1 : 0) << " lines=" << dialogue.stats().linesSeen << "\n";
  std::cout << "interaction: focused=" << interactions.focused() << " opened=" << (opened ? 1 : 0) << "\n";
  std::cout << "npc: state=" << brain.state() << " speed=" << brain.speed() << "\n";
  return 0;
}
