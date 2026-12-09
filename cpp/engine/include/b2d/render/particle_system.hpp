#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class EmissionShape : std::uint8_t { Point = 0, Circle = 1, Ring = 2, Rect = 3, Line = 4, Cone = 5, Edge = 6 };

enum class ParticleBlendMode : std::uint8_t { Alpha = 0, Additive = 1, Multiply = 2 };

enum class ParticlePreset : std::uint8_t { Custom = 0, Smoke = 1, Fire = 2, Rain = 3, Snow = 4, Sparks = 5, Explosion = 6, Magic = 7 };

struct ParticleGradientStop {
  Scalar time = Scalar{0};
  Color color = Color::white();
};

class ParticleGradient {
 public:
  ParticleGradient() = default;
  explicit ParticleGradient(std::vector<ParticleGradientStop> stops);

  void addStop(const ParticleGradientStop& stop);
  void setStops(std::vector<ParticleGradientStop> stops);
  void clear();
  [[nodiscard]] std::size_t stopCount() const noexcept { return stops_.size(); }
  [[nodiscard]] bool empty() const noexcept { return stops_.empty(); }
  [[nodiscard]] const std::vector<ParticleGradientStop>& stops() const noexcept { return stops_; }
  [[nodiscard]] Color sample(Scalar normalizedTime) const;

  [[nodiscard]] static ParticleGradient two(const Color& start, const Color& end);
  [[nodiscard]] static ParticleGradient fire();
  [[nodiscard]] static ParticleGradient smoke();
  [[nodiscard]] static ParticleGradient ice();

 private:
  std::vector<ParticleGradientStop> stops_;
};

struct ParticleSizeCurve {
  std::vector<Vec2> points;

  [[nodiscard]] Scalar sample(Scalar normalizedTime) const;
  [[nodiscard]] bool empty() const noexcept { return points.empty(); }
  void addPoint(Scalar time, Scalar size);
  [[nodiscard]] static ParticleSizeCurve constant(Scalar size);
  [[nodiscard]] static ParticleSizeCurve shrink(Scalar start, Scalar end);
  [[nodiscard]] static ParticleSizeCurve grow(Scalar start, Scalar end);
  [[nodiscard]] static ParticleSizeCurve bulge(Scalar start, Scalar peak, Scalar end);
};

struct ParticleShape {
  EmissionShape shape = EmissionShape::Point;
  Scalar radius = Scalar{0};
  Scalar innerRadius = Scalar{0};
  Vec2 size{};
  Vec2 direction{};
  Scalar coneAngle = Scalar{0.7853982f};
};

struct ParticleSystemSettings {
  int maxParticles = 1024;
  Scalar emissionRate = Scalar{32};
  int burstCount = 0;
  Scalar lifetime = Scalar{1};
  Scalar lifetimeVariance = Scalar{0.2f};
  Scalar startSpeed = Scalar{120};
  Scalar speedVariance = Scalar{40};
  Scalar startAngle = Scalar{-1.5707963f};
  Scalar spread = Scalar{0.5f};
  Scalar gravityX = Scalar{0};
  Scalar gravityY = Scalar{0};
  Scalar drag = Scalar{0};
  Scalar rotationSpeed = Scalar{0};
  Scalar rotationVariance = Scalar{0};
  Scalar startRotation = Scalar{0};
  Scalar angularDrag = Scalar{0};
  bool alignToVelocity = false;
  bool worldSpace = true;
  bool looping = true;
  bool playing = true;
  bool collide = false;
  Scalar restitution = Scalar{0.4f};
  Scalar friction = Scalar{0.3f};
  ParticleBlendMode blend = ParticleBlendMode::Alpha;
  ParticleGradient gradient;
  ParticleSizeCurve sizes;
  ParticleShape emission;
  std::string textureId;
  Vec2 gravityCenter{};
  Scalar attractorStrength = Scalar{0};
  Scalar turbulence = Scalar{0};
  std::uint32_t seed = 0x9e3779b9u;
};

struct ParticleInstance {
  Vec2 position{};
  Vec2 velocity{};
  Vec2 spawnPosition{};
  Vec2 previous{};
  Scalar rotation = Scalar{0};
  Scalar angularVelocity = Scalar{0};
  Scalar age = Scalar{0};
  Scalar lifetime = Scalar{1};
  Scalar size = Scalar{8};
  Color color = Color::white();
  bool alive = false;
  std::uint32_t serial = 0;

  [[nodiscard]] Scalar progress() const noexcept { return lifetime <= Scalar{0.0001f} ? Scalar{1} : clamp01(age / lifetime); }
};

struct ParticleCollisionHit {
  Vec2 position{};
  Vec2 normal{};
  Scalar radius = Scalar{0};
};

using ParticleCollisionTest = std::function<bool(const Vec2& position, Scalar radius, ParticleCollisionHit& hit)>;

struct ParticleRenderCommand {
  Vec2 position{};
  Scalar rotation = Scalar{0};
  Scalar size = Scalar{0};
  Color color = Color::white();
  std::string textureId;
  ParticleBlendMode blend = ParticleBlendMode::Alpha;
};

class ParticleSystem {
 public:
  ParticleSystem() = default;
  explicit ParticleSystem(ParticleSystemSettings settings) { configure(settings); }

  void configure(const ParticleSystemSettings& settings);
  [[nodiscard]] const ParticleSystemSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] ParticleSystemSettings& settings() noexcept { return settings_; }
  void applyPreset(ParticlePreset preset);

  void setPosition(const Vec2& position) noexcept { position_ = position; }
  [[nodiscard]] const Vec2& position() const noexcept { return position_; }
  void setPlaying(bool playing) noexcept { settings_.playing = playing; }
  [[nodiscard]] bool playing() const noexcept { return settings_.playing; }
  void setEmissionRate(Scalar rate);
  [[nodiscard]] Scalar emissionRate() const noexcept { return settings_.emissionRate; }
  void setGravity(const Vec2& gravity) noexcept {
    settings_.gravityX = gravity.x;
    settings_.gravityY = gravity.y;
  }

  void start();
  void stop(bool clear = false);
  void restart();
  void burst(int count);
  void burstAt(int count, const Vec2& position);
  void clearParticles();
  void killAll();

  void update(Scalar deltaTime);
  [[nodiscard]] std::vector<ParticleRenderCommand> commands() const;
  void draw(DrawList& list) const;
  void emit(DrawList& list) const { draw(list); }

  [[nodiscard]] std::size_t aliveCount() const noexcept { return alive_; }
  [[nodiscard]] std::size_t capacity() const noexcept { return particles_.size(); }
  [[nodiscard]] const std::vector<ParticleInstance>& particles() const noexcept { return particles_; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }
  [[nodiscard]] Scalar averageAge() const;
  [[nodiscard]] Aabb bounds() const;

  void setCollisionTest(ParticleCollisionTest test) { collisionTest_ = std::move(test); }
  [[nodiscard]] std::size_t collisionCount() const noexcept { return collisions_; }
  void resetCollisionCount() noexcept { collisions_ = 0; }

  [[nodiscard]] static ParticleSystemSettings smoke();
  [[nodiscard]] static ParticleSystemSettings fire();
  [[nodiscard]] static ParticleSystemSettings rain();
  [[nodiscard]] static ParticleSystemSettings snow();
  [[nodiscard]] static ParticleSystemSettings sparks();
  [[nodiscard]] static ParticleSystemSettings explosion();
  [[nodiscard]] static ParticleSystemSettings magic();

 private:
  void spawn();
  void spawnAt(const Vec2& position, int count);
  void simulate(ParticleInstance& particle, Scalar deltaTime);
  void applyCollision(ParticleInstance& particle);
  [[nodiscard]] Vec2 spawnOffset();
  [[nodiscard]] Scalar random() noexcept;
  [[nodiscard]] Scalar randomRange(Scalar minimum, Scalar maximum);

  ParticleSystemSettings settings_{};
  std::vector<ParticleInstance> particles_;
  Vec2 position_{};
  Scalar accumulator_ = Scalar{0};
  std::size_t alive_ = 0;
  std::size_t collisions_ = 0;
  std::uint32_t randomState_ = 0x9e3779b9u;
  std::uint32_t revision_ = 0;
  std::uint32_t serial_ = 1;
  ParticleCollisionTest collisionTest_;
};

struct TrailSettings {
  Scalar pointLifetime = Scalar{0.35f};
  Scalar minimumDistance = Scalar{2};
  std::size_t maxPoints = 64;
  Scalar startWidth = Scalar{10};
  Scalar endWidth = Scalar{0};
  ParticleGradient gradient;
  bool fadeOut = true;
};

struct TrailPoint {
  Vec2 position{};
  Scalar age = Scalar{0};
  Scalar lifetime = Scalar{1};
};

class TrailEmitter {
 public:
  TrailEmitter() = default;
  explicit TrailEmitter(TrailSettings settings) : settings_(std::move(settings)) {}

  void setSettings(const TrailSettings& settings) { settings_ = settings; }
  [[nodiscard]] const TrailSettings& settings() const noexcept { return settings_; }
  void setTarget(const Vec2* target) noexcept { target_ = target; }
  void setColor(const Color& start, const Color& end);

  void push(const Vec2& position);
  void update(Scalar deltaTime);
  void clear();
  [[nodiscard]] std::size_t pointCount() const noexcept { return points_.size(); }
  [[nodiscard]] const std::vector<TrailPoint>& points() const noexcept { return points_; }
  void draw(DrawList& list) const;

 private:
  TrailSettings settings_{};
  std::vector<TrailPoint> points_;
  const Vec2* target_ = nullptr;
  Vec2 last_{};
  bool hasLast_ = false;
};

struct ParticleChannel {
  std::string name;
  ParticleSystem system;
  Vec2 offset{};
};

class ParticleEngine {
 public:
  ParticleSystem& add(const std::string& name, const ParticleSystemSettings& settings);
  bool remove(const std::string& name);
  [[nodiscard]] bool has(const std::string& name) const;
  [[nodiscard]] ParticleSystem* system(const std::string& name);
  [[nodiscard]] const ParticleSystem* system(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] std::size_t count() const noexcept { return channels_.size(); }

  void setPosition(const std::string& name, const Vec2& position);
  void setPositionAll(const Vec2& position);
  void play(const std::string& name);
  void stop(const std::string& name, bool clear = false);
  void burst(const std::string& name, int count);

  void update(Scalar deltaTime);
  void draw(DrawList& list) const;
  [[nodiscard]] std::size_t aliveCount() const;
  void clear();

 private:
  std::vector<ParticleChannel> channels_;
};

}
