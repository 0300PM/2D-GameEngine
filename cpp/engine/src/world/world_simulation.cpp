#include "b2d/world/world_systems.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

[[nodiscard]] Scalar mixScalar(Scalar from, Scalar to, Scalar t) noexcept { return from + (to - from) * clamp01(t); }

[[nodiscard]] Color mixColor(const Color& from, const Color& to, Scalar t) noexcept {
  const Scalar factor = clamp01(t);
  return Color{from.r + (to.r - from.r) * factor, from.g + (to.g - from.g) * factor, from.b + (to.b - from.b) * factor,
               from.a + (to.a - from.a) * factor};
}

[[nodiscard]] Scalar b2dDistanceSquared(const Vec2& a, const Vec2& b) noexcept {
  const Scalar dx = a.x - b.x;
  const Scalar dy = a.y - b.y;
  return dx * dx + dy * dy;
}

[[nodiscard]] Vec2 normalizedOr(const Vec2& value, const Vec2& fallback) noexcept {
  const Scalar length = value.length();
  if (length <= epsilon) return fallback;
  return Vec2{value.x / length, value.y / length};
}

[[nodiscard]] Scalar cross(const Vec2& a, const Vec2& b) noexcept { return a.x * b.y - a.y * b.x; }

}

FogOfWar::FogOfWar(const FogSettings& settings) { configure(settings); }

void FogOfWar::configure(const FogSettings& settings) {
  settings_ = settings;
  settings_.cellSize = maxOf(settings_.cellSize, 1);
  const std::size_t total = static_cast<std::size_t>(maxOf(settings_.width, 0)) * static_cast<std::size_t>(maxOf(settings_.height, 0));
  visible_.assign(total, 0);
  explored_.assign(total, 0);
}

void FogOfWar::reset() {
  visible_.assign(visible_.size(), std::uint8_t{0});
  explored_.assign(explored_.size(), std::uint8_t{0});
}

void FogOfWar::clearExplored() { explored_.assign(explored_.size(), std::uint8_t{0}); }

bool FogOfWar::inBounds(int x, int y) const { return x >= 0 && y >= 0 && x < settings_.width && y < settings_.height; }

void FogOfWar::reveal(int cellX, int cellY) {
  if (!inBounds(cellX, cellY)) return;
  const std::size_t index = static_cast<std::size_t>(cellY) * static_cast<std::size_t>(settings_.width) + static_cast<std::size_t>(cellX);
  visible_[index] = 1;
  explored_[index] = 1;
}

void FogOfWar::revealCircle(Scalar worldX, Scalar worldY, Scalar radius) {
  if (!configured() || radius <= Scalar{0}) return;
  const Scalar cell = static_cast<Scalar>(settings_.cellSize);
  const int centerX = static_cast<int>(std::floorf(worldX / cell));
  const int centerY = static_cast<int>(std::floorf(worldY / cell));
  const int extent = static_cast<int>(std::ceilf(radius / cell));
  const Scalar radiusSquared = radius * radius;
  for (int y = centerY - extent; y <= centerY + extent; ++y) {
    for (int x = centerX - extent; x <= centerX + extent; ++x) {
      const Scalar dx = static_cast<Scalar>(x) * cell + cell * Scalar{0.5f} - worldX;
      const Scalar dy = static_cast<Scalar>(y) * cell + cell * Scalar{0.5f} - worldY;
      if (dx * dx + dy * dy > radiusSquared) continue;
      if (settings_.shape == FogRevealShape::Square && (std::fabsf(dx) > radius || std::fabsf(dy) > radius)) continue;
      reveal(x, y);
    }
  }
}

void FogOfWar::revealRect(const Rect& area) {
  if (!configured()) return;
  const Scalar cell = static_cast<Scalar>(settings_.cellSize);
  const int minX = static_cast<int>(std::floorf(area.x / cell));
  const int minY = static_cast<int>(std::floorf(area.y / cell));
  const int maxX = static_cast<int>(std::ceilf(area.right() / cell));
  const int maxY = static_cast<int>(std::ceilf(area.bottom() / cell));
  for (int y = minY; y < maxY; ++y) {
    for (int x = minX; x < maxX; ++x) reveal(x, y);
  }
}

void FogOfWar::revealCone(const Vec2& origin, Scalar angle, Scalar radius) {
  if (!configured() || radius <= Scalar{0}) return;
  const Scalar cell = static_cast<Scalar>(settings_.cellSize);
  const int centerX = static_cast<int>(std::floorf(origin.x / cell));
  const int centerY = static_cast<int>(std::floorf(origin.y / cell));
  const int extent = static_cast<int>(std::ceilf(radius / cell));
  const Scalar halfAngle = settings_.visionAngle * Scalar{0.5f};
  for (int y = centerY - extent; y <= centerY + extent; ++y) {
    for (int x = centerX - extent; x <= centerX + extent; ++x) {
      const Vec2 point{static_cast<Scalar>(x) * cell + cell * Scalar{0.5f}, static_cast<Scalar>(y) * cell + cell * Scalar{0.5f}};
      const Vec2 delta = point - origin;
      if (delta.length() > radius) continue;
      const Scalar deltaAngle = std::atan2f(delta.y, delta.x) - angle;
      Scalar wrapped = static_cast<Scalar>(std::atan2f(std::sin(deltaAngle), std::cos(deltaAngle)));
      if (std::fabsf(wrapped) > halfAngle) continue;
      reveal(x, y);
    }
  }
}

void FogOfWar::hide(int cellX, int cellY) {
  if (!inBounds(cellX, cellY)) return;
  visible_[static_cast<std::size_t>(cellY) * static_cast<std::size_t>(settings_.width) + static_cast<std::size_t>(cellX)] = 0;
}

bool FogOfWar::visible(int cellX, int cellY) const {
  if (!inBounds(cellX, cellY)) return false;
  return visible_[static_cast<std::size_t>(cellY) * static_cast<std::size_t>(settings_.width) + static_cast<std::size_t>(cellX)] != 0;
}

bool FogOfWar::explored(int cellX, int cellY) const {
  if (!inBounds(cellX, cellY)) return false;
  return explored_[static_cast<std::size_t>(cellY) * static_cast<std::size_t>(settings_.width) + static_cast<std::size_t>(cellX)] != 0;
}

bool FogOfWar::visibleWorld(const Vec2& world) const {
  const Scalar cell = static_cast<Scalar>(settings_.cellSize);
  return visible(static_cast<int>(std::floorf(world.x / cell)), static_cast<int>(std::floorf(world.y / cell)));
}

Scalar FogOfWar::visibilityAt(const Vec2& world) const {
  if (!configured()) return Scalar{1};
  if (visibleWorld(world)) return Scalar{1};
  const Scalar cell = static_cast<Scalar>(settings_.cellSize);
  const int x = static_cast<int>(std::floorf(world.x / cell));
  const int y = static_cast<int>(std::floorf(world.y / cell));
  if (settings_.rememberExplored && explored(x, y)) return Scalar{1} - settings_.exploredAlpha;
  return Scalar{0};
}

std::size_t FogOfWar::visibleCount() const {
  return static_cast<std::size_t>(std::count_if(visible_.begin(), visible_.end(), [](std::uint8_t value) { return value != 0; }));
}

std::size_t FogOfWar::exploredCount() const {
  return static_cast<std::size_t>(std::count_if(explored_.begin(), explored_.end(), [](std::uint8_t value) { return value != 0; }));
}

void FogOfWar::update(Scalar deltaTime) { time_ += maxOf(deltaTime, Scalar{0}); }

void FogOfWar::draw(DrawList& list, const Rect& viewport) const {
  if (!configured()) return;
  const Scalar cell = static_cast<Scalar>(settings_.cellSize);
  const int startX = maxOf(0, static_cast<int>(std::floorf(viewport.x / cell)));
  const int startY = maxOf(0, static_cast<int>(std::floorf(viewport.y / cell)));
  const int endX = minOf(settings_.width, static_cast<int>(std::ceilf(viewport.right() / cell)));
  const int endY = minOf(settings_.height, static_cast<int>(std::ceilf(viewport.bottom() / cell)));
  Color fog = settings_.fogColor;
  for (int y = startY; y < endY; ++y) {
    for (int x = startX; x < endX; ++x) {
      if (visible(x, y)) continue;
      const bool seen = explored(x, y);
      if (seen && !settings_.rememberExplored) continue;
      Color tint = fog;
      tint.a = clamp01(fog.a * (seen ? settings_.exploredAlpha : settings_.fogAlpha));
      list.rect(Rect{static_cast<Scalar>(x) * cell, static_cast<Scalar>(y) * cell, cell + Scalar{0.5f}, cell + Scalar{0.5f}}, tint);
    }
  }
}

std::string FogOfWar::toAscii() const {
  std::string text;
  for (int y = 0; y < settings_.height; ++y) {
    for (int x = 0; x < settings_.width; ++x) text += visible(x, y) ? '.' : (explored(x, y) ? 'o' : '#');
    text += '\n';
  }
  return text;
}

SaveValue FogOfWar::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["width"] = SaveValue::makeNumber(settings_.width);
  value["height"] = SaveValue::makeNumber(settings_.height);
  value["cellSize"] = SaveValue::makeNumber(settings_.cellSize);
  value["fogAlpha"] = SaveValue::makeNumber(settings_.fogAlpha);
  value["exploredAlpha"] = SaveValue::makeNumber(settings_.exploredAlpha);
  value["rememberExplored"] = SaveValue::makeBool(settings_.rememberExplored);
  std::string visiblePacked;
  visiblePacked.reserve(visible_.size());
  for (const std::uint8_t entry : visible_) visiblePacked += static_cast<char>('0' + entry);
  value["visible"] = SaveValue::makeString(visiblePacked);
  std::string exploredPacked;
  exploredPacked.reserve(explored_.size());
  for (const std::uint8_t entry : explored_) exploredPacked += static_cast<char>('0' + entry);
  value["explored"] = SaveValue::makeString(exploredPacked);
  return value;
}

bool FogOfWar::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  FogSettings settings = settings_;
  settings.width = static_cast<int>(value["width"].asNumber(settings.width));
  settings.height = static_cast<int>(value["height"].asNumber(settings.height));
  settings.cellSize = static_cast<int>(value["cellSize"].asNumber(settings.cellSize));
  settings.fogAlpha = static_cast<Scalar>(value["fogAlpha"].asNumber(settings.fogAlpha));
  settings.exploredAlpha = static_cast<Scalar>(value["exploredAlpha"].asNumber(settings.exploredAlpha));
  settings.rememberExplored = value["rememberExplored"].asBool(settings.rememberExplored);
  configure(settings);
  const std::string visiblePacked = value["visible"].asString();
  const std::string exploredPacked = value["explored"].asString();
  if (visiblePacked.size() != visible_.size() || exploredPacked.size() != explored_.size()) return false;
  for (std::size_t index = 0; index < visible_.size(); ++index) {
    visible_[index] = visiblePacked[index] == '1' ? 1 : 0;
    explored_[index] = exploredPacked[index] == '1' ? 1 : 0;
  }
  return true;
}

void DestructionSystem::registerObject(const std::string& id, const Rect& area, Scalar health, bool indestructible) {
  for (auto& object : objects_) {
    if (object.id == id) {
      object.area = area;
      object.health = health;
      object.maximum = maxOf(health, Scalar{0.0001f});
      object.indestructible = indestructible;
      object.intact = true;
      return;
    }
  }
  TrackedObject object{};
  object.id = id;
  object.area = area;
  object.health = health;
  object.maximum = maxOf(health, Scalar{0.0001f});
  object.intact = true;
  object.indestructible = indestructible;
  objects_.push_back(object);
}

bool DestructionSystem::destroy(const std::string& id, const Vec2& impact, Scalar force) {
  TrackedObject* object = find(id);
  if (object == nullptr || !object->intact || object->indestructible) return false;
  object->intact = false;
  object->health = Scalar{0};
  ++destroyedCount_;
  DestructionEvent event{};
  event.objectId = id;
  event.position = Vec2{object->area.centerX(), object->area.centerY()};
  event.force = force;
  event.pieces = settings_.spawnFragments ? maxOf(settings_.pieces, 1) : 0;
  events_.push_back(event);
  if (onDestroyed_) onDestroyed_(event);
  if (!settings_.spawnFragments) return true;
  const int pieces = maxOf(settings_.pieces, 1);
  const Vec2 center{object->area.centerX(), object->area.centerY()};
  for (int index = 0; index < pieces; ++index) {
    Fragment fragment{};
    fragment.id = "fragment-" + std::to_string(nextFragment_++);
    fragment.sourceId = id;
    fragment.size = Vec2{maxOf(object->area.width / static_cast<Scalar>(pieces), settings_.minPieceSize),
                         maxOf(object->area.height / static_cast<Scalar>(maxOf(pieces / 2, 1)), settings_.minPieceSize)};
    fragment.position = Vec2{object->area.x + (static_cast<Scalar>(index) + Scalar{0.5f}) * fragment.size.x,
                             object->area.y + static_cast<Scalar>(random_.range(Scalar{0}, Scalar{1})) * object->area.height};
    const Vec2 direction = normalizedOr(fragment.position - impact, Vec2{random_.range(Scalar{-1}, Scalar{1}), Scalar{-1}});
    fragment.velocity = direction * settings_.impulse * force + Vec2{random_.range(Scalar{-40}, Scalar{40}), random_.range(Scalar{-160}, Scalar{-20})};
    fragment.rotation = random_.range(Scalar{0}, pi * Scalar{2});
    fragment.angularVelocity = random_.range(Scalar{-6}, Scalar{6});
    fragment.color = settings_.debrisColor;
    fragment.lifetime = settings_.lifetime;
    fragment.gravity = settings_.gravity;
    fragments_.push_back(fragment);
  }
  (void)center;
  return true;
}

bool DestructionSystem::damage(const std::string& id, Scalar amount, const Vec2& impact) {
  TrackedObject* object = find(id);
  if (object == nullptr || !object->intact || object->indestructible || amount <= Scalar{0}) return false;
  object->health -= amount;
  if (object->health <= Scalar{0}) return destroy(id, impact, Scalar{1});
  return true;
}

bool DestructionSystem::intact(const std::string& id) const {
  const auto found = std::find_if(objects_.begin(), objects_.end(), [&id](const TrackedObject& object) { return object.id == id; });
  return found != objects_.end() && found->intact;
}

Scalar DestructionSystem::health(const std::string& id) const {
  const auto found = std::find_if(objects_.begin(), objects_.end(), [&id](const TrackedObject& object) { return object.id == id; });
  return found == objects_.end() ? Scalar{0} : found->health;
}

void DestructionSystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  for (auto& fragment : fragments_) {
    fragment.age += deltaTime;
    fragment.velocity.y += fragment.gravity * deltaTime;
    fragment.velocity = fragment.velocity * (Scalar{1} - minOf(fragment.drag, Scalar{1}));
    fragment.position += fragment.velocity * deltaTime;
    fragment.rotation += fragment.angularVelocity * deltaTime;
    if (fragment.solid) {
      const Scalar halfWidth = fragment.size.x * Scalar{0.5f};
      const Scalar halfHeight = fragment.size.y * Scalar{0.5f};
      if (fragment.position.x - halfWidth < bounds_.x) {
        fragment.position.x = bounds_.x + halfWidth;
        fragment.velocity.x = -fragment.velocity.x * Scalar{0.4f};
      } else if (fragment.position.x + halfWidth > bounds_.right()) {
        fragment.position.x = bounds_.right() - halfWidth;
        fragment.velocity.x = -fragment.velocity.x * Scalar{0.4f};
      }
      if (fragment.position.y + halfHeight > bounds_.bottom()) {
        fragment.position.y = bounds_.bottom() - halfHeight;
        fragment.velocity.y = -fragment.velocity.y * Scalar{0.25f};
        fragment.velocity.x *= Scalar{0.8f};
        fragment.angularVelocity *= Scalar{0.85f};
      }
    }
  }
  fragments_.erase(std::remove_if(fragments_.begin(), fragments_.end(), [](const Fragment& fragment) { return fragment.age >= fragment.lifetime; }),
                   fragments_.end());
}

void DestructionSystem::draw(DrawList& list) const {
  for (const auto& fragment : fragments_) {
    const Scalar fade = fragment.lifetime > Scalar{0} ? clamp01(Scalar{1} - fragment.age / fragment.lifetime) : Scalar{1};
    Color tint = fragment.color;
    tint.a = clamp01(tint.a * fade);
    Transform transform{};
    transform.position = fragment.position;
    transform.rotation = fragment.rotation;
    list.rect(Rect{fragment.position.x - fragment.size.x * Scalar{0.5f}, fragment.position.y - fragment.size.y * Scalar{0.5f}, fragment.size.x, fragment.size.y},
              tint, transform);
  }
}

void DestructionSystem::clear() {
  objects_.clear();
  fragments_.clear();
  events_.clear();
  destroyedCount_ = 0;
}

DestructionSystem::TrackedObject* DestructionSystem::find(const std::string& id) {
  const auto found = std::find_if(objects_.begin(), objects_.end(), [&id](const TrackedObject& object) { return object.id == id; });
  return found == objects_.end() ? nullptr : &*found;
}

SaveValue DestructionSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& object : objects_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(object.id);
    item["x"] = SaveValue::makeNumber(object.area.x);
    item["y"] = SaveValue::makeNumber(object.area.y);
    item["w"] = SaveValue::makeNumber(object.area.width);
    item["h"] = SaveValue::makeNumber(object.area.height);
    item["health"] = SaveValue::makeNumber(object.health);
    item["maximum"] = SaveValue::makeNumber(object.maximum);
    item["intact"] = SaveValue::makeBool(object.intact);
    item["indestructible"] = SaveValue::makeBool(object.indestructible);
    list.push(item);
  }
  value["objects"] = list;
  value["destroyed"] = SaveValue::makeNumber(static_cast<double>(destroyedCount_));
  return value;
}

bool DestructionSystem::deserialize(const SaveValue& value) {
  if (!value.isObject() || !value.has("objects")) return false;
  objects_.clear();
  fragments_.clear();
  for (const auto& item : value["objects"].array) {
    TrackedObject object{};
    object.id = item["id"].asString();
    if (object.id.empty()) continue;
    object.area = Rect{static_cast<Scalar>(item["x"].asNumber(0)), static_cast<Scalar>(item["y"].asNumber(0)), static_cast<Scalar>(item["w"].asNumber(1)),
                       static_cast<Scalar>(item["h"].asNumber(1))};
    object.health = static_cast<Scalar>(item["health"].asNumber(1.0));
    object.maximum = static_cast<Scalar>(item["maximum"].asNumber(1.0));
    object.intact = item["intact"].asBool(true);
    object.indestructible = item["indestructible"].asBool(false);
    objects_.push_back(object);
  }
  destroyedCount_ = static_cast<std::size_t>(maxOf(static_cast<int>(value["destroyed"].asNumber(0)), 0));
  return true;
}

std::string RopeSystem::create(const Vec2& start, const Vec2& end, const RopeSettings& settings) {
  Rope rope{};
  rope.id = "rope-" + std::to_string(nextId_++);
  rope.settings = settings.segments > 1 ? settings : settings_;
  const int segments = maxOf(rope.settings.segments, 1);
  rope.nodes.resize(static_cast<std::size_t>(segments) + 1);
  const Scalar distance = (end - start).length();
  const Vec2 step = distance > epsilon ? (end - start) / static_cast<Scalar>(segments) : Vec2{rope.settings.segmentLength, Scalar{0}};
  for (int index = 0; index <= segments; ++index) {
    RopeNode& node = rope.nodes[static_cast<std::size_t>(index)];
    node.position = start + step * static_cast<Scalar>(index);
    node.previous = node.position;
    node.pinned = index == 0;
  }
  ropes_.push_back(rope);
  return rope.id;
}

std::string RopeSystem::createChain(const std::vector<Vec2>& anchors, const RopeSettings& settings) {
  if (anchors.empty()) return {};
  std::string first;
  for (std::size_t index = 1; index < anchors.size(); ++index) {
    RopeSettings local = settings.segments > 1 ? settings : settings_;
    const Scalar distance = (anchors[index] - anchors[index - 1]).length();
    local.segments = maxOf(static_cast<int>(std::lroundf(distance / maxOf(local.segmentLength, Scalar{1})) + 1), 1);
    const std::string id = create(anchors[index - 1], anchors[index], local);
    if (first.empty()) first = id;
    if (Rope* rope = this->rope(id)) rope->nodes.back().pinned = true;
  }
  return first;
}

bool RopeSystem::remove(const std::string& id) {
  const auto found = std::find_if(ropes_.begin(), ropes_.end(), [&id](const Rope& rope) { return rope.id == id; });
  if (found == ropes_.end()) return false;
  ropes_.erase(found);
  return true;
}

void RopeSystem::clear() { ropes_.clear(); }

Rope* RopeSystem::rope(const std::string& id) {
  const auto found = std::find_if(ropes_.begin(), ropes_.end(), [&id](const Rope& entry) { return entry.id == id; });
  return found == ropes_.end() ? nullptr : &*found;
}

void RopeSystem::pin(const std::string& id, int index, const Vec2& position) {
  Rope* entry = rope(id);
  if (entry == nullptr || index < 0 || index >= static_cast<int>(entry->nodes.size())) return;
  RopeNode& node = entry->nodes[static_cast<std::size_t>(index)];
  node.pinned = true;
  node.position = position;
  node.previous = position;
}

void RopeSystem::unpin(const std::string& id, int index) {
  Rope* entry = rope(id);
  if (entry == nullptr || index < 0 || index >= static_cast<int>(entry->nodes.size())) return;
  entry->nodes[static_cast<std::size_t>(index)].pinned = false;
}

void RopeSystem::movePinned(const std::string& id, int index, const Vec2& position) {
  Rope* entry = rope(id);
  if (entry == nullptr || index < 0 || index >= static_cast<int>(entry->nodes.size())) return;
  RopeNode& node = entry->nodes[static_cast<std::size_t>(index)];
  node.previous = node.position;
  node.position = position;
}

void RopeSystem::applyForce(const std::string& id, int index, const Vec2& force) {
  Rope* entry = rope(id);
  if (entry == nullptr || index < 0 || index >= static_cast<int>(entry->nodes.size())) return;
  entry->nodes[static_cast<std::size_t>(index)].acceleration += force;
}

void RopeSystem::cut(const std::string& id, int index) {
  Rope* entry = rope(id);
  if (entry == nullptr || entry->broken) return;
  if (index < 0 || index >= static_cast<int>(entry->nodes.size()) - 1) return;
  entry->broken = true;
  entry->brokenAt = index;
  entry->nodes[static_cast<std::size_t>(index)].pinned = false;
  entry->nodes[static_cast<std::size_t>(index + 1)].pinned = false;
}

Vec2 RopeSystem::nodePosition(const std::string& id, int index) const {
  const auto found = std::find_if(ropes_.begin(), ropes_.end(), [&id](const Rope& entry) { return entry.id == id; });
  if (found == ropes_.end() || index < 0 || index >= static_cast<int>(found->nodes.size())) return Vec2{};
  return found->nodes[static_cast<std::size_t>(index)].position;
}

Vec2 RopeSystem::center(const std::string& id) const {
  const auto found = std::find_if(ropes_.begin(), ropes_.end(), [&id](const Rope& entry) { return entry.id == id; });
  if (found == ropes_.end() || found->nodes.empty()) return Vec2{};
  Vec2 total{};
  for (const auto& node : found->nodes) total += node.position;
  return total / static_cast<Scalar>(found->nodes.size());
}

Scalar RopeSystem::length(const std::string& id) const {
  const auto found = std::find_if(ropes_.begin(), ropes_.end(), [&id](const Rope& entry) { return entry.id == id; });
  if (found == ropes_.end() || found->nodes.size() < 2) return Scalar{0};
  Scalar total = Scalar{0};
  for (std::size_t index = 1; index < found->nodes.size(); ++index) total += (found->nodes[index].position - found->nodes[index - 1].position).length();
  return total;
}

void RopeSystem::solveSegment(Rope& entry, int first, int second) {
  RopeNode& a = entry.nodes[static_cast<std::size_t>(first)];
  RopeNode& b = entry.nodes[static_cast<std::size_t>(second)];
  const Vec2 delta = b.position - a.position;
  const Scalar distance = delta.length();
  if (distance <= epsilon) return;
  const Scalar difference = (distance - entry.settings.segmentLength) / distance;
  const Scalar stiffness = clamp01(entry.settings.stiffness);
  if (!a.pinned && !b.pinned) {
    const Vec2 correction = delta * (difference * Scalar{0.5f} * stiffness);
    a.position += correction;
    b.position -= correction;
  } else if (!a.pinned) {
    a.position += delta * (difference * stiffness);
  } else if (!b.pinned) {
    b.position -= delta * (difference * stiffness);
  }
  if (entry.settings.breakingForce > Scalar{0} && distance > entry.settings.segmentLength + entry.settings.breakingForce) {
    entry.broken = true;
    entry.brokenAt = first;
  }
}

void RopeSystem::solve(Rope& entry, Scalar deltaTime) {
  if (entry.nodes.empty()) return;
  const Scalar gravity = entry.settings.gravity;
  const Scalar damping = clamp01(entry.settings.damping);
  for (auto& node : entry.nodes) {
    if (node.pinned) {
      node.previous = node.position;
      node.acceleration = Vec2{};
      continue;
    }
    const Vec2 velocity = (node.position - node.previous) * damping;
    node.previous = node.position;
    node.position += velocity + (node.acceleration + Vec2{Scalar{0}, gravity}) * (deltaTime * deltaTime);
    node.acceleration = Vec2{};
  }
  const int iterations = maxOf(entry.settings.iterations, 1);
  for (int pass = 0; pass < iterations; ++pass) {
    const std::size_t limit = entry.broken && entry.brokenAt >= 0 ? static_cast<std::size_t>(entry.brokenAt) + 1 : entry.nodes.size() - 1;
    for (std::size_t index = 0; index + 1 < limit; ++index) solveSegment(entry, static_cast<int>(index), static_cast<int>(index + 1));
    if (entry.broken && entry.brokenAt >= 0 && static_cast<std::size_t>(entry.brokenAt) + 2 < entry.nodes.size()) {
      for (std::size_t index = static_cast<std::size_t>(entry.brokenAt) + 1; index + 1 < entry.nodes.size(); ++index) {
        solveSegment(entry, static_cast<int>(index), static_cast<int>(index + 1));
      }
    }
  }
}

void RopeSystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  const Scalar step = minOf(deltaTime, Scalar{1.0f / 30.0f});
  for (auto& entry : ropes_) solve(entry, step);
}

std::vector<std::string> RopeSystem::query(const Vec2& point, Scalar radius) const {
  std::vector<std::string> list;
  const Scalar radiusSquared = radius * radius;
  for (const auto& entry : ropes_) {
    for (const auto& node : entry.nodes) {
      if (b2dDistanceSquared(node.position, point) <= radiusSquared) {
        list.push_back(entry.id);
        break;
      }
    }
  }
  return list;
}

void RopeSystem::draw(DrawList& list) const {
  for (const auto& entry : ropes_) {
    if (entry.nodes.size() < 2) continue;
    std::vector<Vec2> points;
    points.reserve(entry.nodes.size());
    for (const auto& node : entry.nodes) points.push_back(node.position);
    if (entry.broken && entry.brokenAt >= 0 && static_cast<std::size_t>(entry.brokenAt) + 1 < points.size()) {
      std::vector<Vec2> first(points.begin(), points.begin() + static_cast<std::ptrdiff_t>(entry.brokenAt) + 1);
      std::vector<Vec2> second(points.begin() + static_cast<std::ptrdiff_t>(entry.brokenAt) + 1, points.end());
      if (first.size() >= 2) list.polyline(first, entry.color, entry.thickness, false);
      if (second.size() >= 2) list.polyline(second, entry.color, entry.thickness, false);
    } else {
      list.polyline(points, entry.color, entry.thickness, false);
    }
  }
}

SaveValue RopeSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& entry : ropes_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(entry.id);
    item["broken"] = SaveValue::makeBool(entry.broken);
    item["brokenAt"] = SaveValue::makeNumber(entry.brokenAt);
    item["segmentLength"] = SaveValue::makeNumber(entry.settings.segmentLength);
    SaveValue nodes = SaveValue::makeArray();
    for (const auto& node : entry.nodes) {
      SaveValue point = SaveValue::makeObject();
      point["x"] = SaveValue::makeNumber(node.position.x);
      point["y"] = SaveValue::makeNumber(node.position.y);
      point["pinned"] = SaveValue::makeBool(node.pinned);
      nodes.push(point);
    }
    item["nodes"] = nodes;
    list.push(item);
  }
  value["ropes"] = list;
  return value;
}

bool RopeSystem::deserialize(const SaveValue& value) {
  if (!value.isObject() || !value.has("ropes")) return false;
  clear();
  for (const auto& item : value["ropes"].array) {
    Rope entry{};
    entry.id = item["id"].asString();
    if (entry.id.empty()) continue;
    entry.broken = item["broken"].asBool(false);
    entry.brokenAt = static_cast<int>(item["brokenAt"].asNumber(-1));
    entry.settings = settings_;
    entry.settings.segmentLength = static_cast<Scalar>(item["segmentLength"].asNumber(settings_.segmentLength));
    if (item.has("nodes") && item["nodes"].isArray()) {
      for (const auto& point : item["nodes"].array) {
        RopeNode node{};
        node.position = Vec2{static_cast<Scalar>(point["x"].asNumber(0)), static_cast<Scalar>(point["y"].asNumber(0))};
        node.previous = node.position;
        node.pinned = point["pinned"].asBool(false);
        entry.nodes.push_back(node);
      }
    }
    if (entry.nodes.size() < 2) continue;
    entry.settings.segments = static_cast<int>(entry.nodes.size()) - 1;
    ropes_.push_back(entry);
  }
  return true;
}

}
