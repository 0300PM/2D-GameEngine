#include "b2d/render/particles.hpp"

#include <cmath>

namespace b2d {

namespace {

Scalar nextRandom(std::uint32_t& state) {
  state ^= state << 13u;
  state ^= state >> 17u;
  state ^= state << 5u;
  return static_cast<Scalar>(state & 0xffffu) / 65535.0f;
}

Scalar signedRandom(std::uint32_t& state) { return nextRandom(state) * Scalar{2} - Scalar{1}; }

}

Color ColorRamp::sample(Scalar t) const {
  if (colors.empty()) return Color::white();
  if (colors.size() == 1) return colors.front();
  const Scalar scaled = clamp01(t) * static_cast<Scalar>(colors.size() - 1);
  const auto index = static_cast<std::size_t>(scaled);
  const std::size_t next = index + 1 < colors.size() ? index + 1 : colors.size() - 1;
  return colors[index].lerped(colors[next], scaled - static_cast<Scalar>(index));
}

void ParticleEmitter::configure(const ParticleEmitterConfig& config) {
  config_ = config;
  particles_.assign(static_cast<std::size_t>(maxOf(config_.maxParticles, 1)), Particle{});
  ++revision_;
}

void ParticleEmitter::setColor(const Color& start, const Color& end) { config_.colors.colors = {start, end}; }

void ParticleEmitter::start() { emitting_ = true; }

void ParticleEmitter::stop() { emitting_ = false; }

void ParticleEmitter::clearParticles() {
  for (auto& particle : particles_) particle.alive = false;
  accumulator_ = Scalar{0};
  ++revision_;
}

void ParticleEmitter::burst(int count) {
  for (int index = 0; index < count; ++index) spawnParticle();
  ++revision_;
}

void ParticleEmitter::spawnParticle() {
  if (particles_.empty()) return;
  Particle* slot = nullptr;
  for (auto& particle : particles_) {
    if (particle.alive) continue;
    slot = &particle;
    break;
  }
  if (slot == nullptr) return;
  const Scalar angle = config_.angle + signedRandom(randomState_) * config_.spread;
  const Scalar speed = maxOf(config_.speed + signedRandom(randomState_) * config_.speedVariance, Scalar{0});
  slot->position = position_;
  if (config_.emissionShape == "circle" && config_.emissionRadius > Scalar{0}) {
    const Scalar radius = nextRandom(randomState_) * config_.emissionRadius;
    const Scalar offset = nextRandom(randomState_) * Scalar{6.2831853f};
    slot->position += Vec2{std::cos(offset), std::sin(offset)} * radius;
  } else if (config_.emissionShape == "rect") {
    slot->position += Vec2{signedRandom(randomState_) * config_.emissionSize.x * Scalar{0.5f},
                           signedRandom(randomState_) * config_.emissionSize.y * Scalar{0.5f}};
  }
  slot->velocity = Vec2::fromAngle(angle) * speed;
  slot->lifetime = maxOf(config_.lifetime + signedRandom(randomState_) * config_.lifetimeVariance, Scalar{0.02f});
  slot->age = Scalar{0};
  slot->startSize = config_.startSize;
  slot->endSize = config_.endSize;
  slot->rotation = nextRandom(randomState_) * Scalar{6.2831853f};
  slot->alive = true;
}

void ParticleEmitter::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  if (emitting_ && config_.emissionRate > Scalar{0}) {
    accumulator_ += config_.emissionRate * deltaTime;
    while (accumulator_ >= Scalar{1}) {
      accumulator_ -= Scalar{1};
      spawnParticle();
    }
  }
  seed_ += deltaTime;
  for (auto& particle : particles_) {
    if (!particle.alive) continue;
    particle.age += deltaTime;
    if (particle.age >= particle.lifetime) {
      particle.alive = false;
      continue;
    }
    particle.velocity += Vec2{config_.gravityX, config_.gravityY} * deltaTime;
    if (config_.drag > Scalar{0}) particle.velocity *= maxOf(Scalar{1} - config_.drag * deltaTime, Scalar{0});
    particle.position += particle.velocity * deltaTime;
    particle.rotation += config_.rotationSpeed * deltaTime;
  }
  ++revision_;
}

void ParticleEmitter::emit(DrawList& list) const {
  for (const auto& particle : particles_) {
    if (!particle.alive) continue;
    const Scalar progress = particle.progress();
    const Scalar size = lerp(particle.startSize, particle.endSize, progress);
    if (size <= epsilon) continue;
    Color tint = config_.colors.empty() ? Color::white() : config_.colors.sample(progress);
    tint = tint.withAlpha(tint.a * (Scalar{1} - progress * progress));
    if (tint.a <= epsilon) continue;
    if (config_.alignToVelocity) {
      DrawCommand& command = list.begin(DrawCommandType::Particle);
      command.particle.position = particle.position;
      command.particle.size = size;
      command.particle.rotation = particle.velocity.angle();
      command.particle.tint = tint;
      command.particle.textureId = config_.textureId;
      continue;
    }
    DrawCommand& command = list.begin(DrawCommandType::Particle);
    command.particle.position = particle.position;
    command.particle.size = size;
    command.particle.rotation = particle.rotation;
    command.particle.tint = tint;
    command.particle.textureId = config_.textureId;
  }
}

std::size_t ParticleEmitter::aliveCount() const noexcept {
  std::size_t total = 0;
  for (const auto& particle : particles_) {
    if (particle.alive) ++total;
  }
  return total;
}

ParticleEmitterConfig ParticleEmitter::fire() {
  ParticleEmitterConfig config;
  config.lifetime = Scalar{0.9f};
  config.lifetimeVariance = Scalar{0.35f};
  config.speed = Scalar{110};
  config.speedVariance = Scalar{45};
  config.angle = Scalar{-1.5707963f};
  config.spread = Scalar{0.55f};
  config.startSize = Scalar{14};
  config.endSize = Scalar{0};
  config.gravityY = Scalar{-140};
  config.emissionRate = Scalar{60};
  config.colors.colors = {Color::rgba(0xffe08a, Scalar{1}), Color::rgba(0xff7a1a, Scalar{0.9f}), Color::rgba(0x3a0d00, Scalar{0})};
  return config;
}

ParticleEmitterConfig ParticleEmitter::smoke() {
  ParticleEmitterConfig config;
  config.lifetime = Scalar{2.4f};
  config.lifetimeVariance = Scalar{0.8f};
  config.speed = Scalar{26};
  config.speedVariance = Scalar{14};
  config.angle = Scalar{-1.5707963f};
  config.spread = Scalar{0.9f};
  config.startSize = Scalar{10};
  config.endSize = Scalar{42};
  config.gravityY = Scalar{-30};
  config.drag = Scalar{0.8f};
  config.emissionRate = Scalar{18};
  config.colors.colors = {Color::rgba(0xb9c2cc, Scalar{0.45f}), Color::rgba(0x5c6670, Scalar{0})};
  return config;
}

ParticleEmitterConfig ParticleEmitter::sparks() {
  ParticleEmitterConfig config;
  config.lifetime = Scalar{0.45f};
  config.lifetimeVariance = Scalar{0.2f};
  config.speed = Scalar{260};
  config.speedVariance = Scalar{120};
  config.angle = Scalar{0};
  config.spread = Scalar{3.1415926f};
  config.startSize = Scalar{4};
  config.endSize = Scalar{0};
  config.gravityY = Scalar{520};
  config.emissionRate = Scalar{140};
  config.alignToVelocity = true;
  config.colors.colors = {Color::rgba(0xffffff, Scalar{1}), Color::rgba(0xffc93c, Scalar{1}), Color::rgba(0xff5a00, Scalar{0})};
  return config;
}

ParticleEmitterConfig ParticleEmitter::magic() {
  ParticleEmitterConfig config;
  config.lifetime = Scalar{1.6f};
  config.lifetimeVariance = Scalar{0.5f};
  config.speed = Scalar{40};
  config.speedVariance = Scalar{24};
  config.angle = Scalar{-1.5707963f};
  config.spread = Scalar{1.2f};
  config.startSize = Scalar{6};
  config.endSize = Scalar{0};
  config.gravityY = Scalar{-60};
  config.rotationSpeed = Scalar{2.5f};
  config.emissionRate = Scalar{42};
  config.emissionShape = "circle";
  config.emissionRadius = Scalar{18};
  config.colors.colors = {Color::rgba(0xa7f0ff, Scalar{1}), Color::rgba(0x7a5cff, Scalar{0.9f}), Color::rgba(0x1b0d3a, Scalar{0})};
  return config;
}

}
