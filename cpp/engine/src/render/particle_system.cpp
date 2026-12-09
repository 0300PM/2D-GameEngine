#include "b2d/render/particle_system.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

ParticleGradient::ParticleGradient(std::vector<ParticleGradientStop> stops) : stops_(std::move(stops)) {
  std::sort(stops_.begin(), stops_.end(), [](const ParticleGradientStop& left, const ParticleGradientStop& right) { return left.time < right.time; });
}

void ParticleGradient::addStop(const ParticleGradientStop& stop) {
  stops_.push_back(stop);
  std::sort(stops_.begin(), stops_.end(), [](const ParticleGradientStop& left, const ParticleGradientStop& right) { return left.time < right.time; });
}

void ParticleGradient::setStops(std::vector<ParticleGradientStop> stops) {
  stops_ = std::move(stops);
  std::sort(stops_.begin(), stops_.end(), [](const ParticleGradientStop& left, const ParticleGradientStop& right) { return left.time < right.time; });
}

void ParticleGradient::clear() { stops_.clear(); }

Color ParticleGradient::sample(Scalar normalizedTime) const {
  if (stops_.empty()) return Color::white();
  if (stops_.size() == 1) return stops_.front().color;
  if (normalizedTime <= stops_.front().time) return stops_.front().color;
  if (normalizedTime >= stops_.back().time) return stops_.back().color;
  std::size_t index = 0;
  while (index + 1 < stops_.size() && stops_[index + 1].time <= normalizedTime) ++index;
  const ParticleGradientStop& from = stops_[index];
  const ParticleGradientStop& to = stops_[index + 1];
  const Scalar span = to.time - from.time;
  const Scalar t = span <= Scalar{0} ? Scalar{0} : (normalizedTime - from.time) / span;
  return Color{from.color.r + (to.color.r - from.color.r) * t, from.color.g + (to.color.g - from.color.g) * t,
               from.color.b + (to.color.b - from.color.b) * t, from.color.a + (to.color.a - from.color.a) * t};
}

ParticleGradient ParticleGradient::two(const Color& start, const Color& end) {
  return ParticleGradient({ParticleGradientStop{0.0f, start}, ParticleGradientStop{1.0f, end}});
}

ParticleGradient ParticleGradient::fire() {
  return ParticleGradient({ParticleGradientStop{0.0f, Color::rgb(0xffffff)}, ParticleGradientStop{0.25f, Color::rgb(0xffd45e)},
                           ParticleGradientStop{0.6f, Color::rgb(0xff6a1a)}, ParticleGradientStop{1.0f, Color{0.6f, 0.1f, 0.0f, 0.0f}}});
}

ParticleGradient ParticleGradient::smoke() {
  return ParticleGradient({ParticleGradientStop{0.0f, Color{0.6f, 0.6f, 0.65f, 0.5f}},
                           ParticleGradientStop{0.5f, Color{0.4f, 0.4f, 0.45f, 0.35f}}, ParticleGradientStop{1.0f, Color{0.2f, 0.2f, 0.22f, 0.0f}}});
}

ParticleGradient ParticleGradient::ice() {
  return ParticleGradient({ParticleGradientStop{0.0f, Color::rgb(0xffffff)}, ParticleGradientStop{0.5f, Color::rgb(0x9fe0ff)},
                           ParticleGradientStop{1.0f, Color{0.2f, 0.4f, 0.8f, 0.0f}}});
}

Scalar ParticleSizeCurve::sample(Scalar normalizedTime) const {
  if (points.empty()) return Scalar{0};
  if (points.size() == 1) return points.front().y;
  if (normalizedTime <= points.front().x) return points.front().y;
  if (normalizedTime >= points.back().x) return points.back().y;
  std::size_t index = 0;
  while (index + 1 < points.size() && points[index + 1].x <= normalizedTime) ++index;
  const Vec2& from = points[index];
  const Vec2& to = points[index + 1];
  const Scalar span = to.x - from.x;
  const Scalar t = span <= Scalar{0} ? Scalar{0} : (normalizedTime - from.x) / span;
  return from.y + (to.y - from.y) * t;
}

void ParticleSizeCurve::addPoint(Scalar time, Scalar size) {
  points.push_back(Vec2{time, size});
  std::sort(points.begin(), points.end(), [](const Vec2& left, const Vec2& right) { return left.x < right.x; });
}

ParticleSizeCurve ParticleSizeCurve::constant(Scalar size) { return ParticleSizeCurve({{0.0f, size}, {1.0f, size}}); }

ParticleSizeCurve ParticleSizeCurve::shrink(Scalar start, Scalar end) { return ParticleSizeCurve({{0.0f, start}, {1.0f, end}}); }

ParticleSizeCurve ParticleSizeCurve::grow(Scalar start, Scalar end) { return ParticleSizeCurve({{0.0f, start}, {1.0f, end}}); }

ParticleSizeCurve ParticleSizeCurve::bulge(Scalar start, Scalar peak, Scalar end) {
  return ParticleSizeCurve({{0.0f, start}, {0.4f, peak}, {1.0f, end}});
}

void ParticleSystem::configure(const ParticleSystemSettings& settings) {
  settings_ = settings;
  particles_.assign(static_cast<std::size_t>(settings.maxParticles > 0 ? settings.maxParticles : 1), ParticleInstance{});
  randomState_ = settings.seed;
  alive_ = 0;
  accumulator_ = Scalar{0};
  ++revision_;
}

void ParticleSystem::applyPreset(ParticlePreset preset) {
  switch (preset) {
    case ParticlePreset::Smoke: configure(smoke()); break;
    case ParticlePreset::Fire: configure(fire()); break;
    case ParticlePreset::Rain: configure(rain()); break;
    case ParticlePreset::Snow: configure(snow()); break;
    case ParticlePreset::Sparks: configure(sparks()); break;
    case ParticlePreset::Explosion: configure(explosion()); break;
    case ParticlePreset::Magic: configure(magic()); break;
    default: break;
  }
}

void ParticleSystem::setEmissionRate(Scalar rate) { settings_.emissionRate = rate < Scalar{0} ? Scalar{0} : rate; }

void ParticleSystem::start() {
  settings_.playing = true;
  settings_.looping = true;
}

void ParticleSystem::stop(bool clear) {
  settings_.playing = false;
  if (clear) clearParticles();
}

void ParticleSystem::restart() {
  clearParticles();
  settings_.playing = true;
  accumulator_ = Scalar{0};
}

void ParticleSystem::burst(int count) { burstAt(count, position_); }

void ParticleSystem::burstAt(int count, const Vec2& position) {
  const Vec2 previous = position_;
  position_ = position;
  spawnAt(position, count);
  position_ = previous;
}

void ParticleSystem::clearParticles() {
  for (ParticleInstance& particle : particles_) particle = ParticleInstance{};
  alive_ = 0;
  ++revision_;
}

void ParticleSystem::killAll() { clearParticles(); }

void ParticleSystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  if (settings_.playing && settings_.looping) {
    accumulator_ += settings_.emissionRate * deltaTime;
    while (accumulator_ >= Scalar{1}) {
      accumulator_ -= Scalar{1};
      spawn();
    }
  }
  alive_ = 0;
  for (ParticleInstance& particle : particles_) {
    if (!particle.alive) continue;
    particle.age += deltaTime;
    if (particle.age >= particle.lifetime) {
      particle.alive = false;
      continue;
    }
    simulate(particle, deltaTime);
    const Scalar t = particle.progress();
    particle.size = settings_.sizes.empty() ? Scalar{0} : settings_.sizes.sample(t);
    particle.color = settings_.gradient.empty() ? Color::white() : settings_.gradient.sample(t);
    if (settings_.collide) applyCollision(particle);
    ++alive_;
  }
  ++revision_;
}

std::vector<ParticleRenderCommand> ParticleSystem::commands() const {
  std::vector<ParticleRenderCommand> result;
  result.reserve(alive_);
  for (const ParticleInstance& particle : particles_) {
    if (!particle.alive) continue;
    ParticleRenderCommand command;
    command.position = particle.position;
    command.rotation = particle.rotation;
    command.size = particle.size;
    command.color = particle.color;
    command.textureId = settings_.textureId;
    command.blend = settings_.blend;
    result.push_back(command);
  }
  return result;
}

void ParticleSystem::draw(DrawList& list) const {
  for (const ParticleInstance& particle : particles_) {
    if (!particle.alive) continue;
    const Scalar half = particle.size * Scalar{0.5f};
    if (half <= Scalar{0}) continue;
    if (!settings_.textureId.empty()) {
      Transform transform;
      transform.position = particle.position;
      transform.rotation = particle.rotation;
      transform.scale = Vec2{particle.size, particle.size};
      list.sprite(settings_.textureId, transform, Rect{-0.5f, -0.5f, 1.0f, 1.0f}, particle.color);
    } else {
      list.circle(particle.position, half, particle.color);
    }
  }
}

Scalar ParticleSystem::averageAge() const {
  if (alive_ == 0) return Scalar{0};
  Scalar total = Scalar{0};
  for (const ParticleInstance& particle : particles_) {
    if (particle.alive) total += particle.progress();
  }
  return total / static_cast<Scalar>(alive_);
}

Aabb ParticleSystem::bounds() const {
  bool any = false;
  Aabb box{};
  for (const ParticleInstance& particle : particles_) {
    if (!particle.alive) continue;
    const Scalar half = particle.size * Scalar{0.5f};
    const Aabb current = Aabb::fromCenterSize(particle.position, Vec2{half * Scalar{2}, half * Scalar{2}});
    box = any ? box.merged(current) : current;
    any = true;
  }
  return any ? box : Aabb::fromCenterSize(position_, Vec2{});
}

void ParticleSystem::spawn() { spawnAt(position_, 1); }

void ParticleSystem::spawnAt(const Vec2& origin, int count) {
  if (count <= 0) return;
  for (int index = 0; index < count; ++index) {
    ParticleInstance* slot = nullptr;
    for (ParticleInstance& particle : particles_) {
      if (!particle.alive) {
        slot = &particle;
        break;
      }
    }
    if (slot == nullptr) return;
    const Vec2 offset = spawnOffset();
    const Vec2 spawnPosition{origin.x + offset.x, origin.y + offset.y};
    const Scalar angle = settings_.startAngle + randomRange(-settings_.spread, settings_.spread);
    const Scalar speed = settings_.startSpeed + randomRange(-settings_.speedVariance, settings_.speedVariance);
    ParticleInstance particle;
    particle.position = spawnPosition;
    particle.spawnPosition = spawnPosition;
    particle.previous = spawnPosition;
    particle.velocity = Vec2{std::cos(angle) * speed, std::sin(angle) * speed};
    particle.rotation = settings_.startRotation + randomRange(Scalar{0}, Scalar{6.2831853f});
    particle.angularVelocity = settings_.rotationSpeed + randomRange(-settings_.rotationVariance, settings_.rotationVariance);
    particle.lifetime = settings_.lifetime + randomRange(-settings_.lifetimeVariance, settings_.lifetimeVariance);
    if (particle.lifetime <= Scalar{0.01f}) particle.lifetime = Scalar{0.01f};
    particle.size = settings_.sizes.empty() ? Scalar{8} : settings_.sizes.sample(Scalar{0});
    particle.color = settings_.gradient.empty() ? Color::white() : settings_.gradient.sample(Scalar{0});
    particle.alive = true;
    particle.serial = serial_++;
    *slot = particle;
    ++alive_;
  }
  ++revision_;
}

void ParticleSystem::simulate(ParticleInstance& particle, Scalar deltaTime) {
  particle.previous = particle.position;
  Vec2 acceleration{settings_.gravityX, settings_.gravityY};
  if (settings_.attractorStrength != Scalar{0}) {
    const Vec2 toCenter = settings_.gravityCenter - particle.position;
    const Scalar distance = toCenter.length();
    if (distance > Scalar{0.001f}) {
      const Vec2 direction = toCenter * (Scalar{1} / distance);
      acceleration = acceleration + direction * settings_.attractorStrength;
    }
  }
  if (settings_.turbulence != Scalar{0}) {
    const Scalar noiseX = std::sin(particle.position.y * Scalar{0.05f} + particle.age * Scalar{3.1f});
    const Scalar noiseY = std::cos(particle.position.x * Scalar{0.05f} + particle.age * Scalar{2.7f});
    acceleration = acceleration + Vec2{noiseX, noiseY} * settings_.turbulence;
  }
  particle.velocity = particle.velocity + acceleration * deltaTime;
  if (settings_.drag > Scalar{0}) {
    const Scalar damping = Scalar{1} / (Scalar{1} + settings_.drag * deltaTime);
    particle.velocity = particle.velocity * damping;
  }
  particle.position = particle.position + particle.velocity * deltaTime;
  if (settings_.angularDrag > Scalar{0}) particle.angularVelocity *= Scalar{1} / (Scalar{1} + settings_.angularDrag * deltaTime);
  particle.rotation += particle.angularVelocity * deltaTime;
  if (settings_.alignToVelocity) {
    const Scalar speed = particle.velocity.length();
    if (speed > Scalar{0.001f}) particle.rotation = std::atan2(particle.velocity.y, particle.velocity.x);
  }
}

void ParticleSystem::applyCollision(ParticleInstance& particle) {
  if (!collisionTest_) return;
  ParticleCollisionHit hit;
  if (!collisionTest_(particle.position, particle.size * Scalar{0.5f}, hit)) return;
  ++collisions_;
  particle.position = hit.position;
  const Scalar normalLength = hit.normal.length();
  const Vec2 normal = normalLength > Scalar{0.0001f} ? hit.normal * (Scalar{1} / normalLength) : Vec2{0.0f, -1.0f};
  const Scalar dot = particle.velocity.dot(normal);
  if (dot < Scalar{0}) {
    const Vec2 normalPart = normal * dot;
    const Vec2 tangentPart = particle.velocity - normalPart;
    particle.velocity = tangentPart * (Scalar{1} - settings_.friction) - normalPart * settings_.restitution;
  }
  particle.angularVelocity *= Scalar{0.8f};
}

Vec2 ParticleSystem::spawnOffset() {
  const ParticleShape& shape = settings_.emission;
  switch (shape.shape) {
    case EmissionShape::Circle: {
      const Scalar angle = randomRange(Scalar{0}, Scalar{6.2831853f});
      const Scalar radius = shape.radius * std::sqrt(random());
      return Vec2{std::cos(angle) * radius, std::sin(angle) * radius};
    }
    case EmissionShape::Ring: {
      const Scalar angle = randomRange(Scalar{0}, Scalar{6.2831853f});
      const Scalar radius = shape.innerRadius + (shape.radius - shape.innerRadius) * random();
      return Vec2{std::cos(angle) * radius, std::sin(angle) * radius};
    }
    case EmissionShape::Rect:
      return Vec2{randomRange(-shape.size.x * Scalar{0.5f}, shape.size.x * Scalar{0.5f}),
                  randomRange(-shape.size.y * Scalar{0.5f}, shape.size.y * Scalar{0.5f})};
    case EmissionShape::Line: {
      const Scalar t = randomRange(Scalar{-0.5f}, Scalar{0.5f});
      return Vec2{shape.direction.x * shape.size.x * t, shape.direction.y * shape.size.x * t};
    }
    case EmissionShape::Cone: {
      const Scalar angle = std::atan2(shape.direction.y, shape.direction.x) + randomRange(-shape.coneAngle, shape.coneAngle);
      const Scalar radius = shape.radius * random();
      return Vec2{std::cos(angle) * radius, std::sin(angle) * radius};
    }
    case EmissionShape::Edge: {
      const Scalar t = random();
      return Vec2{shape.direction.x * shape.size.x * t, shape.direction.y * shape.size.y * t};
    }
    default: return Vec2{};
  }
}

Scalar ParticleSystem::random() noexcept {
  randomState_ = randomState_ * 1664525u + 1013904223u;
  return static_cast<Scalar>((randomState_ >> 8) & 0x00ffffffu) / static_cast<Scalar>(0x01000000u);
}

Scalar ParticleSystem::randomRange(Scalar minimum, Scalar maximum) { return minimum + (maximum - minimum) * random(); }

ParticleSystemSettings ParticleSystem::smoke() {
  ParticleSystemSettings settings;
  settings.maxParticles = 256;
  settings.emissionRate = 24;
  settings.lifetime = 2.4f;
  settings.lifetimeVariance = 0.8f;
  settings.startSpeed = 32;
  settings.speedVariance = 16;
  settings.startAngle = -1.5707963f;
  settings.spread = 0.45f;
  settings.gravityY = -8;
  settings.drag = 0.6f;
  settings.rotationSpeed = 0.6f;
  settings.rotationVariance = 0.4f;
  settings.gradient = ParticleGradient::smoke();
  settings.sizes = ParticleSizeCurve::grow(14, 56);
  settings.emission.shape = EmissionShape::Circle;
  settings.emission.radius = 6;
  settings.blend = ParticleBlendMode::Alpha;
  return settings;
}

ParticleSystemSettings ParticleSystem::fire() {
  ParticleSystemSettings settings;
  settings.maxParticles = 320;
  settings.emissionRate = 90;
  settings.lifetime = 0.85f;
  settings.lifetimeVariance = 0.25f;
  settings.startSpeed = 110;
  settings.speedVariance = 45;
  settings.startAngle = -1.5707963f;
  settings.spread = 0.35f;
  settings.gravityY = -60;
  settings.drag = 1.2f;
  settings.gradient = ParticleGradient::fire();
  settings.sizes = ParticleSizeCurve::bulge(18, 22, 2);
  settings.emission.shape = EmissionShape::Circle;
  settings.emission.radius = 10;
  settings.blend = ParticleBlendMode::Additive;
  return settings;
}

ParticleSystemSettings ParticleSystem::rain() {
  ParticleSystemSettings settings;
  settings.maxParticles = 1200;
  settings.emissionRate = 320;
  settings.lifetime = 1.2f;
  settings.lifetimeVariance = 0.2f;
  settings.startSpeed = 620;
  settings.speedVariance = 60;
  settings.startAngle = 1.5707963f;
  settings.spread = 0.04f;
  settings.gravityY = 420;
  settings.alignToVelocity = true;
  settings.gradient = ParticleGradient::two(Color{0.65f, 0.8f, 1.0f, 0.7f}, Color{0.5f, 0.7f, 1.0f, 0.2f});
  settings.sizes = ParticleSizeCurve::constant(2.5f);
  settings.emission.shape = EmissionShape::Rect;
  settings.emission.size = Vec2{1280, 4};
  settings.blend = ParticleBlendMode::Alpha;
  return settings;
}

ParticleSystemSettings ParticleSystem::snow() {
  ParticleSystemSettings settings;
  settings.maxParticles = 800;
  settings.emissionRate = 90;
  settings.lifetime = 5.5f;
  settings.lifetimeVariance = 1.5f;
  settings.startSpeed = 42;
  settings.speedVariance = 18;
  settings.startAngle = 1.5707963f;
  settings.spread = 0.5f;
  settings.gravityY = 26;
  settings.drag = 0.4f;
  settings.turbulence = 12;
  settings.rotationSpeed = 0.8f;
  settings.gradient = ParticleGradient::two(Color{1.0f, 1.0f, 1.0f, 0.95f}, Color{0.9f, 0.95f, 1.0f, 0.35f});
  settings.sizes = ParticleSizeCurve::shrink(6, 3);
  settings.emission.shape = EmissionShape::Rect;
  settings.emission.size = Vec2{1280, 4};
  settings.blend = ParticleBlendMode::Alpha;
  return settings;
}

ParticleSystemSettings ParticleSystem::sparks() {
  ParticleSystemSettings settings;
  settings.maxParticles = 400;
  settings.emissionRate = 120;
  settings.lifetime = 0.5f;
  settings.lifetimeVariance = 0.2f;
  settings.startSpeed = 260;
  settings.speedVariance = 120;
  settings.startAngle = -1.5707963f;
  settings.spread = 1.2f;
  settings.gravityY = 320;
  settings.drag = 0.3f;
  settings.alignToVelocity = true;
  settings.gradient = ParticleGradient::two(Color::rgb(0xfff3b0), Color{1.0f, 0.5f, 0.1f, 0.0f});
  settings.sizes = ParticleSizeCurve::shrink(4, 0.5f);
  settings.blend = ParticleBlendMode::Additive;
  return settings;
}

ParticleSystemSettings ParticleSystem::explosion() {
  ParticleSystemSettings settings;
  settings.maxParticles = 600;
  settings.emissionRate = 0;
  settings.burstCount = 180;
  settings.lifetime = 0.9f;
  settings.lifetimeVariance = 0.35f;
  settings.startSpeed = 420;
  settings.speedVariance = 180;
  settings.startAngle = 0;
  settings.spread = 3.1415927f;
  settings.gravityY = 180;
  settings.drag = 1.6f;
  settings.rotationSpeed = 4;
  settings.rotationVariance = 3;
  settings.gradient = ParticleGradient({ParticleGradientStop{0.0f, Color::rgb(0xffffff)}, ParticleGradientStop{0.2f, Color::rgb(0xffd45e)},
                                        ParticleGradientStop{0.55f, Color::rgb(0xff5a14)},
                                        ParticleGradientStop{1.0f, Color{0.3f, 0.1f, 0.0f, 0.0f}}});
  settings.sizes = ParticleSizeCurve::shrink(22, 2);
  settings.emission.shape = EmissionShape::Circle;
  settings.emission.radius = 4;
  settings.blend = ParticleBlendMode::Additive;
  return settings;
}

ParticleSystemSettings ParticleSystem::magic() {
  ParticleSystemSettings settings;
  settings.maxParticles = 320;
  settings.emissionRate = 40;
  settings.lifetime = 1.8f;
  settings.lifetimeVariance = 0.6f;
  settings.startSpeed = 60;
  settings.speedVariance = 30;
  settings.startAngle = -1.5707963f;
  settings.spread = 3.1415927f;
  settings.drag = 0.8f;
  settings.turbulence = 40;
  settings.attractorStrength = 90;
  settings.gradient = ParticleGradient::ice();
  settings.sizes = ParticleSizeCurve::bulge(2, 9, 1);
  settings.emission.shape = EmissionShape::Ring;
  settings.emission.radius = 64;
  settings.emission.innerRadius = 32;
  settings.blend = ParticleBlendMode::Additive;
  return settings;
}

void TrailEmitter::setColor(const Color& start, const Color& end) { settings_.gradient = ParticleGradient::two(start, end); }

void TrailEmitter::push(const Vec2& position) {
  if (hasLast_ && (position - last_).length() < settings_.minimumDistance) return;
  TrailPoint point;
  point.position = position;
  point.lifetime = settings_.pointLifetime;
  points_.push_back(point);
  last_ = position;
  hasLast_ = true;
  while (points_.size() > settings_.maxPoints) points_.erase(points_.begin());
}

void TrailEmitter::update(Scalar deltaTime) {
  if (target_ != nullptr) push(*target_);
  for (TrailPoint& point : points_) point.age += deltaTime;
  points_.erase(std::remove_if(points_.begin(), points_.end(), [](const TrailPoint& point) { return point.age >= point.lifetime; }),
                points_.end());
}

void TrailEmitter::clear() {
  points_.clear();
  hasLast_ = false;
}

void TrailEmitter::draw(DrawList& list) const {
  if (points_.size() < 2) return;
  for (std::size_t index = 0; index + 1 < points_.size(); ++index) {
    const TrailPoint& from = points_[index];
    const TrailPoint& to = points_[index + 1];
    const Scalar t = static_cast<Scalar>(index) / static_cast<Scalar>(points_.size() - 1);
    const Scalar fade = settings_.fadeOut ? Scalar{1} - t : Scalar{1};
    const Color color = settings_.gradient.empty() ? Color{1.0f, 1.0f, 1.0f, fade} : [&] {
      Color sampled = settings_.gradient.sample(t);
      sampled.a *= fade;
      return sampled;
    }();
    const Scalar width = settings_.startWidth + (settings_.endWidth - settings_.startWidth) * t;
    list.line(from.position, to.position, color, width > Scalar{0.5f} ? width : Scalar{0.5f});
  }
}

ParticleSystem& ParticleEngine::add(const std::string& name, const ParticleSystemSettings& settings) {
  for (ParticleChannel& channel : channels_) {
    if (channel.name == name) {
      channel.system.configure(settings);
      return channel.system;
    }
  }
  ParticleChannel channel;
  channel.name = name;
  channel.system.configure(settings);
  channels_.push_back(std::move(channel));
  return channels_.back().system;
}

bool ParticleEngine::remove(const std::string& name) {
  const auto found = std::find_if(channels_.begin(), channels_.end(), [&name](const ParticleChannel& channel) { return channel.name == name; });
  if (found == channels_.end()) return false;
  channels_.erase(found);
  return true;
}

bool ParticleEngine::has(const std::string& name) const { return system(name) != nullptr; }

ParticleSystem* ParticleEngine::system(const std::string& name) {
  for (ParticleChannel& channel : channels_) {
    if (channel.name == name) return &channel.system;
  }
  return nullptr;
}

const ParticleSystem* ParticleEngine::system(const std::string& name) const {
  for (const ParticleChannel& channel : channels_) {
    if (channel.name == name) return &channel.system;
  }
  return nullptr;
}

std::vector<std::string> ParticleEngine::names() const {
  std::vector<std::string> result;
  result.reserve(channels_.size());
  for (const ParticleChannel& channel : channels_) result.push_back(channel.name);
  return result;
}

void ParticleEngine::setPosition(const std::string& name, const Vec2& position) {
  ParticleSystem* target = system(name);
  if (target == nullptr) return;
  target->setPosition(position);
  for (ParticleChannel& channel : channels_) {
    if (channel.name == name) channel.offset = position;
  }
}

void ParticleEngine::setPositionAll(const Vec2& position) {
  for (ParticleChannel& channel : channels_) {
    channel.system.setPosition(position);
    channel.offset = position;
  }
}

void ParticleEngine::play(const std::string& name) {
  ParticleSystem* target = system(name);
  if (target != nullptr) target->start();
}

void ParticleEngine::stop(const std::string& name, bool clear) {
  ParticleSystem* target = system(name);
  if (target != nullptr) target->stop(clear);
}

void ParticleEngine::burst(const std::string& name, int count) {
  ParticleSystem* target = system(name);
  if (target != nullptr) target->burst(count);
}

void ParticleEngine::update(Scalar deltaTime) {
  for (ParticleChannel& channel : channels_) channel.system.update(deltaTime);
}

void ParticleEngine::draw(DrawList& list) const {
  for (const ParticleChannel& channel : channels_) channel.system.draw(list);
}

std::size_t ParticleEngine::aliveCount() const {
  std::size_t total = 0;
  for (const ParticleChannel& channel : channels_) total += channel.system.aliveCount();
  return total;
}

void ParticleEngine::clear() { channels_.clear(); }

}
