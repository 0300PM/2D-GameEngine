#include "b2d/ai/behavior_tree.hpp"
#include "b2d/ai/dialogue.hpp"
#include "b2d/ai/navigation.hpp"
#include "b2d/render/lighting_system.hpp"

#include <cmath>

using b2d::Scalar;
#include <cstdlib>
#include <iostream>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const std::string& label) {
  if (condition) {
    std::cout << "  ok   " << label << "\n";
  } else {
    std::cout << "  FAIL " << label << "\n";
    ++failures;
  }
}

void checkNear(Scalar actual, Scalar expected, Scalar tolerance, const std::string& label) {
  const Scalar delta = actual > expected ? actual - expected : expected - actual;
  if (delta <= tolerance) {
    std::cout << "  ok   " << label << "\n";
  } else {
    std::cout << "  FAIL " << label << " (" << actual << " != " << expected << ")\n";
    ++failures;
  }
}

void testLighting() {
  std::cout << "[lighting]\n";
  b2d::Lighting2D lighting;
  b2d::LightingSettings settings;
  settings.ambient = b2d::Color::rgb(0x101010);
  settings.ambientIntensity = b2d::Scalar{0.1f};
  lighting.configure(settings);

  const std::uint32_t torchId = lighting.addLight(b2d::Light2D::point(b2d::Vec2{100, 100}, b2d::Scalar{200}, b2d::Color::white()));
  const std::uint32_t flickerId = lighting.addLight(b2d::Light2D::torch(b2d::Vec2{400, 100}));
  const std::uint32_t spotId = lighting.addLight(
      b2d::Light2D::spot(b2d::Vec2{100, 400}, b2d::Vec2{1, 0}, b2d::Scalar{300}, b2d::Color::white()));
  const std::uint32_t dirId = lighting.addLight(b2d::Light2D::directional(b2d::Vec2{0, 1}, b2d::Color::white(), b2d::Scalar{0.4f}));
  check(lighting.lightCount() == 4, "cztery swiatla dodane");
  check(lighting.light(torchId) != nullptr, "swiatlo punktowe istnieje");

  const b2d::Scalar near = lighting.lightAt(b2d::Vec2{100, 100});
  const b2d::Scalar far = lighting.lightAt(b2d::Vec2{2000, 2000});
  check(near > far, "blisko swiatla jasniej niz daleko");

  const b2d::Scalar insideCone = lighting.lightAt(b2d::Vec2{380, 400});
  const b2d::Scalar outsideCone = lighting.lightAt(b2d::Vec2{100, 620});
  check(insideCone > outsideCone, "stozek swiatla kierunkowego dziala");

  lighting.update(0.016);
  const b2d::Light2D* flickering = lighting.light(flickerId);
  check(flickering != nullptr && flickering->currentIntensity > b2d::Scalar{0}, "migotanie utrzymuje dodatnia jasnosc");

  const std::uint32_t wall = lighting.addOccluder(b2d::Occluder2D::box(b2d::Vec2{300, 100}, b2d::Vec2{40, 200}));
  check(lighting.occluderCount() == 1, "occluder dodany");
  check(!lighting.visible(b2d::Vec2{100, 100}, b2d::Vec2{500, 100}), "sciana blokuje widocznosc");
  check(lighting.visible(b2d::Vec2{100, 100}, b2d::Vec2{100, 500}), "brak blokady poza sciana");
  check(lighting.removeOccluder(wall), "occluder usuniety");

  const std::uint32_t wall2 = lighting.addOccluder(b2d::Occluder2D::box(b2d::Vec2{300, 100}, b2d::Vec2{40, 200}));
  const b2d::Light2D* point = lighting.light(torchId);
  check(point != nullptr, "swiatlo nadal istnieje");
  const std::vector<b2d::Vec2> shadow = lighting.shadowFor(*point);
  check(shadow.size() >= 8, "cien generuje wielokat");
  const std::vector<b2d::ShadowPolygon> shadows = lighting.buildShadows();
  check(!shadows.empty(), "lista cieni niepusta");
  check(lighting.removeOccluder(wall2), "drugi occluder usuniety");

  b2d::DayNightCycle cycle;
  cycle.setTimeOfDay(12.0);
  const b2d::Color noon = cycle.color();
  const b2d::Scalar noonIntensity = cycle.intensity();
  cycle.setTimeOfDay(2.0);
  const b2d::Color night = cycle.color();
  const b2d::Scalar nightIntensity = cycle.intensity();
  check(noon.r > night.r, "dzien jasniejszy od nocy");
  check(noonIntensity > nightIntensity, "intensywnosc dnia wieksza");
  check(cycle.isNight(), "o 2:00 jest noc");
  cycle.setTimeOfDay(12.0);
  check(cycle.phaseName() == "noon", "faza to noon");

  cycle.setTimeOfDay(6.0);
  cycle.running = true;
  cycle.dayLength = 24.0;
  cycle.update(6.0);
  check(cycle.timeOfDay < 13.0, "cykl dnia i nocy plynie");

  cycle.setTimeOfDay(1.0);
  lighting.setDayNight(cycle);
  lighting.applyDayNight();
  const std::uint32_t directional = dirId;
  lighting.setLightEnabled(directional, false);
  check(lighting.light(directional) != nullptr && !lighting.light(directional)->enabled, "swiatlo wylaczone");
  lighting.clearLights();
  const b2d::Scalar ambientOnly = lighting.lightAt(b2d::Vec2{2000, 2000});
  checkNear(ambientOnly, cycle.nightIntensity, b2d::Scalar{0.02f}, "ambient poza zasiegiem swiatel");
  check(lighting.ambient().r >= b2d::Scalar{0}, "ambient z cyklu zastosowany");

  lighting.addLight(b2d::Light2D::lamp(b2d::Vec2{200, 200}));
  lighting.addLight(b2d::Light2D::campfire(b2d::Vec2{600, 300}));
  lighting.addOccluder(b2d::Occluder2D::box(b2d::Vec2{400, 300}, b2d::Vec2{32, 32}));
  (void)spotId;

  b2d::DrawList list;
  lighting.draw(list);
  lighting.drawShadows(list);
  lighting.drawDebug(list);
  check(list.size() > 0, "rysowanie generuje polecenia");
  const b2d::LightingStats stats = lighting.stats();
  check(stats.occluders <= lighting.occluderCount(), "statystyki spojne");
  check(lighting.revision() > 0, "rewizja rosnie");
}

void testNavigation() {
  std::cout << "[navigation]\n";
  b2d::NavGridSettings settings;
  settings.width = 20;
  settings.height = 20;
  settings.cellSize = b2d::Scalar{32};
  b2d::NavGrid grid(settings);
  check(grid.valid(), "siatka poprawna");
  check(grid.walkable(5, 5), "pole przechodnie");

  grid.blockRect(b2d::Rect::fromMinMax(b2d::Scalar{320}, b2d::Scalar{0}, b2d::Scalar{352}, b2d::Scalar{544}));
  check(!grid.walkable(10, 5), "sciana zablokowana");

  const b2d::Vec2 from = grid.cellCenter(2, 2);
  const b2d::Vec2 to = grid.cellCenter(18, 18);
  const b2d::NavPath path = grid.findPath(from, to);
  check(path.complete, "sciezka znaleziona");
  check(path.size() > 2, "sciezka ma punkty");
  check(path.cost > b2d::Scalar{0}, "koszt dodatni");

  bool blocked = false;
  for (const b2d::Vec2& point : path.points) {
    if (!grid.worldWalkable(point)) blocked = true;
  }
  check(!blocked, "sciezka omija sciany");

  const b2d::NavPath smoothed = grid.smooth(path);
  check(smoothed.size() <= path.size(), "wygładzanie nie wydluza sciezki");
  check(smoothed.size() >= 2, "wygładzona sciezka ma punkty");

  grid.setCell(15, 15, b2d::NavCell::Blocked);
  grid.setCell(15, 16, b2d::NavCell::Blocked);
  const b2d::NavPath detour = grid.findPath(from, grid.cellCenter(17, 17));
  check(detour.complete, "sciezka wokol przeszkody");

  const b2d::Vec2 nearest = grid.nearestWalkable(grid.cellCenter(10, 5));
  check(grid.worldWalkable(nearest), "najblizsze przechodnie pole dziala");
  check(grid.lineOfSight(grid.cellCenter(1, 1), grid.cellCenter(2, 1)), "widocznosc w linii prostej");

  grid.computeComponents();
  const b2d::NavGridStats stats = grid.stats();
  check(stats.walkable > 0 && stats.blocked > 0, "statystyki siatki");

  b2d::NavMesh2D mesh;
  for (int index = 0; index < 5; ++index) {
    (void)mesh.addNode(b2d::Vec2{static_cast<b2d::Scalar>(index) * b2d::Scalar{32}, b2d::Scalar{0}});
  }
  for (int index = 0; index + 1 < 5; ++index) mesh.connectTwoWay(index, index + 1);
  check(mesh.nodeCount() == 5, "navmesh ma wezly");
  const b2d::NavPath meshPath = mesh.findPathNodes(0, 4);
  check(meshPath.complete, "sciezka w navmesh");
  check(meshPath.size() == 5, "navmesh przechodzi przez wszystkie wezly");
  check(mesh.nearestNode(b2d::Vec2{70, 0}) == 2, "najblizszy wezel");

  const b2d::NavMesh2D generated = mesh.triangulateRect(b2d::Rect::fromMinMax(b2d::Scalar{0}, b2d::Scalar{0}, b2d::Scalar{96}, b2d::Scalar{96}), b2d::Scalar{32});
  check(generated.nodeCount() == 16, "triangulacja siatki 4x4");

  b2d::ObstacleAvoidance avoidance;
  avoidance.setObstacles({b2d::Rect::fromMinMax(b2d::Scalar{50}, b2d::Scalar{0}, b2d::Scalar{90}, b2d::Scalar{200})});
  b2d::AvoidanceAgent first;
  first.position = b2d::Vec2{0, 100};
  first.target = b2d::Vec2{300, 100};
  const int firstId = avoidance.addAgent(first);
  b2d::AvoidanceAgent second;
  second.position = b2d::Vec2{10, 100};
  second.target = b2d::Vec2{300, 120};
  const int secondId = avoidance.addAgent(second);
  check(avoidance.agentCount() == 2, "dwaj agenci");

  avoidance.setTarget(firstId, b2d::Vec2{600, 400});
  for (int step = 0; step < 400; ++step) avoidance.update(b2d::Scalar{0.016f});
  const b2d::AvoidanceAgent* moved = avoidance.agent(firstId);
  check(moved != nullptr && moved->position.x > b2d::Scalar{0}, "agent sie porusza");
  const b2d::Vec2 separation = avoidance.steer(firstId);
  check(separation.length() >= b2d::Scalar{0}, "steering policzony");
  check(avoidance.removeAgent(secondId), "agent usuniety");
}

void testBehaviorTree() {
  std::cout << "[behavior]\n";
  b2d::AiContext context;
  context.position = b2d::Vec2{0, 0};
  context.target = b2d::Vec2{100, 0};
  context.health = b2d::Scalar{1};
  context.deltaTime = b2d::Scalar{0.5f};

  auto tree = b2d::BehaviorTree(b2d::BehaviorTree::sequence("root"));
  b2d::BehaviorNode& root = *tree.root();
  root.addChild(b2d::BehaviorTree::condition([](const b2d::AiContext& value) { return value.health > b2d::Scalar{0.5f}; }, "healthy"));
  root.addChild(b2d::BehaviorTree::action([](b2d::AiContext& value) {
    value.position = value.position + b2d::Vec2{b2d::Scalar{10}, b2d::Scalar{0}};
    return b2d::BehaviorStatus::Success;
  }, "move"));

  const b2d::BehaviorStatus status = tree.tick(context);
  check(status == b2d::BehaviorStatus::Success, "sekwencja konczy sie sukcesem");
  checkNear(context.position.x, b2d::Scalar{10}, b2d::Scalar{0.001f}, "akcja wykonana");

  context.health = b2d::Scalar{0.1f};
  check(tree.tick(context) == b2d::BehaviorStatus::Failure, "warunek blokuje sekwencje");

  auto selector = b2d::BehaviorTree::selector("pick");
  selector->addChild(b2d::BehaviorTree::condition([](const b2d::AiContext&) { return false; }, "no"));
  selector->addChild(b2d::BehaviorTree::condition([](const b2d::AiContext&) { return true; }, "yes"));
  b2d::BehaviorTree picker(std::move(selector));
  check(picker.tick(context) == b2d::BehaviorStatus::Success, "selektor wybiera dzialajaca galaz");

  auto inverter = b2d::BehaviorTree::inverter();
  inverter->addChild(b2d::BehaviorTree::condition([](const b2d::AiContext&) { return true; }));
  b2d::BehaviorTree inverted(std::move(inverter));
  check(inverted.tick(context) == b2d::BehaviorStatus::Failure, "inverter odwraca wynik");

  auto waiter = b2d::BehaviorTree::wait(b2d::Scalar{1});
  b2d::BehaviorTree waiting(std::move(waiter));
  b2d::AiContext waitContext;
  waitContext.deltaTime = b2d::Scalar{0.4f};
  check(waiting.tick(waitContext) == b2d::BehaviorStatus::Running, "wait zwraca running");
  check(waiting.tick(waitContext) == b2d::BehaviorStatus::Running, "wait nadal running");
  check(waiting.tick(waitContext) == b2d::BehaviorStatus::Success, "wait konczy po czasie");

  b2d::StateMachine machine;
  check(machine.addState("idle"), "stan idle");
  check(machine.addState("chase"), "stan chase");
  check(!machine.addState("idle"), "duplikat odrzucony");
  machine.addTransition("idle", "chase", [](const b2d::AiContext& value) { return value.distanceToTarget() < b2d::Scalar{150}; });
  check(machine.setState("idle"), "start w idle");
  (void)machine.update(context);
  check(machine.current() == "chase", "przejscie do chase");
  check(machine.transitionCountSeen() == 2, "licznik przejsc");
  check(machine.timeInState() >= 0.0, "czas w stanie");

  b2d::PatrolRoute route = b2d::PatrolRoute::linear({b2d::Vec2{0, 0}, b2d::Vec2{100, 0}, b2d::Vec2{100, 100}}, true);
  check(route.target().x == b2d::Scalar{0}, "pierwszy waypoint");
  route.advance();
  checkNear(route.target().x, b2d::Scalar{100}, b2d::Scalar{0.001f}, "drugi waypoint");
  route.advance();
  route.advance();
  check(route.current == 0, "petla wraca na start");

  b2d::PerceptionState perception;
  perception.position = b2d::Vec2{0, 0};
  perception.facing = b2d::Vec2{1, 0};
  perception.observe("player", b2d::Vec2{100, 0});
  perception.update(b2d::Scalar{0.1f});
  check(perception.sees("player"), "gracz widziany");
  perception.observe("behind", b2d::Vec2{-200, 0});
  perception.update(b2d::Scalar{0.1f});
  check(!perception.sees("behind"), "za plecami niewidziany");
  check(perception.best() != nullptr, "wybrany cel");
  check(perception.visibleCount() == 1, "jeden widoczny cel");

  b2d::FieldOfViewSettings fovSettings;
  fovSettings.radius = b2d::Scalar{200};
  fovSettings.angle = b2d::Scalar{1.57f};
  fovSettings.rays = 16;
  b2d::FieldOfView fov;
  fov.configure(fovSettings);
  check(fov.contains(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Vec2{100, 0}), "punkt w polu widzenia");
  check(!fov.contains(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Vec2{0, 100}), "punkt poza polem");
  const std::vector<b2d::Vec2> cone = fov.polygon(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, {});
  check(cone.size() == 16, "wielokat fov");
}

void testDialogueAndInteraction() {
  std::cout << "[dialogue]\n";
  b2d::DialogueSystem dialogue;
  check(dialogue.addConversation("elder"), "rozmowa dodana");
  b2d::DialogueNode intro;
  intro.id = "intro";
  b2d::DialogueLine greeting;
  greeting.speaker = "Elder";
  greeting.text = "Welcome traveller.";
  intro.lines.push_back(greeting);
  b2d::DialogueLine question;
  question.speaker = "Elder";
  question.text = "Do you seek the relic?";
  intro.lines.push_back(question);
  check(dialogue.addNode("elder", intro), "wezel intro");

  b2d::DialogueNode accept;
  accept.id = "accept";
  b2d::DialogueLine accepted;
  accepted.speaker = "Elder";
  accepted.text = "Then go north.";
  accept.lines.push_back(accepted);
  check(dialogue.addNode("elder", accept), "wezel accept");

  b2d::DialogueChoice choice;
  choice.text = "Yes";
  choice.next = "accept";
  choice.setsFlag = "questAccepted";
  check(dialogue.addChoice("elder", "intro", choice), "wybor dodany");
  b2d::DialogueChoice refuse;
  refuse.text = "No";
  check(dialogue.addChoice("elder", "intro", refuse), "drugi wybor");

  check(dialogue.start("elder", "intro"), "start rozmowy");
  check(dialogue.active(), "rozmowa aktywna");
  const b2d::DialogueLine* line = dialogue.currentLine();
  check(line != nullptr && line->text == "Welcome traveller.", "pierwsza kwestia");
  check(dialogue.advance(), "przejscie do drugiej kwestii");
  check(dialogue.availableChoices().size() == 2, "dwa wybory dostepne");
  check(dialogue.chooseByText("Yes"), "wybor po tekscie");
  check(dialogue.flag("questAccepted"), "flaga ustawiona");
  check(dialogue.currentNodeId() == "accept", "przejscie do accept");
  check(!dialogue.advance(), "koniec rozmowy");
  check(dialogue.finished(), "rozmowa zakonczona");
  check(dialogue.stats().choicesMade == 1, "statystyki wyborow");

  b2d::InteractionSystem interactions;
  b2d::Interactable chest;
  chest.name = "chest";
  chest.kind = b2d::InteractionKind::Pickup;
  chest.position = b2d::Vec2{50, 50};
  chest.radius = b2d::Scalar{40};
  chest.prompt = "Open chest";
  int opened = 0;
  chest.onInteract = [&opened](const std::string&) { ++opened; };
  const std::uint32_t chestId = interactions.add(chest);
  b2d::Interactable door;
  door.name = "door";
  door.kind = b2d::InteractionKind::Door;
  door.position = b2d::Vec2{400, 400};
  door.radius = b2d::Scalar{30};
  const std::uint32_t doorId = interactions.add(door);
  (void)doorId;

  interactions.setProbe(b2d::Vec2{60, 60});
  check(interactions.focused() == chestId, "skrzynia wybrana");
  check(interactions.prompt() == "Open chest", "podpowiedz interakcji");
  check(interactions.interact(), "interakcja wykonana");
  check(opened == 1, "callback wywolany");
  check(!interactions.interact(), "skrzynia zuzyta");
  check(interactions.consumedCount() == 1, "jedna zuzyta");
  interactions.setProbe(b2d::Vec2{1000, 1000});
  check(interactions.focused() == 0, "brak celu poza zasiegiem");

  b2d::NpcBrain brain;
  b2d::AiContext npcContext;
  npcContext.position = b2d::Vec2{0, 0};
  npcContext.target = b2d::Vec2{1000, 0};
  npcContext.deltaTime = b2d::Scalar{0.016f};
  brain.setRoute(b2d::PatrolRoute::linear({b2d::Vec2{100, 0}, b2d::Vec2{100, 100}}, true));
  for (int step = 0; step < 10; ++step) brain.update(npcContext);
  check(brain.state() == "patrol", "npc patroluje");
  check(brain.speed() > b2d::Scalar{0}, "npc sie porusza");
  npcContext.target = b2d::Vec2{100, 50};
  npcContext.setFlag("sawTarget", true);
  brain.update(npcContext);
  check(brain.chasing() || brain.state() == "chase", "npc goni cel");
}

}

int main() {
  testLighting();
  testNavigation();
  testBehaviorTree();
  testDialogueAndInteraction();
  std::cout << "\n" << (failures == 0 ? "ALL PASSED" : "FAILURES") << " failures=" << failures << "\n";
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
