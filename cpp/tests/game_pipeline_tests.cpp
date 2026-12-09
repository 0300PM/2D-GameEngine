#include "b2d/core/game_pipeline.hpp"

#include <cstdio>
#include <memory>
#include <string>

namespace {

int failures = 0;
int checks = 0;

void check(bool condition, const char* label) {
  ++checks;
  if (!condition) {
    std::printf("  FAIL %s\n", label);
    ++failures;
  } else {
    std::printf("  ok   %s\n", label);
  }
}

void checkNear(b2d::Scalar actual, b2d::Scalar expected, b2d::Scalar tolerance, const char* label) {
  ++checks;
  const b2d::Scalar difference = actual > expected ? actual - expected : expected - actual;
  if (difference > tolerance) {
    std::printf("  FAIL %s (actual=%.4f expected=%.4f)\n", label, actual, expected);
    ++failures;
  } else {
    std::printf("  ok   %s\n", label);
  }
}

void testFrameContext() {
  b2d::GamePipeline pipeline;
  pipeline.setResolution(b2d::Vec2{1280, 720});
  checkNear(pipeline.resolution().x, 1280, 0.001f, "rozdzielczosc ustawiona");

  pipeline.beginFrame(b2d::Scalar{1.0f / 60.0f});
  check(pipeline.frameContext().frame == 1, "licznik klatek");
  checkNear(pipeline.frameContext().deltaTime, 1.0f / 60.0f, 0.0005f, "delta klatki");

  pipeline.setPaused(true);
  pipeline.beginFrame(b2d::Scalar{1.0f / 60.0f});
  checkNear(pipeline.frameContext().deltaTime, 0.0f, 0.0001f, "pauza zeruje delta");
  check(pipeline.frameContext().paused, "flaga pauzy w kontekscie");

  pipeline.setPaused(false);
  pipeline.setTimeScale(2.0f);
  pipeline.beginFrame(b2d::Scalar{0.01f});
  checkNear(pipeline.frameContext().deltaTime, 0.02f, 0.0005f, "skala czasu");

  pipeline.setTimeScale(100.0f);
  checkNear(pipeline.timeScale(), 8.0f, 0.001f, "skala czasu ograniczona");

  pipeline.config().maximumDeltaTime = b2d::Scalar{0.1f};
  pipeline.beginFrame(b2d::Scalar{5.0f});
  check(pipeline.frameContext().deltaTime <= b2d::Scalar{0.85f}, "delta ograniczona");
}

void testFixedStep() {
  b2d::GamePipeline pipeline;
  pipeline.config().fixedStep = b2d::Scalar{0.02f};
  pipeline.config().maxFixedStepsPerFrame = 3;

  int fixedCalls = 0;
  b2d::PipelineCallbacks callbacks;
  callbacks.onFixedUpdate = [&fixedCalls](b2d::FrameContext&) { ++fixedCalls; };
  pipeline.setCallbacks(callbacks);

  pipeline.frame(b2d::Scalar{0.02f});
  check(fixedCalls == 1, "jeden krok fixed dla jednego taktu");

  fixedCalls = 0;
  pipeline.frame(b2d::Scalar{0.09f});
  check(fixedCalls == 3, "kroki fixed ograniczone limitem");

  check(pipeline.stats().fixedSteps >= 4, "statystyka krokow fixed");
}

void testStages() {
  b2d::GamePipeline pipeline;
  check(pipeline.stageEnabled(b2d::PipelineStage::Physics), "fizyka wlaczona domyslnie");
  pipeline.setStageEnabled(b2d::PipelineStage::Physics, false);
  check(!pipeline.stageEnabled(b2d::PipelineStage::Physics), "fizyka wylaczona");

  check(std::string(b2d::pipelineStageName(b2d::PipelineStage::Render)) == "render", "nazwa etapu render");
  check(std::string(b2d::pipelineStageName(b2d::PipelineStage::Navigation)) == "navigation", "nazwa etapu navigation");

  pipeline.setStageEnabled(b2d::PipelineStage::Lighting, false);
  pipeline.frame(b2d::Scalar{0.016f});
  check(pipeline.stats().frames == 1, "klatka policzona z wylaczonym etapem");
}

void testTimings() {
  b2d::GamePipeline pipeline;
  b2d::PipelineCallbacks callbacks;
  int updates = 0;
  int draws = 0;
  callbacks.onUpdate = [&updates](b2d::FrameContext&) { ++updates; };
  callbacks.onDraw = [&draws](b2d::FrameContext&) { ++draws; };
  pipeline.setCallbacks(callbacks);

  pipeline.frame(b2d::Scalar{0.016f});
  check(updates == 1, "callback update wywolany");
  check(draws == 1, "callback draw wywolany");
  check(pipeline.timings().total >= b2d::Scalar{0}, "czas calkowity policzony");
  check(pipeline.timings().stage(b2d::PipelineStage::Scripts) >= b2d::Scalar{0}, "czas etapu scripts");
}

void testSceneAndPhysics() {
  b2d::GamePipeline pipeline;
  auto scene = std::make_unique<b2d::Scene>("level");
  b2d::Scene* level = scene.get();
  check(pipeline.scenes().registerScene(std::move(scene)), "rejestracja sceny");
  check(pipeline.scenes().push("level"), "wlaczenie sceny");

  b2d::GameObject hero = level->create("hero", b2d::Transform::fromPosition(100, 50));
  b2d::GameObject floor = level->create("floor", b2d::Transform::fromPosition(100, 200));
  check(hero.valid() && floor.valid(), "encje utworzone");

  const std::uint32_t floorBody = pipeline.physics().createStatic(b2d::ColliderShape::box(400, 32), b2d::Vec2{100, 200});
  const std::uint32_t heroBody = pipeline.physics().createDynamic(b2d::ColliderShape::box(24, 32), b2d::Vec2{100, 60}, b2d::Scalar{1});
  check(pipeline.bindBody("hero", heroBody), "powiazanie ciala z encja");
  check(pipeline.bodyFor("hero") == heroBody, "odczyt powiazania");
  check(pipeline.bindBody("ghost", 999) == false, "nieistniejace cialo odrzucone");

  pipeline.setStageEnabled(b2d::PipelineStage::Lighting, false);
  for (int i = 0; i < 40; ++i) pipeline.frame(b2d::Scalar{1.0f / 60.0f});

  const b2d::PhysicsBody* body = pipeline.physics().body(heroBody);
  check(body != nullptr, "cialo istnieje po symulacji");
  check(body != nullptr && body->position().y > b2d::Scalar{60}, "grawitacja opuscila cialo");
  checkNear(hero.position().y, body != nullptr ? body->position().y : b2d::Scalar{0}, 1.5f, "pozycja encji zsynchronizowana");

  check(pipeline.unbindBody("hero"), "usuniecie powiazania");
  check(pipeline.bodyFor("hero") == 0u, "powiazanie usuniete");
  check(pipeline.physics().body(floorBody) != nullptr, "cialo statyczne nietkniete");
}

void testScripts() {
  b2d::GamePipeline pipeline;
  auto scene = std::make_unique<b2d::Scene>("level");
  b2d::Scene* level = scene.get();
  (void)pipeline.scenes().registerScene(std::move(scene));
  (void)pipeline.scenes().push("level");
  (void)level->create("hero", b2d::Transform::fromPosition(10, 20));

  check(pipeline.scripts().api().has("engineTime"), "api engineTime dostepne");
  check(pipeline.scripts().api().has("entityPosition"), "api entityPosition dostepne");

  const std::uint32_t script = pipeline.scripts().createScript("controller", "test", b2d::ScriptLanguage::Lua);
  int updates = 0;
  (void)pipeline.scripts().bindFunction(script, b2d::ScriptEvent::OnUpdate,
                                        [&updates](b2d::ScriptContext& context, const b2d::ScriptArgs&) {
                                          context.setGlobal("entity", b2d::ScriptValue::of(std::string("hero")));
                                          ++updates;
                                          return b2d::ScriptValue::nil();
                                        });
  (void)pipeline.scripts().start(script);

  pipeline.frame(b2d::Scalar{0.016f});
  pipeline.frame(b2d::Scalar{0.016f});
  check(updates >= 2, "skrypt aktualizowany w petli");

  b2d::ScriptContext context;
  context.setGlobal("entity", b2d::ScriptValue::of(std::string("hero")));
  const b2d::ScriptValue position = pipeline.scripts().api().call(context, "entityPosition", {});
  check(position.kind == b2d::ScriptValue::Kind::Vector, "api zwraca pozycje encji");
  checkNear(position.asVector().x, 10.0f, 0.01f, "pozycja encji x");

  const b2d::ScriptValue engineTime = pipeline.scripts().api().call(context, "engineTime", {});
  check(engineTime.asNumber() >= 0.0, "api zwraca czas gry");
  check(pipeline.stats().scripts >= 1, "statystyka skryptow");
}

void testDrawAndStats() {
  b2d::GamePipeline pipeline;
  pipeline.setResolution(b2d::Vec2{800, 600});

  b2d::Light2D lamp;
  lamp.type = b2d::LightType::Point;
  lamp.position = b2d::Vec2{400, 300};
  lamp.radius = b2d::Scalar{250};
  const std::uint32_t light = pipeline.lighting().addLight(lamp);
  check(light != 0u, "swiatlo dodane");

  pipeline.particles().burst(24);
  check(pipeline.particles().aliveCount() > 0, "czasteczki wyemitowane");

  b2d::PipelineCallbacks callbacks;
  callbacks.onDraw = [](b2d::FrameContext&) {};
  pipeline.setCallbacks(callbacks);

  pipeline.frame(b2d::Scalar{0.016f});
  pipeline.frame(b2d::Scalar{0.016f});

  const b2d::PipelineStats stats = pipeline.stats();
  check(stats.frames == 2, "licznik klatek");
  check(stats.lights == 1, "statystyka swiatel");
  check(stats.particles > 0, "statystyka czasteczek");
  check(stats.averageFrameTime > b2d::Scalar{0}, "sredni czas klatki");
  check(stats.averageFps > b2d::Scalar{0}, "srednie fps");

  pipeline.reset();
  check(pipeline.stats().frames == 0, "reset czysci statystyki");
  check(pipeline.lighting().lightCount() == 0, "reset czysci swiatla");
  check(pipeline.frameCount() == 0, "reset czysci licznik klatek");
}

void testResourcesAndHotReload() {
  b2d::GamePipeline pipeline;
  int reloads = 0;
  pipeline.resources().setOnReload([&reloads](b2d::ResourceHandle, const std::string&) { ++reloads; });

  std::vector<std::uint8_t> wav(44 + 320, 0);
  wav[0] = 'R'; wav[1] = 'I'; wav[2] = 'F'; wav[3] = 'F';
  wav[8] = 'W'; wav[9] = 'A'; wav[10] = 'V'; wav[11] = 'E';
  wav[12] = 'f'; wav[13] = 'm'; wav[14] = 't'; wav[15] = ' ';
  wav[16] = 16; wav[20] = 1; wav[22] = 1; wav[24] = 0x40; wav[25] = 0x1F; wav[34] = 16;
  wav[36] = 'd'; wav[37] = 'a'; wav[38] = 't'; wav[39] = 'a'; wav[40] = 0x40; wav[41] = 0x01;

  pipeline.resources().setFileReader([&wav](const std::string& path, std::vector<std::uint8_t>& out) {
    if (path != "audio/ping.wav") return false;
    out = wav;
    return true;
  });

  const b2d::ResourceHandle sound = pipeline.resources().importSoundFile("ping", "audio/ping.wav");
  check(sound.valid(), "zasob zaimportowany przez pipeline");

  std::uint64_t stamp = 3;
  pipeline.resources().setStampProvider([&stamp](const std::string&) { return stamp; });
  pipeline.resources().setHotReload(true);

  pipeline.frame(b2d::Scalar{0.016f});
  check(reloads == 0, "brak reloadu bez zmiany");

  stamp = 9;
  pipeline.frame(b2d::Scalar{0.016f});
  check(reloads == 1, "hot reload wykryl zmiane w petli");
  check(pipeline.stats().reloads >= 1, "statystyka reloadow");

  pipeline.config().runHotReload = false;
  stamp = 15;
  pipeline.frame(b2d::Scalar{0.016f});
  check(reloads == 1, "hot reload wylaczony w konfiguracji");
}

void testInputAndUi() {
  b2d::GamePipeline pipeline;
  pipeline.setResolution(b2d::Vec2{800, 600});

  b2d::InputActionDefinition jump;
  jump.name = "Jump";
  jump.keys = {b2d::KeyCode::Space};
  pipeline.input().defineAction(jump);
  check(pipeline.input().hasAction("Jump"), "akcja zarejestrowana");

  b2d::UiDocument document;
  document.setResolution(b2d::Vec2{800, 600});
  const std::string panel = document.addPanel("hud", "", b2d::UiAnchor::preset(b2d::UiAnchorPreset::TopLeft));
  check(!panel.empty(), "panel ui dodany");
  pipeline.ui().setDocument(&document);

  pipeline.frame(b2d::Scalar{0.016f});
  check(pipeline.stats().widgets == 1, "statystyka widgetow");

  pipeline.setPaused(true);
  pipeline.frame(b2d::Scalar{0.016f});
  check(pipeline.paused(), "pipeline w pauzie");
}

}

int main() {
  std::printf("[pipeline]\n");
  testFrameContext();
  testFixedStep();
  testStages();
  testTimings();
  testSceneAndPhysics();
  testScripts();
  testDrawAndStats();
  testResourcesAndHotReload();
  testInputAndUi();

  if (failures == 0) {
    std::printf("ALL PASSED checks=%d\n", checks);
    return 0;
  }
  std::printf("FAILURES failures=%d checks=%d\n", failures, checks);
  return 1;
}
