#include "b2d/studio/studio_bridge.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <sstream>

#include "b2d/animation/easing.hpp"
#include "b2d/core/save_system.hpp"
#include "b2d/render/lighting.hpp"

namespace b2d::studio {

using detail::boolText;
using detail::colorFromHex;
using detail::colorHex;
using detail::jsonBool;
using detail::jsonInt;
using detail::jsonNumber;
using detail::jsonText;
using detail::numberText;
using detail::quoted;

namespace {

[[nodiscard]] bool sameText(const std::string& left, const std::string& right) {
  if (left.size() != right.size()) return false;
  for (std::size_t index = 0; index < left.size(); ++index) {
    const char a = left[index] >= 'A' && left[index] <= 'Z' ? static_cast<char>(left[index] + 32) : left[index];
    const char b = right[index] >= 'A' && right[index] <= 'Z' ? static_cast<char>(right[index] + 32) : right[index];
    if (a != b) return false;
  }
  return true;
}

[[nodiscard]] int indexOfOption(const std::vector<std::string>& options, const std::string& value) {
  for (std::size_t index = 0; index < options.size(); ++index) {
    if (sameText(options[index], value)) return static_cast<int>(index);
  }
  return -1;
}

[[nodiscard]] Scalar scalarOf(const std::string& value) {
  try {
    return static_cast<Scalar>(std::stod(value));
  } catch (...) {
    return Scalar{0};
  }
}

[[nodiscard]] int intOf(const std::string& value) {
  try {
    return static_cast<int>(std::lround(std::stod(value)));
  } catch (...) {
    return 0;
  }
}

[[nodiscard]] std::uint32_t uintOf(const std::string& value) {
  try {
    const long long parsed = std::stoll(value);
    return parsed < 0 ? 0u : static_cast<std::uint32_t>(parsed);
  } catch (...) {
    return 0u;
  }
}

[[nodiscard]] std::string lower(const std::string& value) {
  std::string out = value;
  for (char& character : out) {
    if (character >= 'A' && character <= 'Z') character = static_cast<char>(character + 32);
  }
  return out;
}

[[nodiscard]] EntityId entityOf(const std::string& value) {
  return static_cast<EntityId>(uintOf(value));
}

const std::vector<std::string> kWeatherKinds{"Clear", "Rain", "Snow", "Storm", "Fog", "Wind", "Sandstorm"};
const std::vector<std::string> kRoomStyles{"Rectangular", "Cellular", "Rooms", "Bsp"};
const std::vector<std::string> kNoiseKinds{"Value", "Gradient", "Simplex", "Worley", "Ridged"};
const std::vector<std::string> kParticlePresets{"Custom", "Smoke", "Fire", "Rain", "Snow", "Sparks", "Explosion", "Magic"};
const std::vector<std::string> kBlendModes{"Alpha", "Additive", "Multiply", "Screen"};
const std::vector<std::string> kScaleModes{"Fit", "Fill", "Fixed", "Expand", "Integer"};

}

std::string StudioBridge::modules() {
  return encodeModules(buildModules());
}

std::string StudioBridge::moduleState(const std::string& moduleId) {
  const std::string id = moduleId.empty() ? jsonText(moduleId, "id") : moduleId;
  bool known = false;
  for (const ModuleView& view : buildModules()) {
    if (view.id == id) known = true;
  }
  if (!known) return failPayload("Nieznany moduł: " + id);
  return encodeState(id, collectParams(id), collectMetrics(id), collectRows(id), collectNotes(id));
}

std::string StudioBridge::moduleAction(const std::string& payload) {
  return applyAction(jsonText(payload, "module"), jsonText(payload, "action"));
}

std::string StudioBridge::moduleUpdate(const std::string& payload) {
  return applyUpdate(jsonText(payload, "module"), jsonText(payload, "key"), jsonText(payload, "value"));
}

std::string StudioBridge::state(const std::string& moduleId) {
  return moduleState(moduleId);
}

std::string StudioBridge::applyUpdate(const std::string& moduleId, const std::string& key, const std::string& value) {
  if (moduleId.empty() || key.empty()) return failPayload("Brak modułu lub klucza parametru");

  if (moduleId == "render") {
    if (key == "camera.x") camera_.position.x = scalarOf(value);
    else if (key == "camera.y") camera_.position.y = scalarOf(value);
    else if (key == "camera.zoom") camera_.zoom = std::clamp(scalarOf(value), Scalar{0.1f}, Scalar{16});
    else if (key == "camera.rotation") camera_.rotation = scalarOf(value);
    else if (key == "camera.viewportWidth") camera_.viewport.width = std::max(scalarOf(value), Scalar{1});
    else if (key == "camera.viewportHeight") camera_.viewport.height = std::max(scalarOf(value), Scalar{1});
    else if (key == "camera.followSmoothing") camera_.followSmoothing = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "clearColor") camera_.clearColor = colorFromHex(value);
    else if (key == "culling") perf_.recordCulled(perf_.culled());
    else if (key == "vsync") vsync_ = value == "true";
    else if (key == "targetFps") {
      targetFps_ = std::clamp(intOf(value), 0, 480);
      limiter_.setTargetFps(targetFps_);
    } else if (key == "backend") {
      renderBackend_ = lower(value);
    } else {
      return failPayload("Nieznany parametr renderowania: " + key);
    }
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "physics") {
    PhysicsConfig& config = physicsSystem_.config();
    if (key == "gravity.x") physicsSystem_.setGravity(Vec2{scalarOf(value), config.gravity.y});
    else if (key == "gravity.y") physicsSystem_.setGravity(Vec2{config.gravity.x, scalarOf(value)});
    else if (key == "enabled") physicsSystem_.setEnabled(value == "true");
    else if (key == "fixedTimeStep") config.fixedTimeStep = std::max(scalarOf(value), Scalar{0.0001f});
    else if (key == "substeps") config.substeps = static_cast<std::uint32_t>(std::clamp(intOf(value), 1, 16));
    else if (key == "velocityIterations") config.velocityIterations = static_cast<std::uint32_t>(std::clamp(intOf(value), 1, 32));
    else if (key == "positionIterations") config.positionIterations = static_cast<std::uint32_t>(std::clamp(intOf(value), 1, 32));
    else if (key == "allowSleep") config.allowSleep = value == "true";
    else if (key == "continuous") config.continuous = value == "true";
    else if (key == "restitutionThreshold") config.restitutionThreshold = scalarOf(value);
    else if (key == "slop") config.slop = scalarOf(value);
    else return failPayload("Nieznany parametr fizyki: " + key);
    physics_.setGravity(config.gravity);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "world") {
    if (key == "time.scale") worldSystems_.clock().setTimeScale(scalarOf(value));
    else if (key == "time.dayLength") worldSystems_.clock().settings().dayLength = std::max(scalarOf(value), Scalar{1});
    else if (key == "time.nightLength") worldSystems_.clock().settings().nightLength = std::max(scalarOf(value), Scalar{1});
    else if (key == "time.startHour") worldSystems_.clock().setHour(scalarOf(value));
    else if (key == "time.paused") {
      if (value == "true") worldSystems_.clock().pause();
      else worldSystems_.clock().resume();
    } else if (key == "weather.kind") {
      const int index = std::max(0, indexOfOption(kWeatherKinds, value));
      worldSystems_.weather().setWeather(static_cast<WeatherKind>(index));
    } else if (key == "weather.intensity") {
      WeatherSettings settings = worldSystems_.weather().settings();
      settings.intensity = std::clamp(scalarOf(value), Scalar{0}, Scalar{2});
      worldSystems_.weather().setSettings(settings);
    } else if (key == "weather.wind") {
      WeatherSettings settings = worldSystems_.weather().settings();
      settings.wind = scalarOf(value);
      worldSystems_.weather().setSettings(settings);
    } else if (key == "weather.maxParticles") {
      WeatherSettings settings = worldSystems_.weather().settings();
      settings.maxParticles = std::clamp(intOf(value), 0, 20000);
      worldSystems_.weather().setSettings(settings);
    } else if (key == "procedural.seed") proceduralSettings_.seed = uintOf(value);
    else if (key == "procedural.width") proceduralSettings_.width = std::clamp(intOf(value), 8, 512);
    else if (key == "procedural.height") proceduralSettings_.height = std::clamp(intOf(value), 8, 512);
    else if (key == "procedural.fill") proceduralSettings_.fill = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "procedural.smoothIterations") proceduralSettings_.smoothIterations = std::clamp(intOf(value), 0, 16);
    else if (key == "procedural.roomStyle") {
      const int index = std::max(0, indexOfOption(kRoomStyles, value));
      proceduralSettings_.roomStyle = static_cast<RoomStyle>(index);
    } else if (key == "procedural.lootDensity") proceduralSettings_.lootDensity = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "procedural.enemyDensity") proceduralSettings_.enemyDensity = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "noise.kind") {
      const int index = std::max(0, indexOfOption(kNoiseKinds, value));
      proceduralSettings_.noise.kind = static_cast<NoiseKind>(index);
    } else if (key == "noise.frequency") proceduralSettings_.noise.frequency = std::max(scalarOf(value), Scalar{0.0001f});
    else if (key == "noise.octaves") proceduralSettings_.noise.octaves = std::clamp(intOf(value), 1, 10);
    else if (key == "noise.gain") proceduralSettings_.noise.gain = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "noise.lacunarity") proceduralSettings_.noise.lacunarity = std::max(scalarOf(value), Scalar{1});
    else if (key == "terrain.width") terrainSettings_.width = std::clamp(intOf(value), 16, 2048);
    else if (key == "terrain.height") terrainSettings_.height = std::clamp(intOf(value), 16, 1024);
    else if (key == "terrain.tileSize") terrainSettings_.tileSize = std::clamp(intOf(value), 1, 128);
    else if (key == "terrain.amplitude") terrainSettings_.amplitude = scalarOf(value);
    else if (key == "terrain.frequency") terrainSettings_.frequency = std::max(scalarOf(value), Scalar{0.0001f});
    else if (key == "terrain.octaves") terrainSettings_.octaves = std::clamp(intOf(value), 1, 10);
    else if (key == "terrain.caveDensity") terrainSettings_.caveDensity = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "terrain.waterLevel") terrainSettings_.waterLevel = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "terrain.erosion") terrainSettings_.erosion = value == "true";
    else if (key == "terrain.caves") terrainSettings_.caves = value == "true";
    else if (key == "terrain.oreVeins") terrainSettings_.oreVeins = value == "true";
    else if (key == "terrain.seed") terrainSettings_.seed = uintOf(value);
    else if (key == "shake.intensity") worldSystems_.shake().setIntensity(scalarOf(value));
    else if (key == "fog.radius") worldSystems_.fog().setRadius(scalarOf(value));
    else return failPayload("Nieznany parametr świata: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "lighting") {
    LightingSettings settings = lighting_.settings();
    if (key == "ambient") {
      settings.ambient = colorFromHex(value);
      lighting_.setAmbient(settings.ambient, settings.ambientIntensity);
    } else if (key == "ambientIntensity") {
      settings.ambientIntensity = std::clamp(scalarOf(value), Scalar{0}, Scalar{4});
      lighting_.setAmbient(settings.ambient, settings.ambientIntensity);
    } else if (key == "darkness") settings.darkness = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "enabled") lighting_.setEnabled(value == "true");
    else if (key == "halfResolution") settings.halfResolution = value == "true";
    else if (key == "softShadows") settings.softShadows = value == "true";
    else if (key == "shadowRayCount") settings.shadowRayCount = std::clamp(intOf(value), 4, 512);
    else if (key == "shadowLength") settings.shadowLength = std::max(scalarOf(value), Scalar{1});
    else if (key == "dayNight.running") lighting_.dayNight().running = value == "true";
    else if (key == "dayNight.speed") lighting_.dayNight().speed = scalarOf(value);
    else if (key == "dayNight.timeOfDay") lighting_.dayNight().timeOfDay = std::fmod(std::max(scalarOf(value), Scalar{0}), Scalar{24});
    else return failPayload("Nieznany parametr oświetlenia: " + key);
    lighting_.configure(settings);
    lighting_.applyDayNight();
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "particles") {
    ParticleSystemSettings settings = particles_.settings();
    if (key == "preset") {
      const int index = std::max(0, indexOfOption(kParticlePresets, value));
      particles_.applyPreset(static_cast<ParticlePreset>(index));
    } else if (key == "emissionRate") {
      particles_.setEmissionRate(std::max(scalarOf(value), Scalar{0}));
    } else if (key == "lifetime") settings.lifetime = std::max(scalarOf(value), Scalar{0.01f});
    else if (key == "lifetimeVariance") settings.lifetimeVariance = std::max(scalarOf(value), Scalar{0});
    else if (key == "startSpeed") settings.startSpeed = scalarOf(value);
    else if (key == "speedVariance") settings.speedVariance = std::max(scalarOf(value), Scalar{0});
    else if (key == "spread") settings.spread = std::clamp(scalarOf(value), Scalar{0}, Scalar{6.2832f});
    else if (key == "gravityY") particles_.setGravity(Vec2{settings.gravityX, scalarOf(value)});
    else if (key == "gravityX") particles_.setGravity(Vec2{scalarOf(value), settings.gravityY});
    else if (key == "drag") settings.drag = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
    else if (key == "maxParticles") settings.maxParticles = std::clamp(intOf(value), 1, 20000);
    else if (key == "looping") settings.looping = value == "true";
    else if (key == "worldSpace") settings.worldSpace = value == "true";
    else if (key == "collide") settings.collide = value == "true";
    else if (key == "alignToVelocity") settings.alignToVelocity = value == "true";
    else if (key == "blend") {
      const int index = std::max(0, indexOfOption(kBlendModes, value));
      settings.blend = static_cast<ParticleBlendMode>(index);
    } else return failPayload("Nieznany parametr cząsteczek: " + key);
    particles_.configure(settings);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "audio") {
    const int channel = intOf(jsonText(moduleId, "channel", "0"));
    if (key == "masterVolume") audio_.setMasterVolume(std::clamp(scalarOf(value), Scalar{0}, Scalar{1}));
    else if (key == "muted") audio_.setMuted(value == "true");
    else if (key == "musicVolume") audio_.setChannelVolume(AudioChannel::Music, std::clamp(scalarOf(value), Scalar{0}, Scalar{1}));
    else if (key == "sfxVolume") audio_.setChannelVolume(AudioChannel::Sfx, std::clamp(scalarOf(value), Scalar{0}, Scalar{1}));
    else if (key == "uiVolume") audio_.setChannelVolume(AudioChannel::Ui, std::clamp(scalarOf(value), Scalar{0}, Scalar{1}));
    else if (key == "voiceVolume") audio_.setChannelVolume(AudioChannel::Voice, std::clamp(scalarOf(value), Scalar{0}, Scalar{1}));
    else if (key == "ambienceVolume") audio_.setChannelVolume(AudioChannel::Ambience, std::clamp(scalarOf(value), Scalar{0}, Scalar{1}));
    else if (key == "channel") {
      const Scalar level = std::clamp(scalarOf(value), Scalar{0}, Scalar{1});
      if (channel >= 0 && channel < static_cast<int>(AudioChannel::Count)) audio_.setChannelVolume(static_cast<AudioChannel>(channel), level);
    } else return failPayload("Nieznany parametr audio: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "input") {
    if (key == "threshold") input_.setActionThreshold(jsonText(moduleId, "action", "Jump"), std::clamp(scalarOf(value), Scalar{0}, Scalar{1}));
    else return failPayload("Nieznany parametr wejścia: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "ui") {
    if (key == "referenceWidth") {
      UiScaleSettings settings = ui_.scaleSettings();
      settings.referenceResolution.x = std::max(scalarOf(value), Scalar{1});
      ui_.setScaleSettings(settings);
      ui_.setResolution(ui_.resolution());
    } else if (key == "referenceHeight") {
      UiScaleSettings settings = ui_.scaleSettings();
      settings.referenceResolution.y = std::max(scalarOf(value), Scalar{1});
      ui_.setScaleSettings(settings);
      ui_.setResolution(ui_.resolution());
    } else if (key == "matchWidth") {
      UiScaleSettings settings = ui_.scaleSettings();
      settings.matchWidth = value == "true";
      ui_.setScaleSettings(settings);
      ui_.setResolution(ui_.resolution());
    } else if (key == "matchHeight") {
      UiScaleSettings settings = ui_.scaleSettings();
      settings.matchHeight = value == "true";
      ui_.setScaleSettings(settings);
      ui_.setResolution(ui_.resolution());
    } else if (key == "integerScale") {
      UiScaleSettings settings = ui_.scaleSettings();
      settings.integerScale = value == "true";
      ui_.setScaleSettings(settings);
      ui_.setResolution(ui_.resolution());
    } else if (key == "minimumScale") {
      UiScaleSettings settings = ui_.scaleSettings();
      settings.minimumScale = std::max(scalarOf(value), Scalar{0.05f});
      ui_.setScaleSettings(settings);
      ui_.setResolution(ui_.resolution());
    } else if (key == "maximumScale") {
      UiScaleSettings settings = ui_.scaleSettings();
      settings.maximumScale = std::max(scalarOf(value), Scalar{0.1f});
      ui_.setScaleSettings(settings);
      ui_.setResolution(ui_.resolution());
    } else if (key == "theme") {
      const std::string name = lower(value);
      ui_.setTheme(name == "light" ? UiTheme::light() : (name == "neon" ? UiTheme::neon() : UiTheme::dark()));
      ui_.layout();
    } else return failPayload("Nieznany parametr UI: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "tilemap") {
    if (key == "tileWidth") {
      TilemapSettings settings = tilemap_.settings();
      settings.tileWidth = std::max(scalarOf(value), Scalar{1});
      tilemap_.setSettings(settings);
    } else if (key == "tileHeight") {
      TilemapSettings settings = tilemap_.settings();
      settings.tileHeight = std::max(scalarOf(value), Scalar{1});
      tilemap_.setSettings(settings);
    } else if (key == "yDown") {
      TilemapSettings settings = tilemap_.settings();
      settings.yDown = value == "true";
      tilemap_.setSettings(settings);
    } else if (key == "columns") tilemap_.resize(std::clamp(intOf(value), 1, 1024), tilemap_.height());
    else if (key == "rows") tilemap_.resize(tilemap_.width(), std::clamp(intOf(value), 1, 1024));
    else return failPayload("Nieznany parametr tilemapy: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "animation") {
    if (key == "speed") animator_.setSpeed(std::max(scalarOf(value), Scalar{0}));
    else return failPayload("Nieznany parametr animacji: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "platform") {
    if (key == "target") {
      const int index = indexOfOption(std::vector<std::string>{"Windows", "Linux", "MacOs", "Android", "Ios", "WebAssembly"}, value);
      exporter_.setTarget(static_cast<ExportTarget>(std::max(0, index)));
    } else if (key == "resolutionWidth") resolution_.width = std::clamp(intOf(value), 16, 16384);
    else if (key == "resolutionHeight") resolution_.height = std::clamp(intOf(value), 16, 16384);
    else if (key == "refreshRate") resolution_.refreshRate = std::clamp(intOf(value), 1, 480);
    else if (key == "scaleMode") scaleMode_ = static_cast<ScaleMode>(std::max(0, indexOfOption(kScaleModes, value)));
    else if (key == "fullscreen") fullscreen_ = value == "true";
    else return failPayload("Nieznany parametr platformy: " + key);
    resolutions_.setTarget(resolution_);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "optimization") {
    if (key == "frameBudget") perf_.setFrameBudget(std::max(scalarOf(value), Scalar{0.0001f}));
    else if (key == "targetFps") {
      targetFps_ = std::clamp(intOf(value), 0, 480);
      limiter_.setTargetFps(targetFps_);
    } else if (key == "vsync") {
      vsync_ = value == "true";
      limiter_.setVsync(vsync_);
    } else if (key == "uncapped") limiter_.setUncapped(value == "true");
    else if (key == "windowSamples") perf_.setWindow(static_cast<std::size_t>(std::clamp(intOf(value), 4, 4096)));
    else return failPayload("Nieznany parametr optymalizacji: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  if (moduleId == "network") {
    if (key == "host") {
      NetworkSettings settings = session_.settings();
      settings.address.host = value;
      session_.stop();
      session_.start(settings);
    } else if (key == "port") {
      NetworkSettings settings = session_.settings();
      settings.address.port = static_cast<std::uint16_t>(std::clamp(intOf(value), 0, 65535));
      session_.stop();
      session_.start(settings);
    } else if (key == "tickRate") {
      NetworkSettings settings = session_.settings();
      settings.tickRate = std::clamp(static_cast<double>(scalarOf(value)), 1.0, 240.0);
      session_.stop();
      session_.start(settings);
    } else if (key == "maxPeers") {
      NetworkSettings settings = session_.settings();
      settings.maxPeers = static_cast<std::size_t>(std::clamp(intOf(value), 1, 256));
      session_.stop();
      session_.start(settings);
    } else return failPayload("Nieznany parametr sieci: " + key);
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }

  return failPayload("Moduł nie przyjmuje parametrów: " + moduleId);
}

std::string StudioBridge::applyAction(const std::string& moduleId, const std::string& actionId) {
  if (moduleId.empty() || actionId.empty()) return failPayload("Brak modułu lub akcji");

  if (moduleId == "world") {
    if (actionId == "w.generate") {
      const ProceduralMap map = worldSystems_.procedural().generate();
      logLine("info", "Wygenerowano mapę " + std::to_string(map.width) + "x" + std::to_string(map.height));
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "w.terrain") {
      const Terrain terrain = worldSystems_.terrain().generate();
      logLine("info", "Wygenerowano teren " + std::to_string(terrain.width) + "x" + std::to_string(terrain.height));
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "w.rain") {
      worldSystems_.weather().setWeather(WeatherKind::Rain);
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "w.clear") {
      worldSystems_.weather().setWeather(WeatherKind::Clear);
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "w.shake") {
      worldSystems_.shake().shake(Scalar{8}, Scalar{0.35f});
      logLine("info", "Wstrząs ekranu");
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "w.event") {
      const GlobalEvent event{"demo", "Demo event", 0, 0, 1, true, {}};
      worldSystems_.events().registerEvent(event);
      worldSystems_.events().fire("demo");
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "w.advanceHour") {
      worldSystems_.clock().advanceHours(Scalar{1});
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  if (moduleId == "lighting") {
    if (actionId == "l.addPoint") {
      const std::uint32_t id = lighting_.addLight(Light2D::point(camera_.position, Scalar{240}, Color::rgb(0xffd28a)));
      logLine("info", "Dodano światło punktowe #" + std::to_string(id));
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "l.clear") {
      lighting_.clearLights();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "l.dayNight") {
      lighting_.applyDayNight();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  if (moduleId == "particles") {
    if (actionId == "p.burst") {
      particles_.burst(64);
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "p.restart") {
      particles_.restart();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "p.stop") {
      particles_.stop(true);
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  if (moduleId == "audio") {
    if (actionId == "a.click") {
      audio_.play("ui-click");
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "a.music") {
      audio_.playMusic("music-theme");
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "a.stop") {
      audio_.stopAll();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "a.mute") {
      audio_.toggleMute();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  if (moduleId == "scene") {
    if (actionId == "s.new") {
      return sceneNew("{\"name\":\"NowaScena\"}");
    }
    if (actionId == "s.save") {
      return sceneSave("{\"name\":\"" + activeScene_ + "\"}");
    }
  }

  if (moduleId == "physics") {
    if (actionId == "ph.reset") {
      physicsSystem_.config() = PhysicsConfig{};
      physics_.setGravity(physicsSystem_.config().gravity);
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  if (moduleId == "optimization") {
    if (actionId == "o.reset") {
      perf_.reset();
      frameTime_.reset();
      cpuProfiler_.reset();
      gpuProfiler_.reset();
      memory_.reset();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  if (moduleId == "network") {
    if (actionId == "n.start") {
      NetworkSettings settings = session_.settings();
      settings.server = true;
      session_.start(settings);
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (actionId == "n.stop") {
      session_.stop();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  if (moduleId == "ui") {
    if (actionId == "u.themeDark" || actionId == "u.themeLight" || actionId == "u.themeNeon") {
      ui_.setTheme(actionId == "u.themeLight" ? UiTheme::light() : (actionId == "u.themeNeon" ? UiTheme::neon() : UiTheme::dark()));
      ui_.layout();
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
  }

  return failPayload("Nieznana akcja " + actionId + " dla modułu " + moduleId);
}

std::string StudioBridge::applyTableAction(const std::string& moduleId, const std::string& action, const std::string& rowId,
                                           const std::string& field, const std::string& value) {
  (void)field;
  if (moduleId == "scripting") {
    if (action == "add") {
      const std::string entity = jsonText(rowId, "entity", "Player");
      return scriptRun("{\"language\":\"lua\",\"entity\":\"" + entity + "\"}");
    }
    if (action == "remove") {
      scriptSystem_.destroy(static_cast<std::uint32_t>(uintOf(rowId)));
      return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
    }
    if (action == "edit") {
      const std::uint32_t id = static_cast<std::uint32_t>(uintOf(rowId));
      return "{\"ok\":true,\"script\":" + std::to_string(id) + ",\"source\":" +
             quoted(scriptSystem_.script(id) != nullptr ? scriptSystem_.script(id)->source : std::string{}) + "}";
    }
  }
  if (moduleId == "network" && action == "kick") {
    session_.disconnect(static_cast<PeerId>(uintOf(rowId)));
    return encodeState(moduleId, collectParams(moduleId), collectMetrics(moduleId), collectRows(moduleId), collectNotes(moduleId));
  }
  if (moduleId == "scene") {
    if (action == "load") return sceneLoad("{\"name\":" + quoted(rowId) + "}");
    if (action == "delete") return sceneDelete("{\"name\":" + quoted(rowId) + "}");
  }
  (void)value;
  return failPayload("Nieznana akcja tabeli: " + action);
}

}
