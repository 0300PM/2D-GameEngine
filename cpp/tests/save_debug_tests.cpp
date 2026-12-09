#include "b2d/core/game_save.hpp"
#include "b2d/core/serialization.hpp"
#include "b2d/debug/debug_tools.hpp"
#include "b2d/ecs/components.hpp"
#include "b2d/physics/physics_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/scene/game_object.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

namespace {

int failures = 0;
int checks = 0;

void check(bool condition, const char* label) {
  ++checks;
  std::fflush(stdout);
  if (!condition) {
    std::printf("  FAIL %s\n", label);
    ++failures;
  } else {
    std::printf("  ok   %s\n", label);
  }
}

void checkNear(double actual, double expected, double tolerance, const char* label) {
  ++checks;
  const double difference = actual > expected ? actual - expected : expected - actual;
  if (difference > tolerance) {
    std::printf("  FAIL %s (%.6f != %.6f)\n", label, actual, expected);
    ++failures;
  } else {
    std::printf("  ok   %s\n", label);
  }
}

b2d::SaveValue sampleValue() {
  b2d::SaveValue root = b2d::SaveValue::makeObject();
  root["name"] = b2d::SaveValue::makeString("gracz");
  root["level"] = b2d::SaveValue::makeNumber(7.0);
  root["alive"] = b2d::SaveValue::makeBool(true);
  root["position"] = b2d::SaveValue::makeArray();
  root["position"].push(b2d::SaveValue::makeNumber(12.5));
  root["position"].push(b2d::SaveValue::makeNumber(-3.25));
  b2d::SaveValue nested = b2d::SaveValue::makeObject();
  nested["hp"] = b2d::SaveValue::makeNumber(42.0);
  nested["note"] = b2d::SaveValue::makeString("cytat \"x\" <y>");
  root["stats"] = std::move(nested);
  return root;
}

void testJsonRoundTrip() {
  std::printf("[json]\n");
  const b2d::SaveValue root = sampleValue();
  const std::string text = b2d::serializeValue(root, b2d::DataFormat::Json);
  check(!text.empty(), "json niepusty");
  check(text.find("\"gracz\"") != std::string::npos, "json zawiera string");
  b2d::SaveValue parsed;
  check(b2d::deserializeValue(text, parsed, b2d::DataFormat::Json), "json odczyt");
  check(parsed["name"].asString() == "gracz", "json name");
  checkNear(parsed["level"].asNumber(), 7.0, 1e-9, "json level");
  check(parsed["alive"].asBool(), "json bool");
  check(parsed["position"].isArray() && parsed["position"].array.size() == 2u, "json array");
  checkNear(parsed["position"].array[1].asNumber(), -3.25, 1e-9, "json array value");
  check(parsed["stats"]["note"].asString() == "cytat \"x\" <y>", "json escape round trip");
}

void testXmlRoundTrip() {
  std::printf("[xml]\n");
  const b2d::SaveValue root = sampleValue();
  const std::string text = b2d::serializeValue(root, b2d::DataFormat::Xml);
  check(text.find("<?xml") != std::string::npos, "xml prolog");
  b2d::SaveValue parsed;
  check(b2d::deserializeValue(text, parsed, b2d::DataFormat::Xml), "xml odczyt");
  check(parsed["name"].asString() == "gracz", "xml name");
  checkNear(parsed["level"].asNumber(), 7.0, 1e-9, "xml level");
  check(parsed["position"].isArray() && parsed["position"].array.size() == 2u, "xml array");
  check(parsed["stats"]["note"].asString() == "cytat \"x\" <y>", "xml escape round trip");
}

void testBinaryRoundTrip() {
  std::printf("[binary]\n");
  const b2d::SaveValue root = sampleValue();
  const std::string text = b2d::serializeValue(root, b2d::DataFormat::Binary);
  check(!text.empty(), "binary niepusty");
  b2d::SaveValue parsed;
  check(b2d::deserializeValue(text, parsed, b2d::DataFormat::Binary), "binary odczyt");
  check(parsed["name"].asString() == "gracz", "binary name");
  checkNear(parsed["level"].asNumber(), 7.0, 1e-9, "binary level");
  check(parsed["alive"].asBool(), "binary bool");
  check(parsed["position"].isArray() && parsed["position"].array.size() == 2u, "binary array");
  checkNear(parsed["position"].array[0].asNumber(), 12.5, 1e-9, "binary array value");
  check(parsed["stats"]["note"].asString() == "cytat \"x\" <y>", "binary string round trip");
}

void buildScene(b2d::Scene& scene) {
  std::printf("  (create player)\n");
  b2d::GameObject player = scene.create("player", b2d::Transform::fromPosition(64, 96));
  (void)player.addTag("player");
  (void)player.addToGroup("actors");
  std::printf("  (add sprite)\n");
  b2d::SpriteComponent* sprite = player.addComponent<b2d::SpriteComponent>();
  sprite->setTexture("player.png");
  sprite->setSize(b2d::Vec2{24, 32});
  std::printf("  (create child)\n");
  b2d::GameObject child = scene.create("weapon", b2d::Transform::fromPosition(4, 0), player.id());
  std::printf("  (child created valid=%d)\n", static_cast<int>(child.valid()));
  std::printf("  (tag child)\n");
  (void)child.addTag("equipment");
  std::printf("  (tag done)\n");
  std::printf("  (create wall)\n");
  b2d::GameObject wall = scene.create("wall", b2d::Transform::fromPosition(0, 200));
  std::printf("  (wall visible)\n");
  wall.setVisible(false);
  std::printf("  (wall hidden)\n");
  std::printf("  (add shape)\n");
  b2d::ShapeComponent* shape = wall.addComponent<b2d::ShapeComponent>();
  std::printf("  (shape=%p)\n", static_cast<void*>(shape));
  shape->setKind(b2d::ShapeComponent::Kind::Rect);
  std::printf("  (shape done)\n");
}

void printRecord(const b2d::SceneRecord& record) {
  for (const auto& entry : record.objects) {
    std::printf("    obj %u '%s' parent=%u tags=%zu comps=%zu\n", static_cast<unsigned>(entry.id), entry.name.c_str(),
                static_cast<unsigned>(entry.parent), entry.tags.size(), entry.components.size());
  }
}

void testSceneSerialization() {
  std::printf("[scene]\n");
  b2d::Scene source("level-1");
  buildScene(source);
  b2d::SceneRecord record;
  b2d::SceneSerializer::saveObjects(source, record);
  std::printf("  (objects=%zu)\n", record.objects.size());
  printRecord(record);
  check(record.objects.size() == 3u, "zapisano 3 obiekty");
  check(record.name == "level-1", "nazwa sceny");

  for (const auto format : {b2d::DataFormat::Json, b2d::DataFormat::Xml, b2d::DataFormat::Binary}) {
    const std::string text = b2d::SceneSerializer::serialize(record, format);
    b2d::SceneRecord parsed;
    check(b2d::SceneSerializer::deserialize(text, parsed, format), "scena odczyt");
    b2d::Scene target("target");
    check(b2d::SceneSerializer::loadObjects(target, parsed), "scena zaladowana");
    check(target.count() == 3u, "scena count");
    const b2d::GameObject player = target.find("player");
    check(player.valid(), "player istnieje");
    check(player.hasTag("player"), "tag zachowany");
    check(player.inGroup("actors"), "grupa zachowana");
    checkNear(static_cast<double>(player.position().x), 64.0, 1e-3, "pozycja x");
    check(player.getComponent<b2d::SpriteComponent>() != nullptr, "sprite zachowany");
    const b2d::GameObject wall = target.find("wall");
    check(!wall.visible(), "widocznosc zachowana");
    const b2d::GameObject weapon = target.find("weapon");
    check(weapon.valid() && weapon.parent().sameAs(player), "hierarchia zachowana");
  }
}

void testPhysicsSerialization() {
  std::printf("[physics]\n");
  b2d::PhysicsSystem source;
  source.setGravity(b2d::Vec2{0, 400});
  b2d::RigidbodySettings settings;
  settings.velocity = b2d::Vec2{12, -4};
  settings.restitution = b2d::Scalar{0.5f};
  b2d::ColliderSettings collider;
  collider.shape = b2d::ColliderShape::circle(b2d::Scalar{8});
  const std::uint32_t id = source.createBody(settings, collider, b2d::Vec2{32, 48}, 0u);
  check(id != 0u, "utworzono cialo");

  b2d::SceneRecord record;
  b2d::SceneSerializer::savePhysics(source, record);
  check(record.bodies.size() == 1u, "zapisano cialo");

  b2d::PhysicsSystem target;
  check(b2d::SceneSerializer::loadPhysics(target, record), "ciala odczytane");
  check(target.bodyIds().size() == 1u, "cialo w systemie");
  const b2d::PhysicsBody* body = target.body(target.bodyIds().front());
  check(body != nullptr, "cialo dostepne");
  if (body != nullptr) {
    checkNear(static_cast<double>(body->position().x), 32.0, 1e-3, "pozycja ciala");
    checkNear(static_cast<double>(body->settings().velocity.x), 12.0, 1e-3, "predkosc ciala");
    check(body->collider().shape.type == b2d::ColliderType::Circle, "ksztalt ciala");
  }
}

void testSaveGameSlots() {
  std::printf("[save]\n");
  const std::filesystem::path root = std::filesystem::temp_directory_path() / "b2d_save_tests";
  std::filesystem::remove_all(root);
  b2d::SaveGameSystem saves;
  saves.setDirectory(root.string());

  b2d::Scene scene("world");
  buildScene(scene);
  b2d::SaveGameOptions options;
  options.slot = "slot-a";
  options.timestamp = 12.5;
  check(saves.saveGame(scene, options), "zapis gry");
  check(saves.exists("slot-a"), "slot istnieje");
  check(!saves.slots().empty(), "lista slotow");

  b2d::Scene loaded("loaded");
  check(saves.loadGame(loaded, "slot-a"), "odczyt gry");
  check(loaded.count() == 3u, "obiekty po odczycie");
  check(loaded.find("player").valid(), "gracz po odczycie");
  checkNear(saves.lastSave().header.timestamp, 12.5, 1e-6, "timestamp zachowany");

  for (const auto format : {b2d::DataFormat::Xml, b2d::DataFormat::Binary}) {
    b2d::SaveGameSystem alternative;
    alternative.setDirectory(root.string());
    alternative.setFormat(format);
    check(alternative.saveGame(scene, options), "zapis w formacie");
    b2d::Scene reloaded("reloaded");
    check(alternative.loadGame(reloaded, "slot-a"), "odczyt w formacie");
    check(reloaded.count() == 3u, "obiekty w formacie");
  }

  check(saves.remove("slot-a"), "usuniecie slotu");
  check(!saves.exists("slot-a"), "slot usuniety");
  std::filesystem::remove_all(root);
}

void testCheckpoints() {
  std::printf("[checkpoint]\n");
  const std::filesystem::path root = std::filesystem::temp_directory_path() / "b2d_checkpoint_tests";
  std::filesystem::remove_all(root);
  b2d::SaveGameSystem saves;
  saves.setDirectory(root.string());

  b2d::CheckpointSystem checkpoints;
  checkpoints.setSaveSystem(&saves);
  b2d::CheckpointOptions options;
  options.capacity = 3;
  checkpoints.configure(options);

  b2d::Scene scene("level");
  (void)scene.create("start");
  check(checkpoints.capture(scene, "start", 1u), "checkpoint 1");
  (void)scene.create("mid");
  check(checkpoints.capture(scene, "mid", 2u), "checkpoint 2");
  check(checkpoints.count() == 2u, "dwa checkpointy");
  (void)scene.create("boss");
  check(checkpoints.capture(scene, "boss", 3u), "checkpoint 3");
  (void)scene.create("extra");
  check(checkpoints.capture(scene, "extra", 4u), "checkpoint 4");
  check(checkpoints.count() == 3u, "pojemnosc ograniczona");

  check(checkpoints.restoreLatest(scene), "przywrocenie najnowszego");
  check(scene.find("extra").valid(), "stan najnowszego checkpointu");
  check(!scene.find("boss").valid(), "stan nadpisany");

  const std::string oldest = checkpoints.checkpoints().front().id;
  check(checkpoints.restore(scene, oldest), "przywrocenie starszego");
  check(scene.find("mid").valid(), "stan starszego checkpointu");
  check(checkpoints.remove(oldest), "usuniecie checkpointu");
  check(!checkpoints.has(oldest), "checkpoint usuniety");
  checkpoints.clear();
  check(checkpoints.count() == 0u, "checkpointy wyczyszczone");
  std::filesystem::remove_all(root);
}

void testAutoSave() {
  std::printf("[autosave]\n");
  const std::filesystem::path root = std::filesystem::temp_directory_path() / "b2d_autosave_tests";
  std::filesystem::remove_all(root);
  b2d::SaveGameSystem saves;
  saves.setDirectory(root.string());

  b2d::Scene scene("autosave");
  (void)scene.create("entity");
  b2d::AutoSaveSystem autosave;
  autosave.setSaveSystem(&saves);
  autosave.setScene(&scene);
  b2d::AutoSaveOptions options;
  options.intervalSeconds = 1.0;
  autosave.configure(options);

  autosave.update(0.5);
  check(autosave.savesCount() == 0u, "brak zapisu przed interwalem");
  autosave.update(0.6);
  check(autosave.savesCount() == 1u, "zapis po interwale");
  check(saves.exists("autosave"), "plik autosave");
  check(!autosave.dirty(), "flaga brudna wyczyszczona");

  autosave.update(1.1);
  check(autosave.savesCount() == 1u, "brak zapisu bez zmian");
  autosave.markDirty();
  autosave.update(1.1);
  check(autosave.savesCount() == 2u, "zapis po zmianie");

  autosave.triggerPause();
  check(autosave.savesCount() == 3u, "zapis przy pauzie");
  autosave.reset();
  check(autosave.dirty(), "reset ustawia brudna");
  std::filesystem::remove_all(root);
}

void testGameSettings() {
  std::printf("[settings]\n");
  b2d::GameSettings settings;
  check(settings.size() >= 12u, "domyslne ustawienia");
  check(settings.has("audio.master"), "klucz audio");
  checkNear(settings.number("audio.master"), 1.0, 1e-9, "domyslna glosnosc");
  check(settings.setNumber("audio.master", 0.25), "ustawienie glosnosci");
  checkNear(settings.number("audio.master"), 0.25, 1e-9, "nowa glosnosc");
  check(settings.setNumber("audio.master", 4.0), "przyciecie wartosci");
  checkNear(settings.number("audio.master"), 1.0, 1e-9, "wartosc przycieta");
  check(settings.setBool("game.showFps", true), "ustawienie bool");
  check(settings.boolean("game.showFps"), "bool odczyt");
  check(settings.setText("game.language", "en"), "ustawienie tekstu");
  check(settings.text("game.language") == "en", "tekst odczyt");
  check(!settings.setNumber("missing", 1.0), "brak klucza");

  int changes = 0;
  settings.onChange([&changes]() { ++changes; });
  check(settings.setNumber("audio.sfx", 0.5), "zmiana z handlerem");
  check(changes == 1, "handler wywolany");

  check(settings.groups().size() >= 3u, "grupy ustawien");
  check(!settings.settingsIn("audio").empty(), "ustawienia w grupie");

  const std::string json = settings.serialize(b2d::DataFormat::Json);
  b2d::GameSettings restored;
  check(restored.deserialize(json, b2d::DataFormat::Json), "odczyt ustawien");
  checkNear(restored.number("audio.master"), 1.0, 1e-9, "glosnosc po odczycie");
  check(restored.boolean("game.showFps"), "bool po odczycie");
  check(restored.text("game.language") == "en", "tekst po odczycie");

  restored.resetDefaults();
  checkNear(restored.number("audio.master"), 1.0, 1e-9, "reset do domyslnych");
  check(!restored.boolean("game.showFps"), "reset bool");

  const std::filesystem::path root = std::filesystem::temp_directory_path() / "b2d_settings_tests";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root);
  const std::string path = (root / "settings.b2dsave").string();
  check(settings.save(path), "zapis ustawien do pliku");
  b2d::GameSettings fromFile;
  check(fromFile.load(path), "odczyt ustawien z pliku");
  check(fromFile.text("game.language") == "en", "wartosc z pliku");
  std::filesystem::remove_all(root);
}

void testFrameTime() {
  std::printf("[frametime]\n");
  b2d::FrameTimeMonitor monitor(60);
  for (int index = 0; index < 30; ++index) monitor.addSample(1.0 / 60.0, static_cast<std::uint64_t>(index));
  const b2d::FrameTimeStats stats = monitor.stats();
  checkNear(stats.fps, 60.0, 0.01, "fps z probek");
  checkNear(stats.average * 1000.0, 16.666, 0.01, "sredni czas klatki");
  check(stats.frames == 30u, "liczba klatek");
  check(stats.stutters == 0u, "brak zaciiec");
  monitor.addSample(0.5, 31u);
  check(monitor.stats().stutters == 1u, "wykryto zaciecie");
  check(monitor.stats().percentile99 >= monitor.stats().percentile95, "percentyle uporzadkowane");
  check(monitor.histogram(8).size() == 8u, "histogram");
  monitor.reset();
  check(monitor.samples().empty(), "reset probek");
}

void testMemory() {
  std::printf("[memory]\n");
  b2d::MemoryMonitor monitor;
  b2d::MemorySnapshot snapshot;
  snapshot.textures = 4;
  snapshot.entities = 10;
  snapshot.bodies = 3;
  monitor.sample(snapshot);
  check(monitor.current().bytes > 0u, "oszacowane bajty");
  check(monitor.peak().textures == 4u, "szczyt tekstur");
  snapshot.textures = 2;
  monitor.sample(snapshot);
  check(monitor.current().textures == 2u, "aktualne tekstury");
  check(monitor.peak().textures == 4u, "szczyt zachowany");
  check(monitor.history().size() == 2u, "historia");
  check(monitor.growth() < 0.0, "ujemny wzrost");
  monitor.reset();
  check(monitor.history().empty(), "reset historii");
}

void testCpuProfiler() {
  std::printf("[cpu]\n");
  b2d::CpuProfiler profiler;
  profiler.beginFrame();
  {
    b2d::ScopeTimer timer(profiler, "update");
    for (int index = 0; index < 1000; ++index) {
      volatile int value = index * index;
      (void)value;
    }
  }
  profiler.record("render", 0.002);
  profiler.endFrame();
  check(profiler.samples().size() == 2u, "dwie sekcje");
  check(profiler.sample("update").calls == 1u, "licznik wywolan");
  check(profiler.sample("render").lastSeconds > 0.0, "czas sekcji");
  check(profiler.frameSeconds() > 0.0, "czas klatki");
  check(profiler.top(1).size() == 1u, "ranking sekcji");
  check(profiler.scopeShare("render") >= 0.0, "udzial sekcji");
  profiler.reset();
  check(profiler.samples().empty(), "reset profilera");
}

void testGpuProfiler() {
  std::printf("[gpu]\n");
  b2d::GpuProfiler profiler;
  profiler.beginFrame();
  profiler.recordDraw("sprite", 6u, 1u);
  profiler.recordDraw("sprite", 6u, 0u);
  profiler.recordDraw("ui", 6u, 1u);
  profiler.recordSubmit(0.001);
  profiler.endFrame();
  check(profiler.current().drawCalls == 3u, "wywolania rysowania");
  check(profiler.current().vertices == 18u, "wierzcholki");
  check(profiler.current().triangles == 6u, "trojkaty");
  check(profiler.pipeline("sprite").drawCalls == 2u, "statystyki potoku");
  check(profiler.current().submitSeconds > 0.0, "czas submitu");
  profiler.beginFrame();
  check(profiler.current().drawCalls == 0u, "nowa klatka wyzerowana");
  check(profiler.previous().drawCalls == 3u, "poprzednia klatka");
  checkNear(profiler.averageDrawCalls(), 3.0, 1e-9, "srednia liczba rysowan");
}

void testDebugDraw() {
  std::printf("[debugdraw]\n");
  b2d::PhysicsSystem physics;
  b2d::ColliderSettings collider;
  collider.shape = b2d::ColliderShape::box(b2d::Scalar{32}, b2d::Scalar{32});
  const std::uint32_t body = physics.createBody(b2d::RigidbodySettings{}, collider, b2d::Vec2{100, 100}, 0u);
  check(body != 0u, "cialo do podgladu");

  b2d::Scene scene("debug");
  (void)scene.create("box", b2d::Transform::fromPosition(50, 50));

  b2d::DebugDraw draw;
  draw.recordRaycast(b2d::Vec2{0, 0}, b2d::Vec2{100, 0}, true, b2d::Vec2{80, 0});
  check(draw.raycastCount() == 1u, "zapisany raycast");
  draw.update(0.5);
  check(draw.raycastCount() == 0u, "raycast wygasl");

  draw.recordRaycast(b2d::Vec2{0, 0}, b2d::Vec2{10, 0}, false, b2d::Vec2{});
  b2d::DrawList list;
  draw.drawColliders(list, physics);
  check(list.size() > 0u, "podglad colliderow");
  const std::size_t afterColliders = list.size();
  draw.drawBounds(list, scene);
  check(list.size() > afterColliders, "podglad bounding boxow");
  draw.drawRaycasts(list);
  check(list.size() > afterColliders, "podglad raycastow");
  draw.drawGrid(list, b2d::Aabb::fromMinMax(b2d::Vec2{0, 0}, b2d::Vec2{64, 64}));
  check(list.size() > 0u, "siatka debug");

  b2d::DrawList full;
  draw.submit(full, b2d::Aabb::fromMinMax(b2d::Vec2{-100, -100}, b2d::Vec2{300, 300}), &physics, &scene);
  check(full.size() > 0u, "submit pelny");
  draw.setEnabled(false);
  b2d::DrawList disabled;
  draw.submit(disabled, b2d::Aabb::fromMinMax(b2d::Vec2{-100, -100}, b2d::Vec2{300, 300}), &physics, &scene);
  check(disabled.size() == 0u, "debug draw wylaczony");
  draw.clear();
  check(draw.raycastCount() == 0u, "czyszczenie raycastow");
}

void testDebugConsole() {
  std::printf("[console]\n");
  b2d::DebugConsole console;
  int calls = 0;
  console.registerCommand("echo", [&calls](const std::vector<std::string>& arguments) {
    ++calls;
    std::string out;
    for (const auto& argument : arguments) out += argument + " ";
    return out;
  }, "echo arguments");
  check(console.hasCommand("echo"), "komenda zarejestrowana");
  check(console.execute("echo hello world") == "hello world ", "echo dziala");
  check(calls == 1, "licznik wywolan");
  check(!console.execute("unknown").empty(), "nieznana komenda");
  check(console.lines().size() == 2u, "linie konsoli");
  check(console.count("error") == 1u, "licznik bledow");
  console.warning("uwaga");
  check(console.count("warn") == 1u, "licznik ostrzezen");
  check(!console.filter("uwaga").empty(), "filtrowanie");
  check(console.recent(1).size() == 1u, "ostatnie linie");
  check(console.complete("ec").size() == 1u, "autouzupenianie");
  check(console.commands().size() >= 2u, "lista komend");
  check(!console.help().empty(), "pomoc");
  check(console.history().size() == 2u, "historia");
  check(console.unregisterCommand("echo"), "usuniecie komendy");
  check(!console.hasCommand("echo"), "komenda usunieta");
  const std::vector<std::string> tokens = b2d::DebugConsole::tokenize("say \"hello world\" now");
  check(tokens.size() == 3u && tokens[1] == "hello world", "tokenizacja");
  console.clear();
  check(console.lines().empty(), "czyszczenie konsoli");
}

void testInspector() {
  std::printf("[inspector]\n");
  b2d::Scene scene("inspect");
  b2d::GameObject object = scene.create("hero", b2d::Transform::fromPosition(10, 20));
  (void)object.addTag("player");
  object.addComponent<b2d::SpriteComponent>();

  b2d::ObjectInspector inspector;
  inspector.setScene(&scene);
  inspector.inspect(object);
  check(inspector.active(), "inspektor aktywny");
  check(inspector.selected() == object.id(), "wybrany obiekt");
  check(!inspector.fields().empty(), "pola inspektora");
  check(inspector.components().size() == 1u, "lista komponentow");
  check(inspector.describe().find("hero") != std::string::npos, "opis zawiera nazwe");

  check(inspector.setPosition(b2d::Vec2{30, 40}), "zmiana pozycji");
  checkNear(static_cast<double>(object.position().x), 30.0, 1e-3, "pozycja zmieniona");
  check(inspector.setRotation(b2d::Scalar{0.5f}), "zmiana rotacji");
  check(inspector.setScale(b2d::Vec2{2, 2}), "zmiana skali");
  check(inspector.setName("hero2"), "zmiana nazwy");
  check(object.name() == "hero2", "nazwa zmieniona");
  check(inspector.setActive(false), "zmiana aktywnosci");
  check(!object.active(), "obiekt nieaktywny");
  check(inspector.setVisible(false), "zmiana widocznosci");
  check(!object.visible(), "obiekt niewidoczny");

  b2d::DrawList list;
  inspector.draw(list, b2d::Vec2{0, 0}, b2d::Vec2{200, 200});
  check(list.size() > 0u, "rysowanie inspektora");
  inspector.clear();
  check(!inspector.active(), "inspektor wyczyszczony");
}

void testOverlayAndErrors() {
  std::printf("[overlay]\n");
  b2d::DebugOverlay overlay;
  overlay.setResolution(b2d::Vec2{800, 600});
  overlay.beginFrame(1u);
  b2d::MemorySnapshot snapshot;
  snapshot.drawCommands = 5;
  overlay.samplePipeline(snapshot);
  overlay.endFrame(1.0 / 60.0);
  check(overlay.frameTime().stats().frames == 1u, "probka klatki");
  check(overlay.memory().current().drawCommands == 5u, "probka pamieci");

  b2d::Scene scene("overlay");
  (void)scene.create("a");
  overlay.sampleScene(scene);
  check(overlay.memory().current().entities == 1u, "liczba encji");
  check(overlay.memory().current().components >= 1u, "liczba komponentow");

  b2d::PhysicsSystem physics;
  (void)physics.createBody(b2d::RigidbodySettings{}, b2d::ColliderSettings{}, b2d::Vec2{}, 0u);
  overlay.samplePhysics(physics);
  check(overlay.memory().current().bodies == 1u, "liczba cial");

  b2d::DrawList list;
  overlay.drawOverlay(list);
  check(list.size() > 0u, "rysowanie overlay");
  overlay.setVisible(false);
  b2d::DrawList hidden;
  overlay.drawOverlay(hidden);
  check(hidden.size() == 0u, "overlay ukryty");
  overlay.setVisible(true);

  b2d::DrawList world;
  overlay.drawDebugWorld(world, b2d::Aabb::fromMinMax(b2d::Vec2{-50, -50}, b2d::Vec2{50, 50}), &physics, &scene);
  check(world.size() > 0u, "rysowanie swiata debug");
  check(overlay.report().find("fps") != std::string::npos, "raport zawiera fps");
  check(!overlay.console().commands().empty(), "konsola overlay ma komendy");
  check(overlay.console().execute("fps").find("fps") != std::string::npos, "komenda fps");
  (void)overlay.console().execute("profile");
  check(overlay.showProfiler(), "profil wlaczony komenda");
  overlay.reset();
  check(overlay.frameTime().stats().frames == 0u, "reset overlay");

  std::printf("[errors]\n");
  b2d::ErrorLogger& logger = b2d::ErrorLogger::instance();
  logger.clear();
  logger.record("boom", "physics", "file.cpp", 42, false);
  logger.record("boom", "physics", "file.cpp", 42, false);
  logger.record("fatal", "render", "render.cpp", 7, true);
  check(logger.count() == 2u, "dwa unikalne bledy");
  check(logger.occurrences() == 3u, "trzy wystapienia");
  check(logger.hasFatal(), "blad krytyczny");
  check(logger.byCategory("physics").size() == 1u, "kategoria bledu");
  check(!logger.summary().empty(), "podsumowanie");
  check(!logger.dump().empty(), "dump");
  const std::filesystem::path root = std::filesystem::temp_directory_path() / "b2d_error_tests";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root);
  check(logger.write((root / "errors.log").string()), "zapis logu");
  check(std::filesystem::exists(root / "errors.log"), "plik logu istnieje");
  logger.clear();
  check(logger.count() == 0u, "log wyczyszczony");
  std::filesystem::remove_all(root);
}

}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  std::printf("[serialization]\n");
  testJsonRoundTrip();
  testXmlRoundTrip();
  testBinaryRoundTrip();
  testSceneSerialization();
  testPhysicsSerialization();
  testSaveGameSlots();
  testCheckpoints();
  testAutoSave();
  testGameSettings();
  std::printf("[debug]\n");
  testFrameTime();
  testMemory();
  testCpuProfiler();
  testGpuProfiler();
  testDebugDraw();
  testDebugConsole();
  testInspector();
  testOverlayAndErrors();

  if (failures == 0) {
    std::printf("ALL PASSED checks=%d\n", checks);
    return 0;
  }
  std::printf("FAILURES failures=%d checks=%d\n", failures, checks);
  return 1;
}
