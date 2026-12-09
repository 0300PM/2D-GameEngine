#pragma once

#include "b2d/math/vec.hpp"
#include "b2d/render/render_types.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace b2d {

struct ColorRamp {
  std::vector<Color> colors;

  [[nodiscard]] Color sample(Scalar t) const;
  [[nodiscard]] bool empty() const noexcept { return colors.empty(); }
};

struct ParticleEmitterConfig {
  int maxParticles = 512;
  Scalar emissionRate = Scalar{32};
  int burstCount = 0;
  Scalar lifetime = Scalar{1};
  Scalar lifetimeVariance = Scalar{0.2f};
  Scalar speed = Scalar{120};
  Scalar speedVariance = Scalar{40};
  Scalar angle = Scalar{-1.5707963f};
  Scalar spread = Scalar{0.5f};
  Scalar startSize = Scalar{8};
  Scalar endSize = Scalar{0};
  Scalar gravityX = Scalar{0};
  Scalar gravityY = Scalar{0};
  Scalar drag = Scalar{0};
  Scalar rotationSpeed = Scalar{0};
  bool alignToVelocity = false;
  bool looping = true;
  ColorRamp colors;
  std::string textureId;
  std::string emissionShape = "point";
  Scalar emissionRadius = Scalar{0};
  Vec2 emissionSize{};
};

struct Particle {
  Vec2 position{};
  Vec2 velocity{};
  Scalar rotation = Scalar{0};
  Scalar age = Scalar{0};
  Scalar lifetime = Scalar{1};
  Scalar startSize = Scalar{8};
  Scalar endSize = Scalar{0};
  bool alive = false;

  [[nodiscard]] Scalar progress() const noexcept { return lifetime <= epsilon ? Scalar{1} : clamp01(age / lifetime); }
};

class ParticleEmitter {
 public:
  ParticleEmitter() = default;
  explicit ParticleEmitter(ParticleEmitterConfig config) : config_(std::move(config)) {}

  void configure(const ParticleEmitterConfig& config);
  [[nodiscard]] const ParticleEmitterConfig& config() const noexcept { return config_; }
  [[nodiscard]] ParticleEmitterConfig& config() noexcept { return config_; }

  void setPosition(const Vec2& position) noexcept { position_ = position; }
  [[nodiscard]] const Vec2& position() const noexcept { return position_; }

  void setEmissionRate(Scalar rate) noexcept { config_.emissionRate = maxOf(rate, Scalar{0}); }
  void setLifetime(Scalar lifetime) noexcept { config_.lifetime = maxOf(lifetime, Scalar{0.01f}); }
  void setSpeed(Scalar speed) noexcept { config_.speed = speed; }
  void setColor(const Color& start, const Color& end);
  void setTexture(const std::string& id) { config_.textureId = id; }

  void start();
  void stop();
  void burst(int count);
  void clearParticles();
  [[nodiscard]] bool emitting() const noexcept { return emitting_; }

  void update(Scalar deltaTime);
  void emit(DrawList& list) const;

  [[nodiscard]] std::size_t aliveCount() const noexcept;
  [[nodiscard]] const std::vector<Particle>& particles() const noexcept { return particles_; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }

  [[nodiscard]] static ParticleEmitterConfig fire();
  [[nodiscard]] static ParticleEmitterConfig smoke();
  [[nodiscard]] static ParticleEmitterConfig sparks();
  [[nodiscard]] static ParticleEmitterConfig magic();

 private:
  void spawnParticle();

  ParticleEmitterConfig config_{};
  std::vector<Particle> particles_;
  Vec2 position_{};
  Scalar accumulator_ = Scalar{0};
  Scalar seed_ = Scalar{0};
  bool emitting_ = true;
  std::uint32_t revision_ = 0;
  std::uint32_t randomState_ = 0x9e3779b9u;
};

}
