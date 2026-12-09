#include "b2d/world/world_systems.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

constexpr Scalar kTwoPi = pi * Scalar{2};

[[nodiscard]] Scalar mixScalar(Scalar from, Scalar to, Scalar t) noexcept { return from + (to - from) * clamp01(t); }

[[nodiscard]] Color mixColor(const Color& from, const Color& to, Scalar t) noexcept {
  const Scalar factor = clamp01(t);
  return Color{from.r + (to.r - from.r) * factor, from.g + (to.g - from.g) * factor, from.b + (to.b - from.b) * factor,
               from.a + (to.a - from.a) * factor};
}

[[nodiscard]] Vec2 normalizedOr(const Vec2& value, const Vec2& fallback) noexcept {
  const Scalar length = value.length();
  if (length <= epsilon) return fallback;
  return Vec2{value.x / length, value.y / length};
}

[[nodiscard]] Vec2 rotate(const Vec2& value, Scalar radians) noexcept {
  const Scalar cosine = std::cos(radians);
  const Scalar sine = std::sin(radians);
  return Vec2{value.x * cosine - value.y * sine, value.x * sine + value.y * cosine};
}

}

void WaterSystem::addBody(const WaterBody& body) {
  for (auto& existing : bodies_) {
    if (existing.id == body.id) {
      existing = body;
      return;
    }
  }
  bodies_.push_back(body);
  const std::size_t segments = static_cast<std::size_t>(maxOf(settings_.surfaceSegments, 4));
  surfaceHeights_[body.id] = std::vector<Scalar>(segments, Scalar{0});
  surfaceVelocity_[body.id] = std::vector<Scalar>(segments, Scalar{0});
}

bool WaterSystem::removeBody(const std::string& id) {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const WaterBody& body) { return body.id == id; });
  if (found == bodies_.end()) return false;
  bodies_.erase(found);
  surfaceHeights_.erase(id);
  surfaceVelocity_.erase(id);
  return true;
}

void WaterSystem::clear() {
  bodies_.clear();
  surfaceHeights_.clear();
  surfaceVelocity_.clear();
}

WaterBody* WaterSystem::body(const std::string& id) {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const WaterBody& body) { return body.id == id; });
  return found == bodies_.end() ? nullptr : &*found;
}

const WaterBody* WaterSystem::body(const std::string& id) const {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const WaterBody& body) { return body.id == id; });
  return found == bodies_.end() ? nullptr : &*found;
}

std::vector<Scalar>* WaterSystem::heights(const std::string& id) {
  const auto found = surfaceHeights_.find(id);
  return found == surfaceHeights_.end() ? nullptr : &found->second;
}

const std::vector<Scalar>* WaterSystem::heights(const std::string& id) const {
  const auto found = surfaceHeights_.find(id);
  return found == surfaceHeights_.end() ? nullptr : &found->second;
}

void WaterSystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  time_ += deltaTime;
  const Scalar step = minOf(deltaTime, Scalar{1.0f / 30.0f});
  for (const auto& body_ : bodies_) {
    std::vector<Scalar>* height = heights(body_.id);
    std::vector<Scalar>* velocity = nullptr;
    const auto velocityFound = surfaceVelocity_.find(body_.id);
    if (velocityFound != surfaceVelocity_.end()) velocity = &velocityFound->second;
    if (height == nullptr || velocity == nullptr || height->size() < 3) continue;
    const std::size_t count = height->size();
    for (std::size_t index = 0; index < count; ++index) {
      const std::size_t left = (index + count - 1) % count;
      const std::size_t right = (index + 1) % count;
      const Scalar neighbourAverage = ((*height)[left] + (*height)[right]) * Scalar{0.5f};
      const Scalar acceleration = (neighbourAverage - (*height)[index]) * settings_.spread - settings_.damping * (*velocity)[index];
      (*velocity)[index] += acceleration * step;
    }
    for (std::size_t index = 0; index < count; ++index) (*height)[index] = maxOf((*height)[index] + (*velocity)[index] * step, -settings_.maxDepth);
    if (!body_.animated) {
      height->assign(count, Scalar{0});
      velocity->assign(count, Scalar{0});
    }
  }
}

void WaterSystem::splash(const std::string& id, Scalar position, Scalar force) {
  std::vector<Scalar>* height = heights(id);
  const auto velocityFound = surfaceVelocity_.find(id);
  const WaterBody* bodyData = body(id);
  if (height == nullptr || velocityFound == surfaceVelocity_.end() || bodyData == nullptr || height->empty()) return;
  std::vector<Scalar>& velocity = velocityFound->second;
  const Scalar width = maxOf(bodyData->bounds.width, Scalar{1});
  const Scalar normalized = clamp01((position - bodyData->bounds.x) / width);
  const std::size_t center = minOf(static_cast<std::size_t>(normalized * static_cast<Scalar>(height->size())), height->size() - 1);
  for (std::size_t index = 0; index < height->size(); ++index) {
    const Scalar distance = static_cast<Scalar>(index > center ? index - center : center - index) / static_cast<Scalar>(height->size());
    const Scalar falloff = maxOf(Scalar{0}, Scalar{1} - distance * Scalar{4});
    velocity[index] -= force * falloff;
  }
}

Scalar WaterSystem::surfaceLevel(const std::string& id) const {
  const WaterBody* bodyData = body(id);
  if (bodyData == nullptr) return Scalar{0};
  const std::vector<Scalar>* height = heights(id);
  Scalar offset = Scalar{0};
  if (height != nullptr && !height->empty()) {
    for (const Scalar entry : *height) offset += entry;
    offset /= static_cast<Scalar>(height->size());
  }
  return bodyData->level + offset;
}

Scalar WaterSystem::heightAt(const std::string& id, Scalar position) const {
  const WaterBody* bodyData = body(id);
  const std::vector<Scalar>* height = heights(id);
  if (bodyData == nullptr || height == nullptr || height->empty()) return Scalar{0};
  const Scalar width = maxOf(bodyData->bounds.width, Scalar{1});
  const Scalar normalized = clamp01((position - bodyData->bounds.x) / width);
  const Scalar grid = normalized * static_cast<Scalar>(height->size());
  const std::size_t low = minOf(static_cast<std::size_t>(grid), height->size() - 1);
  const std::size_t high = (low + 1) % height->size();
  const Scalar t = grid - static_cast<Scalar>(low);
  Scalar offset = (*height)[low] + ((*height)[high] - (*height)[low]) * t;
  if (bodyData->animated) {
    const Scalar wave = std::sin((position - bodyData->bounds.x) / maxOf(bodyData->waveLength, Scalar{1}) * kTwoPi + time_ * bodyData->waveSpeed);
    offset += wave * bodyData->waveAmplitude;
  }
  return bodyData->level + offset;
}

std::vector<Vec2> WaterSystem::surface(const std::string& id) const {
  std::vector<Vec2> points;
  const WaterBody* bodyData = body(id);
  const std::vector<Scalar>* height = heights(id);
  if (bodyData == nullptr || height == nullptr || height->empty()) return points;
  points.reserve(height->size());
  const Scalar width = maxOf(bodyData->bounds.width, Scalar{1});
  for (std::size_t index = 0; index < height->size(); ++index) {
    const Scalar x = bodyData->bounds.x + width * static_cast<Scalar>(index) / static_cast<Scalar>(height->size() - (height->size() > 1 ? 1 : 0));
    points.push_back(Vec2{x, heightAt(id, x)});
  }
  return points;
}

Vec2 WaterSystem::buoyancyAt(const std::string& id, const Vec2& point, Scalar volume, Scalar mass) const {
  const WaterBody* bodyData = body(id);
  if (bodyData == nullptr || !inside(id, point) || volume <= Scalar{0}) return Vec2{};
  const Scalar surface = maxOf(surfaceLevel(id), bodyData->bounds.y);
  const Scalar waterColumn = maxOf(bodyData->bounds.bottom() - surface, Scalar{0.5f});
  const Scalar depthBelowSurface = surface - point.y;
  const Scalar submerged = minOf(maxOf(depthBelowSurface, Scalar{0}) / waterColumn, Scalar{1});
  const Scalar displaced = settings_.buoyancy * volume * submerged;
  const Scalar force = settings_.gravity * (displaced - mass);
  return Vec2{Scalar{0}, -force};
}

Scalar WaterSystem::dragAt(const std::string& id, const Vec2& point) const {
  if (!inside(id, point)) return Scalar{0};
  return settings_.drag;
}

bool WaterSystem::inside(const std::string& id, const Vec2& point) const {
  const WaterBody* bodyData = body(id);
  if (bodyData == nullptr) return false;
  return point.x >= bodyData->bounds.x && point.x <= bodyData->bounds.right() && point.y >= surfaceLevel(id) && point.y <= bodyData->bounds.bottom();
}

void WaterSystem::draw(DrawList& list) const {
  for (const auto& bodyData : bodies_) {
    const std::vector<Vec2> points = surface(bodyData.id);
    if (points.size() < 2) continue;
    std::vector<Vec2> polygon = points;
    polygon.push_back(Vec2{bodyData.bounds.right(), bodyData.bounds.bottom()});
    polygon.push_back(Vec2{bodyData.bounds.x, bodyData.bounds.bottom()});
    list.polygon(polygon, bodyData.deep);
    std::vector<Vec2> crest = points;
    for (auto& point : crest) point.y += Scalar{2};
    list.polyline(crest, bodyData.shallow, Scalar{2}, false);
  }
}

SaveValue WaterSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& bodyData : bodies_) {
    SaveValue entry = SaveValue::makeObject();
    entry["id"] = SaveValue::makeString(bodyData.id);
    entry["x"] = SaveValue::makeNumber(bodyData.bounds.x);
    entry["y"] = SaveValue::makeNumber(bodyData.bounds.y);
    entry["w"] = SaveValue::makeNumber(bodyData.bounds.width);
    entry["h"] = SaveValue::makeNumber(bodyData.bounds.height);
    entry["level"] = SaveValue::makeNumber(bodyData.level);
    entry["depth"] = SaveValue::makeNumber(bodyData.depth);
    entry["flow"] = SaveValue::makeNumber(bodyData.flow);
    entry["amplitude"] = SaveValue::makeNumber(bodyData.waveAmplitude);
    entry["animated"] = SaveValue::makeBool(bodyData.animated);
    list.push(entry);
  }
  value["bodies"] = list;
  return value;
}

bool WaterSystem::deserialize(const SaveValue& value) {
  if (!value.isObject() || !value.has("bodies")) return false;
  clear();
  for (const auto& entry : value["bodies"].array) {
    WaterBody bodyData{};
    bodyData.id = entry["id"].asString();
    if (bodyData.id.empty()) continue;
    bodyData.bounds = Rect{static_cast<Scalar>(entry["x"].asNumber(0)), static_cast<Scalar>(entry["y"].asNumber(0)),
                           static_cast<Scalar>(entry["w"].asNumber(1)), static_cast<Scalar>(entry["h"].asNumber(1))};
    bodyData.level = static_cast<Scalar>(entry["level"].asNumber(bodyData.bounds.y));
    bodyData.depth = static_cast<Scalar>(entry["depth"].asNumber(bodyData.bounds.height));
    bodyData.flow = static_cast<Scalar>(entry["flow"].asNumber(0));
    bodyData.waveAmplitude = static_cast<Scalar>(entry["amplitude"].asNumber(3));
    bodyData.animated = entry["animated"].asBool(true);
    addBody(bodyData);
  }
  return true;
}

WeatherSystem::WeatherSystem(const WeatherSettings& settings) : current_(settings), target_(settings), from_(settings), random_(settings.seed) {
  setSettings(settings);
}

void WeatherSystem::setSettings(const WeatherSettings& settings) {
  current_ = settings;
  target_ = settings;
  from_ = settings;
  blend_ = Scalar{1};
  particles_.clear();
  particles_.reserve(static_cast<std::size_t>(maxOf(settings.maxParticles, 0)));
  for (int index = 0; index < settings.maxParticles; ++index) {
    WeatherParticle particle{};
    respawn(particle, true);
    particles_.push_back(particle);
  }
}

void WeatherSystem::setWeather(WeatherKind kind, Scalar intensity, Scalar blendTime) {
  from_ = current_;
  target_ = current_;
  target_.kind = kind;
  target_.intensity = clamp01(intensity);
  blendDuration_ = maxOf(blendTime, Scalar{0.01f});
  blend_ = Scalar{0};
  if (blendTime <= Scalar{0}) {
    current_ = target_;
    blend_ = Scalar{1};
  }
}

Scalar WeatherSystem::lerp(Scalar from, Scalar to) const { return mixScalar(from, to, blend_); }

void WeatherSystem::update(Scalar deltaTime, const Vec2& focus) {
  if (deltaTime <= Scalar{0}) return;
  time_ += deltaTime;
  if (blend_ < Scalar{1}) {
    blend_ = minOf(Scalar{1}, blend_ + deltaTime / blendDuration_);
    current_.intensity = lerp(from_.intensity, target_.intensity);
    current_.wind = lerp(from_.wind, target_.wind);
    current_.fogDensity = lerp(from_.fogDensity, target_.fogDensity);
    if (blend_ >= Scalar{1}) current_ = target_;
  }
  const Scalar rate = current_.kind == WeatherKind::Clear ? Scalar{0.5f} : Scalar{0.08f};
  const Scalar targetWetness = (current_.kind == WeatherKind::Rain || current_.kind == WeatherKind::Storm) ? current_.intensity : Scalar{0};
  wetness_ += (targetWetness - wetness_) * minOf(Scalar{1}, deltaTime * rate * Scalar{4});
  wetness_ = clamp01(wetness_);
  if (current_.kind == WeatherKind::Storm && current_.intensity > Scalar{0.2f}) {
    if (random_.chance(current_.lightningChance * deltaTime)) flash_ = Scalar{1};
  }
  flash_ = maxOf(Scalar{0}, flash_ - deltaTime * Scalar{3});
  const int wanted = current_.kind == WeatherKind::Clear ? 0 : static_cast<int>(static_cast<Scalar>(current_.maxParticles) * current_.intensity);
  for (int index = 0; index < static_cast<int>(particles_.size()); ++index) {
    WeatherParticle& particle = particles_[static_cast<std::size_t>(index)];
    if (index >= wanted) {
      particle.life = Scalar{0};
      continue;
    }
    if (particle.life <= Scalar{0}) respawn(particle, false);
    particle.velocity.x += current_.wind * deltaTime * Scalar{20};
    particle.velocity.y += current_.gravity * deltaTime * (current_.kind == WeatherKind::Snow ? Scalar{0.12f} : Scalar{1});
    particle.position += particle.velocity * deltaTime;
    particle.position.x += focus.x * Scalar{0.02f};
    particle.position.y += focus.y * Scalar{0.02f};
    if (particle.position.y > viewport_.bottom() + Scalar{16} || particle.position.x < viewport_.x - Scalar{32} ||
        particle.position.x > viewport_.right() + Scalar{32}) {
      respawn(particle, false);
    }
  }
}

WeatherSample WeatherSystem::sample() const {
  WeatherSample result{};
  result.kind = current_.kind;
  result.intensity = current_.intensity;
  result.wind = current_.wind;
  result.visibility = visibility();
  result.wetness = wetness_;
  result.tint = ambientTint();
  result.lightning = flash_ > Scalar{0.6f};
  return result;
}

void WeatherSystem::respawn(WeatherParticle& particle, bool initial) {
  particle.position = Vec2{random_.range(viewport_.x - Scalar{32}, viewport_.right() + Scalar{32}),
                           initial ? random_.range(viewport_.y, viewport_.bottom()) : viewport_.y - Scalar{16}};
  const Scalar speed = current_.kind == WeatherKind::Snow ? random_.range(Scalar{40}, Scalar{90}) : random_.range(Scalar{220}, Scalar{420});
  particle.velocity = Vec2{current_.wind * Scalar{40}, speed};
  particle.size = current_.kind == WeatherKind::Snow ? random_.range(Scalar{1.5f}, Scalar{3}) : random_.range(Scalar{1}, Scalar{2});
  particle.life = Scalar{1};
}

Scalar WeatherSystem::visibility() const {
  Scalar visibility_ = Scalar{1};
  switch (current_.kind) {
    case WeatherKind::Fog: visibility_ = Scalar{1} - current_.fogDensity * current_.intensity; break;
    case WeatherKind::Sandstorm: visibility_ = Scalar{1} - Scalar{0.5f} * current_.intensity; break;
    case WeatherKind::Storm: visibility_ = Scalar{1} - Scalar{0.2f} * current_.intensity; break;
    case WeatherKind::Rain: visibility_ = Scalar{1} - Scalar{0.1f} * current_.intensity; break;
    default: break;
  }
  return clamp01(visibility_);
}

Color WeatherSystem::ambientTint() const {
  Color base = Color::white();
  switch (current_.kind) {
    case WeatherKind::Storm: base = Color{0.72f, 0.76f, 0.86f, 1}; break;
    case WeatherKind::Rain: base = Color{0.82f, 0.86f, 0.94f, 1}; break;
    case WeatherKind::Snow: base = Color{0.94f, 0.97f, 1.0f, 1}; break;
    case WeatherKind::Fog: base = current_.fogColor; break;
    case WeatherKind::Sandstorm: base = Color{0.85f, 0.72f, 0.48f, 1}; break;
    case WeatherKind::Wind: base = Color{0.9f, 0.94f, 0.92f, 1}; break;
    default: break;
  }
  return mixColor(Color::white(), base, current_.intensity);
}

void WeatherSystem::draw(DrawList& list) const {
  if (current_.kind == WeatherKind::Clear || particles_.empty()) return;
  const Color tint = current_.kind == WeatherKind::Snow ? Color{0.95f, 0.97f, 1.0f, 0.85f} : Color{0.7f, 0.8f, 0.95f, 0.6f};
  for (const auto& particle : particles_) {
    if (particle.life <= Scalar{0}) continue;
    if (current_.kind == WeatherKind::Rain || current_.kind == WeatherKind::Storm) {
      list.line(particle.position, Vec2{particle.position.x - particle.velocity.x * Scalar{0.01f}, particle.position.y - Scalar{10}}, tint, Scalar{1});
    } else {
      list.circle(particle.position, particle.size, tint);
    }
  }
}

void WeatherSystem::drawOverlay(DrawList& list) const {
  const Scalar strength = current_.kind == WeatherKind::Fog ? current_.fogDensity * current_.intensity
                                                            : (current_.kind == WeatherKind::Sandstorm ? Scalar{0.4f} * current_.intensity : Scalar{0});
  if (strength <= Scalar{0}) return;
  Color overlay = current_.fogColor;
  overlay.a = clamp01(strength * Scalar{0.6f});
  list.rect(viewport_, overlay);
}

SaveValue WeatherSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["kind"] = SaveValue::makeString(weatherKindName(current_.kind));
  value["intensity"] = SaveValue::makeNumber(current_.intensity);
  value["wind"] = SaveValue::makeNumber(current_.wind);
  value["fogDensity"] = SaveValue::makeNumber(current_.fogDensity);
  value["wetness"] = SaveValue::makeNumber(wetness_);
  return value;
}

bool WeatherSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  WeatherSettings settings = current_;
  const std::string kind = value["kind"].asString(weatherKindName(current_.kind));
  for (WeatherKind candidate : {WeatherKind::Clear, WeatherKind::Rain, WeatherKind::Snow, WeatherKind::Storm, WeatherKind::Fog, WeatherKind::Wind,
                                WeatherKind::Sandstorm}) {
    if (kind == weatherKindName(candidate)) settings.kind = candidate;
  }
  settings.intensity = static_cast<Scalar>(value["intensity"].asNumber(settings.intensity));
  settings.wind = static_cast<Scalar>(value["wind"].asNumber(settings.wind));
  settings.fogDensity = static_cast<Scalar>(value["fogDensity"].asNumber(settings.fogDensity));
  setSettings(settings);
  wetness_ = clamp01(static_cast<Scalar>(value["wetness"].asNumber(wetness_)));
  return true;
}

void ParallaxSystem::addLayer(const ParallaxLayer& layer) {
  for (auto& existing : layers_) {
    if (existing.id == layer.id) {
      existing = layer;
      return;
    }
  }
  layers_.push_back(layer);
  std::sort(layers_.begin(), layers_.end(), [](const ParallaxLayer& a, const ParallaxLayer& b) { return a.depth < b.depth; });
}

bool ParallaxSystem::removeLayer(const std::string& id) {
  const auto found = std::find_if(layers_.begin(), layers_.end(), [&id](const ParallaxLayer& layer) { return layer.id == id; });
  if (found == layers_.end()) return false;
  layers_.erase(found);
  return true;
}

void ParallaxSystem::clear() { layers_.clear(); }

ParallaxLayer* ParallaxSystem::layer(const std::string& id) {
  const auto found = std::find_if(layers_.begin(), layers_.end(), [&id](const ParallaxLayer& entry) { return entry.id == id; });
  return found == layers_.end() ? nullptr : &*found;
}

void ParallaxSystem::setFactor(const std::string& id, Scalar factor) {
  if (ParallaxLayer* entry = layer(id)) entry->factor = maxOf(factor, Scalar{0});
}

void ParallaxSystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  time_ += deltaTime;
  for (auto& entry : layers_) {
    if (entry.scrollAuto) entry.offset += entry.autoScroll * deltaTime;
  }
}

Vec2 ParallaxSystem::offsetFor(const ParallaxLayer& layer, const Camera2D& camera) const {
  const Scalar zoom = maxOf(camera.zoom(), Scalar{0.01f});
  const Vec2 cameraPosition = camera.position();
  const Scalar factor = minOf(maxOf(layer.factor, Scalar{0}), settings_.maxParallax);
  Vec2 offset = Vec2{-cameraPosition.x * factor, -cameraPosition.y * factor};
  const Scalar zoomFactor = Scalar{1} + (zoom - Scalar{1}) * settings_.zoomInfluence;
  offset = offset * zoomFactor;
  offset += layer.offset;
  offset += settings_.origin;
  if (settings_.pixelSnap) offset = Vec2{std::roundf(offset.x), std::roundf(offset.y)};
  return offset;
}

void ParallaxSystem::draw(DrawList& list, const Camera2D& camera) const {
  const Vec2 viewport = camera.screenSize();
  for (const auto& entry : layers_) {
    const Vec2 offset = offsetFor(entry, camera);
    const Vec2 size = Vec2{viewport.x * entry.scale, viewport.y * entry.scale};
    const int repeatX = entry.tileX ? maxOf(1, static_cast<int>(std::ceilf(viewport.x / maxOf(size.x, Scalar{1})) + 1)) : 1;
    const int repeatY = entry.tileY ? maxOf(1, static_cast<int>(std::ceilf(viewport.y / maxOf(size.y, Scalar{1})) + 1)) : 1;
    Color tint = entry.tint;
    tint.a = clamp01(entry.opacity * entry.tint.a);
    for (int row = 0; row < repeatY; ++row) {
      for (int column = 0; column < repeatX; ++column) {
        const Rect destination{offset.x + static_cast<Scalar>(column) * size.x, offset.y + static_cast<Scalar>(row) * size.y, size.x, size.y};
        Transform transform{};
        transform.position = Vec2{};
        list.sprite(entry.textureId, transform, destination, tint);
      }
    }
  }
}

SaveValue ParallaxSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& entry : layers_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(entry.id);
    item["texture"] = SaveValue::makeString(entry.textureId);
    item["factor"] = SaveValue::makeNumber(entry.factor);
    item["scale"] = SaveValue::makeNumber(entry.scale);
    item["tileX"] = SaveValue::makeBool(entry.tileX);
    item["tileY"] = SaveValue::makeBool(entry.tileY);
    item["opacity"] = SaveValue::makeNumber(entry.opacity);
    item["depth"] = SaveValue::makeNumber(entry.depth);
    list.push(item);
  }
  value["layers"] = list;
  return value;
}

bool ParallaxSystem::deserialize(const SaveValue& value) {
  if (!value.isObject() || !value.has("layers")) return false;
  clear();
  for (const auto& item : value["layers"].array) {
    ParallaxLayer entry{};
    entry.id = item["id"].asString();
    if (entry.id.empty()) continue;
    entry.textureId = item["texture"].asString();
    entry.factor = static_cast<Scalar>(item["factor"].asNumber(0.5));
    entry.scale = static_cast<Scalar>(item["scale"].asNumber(1.0));
    entry.tileX = item["tileX"].asBool(true);
    entry.tileY = item["tileY"].asBool(false);
    entry.opacity = static_cast<Scalar>(item["opacity"].asNumber(1.0));
    entry.depth = static_cast<int>(item["depth"].asNumber(0));
    addLayer(entry);
  }
  return true;
}

void ScreenShakeSystem::shake(Scalar intensity, Scalar duration, Scalar frequency) {
  intensity_ = maxOf(intensity, Scalar{0});
  trauma_ = clamp01(trauma_ + intensity_);
  duration_ = duration > Scalar{0} ? duration : profile_.duration;
  frequency_ = frequency > Scalar{0} ? frequency : profile_.frequency;
  time_ = Scalar{0};
}

void ScreenShakeSystem::addTrauma(Scalar amount) {
  trauma_ = clamp01(trauma_ + amount);
  if (duration_ <= Scalar{0}) duration_ = profile_.duration;
  frequency_ = profile_.frequency;
  time_ = Scalar{0};
}

void ScreenShakeSystem::stop() {
  trauma_ = Scalar{0};
  time_ = duration_;
  offset_ = Vec2{};
  rotation_ = Scalar{0};
}

Scalar ScreenShakeSystem::envelope(Scalar progress) const {
  const Scalar clamped = clamp01(progress);
  const Scalar exponent = maxOf(profile_.falloff, Scalar{0.01f});
  return std::powf(Scalar{1} - clamped, exponent);
}

void ScreenShakeSystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  time_ += deltaTime;
  if (profile_.traumaDecay) trauma_ = maxOf(Scalar{0}, trauma_ - profile_.traumaDecayRate * deltaTime);
  const Scalar progress = duration_ > Scalar{0} ? time_ / duration_ : Scalar{1};
  const Scalar strength = envelope(progress) * trauma_ * intensity_;
  if (strength <= Scalar{0.0001f}) {
    offset_ = Vec2{};
    rotation_ = Scalar{0};
    return;
  }
  const Scalar phase = time_ * frequency_;
  const Scalar jitterX = std::sin(phase * Scalar{2} + Scalar{1.7f}) * Scalar{0.5f} + std::sin(phase * Scalar{5.3f}) * Scalar{0.5f};
  const Scalar jitterY = std::cos(phase * Scalar{2.3f} + Scalar{0.4f}) * Scalar{0.5f} + std::cos(phase * Scalar{4.7f}) * Scalar{0.5f};
  offset_ = Vec2{jitterX * profile_.amplitude * strength, jitterY * profile_.amplitude * strength};
  rotation_ = jitterX * profile_.rotation * strength;
  (void)random_;
}

void ScreenShakeSystem::apply(Camera2D& camera) const {
  if (offset_.x == Scalar{0} && offset_.y == Scalar{0} && rotation_ == Scalar{0}) return;
  camera.setPosition(camera.position() + offset_);
  camera.setRotation(camera.rotation() + rotation_);
}

SaveValue ScreenShakeSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["trauma"] = SaveValue::makeNumber(trauma_);
  value["amplitude"] = SaveValue::makeNumber(profile_.amplitude);
  value["duration"] = SaveValue::makeNumber(profile_.duration);
  value["frequency"] = SaveValue::makeNumber(profile_.frequency);
  return value;
}

bool ScreenShakeSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  trauma_ = clamp01(static_cast<Scalar>(value["trauma"].asNumber(trauma_)));
  profile_.amplitude = static_cast<Scalar>(value["amplitude"].asNumber(profile_.amplitude));
  profile_.duration = static_cast<Scalar>(value["duration"].asNumber(profile_.duration));
  profile_.frequency = static_cast<Scalar>(value["frequency"].asNumber(profile_.frequency));
  return true;
}

}
