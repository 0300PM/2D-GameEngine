#include "b2d/render/lighting_system.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

[[nodiscard]] bool segmentIntersects(const Vec2& a, const Vec2& b, const Vec2& c, const Vec2& d, Vec2& out) {
  const Vec2 r = b - a;
  const Vec2 s = d - c;
  const Scalar denominator = r.cross(s);
  if (denominator > -Scalar{0.000001f} && denominator < Scalar{0.000001f}) return false;
  const Vec2 delta = c - a;
  const Scalar t = delta.cross(s) / denominator;
  const Scalar u = delta.cross(r) / denominator;
  if (t < Scalar{0} || t > Scalar{1} || u < Scalar{0} || u > Scalar{1}) return false;
  out = a + r * t;
  return true;
}

[[nodiscard]] bool pointInPolygon(const std::vector<Vec2>& polygon, const Vec2& point) {
  bool inside = false;
  const std::size_t count = polygon.size();
  for (std::size_t index = 0, previous = count - 1; index < count; previous = index++) {
    const Vec2& current = polygon[index];
    const Vec2& last = polygon[previous];
    if (((current.y > point.y) != (last.y > point.y)) &&
        (point.x < (last.x - current.x) * (point.y - current.y) / (last.y - current.y + Scalar{0.000001f}) + current.x)) {
      inside = !inside;
    }
  }
  return inside;
}

[[nodiscard]] Scalar smoothstep(Scalar edge0, Scalar edge1, Scalar value) {
  if (edge0 == edge1) return value < edge0 ? Scalar{0} : Scalar{1};
  const Scalar t = clamp01((value - edge0) / (edge1 - edge0));
  return t * t * (Scalar{3} - Scalar{2} * t);
}

}

Scalar LightCone::factor(Scalar angleOffset) const {
  const Scalar absolute = angleOffset < Scalar{0} ? -angleOffset : angleOffset;
  if (absolute <= innerAngle) return Scalar{1};
  if (absolute >= outerAngle) return Scalar{0};
  const Scalar span = outerAngle - innerAngle;
  if (span <= Scalar{0}) return Scalar{0};
  const Scalar t = (absolute - innerAngle) / span;
  return Scalar{1} - smoothstep(Scalar{0}, Scalar{1}, t) * (Scalar{1} - falloff);
}

Light2D Light2D::point(const Vec2& position, Scalar radius, const Color& color, Scalar intensity) {
  Light2D light;
  light.type = LightType::Point;
  light.position = position;
  light.radius = radius;
  light.color = color;
  light.intensity = intensity;
  light.currentIntensity = intensity;
  return light;
}

Light2D Light2D::directional(const Vec2& direction, const Color& color, Scalar intensity) {
  Light2D light;
  light.type = LightType::Directional;
  light.direction = direction;
  light.radius = Scalar{4096};
  light.color = color;
  light.intensity = intensity;
  light.currentIntensity = intensity;
  return light;
}

Light2D Light2D::spot(const Vec2& position, const Vec2& direction, Scalar radius, const Color& color, Scalar intensity) {
  Light2D light = point(position, radius, color, intensity);
  light.type = LightType::Spot;
  light.direction = direction;
  return light;
}

Light2D Light2D::ambient(const Color& color, Scalar intensity) {
  Light2D light;
  light.type = LightType::Ambient;
  light.color = color;
  light.intensity = intensity;
  light.currentIntensity = intensity;
  light.castsShadows = false;
  return light;
}

Light2D Light2D::torch(const Vec2& position) {
  Light2D light = point(position, Scalar{220}, Color{1.0f, 0.78f, 0.42f, 1.0f}, Scalar{1.1f});
  light.flicker = true;
  light.flickerAmount = Scalar{0.18f};
  light.flickerSpeed = Scalar{14};
  light.name = "torch";
  return light;
}

Light2D Light2D::campfire(const Vec2& position) {
  Light2D light = point(position, Scalar{320}, Color{1.0f, 0.62f, 0.24f, 1.0f}, Scalar{1.3f});
  light.flicker = true;
  light.flickerAmount = Scalar{0.26f};
  light.flickerSpeed = Scalar{9};
  light.name = "campfire";
  return light;
}

Light2D Light2D::lamp(const Vec2& position) {
  Light2D light = point(position, Scalar{180}, Color{1.0f, 0.92f, 0.72f, 1.0f}, Scalar{0.9f});
  light.flicker = true;
  light.flickerAmount = Scalar{0.05f};
  light.flickerSpeed = Scalar{3};
  light.name = "lamp";
  return light;
}

Occluder2D Occluder2D::box(const Vec2& center, const Vec2& size, const std::string& name) {
  Occluder2D occluder;
  occluder.name = name;
  const Scalar halfWidth = size.x * Scalar{0.5f};
  const Scalar halfHeight = size.y * Scalar{0.5f};
  occluder.vertices = {Vec2{center.x - halfWidth, center.y - halfHeight}, Vec2{center.x + halfWidth, center.y - halfHeight},
                       Vec2{center.x + halfWidth, center.y + halfHeight}, Vec2{center.x - halfWidth, center.y + halfHeight}};
  return occluder;
}

Occluder2D Occluder2D::rect(const Rect& area, const std::string& name) {
  Occluder2D occluder;
  occluder.name = name;
  occluder.vertices = {Vec2{area.x, area.y}, Vec2{area.x + area.width, area.y}, Vec2{area.x + area.width, area.y + area.height},
                       Vec2{area.x, area.y + area.height}};
  return occluder;
}

Occluder2D Occluder2D::polygon(std::vector<Vec2> vertices, const std::string& name) {
  Occluder2D occluder;
  occluder.name = name;
  occluder.vertices = std::move(vertices);
  return occluder;
}

std::vector<std::pair<Vec2, Vec2>> Occluder2D::edges() const {
  std::vector<std::pair<Vec2, Vec2>> result;
  if (vertices.size() < 2) return result;
  for (std::size_t index = 0; index + 1 < vertices.size(); ++index) result.emplace_back(vertices[index], vertices[index + 1]);
  if (closed) result.emplace_back(vertices.back(), vertices.front());
  return result;
}

Aabb Occluder2D::bounds() const {
  if (vertices.empty()) return Aabb{};
  Vec2 minimum = vertices.front();
  Vec2 maximum = vertices.front();
  for (const Vec2& vertex : vertices) {
    minimum.x = minOf(minimum.x, vertex.x);
    minimum.y = minOf(minimum.y, vertex.y);
    maximum.x = maxOf(maximum.x, vertex.x);
    maximum.y = maxOf(maximum.y, vertex.y);
  }
  return Aabb::fromMinMax(minimum, maximum);
}

void DayNightCycle::update(double deltaTime) {
  if (!running) return;
  timeOfDay += (deltaTime * speed / dayLength) * 24.0;
  while (timeOfDay >= 24.0) timeOfDay -= 24.0;
  while (timeOfDay < 0.0) timeOfDay += 24.0;
}

void DayNightCycle::setTimeOfDay(double hour) {
  timeOfDay = hour;
  while (timeOfDay >= 24.0) timeOfDay -= 24.0;
  while (timeOfDay < 0.0) timeOfDay += 24.0;
}

double DayNightCycle::normalizedTime() const { return timeOfDay / 24.0; }

bool DayNightCycle::isNight() const { return timeOfDay < 5.5 || timeOfDay > 20.5; }

bool DayNightCycle::isDay() const { return !isNight(); }

Color DayNightCycle::color() const {
  const double hour = timeOfDay;
  if (hour < 4.0) return nightColor;
  if (hour < 7.0) {
    const Scalar t = static_cast<Scalar>((hour - 4.0) / 3.0);
    return Color{nightColor.r + (dawnColor.r - nightColor.r) * t, nightColor.g + (dawnColor.g - nightColor.g) * t,
                 nightColor.b + (dawnColor.b - nightColor.b) * t, Scalar{1}};
  }
  if (hour < 11.0) {
    const Scalar t = static_cast<Scalar>((hour - 7.0) / 4.0);
    return Color{dawnColor.r + (noonColor.r - dawnColor.r) * t, dawnColor.g + (noonColor.g - dawnColor.g) * t,
                 dawnColor.b + (noonColor.b - dawnColor.b) * t, Scalar{1}};
  }
  if (hour < 15.0) return noonColor;
  if (hour < 18.5) {
    const Scalar t = static_cast<Scalar>((hour - 15.0) / 3.5);
    return Color{noonColor.r + (duskColor.r - noonColor.r) * t, noonColor.g + (duskColor.g - noonColor.g) * t,
                 noonColor.b + (duskColor.b - noonColor.b) * t, Scalar{1}};
  }
  if (hour < 21.0) {
    const Scalar t = static_cast<Scalar>((hour - 18.5) / 2.5);
    return Color{duskColor.r + (nightColor.r - duskColor.r) * t, duskColor.g + (nightColor.g - duskColor.g) * t,
                 duskColor.b + (nightColor.b - duskColor.b) * t, Scalar{1}};
  }
  return nightColor;
}

Scalar DayNightCycle::intensity() const {
  const double hour = timeOfDay;
  if (hour < 4.0) return nightIntensity;
  if (hour < 7.0) return nightIntensity + (dawnIntensity - nightIntensity) * static_cast<Scalar>((hour - 4.0) / 3.0);
  if (hour < 11.0) return dawnIntensity + (noonIntensity - dawnIntensity) * static_cast<Scalar>((hour - 7.0) / 4.0);
  if (hour < 15.0) return noonIntensity;
  if (hour < 18.5) return noonIntensity + (duskIntensity - noonIntensity) * static_cast<Scalar>((hour - 15.0) / 3.5);
  if (hour < 21.0) return duskIntensity + (nightIntensity - duskIntensity) * static_cast<Scalar>((hour - 18.5) / 2.5);
  return nightIntensity;
}

Vec2 DayNightCycle::sunDirection() const {
  const Scalar angle = static_cast<Scalar>((timeOfDay - 6.0) / 24.0 * 6.2831853f);
  return Vec2{std::cos(angle), std::sin(angle)};
}

Color DayNightCycle::ambientColor() const {
  const Color sky = color();
  return Color{sky.r * Scalar{0.22f} + Scalar{0.04f}, sky.g * Scalar{0.22f} + Scalar{0.05f}, sky.b * Scalar{0.24f} + Scalar{0.08f},
               Scalar{1}};
}

std::string DayNightCycle::phaseName() const {
  if (timeOfDay < 4.0) return "night";
  if (timeOfDay < 7.0) return "dawn";
  if (timeOfDay < 11.0) return "morning";
  if (timeOfDay < 15.0) return "noon";
  if (timeOfDay < 18.5) return "afternoon";
  if (timeOfDay < 21.0) return "dusk";
  return "night";
}

void Lighting2D::setAmbient(const Color& color, Scalar intensity) {
  settings_.ambient = color;
  settings_.ambientIntensity = intensity;
  ++revision_;
}

std::uint32_t Lighting2D::addLight(const Light2D& light) {
  Light2D copy = light;
  copy.id = nextId_++;
  copy.currentIntensity = light.intensity;
  lights_[copy.id] = copy;
  lightOrder_.push_back(copy.id);
  ++revision_;
  return copy.id;
}

bool Lighting2D::removeLight(std::uint32_t id) {
  if (lights_.erase(id) == 0) return false;
  lightOrder_.erase(std::remove(lightOrder_.begin(), lightOrder_.end(), id), lightOrder_.end());
  ++revision_;
  return true;
}

void Lighting2D::clearLights() {
  lights_.clear();
  lightOrder_.clear();
  ++revision_;
}

Light2D* Lighting2D::light(std::uint32_t id) {
  const auto found = lights_.find(id);
  return found == lights_.end() ? nullptr : &found->second;
}

const Light2D* Lighting2D::light(std::uint32_t id) const {
  const auto found = lights_.find(id);
  return found == lights_.end() ? nullptr : &found->second;
}

void Lighting2D::setLightPosition(std::uint32_t id, const Vec2& position) {
  Light2D* target = light(id);
  if (target == nullptr) return;
  if (target->followVelocity) target->velocity = (position - target->position) * (Scalar{1} / Scalar{0.016f});
  target->position = position;
  ++revision_;
}

void Lighting2D::setLightIntensity(std::uint32_t id, Scalar intensity) {
  Light2D* target = light(id);
  if (target == nullptr) return;
  target->intensity = intensity;
  target->currentIntensity = intensity;
  ++revision_;
}

void Lighting2D::setLightColor(std::uint32_t id, const Color& color) {
  Light2D* target = light(id);
  if (target == nullptr) return;
  target->color = color;
  ++revision_;
}

void Lighting2D::setLightRadius(std::uint32_t id, Scalar radius) {
  Light2D* target = light(id);
  if (target == nullptr) return;
  target->radius = radius;
  ++revision_;
}

void Lighting2D::setLightEnabled(std::uint32_t id, bool enabled) {
  Light2D* target = light(id);
  if (target == nullptr) return;
  target->enabled = enabled;
  ++revision_;
}

std::uint32_t Lighting2D::addOccluder(const Occluder2D& occluder) {
  Occluder2D copy = occluder;
  copy.id = nextId_++;
  occluders_[copy.id] = copy;
  occluderOrder_.push_back(copy.id);
  ++revision_;
  return copy.id;
}

bool Lighting2D::removeOccluder(std::uint32_t id) {
  if (occluders_.erase(id) == 0) return false;
  occluderOrder_.erase(std::remove(occluderOrder_.begin(), occluderOrder_.end(), id), occluderOrder_.end());
  ++revision_;
  return true;
}

void Lighting2D::clearOccluders() {
  occluders_.clear();
  occluderOrder_.clear();
  ++revision_;
}

Occluder2D* Lighting2D::occluder(std::uint32_t id) {
  const auto found = occluders_.find(id);
  return found == occluders_.end() ? nullptr : &found->second;
}

void Lighting2D::setOccluderVertices(std::uint32_t id, const std::vector<Vec2>& vertices) {
  Occluder2D* target = occluder(id);
  if (target == nullptr) return;
  target->vertices = vertices;
  ++revision_;
}

void Lighting2D::addCaster(const ShadowCaster& caster) {
  casters_.push_back(caster);
  ++revision_;
}

void Lighting2D::clearCasters() {
  casters_.clear();
  ++revision_;
}

void Lighting2D::applyDayNight() {
  refreshDayNight();
  ++revision_;
}

void Lighting2D::setViewport(const Aabb& bounds) { viewport_ = bounds; }

void Lighting2D::update(double deltaTime) {
  cycle_.update(deltaTime);
  for (std::uint32_t id : lightOrder_) {
    Light2D& target = lights_[id];
    if (target.flicker) {
      target.flickerPhase += static_cast<Scalar>(deltaTime) * target.flickerSpeed;
      const Scalar noise = std::sin(target.flickerPhase) * Scalar{0.6f} + std::sin(target.flickerPhase * Scalar{2.37f}) * Scalar{0.4f};
      target.currentIntensity = target.intensity * (Scalar{1} + noise * target.flickerAmount);
      if (target.currentIntensity < Scalar{0}) target.currentIntensity = Scalar{0};
    } else {
      target.currentIntensity = target.intensity;
    }
    if (target.followVelocity && target.velocity.lengthSquared() > Scalar{0.0001f}) {
      target.position = target.position + target.velocity * target.velocityLag * static_cast<Scalar>(deltaTime);
      target.velocity = target.velocity * (Scalar{1} - clamp01(target.velocityLag * static_cast<Scalar>(deltaTime)));
    }
  }
  refreshDayNight();
  ++revision_;
}

void Lighting2D::refreshDayNight() {
  const Color ambientColor = cycle_.ambientColor();
  settings_.ambient = ambientColor;
  settings_.ambientIntensity = cycle_.intensity();
}

Scalar Lighting2D::effectiveIntensity(const Light2D& target) const {
  if (target.flicker) return target.currentIntensity;
  return target.intensity;
}

Scalar Lighting2D::attenuation(const Light2D& target, const Vec2& point) const {
  if (target.type == LightType::Ambient) return effectiveIntensity(target);
  if (target.type == LightType::Directional) return effectiveIntensity(target);
  const Scalar distance = (point - target.position).length();
  const Scalar normalized = target.radius <= Scalar{0} ? Scalar{1} : distance / target.radius;
  Scalar base = Scalar{0};
  if (distance < target.radius) base = LightAttenuation::evaluate(target.falloff, normalized, target.falloffPower);
  Scalar result = base * effectiveIntensity(target);
  if (target.type == LightType::Spot) {
    const Vec2 toPoint = point - target.position;
    if (toPoint.lengthSquared() > Scalar{0.0001f}) {
      const Scalar angle = std::atan2(toPoint.y, toPoint.x) - std::atan2(target.direction.y, target.direction.x);
      result *= target.cone.factor(wrapAngle(angle));
    }
  }
  return result;
}

Scalar Lighting2D::shadowFactor(const Light2D& target, const Vec2& point) const {
  if (!target.castsShadows) return Scalar{1};
  if (!segmentBlocked(target.position, point)) return Scalar{1};
  return Scalar{0};
}

Scalar Lighting2D::lightAt(const Vec2& point, int layer) const {
  if (!settings_.enabled) return Scalar{1};
  Scalar total = settings_.ambientIntensity;
  for (std::uint32_t id : lightOrder_) {
    const auto found = lights_.find(id);
    if (found == lights_.end()) continue;
    const Light2D& target = found->second;
    if (!target.enabled) continue;
    if ((target.layerMask & (1 << layer)) == 0) continue;
    const Scalar contribution = attenuation(target, point) * shadowFactor(target, point);
    total += contribution;
  }
  return total > Scalar{1} ? Scalar{1} : total;
}

Color Lighting2D::colorAt(const Vec2& point, int layer) const {
  if (!settings_.enabled) return Color::white();
  Color ambientPart = settings_.ambient;
  Scalar ambientWeight = settings_.ambientIntensity;
  Scalar r = ambientPart.r * ambientWeight;
  Scalar g = ambientPart.g * ambientWeight;
  Scalar b = ambientPart.b * ambientWeight;
  Scalar weight = ambientWeight;
  for (std::uint32_t id : lightOrder_) {
    const auto found = lights_.find(id);
    if (found == lights_.end()) continue;
    const Light2D& target = found->second;
    if (!target.enabled) continue;
    if ((target.layerMask & (1 << layer)) == 0) continue;
    const Scalar contribution = attenuation(target, point) * shadowFactor(target, point);
    if (contribution <= Scalar{0}) continue;
    r += target.color.r * contribution;
    g += target.color.g * contribution;
    b += target.color.b * contribution;
    weight += contribution;
  }
  if (weight > Scalar{0}) {
    r /= weight;
    g /= weight;
    b /= weight;
  }
  return Color{r > Scalar{1} ? Scalar{1} : r, g > Scalar{1} ? Scalar{1} : g, b > Scalar{1} ? Scalar{1} : b, Scalar{1}};
}

bool Lighting2D::segmentBlocked(const Vec2& from, const Vec2& to) const {
  Vec2 hit;
  for (std::uint32_t id : occluderOrder_) {
    const auto found = occluders_.find(id);
    if (found == occluders_.end()) continue;
    const Occluder2D& target = found->second;
    if (!target.enabled) continue;
    for (const auto& edge : target.edges()) {
      if (segmentIntersects(from, to, edge.first, edge.second, hit)) return true;
    }
  }
  for (const ShadowCaster& caster : casters_) {
    for (std::size_t index = 0; index < caster.vertices.size(); ++index) {
      const Vec2& current = caster.vertices[index];
      const Vec2& next = caster.vertices[(index + 1) % caster.vertices.size()];
      if (segmentIntersects(from, to, current, next, hit)) return true;
    }
  }
  return false;
}

bool Lighting2D::visible(const Vec2& from, const Vec2& to) const { return !segmentBlocked(from, to); }

std::vector<Vec2> Lighting2D::shadowFor(const Light2D& target) const {
  std::vector<Vec2> result;
  if (!target.castsShadows) return result;
  std::vector<Vec2> corners;
  std::vector<std::pair<Vec2, Vec2>> edges;
  for (std::uint32_t id : occluderOrder_) {
    const auto found = occluders_.find(id);
    if (found == occluders_.end()) continue;
    const Occluder2D& occluderValue = found->second;
    if (!occluderValue.enabled) continue;
    for (const Vec2& vertex : occluderValue.vertices) corners.push_back(vertex);
    for (const auto& edge : occluderValue.edges()) edges.push_back(edge);
  }
  for (const ShadowCaster& caster : casters_) {
    for (const Vec2& vertex : caster.vertices) corners.push_back(vertex);
    for (std::size_t index = 0; index < caster.vertices.size(); ++index) {
      edges.emplace_back(caster.vertices[index], caster.vertices[(index + 1) % caster.vertices.size()]);
    }
  }
  if (corners.empty()) return result;

  const int rays = settings_.shadowRayCount < 8 ? 8 : settings_.shadowRayCount;
  std::vector<Scalar> angles;
  angles.reserve(corners.size() * 3 + static_cast<std::size_t>(rays));
  for (const Vec2& corner : corners) {
    const Vec2 direction = corner - target.position;
    const Scalar base = std::atan2(direction.y, direction.x);
    angles.push_back(base - Scalar{0.0015f});
    angles.push_back(base);
    angles.push_back(base + Scalar{0.0015f});
  }
  for (int index = 0; index < rays; ++index) {
    angles.push_back(static_cast<Scalar>(index) * Scalar{6.2831853f} / static_cast<Scalar>(rays));
  }
  std::sort(angles.begin(), angles.end());
  angles.erase(std::unique(angles.begin(), angles.end(), [](Scalar left, Scalar right) {
                 return (left - right) < Scalar{0.0001f} && (right - left) < Scalar{0.0001f};
               }),
               angles.end());

  for (Scalar angle : angles) {
    const Vec2 direction{std::cos(angle), std::sin(angle)};
    Scalar nearest = settings_.shadowLength;
    Vec2 hit;
    for (const auto& edge : edges) {
      const Vec2 far = target.position + direction * settings_.shadowLength;
      if (!segmentIntersects(target.position, far, edge.first, edge.second, hit)) continue;
      const Scalar distance = (hit - target.position).length();
      if (distance < nearest) nearest = distance;
    }
    result.push_back(target.position + direction * nearest);
  }
  return result;
}

std::vector<ShadowPolygon> Lighting2D::buildShadows() const {
  std::vector<ShadowPolygon> result;
  for (std::uint32_t id : lightOrder_) {
    const auto found = lights_.find(id);
    if (found == lights_.end()) continue;
    const Light2D& target = found->second;
    if (!target.enabled || !target.castsShadows) continue;
    std::vector<Vec2> polygon = shadowFor(target);
    if (polygon.size() < 3) continue;
    ShadowPolygon shadow;
    shadow.lightId = id;
    shadow.vertices = std::move(polygon);
    shadow.opacity = settings_.darkness;
    shadow.color = settings_.ambient;
    result.push_back(std::move(shadow));
  }
  return result;
}

void Lighting2D::draw(DrawList& list) const {
  if (!settings_.enabled) return;
  for (std::uint32_t id : lightOrder_) {
    const auto found = lights_.find(id);
    if (found == lights_.end()) continue;
    const Light2D& target = found->second;
    if (!target.enabled) continue;
    if (target.type == LightType::Ambient || target.type == LightType::Directional) continue;
    const Scalar intensity = effectiveIntensity(target);
    if (intensity <= Scalar{0}) continue;
    const int rings = 4;
    for (int ring = rings; ring >= 1; --ring) {
      const Scalar t = static_cast<Scalar>(ring) / static_cast<Scalar>(rings);
      const Scalar radius = target.radius * t;
      const Scalar alpha = (Scalar{1} - t) * intensity * Scalar{0.22f};
      Color color = target.color;
      color.a = alpha > Scalar{0} ? alpha : Scalar{0};
      list.circle(target.position, radius, color);
    }
  }
}

void Lighting2D::drawShadows(DrawList& list) const {
  const std::vector<ShadowPolygon> shadows = buildShadows();
  for (const ShadowPolygon& shadow : shadows) {
    if (shadow.vertices.size() < 3) continue;
    Color color = shadow.color;
    color.a = shadow.opacity;
    list.polygon(shadow.vertices, color, Color::transparent());
  }
}

void Lighting2D::drawDebug(DrawList& list) const {
  for (std::uint32_t id : lightOrder_) {
    const auto found = lights_.find(id);
    if (found == lights_.end()) continue;
    const Light2D& target = found->second;
    Color color = target.color;
    color.a = Scalar{0.9f};
    list.circle(target.position, Scalar{4}, color);
    list.circle(target.position, target.radius, Color{color.r, color.g, color.b, Scalar{0.12f}});
  }
  for (std::uint32_t id : occluderOrder_) {
    const auto found = occluders_.find(id);
    if (found == occluders_.end()) continue;
    const Occluder2D& target = found->second;
    if (target.vertices.size() < 2) continue;
    list.polyline(target.vertices, Color{1.0f, 0.4f, 0.4f, Scalar{0.9f}}, Scalar{1.5f}, target.closed);
  }
}

void Lighting2D::submit(DrawList& list, const Aabb& view) const {
  (void)view;
  drawShadows(list);
  draw(list);
}

void Lighting2D::setNormalMap(const std::string& lightId, const NormalMapSettings& settings) { normalMaps_[lightId] = settings; }

void Lighting2D::clearNormalMaps() { normalMaps_.clear(); }

}
