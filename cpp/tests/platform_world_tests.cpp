#include "b2d/platform/export.hpp"
#include "b2d/platform/platform.hpp"
#include "b2d/world/world_systems.hpp"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const char* label) {
  if (!condition) {
    std::printf("FAIL %s\n", label);
    ++failures;
  }
}

void checkNear(double actual, double expected, double tolerance, const char* label) {
  const double difference = actual > expected ? actual - expected : expected - actual;
  if (difference > tolerance) {
    std::printf("FAIL %s (actual=%.4f expected=%.4f)\n", label, actual, expected);
    ++failures;
  }
}

void testResolutionManager() {
  b2d::ResolutionManager manager;
  manager.setNativeResolution(b2d::Resolution{1280, 720, 60});
  manager.setDesignResolution(b2d::Resolution{1280, 720, 60});
  checkNear(static_cast<double>(manager.scaleFactor()), 1.0, 0.001, "resolution uniform scale");
  const b2d::ViewportTransform transform = manager.transform();
  checkNear(static_cast<double>(transform.rect.width), 1280.0, 0.5, "resolution viewport width");
  checkNear(static_cast<double>(transform.rect.height), 720.0, 0.5, "resolution viewport height");
  check(!transform.hasBars(), "fit mode letterbox");

  manager.setScaleMode(b2d::ScaleMode::Fixed);
  checkNear(static_cast<double>(manager.scaleFactor()), 1.0, 0.001, "fixed scale");

  manager.setScaleMode(b2d::ScaleMode::Integer);
  checkNear(static_cast<double>(manager.scaleFactor()), 1.0, 0.001, "integer scale keeps fractional scale");

  manager.setScaleMode(b2d::ScaleMode::Fit);
  const b2d::Vec2 logical = manager.screenToLogical(b2d::Vec2{640, 360});
  checkNear(static_cast<double>(logical.x), 640.0, 1.0, "screen to logical x");
  checkNear(static_cast<double>(logical.y), 360.0, 1.0, "screen to logical y");
  const b2d::Vec2 back = manager.logicalToScreen(logical);
  checkNear(static_cast<double>(back.x), 640.0, 1.0, "logical to screen x");
  checkNear(static_cast<double>(back.y), 360.0, 1.0, "logical to screen y");
  check(manager.isInside(b2d::Vec2{640, 360}), "inside viewport");
  check(!manager.isInside(b2d::Vec2{-10, 360}), "outside viewport");
  check(manager.orientation() == b2d::Orientation::Landscape, "landscape orientation");

  manager.setNativeResolution(b2d::Resolution{720, 1280, 60});
  check(manager.isPortrait(), "portrait orientation");

  const std::vector<b2d::Resolution> resolutions = manager.availableResolutions(b2d::PlatformTarget::Windows);
  check(!resolutions.empty(), "available resolutions");
  const b2d::Resolution closest = manager.closestSupported(b2d::Resolution{1281, 721, 60}, b2d::PlatformTarget::Windows);
  check(closest.valid(), "closest supported resolution");
}

void testAspectRatio() {
  const b2d::AspectRatio ratio = b2d::AspectRatio::fromValue(1.7777f);
  checkNear(static_cast<double>(ratio.value()), 1.7778, 0.01, "aspect ratio value");
  const b2d::AspectRatio square = b2d::AspectRatio::fromValue(1.0f);
  checkNear(static_cast<double>(square.value()), 1.0, 0.01, "square aspect value");
  const b2d::AspectRatio tall = b2d::AspectRatio::fromValue(0.5625f);
  checkNear(static_cast<double>(tall.value()), 0.5625, 0.01, "tall aspect value");
  check(!ratio.toString().empty(), "aspect ratio string");

  const b2d::AspectRatio wide{16, 9};
  const b2d::Resolution fitted = wide.fit(b2d::Resolution{1000, 1000, 60});
  checkNear(static_cast<double>(fitted.height), 562.0, 1.0, "fit keeps aspect");
  const b2d::Resolution covered = wide.cover(b2d::Resolution{1000, 1000, 60});
  checkNear(static_cast<double>(covered.width), 1778.0, 1.0, "cover keeps aspect");
  check(wide.matches(b2d::Resolution{1920, 1080, 60}), "matches 16:9");
  check(!wide.matches(b2d::Resolution{1000, 1000, 60}), "does not match square");
}

void testCompatibilityMatrix() {
  b2d::PlatformServices windows(b2d::PlatformTarget::Windows);
  check(windows.supports(b2d::PlatformFeature::Window), "windows windowed mode");
  b2d::PlatformServices web(b2d::PlatformTarget::WebAssembly);
  check(!web.supports(b2d::PlatformFeature::NativeExecutable), "wasm no native fs");
  check(!windows.dataDirectory().empty(), "windows data directory");
  check(windows.processorCount() > 0, "processor count");
  check(windows.suggestedTargetFps() > 0, "suggested fps");

  b2d::CompatibilityMatrix matrix;
  check(matrix.size() > 0, "compatibility profiles");
  b2d::ResolutionManager manager;
  const std::size_t evaluated = matrix.evaluateAll(manager);
  check(evaluated > 0, "compatibility evaluated");
  check(matrix.report().isObject(), "compatibility report");
  const std::vector<b2d::DeviceProfile> profiles = b2d::DeviceProfile::all();
  check(!profiles.empty(), "device profiles");
}

void testExportPipeline() {
  b2d::ExportOptions options;
  options.target = b2d::ExportTarget::WindowsExe;
  options.metadata.title = "Sample Game";
  options.metadata.packageName = "com.example.sample";
  options.outputDirectory = "export/windows";

  b2d::ExportValidator validator;
  const std::vector<b2d::ExportCheck> checks = validator.validate(options);
  check(!checks.empty(), "windows checks generated");
  bool allPassed = true;
  for (const auto& entry : checks) {
    if (entry.critical && !entry.passed) allPassed = false;
  }
  check(allPassed, "windows checks pass");

  const b2d::PlatformExportManifest manifest;
  (void)manifest;
  check(!b2d::PlatformExportManifest::build(options).empty(), "windows build manifest");
  check(!b2d::PlatformExportManifest::windowsResourceScript(options).empty(), "windows resource script");
  check(!b2d::PlatformExportManifest::artifacts(options).empty(), "windows artifacts");

  options.target = b2d::ExportTarget::AndroidApk;
  check(!b2d::PlatformExportManifest::androidManifest(options).empty(), "android manifest");
  check(!b2d::PlatformExportManifest::androidGradle(options).empty(), "android gradle");

  options.target = b2d::ExportTarget::WebAssembly;
  check(!b2d::PlatformExportManifest::webShell(options).empty(), "wasm shell");

  options.target = b2d::ExportTarget::MacOsBundle;
  check(!b2d::PlatformExportManifest::macOsInfoPlist(options).empty(), "macos plist");

  options.target = b2d::ExportTarget::LinuxBinary;
  check(!b2d::PlatformExportManifest::cmakeToolchain(options.target).empty(), "linux toolchain");

  b2d::ExportPipeline pipeline;
  pipeline.setDryRun(true);
  options.target = b2d::ExportTarget::WindowsExe;
  const b2d::ExportReport report = pipeline.run(options);
  check(report.success, "dry run export succeeded");
  check(!report.summary().empty(), "export summary");
  check(pipeline.history().size() == 1, "export history");
  check(!b2d::defaultOutputName(b2d::ExportTarget::AndroidApk, "Sample Game").empty(), "default output name");
}

void testProceduralGeneration() {
  b2d::Noise noise(1234);
  const b2d::Scalar value = noise.value(3.25f, 7.75f);
  check(value >= b2d::Scalar{0} && value <= b2d::Scalar{1}, "noise range");
  checkNear(static_cast<double>(noise.value(3.25f, 7.75f)), static_cast<double>(value), 0.0001, "noise deterministic");
  check(noise.simplex(0.5f, 0.5f) >= b2d::Scalar{-1} && noise.simplex(0.5f, 0.5f) <= b2d::Scalar{1}, "simplex range");
  check(noise.fractal(1.5f, 2.5f, 4) >= b2d::Scalar{0}, "fractal value");
  check(noise.worley(4.5f, 8.5f) >= b2d::Scalar{0}, "worley value");

  b2d::ProceduralGenerator generator(b2d::ProceduralSettings{});
  b2d::ProceduralGenerator other(b2d::ProceduralSettings{});
  const b2d::ProceduralMap first = generator.generate();
  const b2d::ProceduralMap second = other.generate();
  check(first.width > 0 && first.height > 0, "map dimensions");
  check(first.cells.size() == second.cells.size(), "map deterministic size");
  check(first.toAscii() == second.toAscii(), "map deterministic content");
  check(first.count(b2d::CellType::Floor) > 0, "map has floor");
  check(!first.positions(b2d::CellType::Floor).empty(), "map floor positions");

  b2d::TerrainSettings terrainSettings{};
  terrainSettings.width = 64;
  terrainSettings.height = 48;
  b2d::TerrainGenerator terrainGen(terrainSettings);
  const b2d::Terrain terrain = terrainGen.generate();
  check(static_cast<int>(terrain.columns.size()) == 64, "terrain columns");
  check(terrain.worldHeightAt(12.5f) > b2d::Scalar{0}, "terrain world height");
  check(terrain.heightAt(12) >= 0, "terrain height");
  check(!terrain.toAscii().empty(), "terrain ascii");
  const b2d::Terrain restored = b2d::TerrainGenerator::generateFrom(7, 32, 24, 16);
  check(restored.valid(), "terrain generated from seed");
}

void testWorldEnvironment() {
  b2d::WaterSystem water;
  b2d::WaterBody body{};
  body.id = "lake";
  body.bounds = b2d::Rect{0, 100, 400, 80};
  body.level = 0.5f;
  water.addBody(body);
  check(water.size() == 1, "water body count");
  water.update(0.016f);
  water.splash("lake", 200, 10);
  water.update(0.016f);
  check(!water.surface("lake").empty(), "water surface");
  check(water.inside("lake", b2d::Vec2{200, 180}), "water inside");
  const b2d::Vec2 buoyancy = water.buoyancyAt("lake", b2d::Vec2{200, 50}, 4, 1);
  const b2d::Vec2 sinking = water.buoyancyAt("lake", b2d::Vec2{200, 50}, 0.5f, 1);
  check(sinking.y > b2d::Scalar{0}, "dense body sinks");
  check(buoyancy.y < b2d::Scalar{0}, "water buoyancy lifts a body lighter than the displaced water");

  b2d::WeatherSystem weather;
  weather.setViewport(b2d::Rect{0, 0, 640, 360});
  weather.setWeather(b2d::WeatherKind::Rain, 1, 0);
  weather.update(0.016f, b2d::Vec2{320, 180});
  check(weather.kind() == b2d::WeatherKind::Rain, "weather kind");
  check(weather.settings().maxParticles > 0, "weather particle budget");
  check(weather.visibility() > b2d::Scalar{0}, "weather visibility");
  weather.setWeather(b2d::WeatherKind::Snow, 1, 0);
  weather.update(0.016f, b2d::Vec2{320, 180});
  check(weather.kind() == b2d::WeatherKind::Snow, "weather changed");

  b2d::ParallaxSystem parallax;
  b2d::ParallaxLayer layer{};
  layer.id = "sky";
  layer.factor = 0.5f;
  parallax.addLayer(layer);
  check(parallax.size() == 1, "parallax layer count");
  parallax.setFactor("sky", 0.25f);
  const b2d::ParallaxLayer* stored = parallax.layer("sky");
  check(stored != nullptr, "parallax layer lookup");
  parallax.update(0.016f);

  b2d::ScreenShakeSystem shake;
  shake.shake(1, 0.5f);
  shake.update(0.016f);
  check(shake.active(), "screen shake active");
  shake.stop();
  check(!shake.active(), "screen shake stopped");
}

void testWorldEffects() {
  b2d::PostProcessingStack post;
  b2d::PostEffect effect{};
  effect.id = "vignette";
  effect.kind = b2d::PostEffectKind::Vignette;
  post.add(effect);
  check(post.size() == 1, "post effect added");
  check(post.enabled("vignette"), "post effect enabled");
  b2d::Color color = b2d::Color::white();
  post.apply(color, b2d::Vec2{0.5f, 0.5f}, 0);
  check(color.a >= b2d::Scalar{0}, "post effect apply");

  b2d::TransitionSystem transitions;
  bool midpoint = false;
  b2d::TransitionEffect transition{};
  transition.kind = b2d::TransitionKind::Fade;
  transition.duration = 0.5f;
  transitions.play(transition, [&midpoint]() { midpoint = true; }, {});
  check(transitions.active(), "transition active");
  transitions.update(1.0f);
  check(midpoint, "transition midpoint fired");
  check(!transitions.active(), "transition finished");

  b2d::DecalSystem decals;
  b2d::Decal decal{};
  decal.position = b2d::Vec2{10, 10};
  decal.size = b2d::Vec2{16, 16};
  decal.textureId = "blood";
  decals.add(decal);
  check(decals.size() == 1, "decal added");
  check(!decals.overlapping(b2d::Rect{8, 8, 32, 32}).empty(), "decal overlap query");
  decals.update(0.016f);
}

void testFogAndDestruction() {
  b2d::FogSettings fogSettings{};
  fogSettings.width = 16;
  fogSettings.height = 16;
  fogSettings.cellSize = 8;
  b2d::FogOfWar fog(fogSettings);
  check(fog.visibleCount() == 0, "fog initially hidden");
  fog.revealCircle(64, 64, 24);
  check(fog.visibleCount() > 0, "fog revealed");
  check(fog.visibleWorld(b2d::Vec2{64, 64}), "fog visible at center");
  check(!fog.visibleWorld(b2d::Vec2{8, 8}), "fog hidden at corner");
  check(fog.visibilityAt(b2d::Vec2{64, 64}) > b2d::Scalar{0}, "fog visibility value");
  fog.update(0.016f);
  check(!fog.toAscii().empty(), "fog ascii");

  b2d::DestructionSystem destruction;
  destruction.registerObject("crate", b2d::Rect{0, 0, 32, 32}, 10);
  check(destruction.intact("crate"), "crate intact");
  check(destruction.damage("crate", 4, b2d::Vec2{16, 16}), "crate damaged");
  checkNear(static_cast<double>(destruction.health("crate")), 6.0, 0.01, "crate health");
  check(destruction.destroy("crate", b2d::Vec2{16, 16}, 1), "crate destroyed");
  check(!destruction.intact("crate"), "crate not intact");
  check(!destruction.fragments().empty(), "crate fragments");
  check(destruction.destroyedCount() == 1, "crate destroyed count");
  destruction.update(0.016f);
}

void testPhysicsExtras() {
  b2d::RopeSystem ropes;
  const std::string rope = ropes.create(b2d::Vec2{0, 0}, b2d::Vec2{100, 0}, b2d::RopeSettings{});
  check(!rope.empty(), "rope created");
  ropes.update(0.016f);
  const b2d::Vec2 node = ropes.nodePosition(rope, 0);
  checkNear(static_cast<double>(node.x), 0.0, 0.01, "rope pinned node");
  check(ropes.length(rope) > b2d::Scalar{0}, "rope length");
  ropes.cut(rope, 5);
  ropes.update(0.016f);
  check(!ropes.query(b2d::Vec2{0, 0}, 10).empty(), "rope query");

  b2d::SoftBodySystem soft;
  const std::string blob = soft.createBlob(b2d::Vec2{100, 100}, 20, 8, b2d::SoftBodySettings{});
  check(!blob.empty(), "soft body created");
  soft.update(0.016f);
  check(soft.contains(blob, b2d::Vec2{100, 100}), "soft body contains center");
  const b2d::Rect area = soft.bounds(blob);
  check(area.width > b2d::Scalar{0}, "soft body bounds");
  soft.applyForce(blob, b2d::Vec2{10, 0});
  soft.update(0.016f);
  check(soft.size() == 1, "soft body count");
}

void testTimeAndEvents() {
  b2d::GameTimeSystem clock;
  b2d::GameTimeSettings settings{};
  settings.startHour = 8;
  settings.dayLength = 60;
  clock.setSettings(settings);
  check(clock.now().hour == 8, "clock start hour");
  clock.advance(60);
  check(clock.now().day == 2, "clock advanced day");
  check(clock.daylight() > b2d::Scalar{0}, "clock daylight");
  check(!clock.phase().empty(), "clock phase");
  check(!clock.now().toString().empty(), "clock string");
  clock.pause();
  check(clock.paused(), "clock paused");
  clock.resume();

  b2d::GlobalEventSystem events;
  b2d::GlobalEvent event{};
  event.id = "meteor";
  event.name = "Meteor Shower";
  int fired = 0;
  event.action = [&fired]() { ++fired; };
  events.registerEvent(event);
  check(events.fire("meteor", "test"), "event fired");
  check(fired == 1, "event action ran");
  check(events.history().size() == 1, "event history");

  b2d::WorldSystems world;
  world.update(0.016f);
  check(world.clock().now().day >= 1, "world clock running");
  const b2d::SaveValue saved = world.serialize();
  b2d::WorldSystems restored;
  check(restored.deserialize(saved), "world systems round trip");
}

}

int main() {
  testResolutionManager();
  testAspectRatio();
  testCompatibilityMatrix();
  testExportPipeline();
  testProceduralGeneration();
  testWorldEnvironment();
  testWorldEffects();
  testFogAndDestruction();
  testPhysicsExtras();
  testTimeAndEvents();

  if (failures == 0) {
    std::printf("all platform and world tests passed\n");
    return 0;
  }
  std::printf("%d failures\n", failures);
  return 1;
}
