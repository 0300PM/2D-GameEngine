#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/lighting.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct ShadowSettings {
  bool enabled = true;
  int rayCount = 48;
  Scalar length = Scalar{600};
  Scalar softness = Scalar{0};
  int softSamples = 4;
  Scalar opacity = Scalar{0.72f};
  Color color{0.0f, 0.0f, 0.0f, 1.0f};
  bool occludeStatic = true;
  bool occludeDynamic = true;
};

struct LightCone {
  Scalar innerAngle = Scalar{0.35f};
  Scalar outerAngle = Scalar{0.9f};
  Scalar falloff = Scalar{0.35f};

  [[nodiscard]] Scalar factor(Scalar angleOffset) const;
};

struct Light2D {
  std::uint32_t id = 0;
  std::string name;
  LightType type = LightType::Point;
  LightFalloff falloff = LightFalloff::Smooth;
  Vec2 position{};
  Vec2 direction{0, 1};
  Scalar radius = Scalar{256};
  Color color = Color::white();
  Scalar intensity = Scalar{1};
  Scalar falloffPower = Scalar{2};
  LightCone cone{};
  int layerMask = 0x7fffffff;
  bool enabled = true;
  bool castsShadows = true;
  bool flicker = false;
  Scalar flickerAmount = Scalar{0.15f};
  Scalar flickerSpeed = Scalar{12};
  Scalar flickerPhase = Scalar{0};
  Scalar currentIntensity = Scalar{1};
  Vec2 velocity{};
  bool followVelocity = false;
  Scalar velocityLag = Scalar{0.15f};

  [[nodiscard]] static Light2D point(const Vec2& position, Scalar radius, const Color& color, Scalar intensity = Scalar{1});
  [[nodiscard]] static Light2D directional(const Vec2& direction, const Color& color, Scalar intensity = Scalar{1});
  [[nodiscard]] static Light2D spot(const Vec2& position, const Vec2& direction, Scalar radius, const Color& color,
                                    Scalar intensity = Scalar{1});
  [[nodiscard]] static Light2D ambient(const Color& color, Scalar intensity = Scalar{1});
  [[nodiscard]] static Light2D torch(const Vec2& position);
  [[nodiscard]] static Light2D campfire(const Vec2& position);
  [[nodiscard]] static Light2D lamp(const Vec2& position);
};

struct Occluder2D {
  std::uint32_t id = 0;
  std::string name;
  std::vector<Vec2> vertices;
  bool closed = true;
  bool enabled = true;
  bool dynamic = false;

  [[nodiscard]] static Occluder2D box(const Vec2& center, const Vec2& size, const std::string& name = "");
  [[nodiscard]] static Occluder2D rect(const Rect& area, const std::string& name = "");
  [[nodiscard]] static Occluder2D polygon(std::vector<Vec2> vertices, const std::string& name = "");
  [[nodiscard]] std::vector<std::pair<Vec2, Vec2>> edges() const;
  [[nodiscard]] Aabb bounds() const;
};

struct ShadowPolygon {
  std::uint32_t lightId = 0;
  std::vector<Vec2> vertices;
  Scalar opacity = Scalar{0.7f};
  Color color{0.0f, 0.0f, 0.0f, 1.0f};
};

struct ShadowCaster {
  Vec2 position{};
  std::vector<Vec2> vertices;
};

struct LightingSettings {
  Color ambient{Color::rgb(0x101318)};
  Scalar ambientIntensity = Scalar{1};
  Scalar darkness = Scalar{0.85f};
  bool enabled = true;
  bool halfResolution = false;
  bool softShadows = false;
  int shadowRayCount = 48;
  Scalar shadowLength = Scalar{600};
  Scalar lightmapScale = Scalar{1};
};

struct DayNightCycle {
  double timeOfDay = 12.0;
  double dayLength = 600.0;
  bool running = true;
  double speed = 1.0;
  Color dawnColor = Color{0.90f, 0.62f, 0.45f, 1.0f};
  Color noonColor = Color{1.0f, 0.98f, 0.92f, 1.0f};
  Color duskColor = Color{0.95f, 0.55f, 0.35f, 1.0f};
  Color nightColor = Color{0.10f, 0.14f, 0.30f, 1.0f};
  Scalar dawnIntensity = Scalar{0.55f};
  Scalar noonIntensity = Scalar{1};
  Scalar duskIntensity = Scalar{0.5f};
  Scalar nightIntensity = Scalar{0.12f};

  void update(double deltaTime);
  void setTimeOfDay(double hour);
  [[nodiscard]] double normalizedTime() const;
  [[nodiscard]] bool isNight() const;
  [[nodiscard]] bool isDay() const;
  [[nodiscard]] Color color() const;
  [[nodiscard]] Scalar intensity() const;
  [[nodiscard]] Vec2 sunDirection() const;
  [[nodiscard]] Color ambientColor() const;
  [[nodiscard]] std::string phaseName() const;
};

struct NormalMapSettings {
  std::string textureId;
  Scalar strength = Scalar{1};
  bool flipY = true;
};

struct LightingStats {
  std::size_t lights = 0;
  std::size_t activeLights = 0;
  std::size_t occluders = 0;
  std::size_t shadowPolygons = 0;
  std::size_t shadowVertices = 0;
  double bakeMs = 0.0;
};

class Lighting2D {
 public:
  Lighting2D() = default;

  void configure(const LightingSettings& settings) { settings_ = settings; }
  [[nodiscard]] const LightingSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] LightingSettings& settings() noexcept { return settings_; }
  void setAmbient(const Color& color, Scalar intensity);
  [[nodiscard]] Color ambient() const noexcept { return settings_.ambient; }
  void setEnabled(bool enabled) noexcept { settings_.enabled = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return settings_.enabled; }

  std::uint32_t addLight(const Light2D& light);
  bool removeLight(std::uint32_t id);
  void clearLights();
  [[nodiscard]] Light2D* light(std::uint32_t id);
  [[nodiscard]] const Light2D* light(std::uint32_t id) const;
  [[nodiscard]] std::size_t lightCount() const noexcept { return lightOrder_.size(); }
  [[nodiscard]] std::vector<std::uint32_t> lightIds() const { return lightOrder_; }
  void setLightPosition(std::uint32_t id, const Vec2& position);
  void setLightIntensity(std::uint32_t id, Scalar intensity);
  void setLightColor(std::uint32_t id, const Color& color);
  void setLightRadius(std::uint32_t id, Scalar radius);
  void setLightEnabled(std::uint32_t id, bool enabled);

  std::uint32_t addOccluder(const Occluder2D& occluder);
  bool removeOccluder(std::uint32_t id);
  void clearOccluders();
  [[nodiscard]] Occluder2D* occluder(std::uint32_t id);
  [[nodiscard]] std::size_t occluderCount() const noexcept { return occluderOrder_.size(); }
  void setOccluderVertices(std::uint32_t id, const std::vector<Vec2>& vertices);

  void addCaster(const ShadowCaster& caster);
  void clearCasters();
  [[nodiscard]] std::size_t casterCount() const noexcept { return casters_.size(); }

  void setDayNight(const DayNightCycle& cycle) { cycle_ = cycle; }
  [[nodiscard]] DayNightCycle& dayNight() noexcept { return cycle_; }
  [[nodiscard]] const DayNightCycle& dayNight() const noexcept { return cycle_; }
  void applyDayNight();

  void setViewport(const Aabb& bounds);
  [[nodiscard]] const Aabb& viewport() const noexcept { return viewport_; }

  void update(double deltaTime);
  [[nodiscard]] Scalar lightAt(const Vec2& point, int layer = 0) const;
  [[nodiscard]] Color colorAt(const Vec2& point, int layer = 0) const;
  [[nodiscard]] bool visible(const Vec2& from, const Vec2& to) const;
  [[nodiscard]] std::vector<ShadowPolygon> buildShadows() const;
  [[nodiscard]] std::vector<Vec2> shadowFor(const Light2D& light) const;

  void draw(DrawList& list) const;
  void drawShadows(DrawList& list) const;
  void drawDebug(DrawList& list) const;
  void submit(DrawList& list, const Aabb& view) const;

  [[nodiscard]] const LightingStats& stats() const noexcept { return stats_; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }

  void setNormalMap(const std::string& lightId, const NormalMapSettings& settings);
  void clearNormalMaps();

 private:
  [[nodiscard]] Scalar attenuation(const Light2D& light, const Vec2& point) const;
  [[nodiscard]] Scalar shadowFactor(const Light2D& light, const Vec2& point) const;
  [[nodiscard]] bool segmentBlocked(const Vec2& from, const Vec2& to) const;
  [[nodiscard]] Scalar effectiveIntensity(const Light2D& light) const;
  void refreshDayNight();

  LightingSettings settings_{};
  DayNightCycle cycle_{};
  std::unordered_map<std::uint32_t, Light2D> lights_;
  std::vector<std::uint32_t> lightOrder_;
  std::unordered_map<std::uint32_t, Occluder2D> occluders_;
  std::vector<std::uint32_t> occluderOrder_;
  std::vector<ShadowCaster> casters_;
  std::unordered_map<std::string, NormalMapSettings> normalMaps_;
  Aabb viewport_{};
  LightingStats stats_{};
  std::uint32_t nextId_ = 1;
  std::uint32_t revision_ = 0;
};

}
