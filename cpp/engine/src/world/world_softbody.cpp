#include "b2d/world/world_systems.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

[[nodiscard]] Scalar b2dDistanceSquared(const Vec2& a, const Vec2& b) noexcept {
  const Scalar dx = a.x - b.x;
  const Scalar dy = a.y - b.y;
  return dx * dx + dy * dy;
}

[[nodiscard]] Scalar polygonArea(const std::vector<SoftBodyVertex>& vertices, const std::vector<std::array<int, 3>>& triangles) {
  Scalar total = Scalar{0};
  for (const auto& triangle : triangles) {
    const Vec2 a = vertices[static_cast<std::size_t>(triangle[0])].position;
    const Vec2 b = vertices[static_cast<std::size_t>(triangle[1])].position;
    const Vec2 c = vertices[static_cast<std::size_t>(triangle[2])].position;
    total += std::fabsf((b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)) * Scalar{0.5f};
  }
  return total;
}

[[nodiscard]] bool pointInTriangle(const Vec2& point, const Vec2& a, const Vec2& b, const Vec2& c) noexcept {
  const Scalar d1 = (point.x - b.x) * (a.y - b.y) - (a.x - b.x) * (point.y - b.y);
  const Scalar d2 = (point.x - c.x) * (b.y - c.y) - (b.x - c.x) * (point.y - c.y);
  const Scalar d3 = (point.x - a.x) * (c.y - a.y) - (c.x - a.x) * (point.y - a.y);
  const bool hasNegative = d1 < Scalar{0} || d2 < Scalar{0} || d3 < Scalar{0};
  const bool hasPositive = d1 > Scalar{0} || d2 > Scalar{0} || d3 > Scalar{0};
  return !(hasNegative && hasPositive);
}

}

void SoftBodySystem::buildSprings(SoftBody& body) {
  body.springs.clear();
  const std::size_t count = body.vertices.size();
  body.springs.reserve(count * 4);
  const auto addSpring = [&body](int a, int b, Scalar stiffness) {
    if (a == b) return;
    SoftBodySpring spring{};
    spring.a = a;
    spring.b = b;
    spring.rest = (body.vertices[static_cast<std::size_t>(b)].rest - body.vertices[static_cast<std::size_t>(a)].rest).length();
    spring.stiffness = stiffness;
    spring.damping = body.settings.damping > Scalar{0} ? Scalar{1} - body.settings.damping : Scalar{0.1f};
    body.springs.push_back(spring);
  };
  for (std::size_t index = 0; index < count; ++index) {
    addSpring(static_cast<int>(index), static_cast<int>((index + 1) % count), body.settings.stiffness);
    addSpring(static_cast<int>(index), static_cast<int>((index + 2) % count), body.settings.stiffness * Scalar{0.6f});
  }
  body.area = polygonArea(body.vertices, body.triangles);
}

std::string SoftBodySystem::createBlob(const Vec2& center, Scalar radius, int segments, const SoftBodySettings& settings) {
  SoftBody body{};
  body.id = "soft-" + std::to_string(nextId_++);
  body.settings = settings.iterations > 0 ? settings : settings_;
  const int count = maxOf(segments, 3);
  body.vertices.resize(static_cast<std::size_t>(count));
  for (int index = 0; index < count; ++index) {
    const Scalar angle = static_cast<Scalar>(index) / static_cast<Scalar>(count) * pi * Scalar{2};
    const Vec2 position{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
    SoftBodyVertex& vertex = body.vertices[static_cast<std::size_t>(index)];
    vertex.position = position;
    vertex.previous = position;
    vertex.rest = position;
    vertex.pinned = false;
  }
  for (int index = 1; index + 1 < count; ++index) body.triangles.push_back({0, index, index + 1});
  body.center = center;
  buildSprings(body);
  bodies_.push_back(body);
  return body.id;
}

std::string SoftBodySystem::createBox(const Rect& rect, int subdivisions, const SoftBodySettings& settings) {
  SoftBody body{};
  body.id = "soft-" + std::to_string(nextId_++);
  body.settings = settings.iterations > 0 ? settings : settings_;
  const int columns = maxOf(subdivisions, 1) * 2;
  const int rows = maxOf(subdivisions, 1) * 2;
  body.vertices.reserve(static_cast<std::size_t>((columns + 1) * (rows + 1)));
  for (int row = 0; row <= rows; ++row) {
    for (int column = 0; column <= columns; ++column) {
      const Vec2 position{rect.x + rect.width * static_cast<Scalar>(column) / static_cast<Scalar>(columns),
                          rect.y + rect.height * static_cast<Scalar>(row) / static_cast<Scalar>(rows)};
      SoftBodyVertex vertex{};
      vertex.position = position;
      vertex.previous = position;
      vertex.rest = position;
      body.vertices.push_back(vertex);
    }
  }
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < columns; ++column) {
      const int topLeft = row * (columns + 1) + column;
      const int topRight = topLeft + 1;
      const int bottomLeft = topLeft + columns + 1;
      const int bottomRight = bottomLeft + 1;
      body.triangles.push_back({topLeft, topRight, bottomRight});
      body.triangles.push_back({topLeft, bottomRight, bottomLeft});
    }
  }
  body.center = Vec2{rect.centerX(), rect.centerY()};
  body.springs.clear();
  const auto addSpring = [&body](int a, int b) {
    SoftBodySpring spring{};
    spring.a = a;
    spring.b = b;
    spring.rest = (body.vertices[static_cast<std::size_t>(b)].rest - body.vertices[static_cast<std::size_t>(a)].rest).length();
    spring.stiffness = body.settings.stiffness;
    body.springs.push_back(spring);
  };
  for (int row = 0; row <= rows; ++row) {
    for (int column = 0; column <= columns; ++column) {
      const int index = row * (columns + 1) + column;
      if (column < columns) addSpring(index, index + 1);
      if (row < rows) addSpring(index, index + columns + 1);
      if (column < columns && row < rows) addSpring(index, index + columns + 2);
    }
  }
  body.area = polygonArea(body.vertices, body.triangles);
  bodies_.push_back(body);
  return body.id;
}

std::string SoftBodySystem::createCloth(const Vec2& origin, int columns, int rows, Scalar spacing, const SoftBodySettings& settings) {
  SoftBody body{};
  body.id = "soft-" + std::to_string(nextId_++);
  body.settings = settings.iterations > 0 ? settings : settings_;
  const int columnCount = maxOf(columns, 2);
  const int rowCount = maxOf(rows, 2);
  body.vertices.reserve(static_cast<std::size_t>(columnCount * rowCount));
  for (int row = 0; row < rowCount; ++row) {
    for (int column = 0; column < columnCount; ++column) {
      const Vec2 position{origin.x + static_cast<Scalar>(column) * spacing, origin.y + static_cast<Scalar>(row) * spacing};
      SoftBodyVertex vertex{};
      vertex.position = position;
      vertex.previous = position;
      vertex.rest = position;
      vertex.pinned = row == 0 && (column == 0 || column == columnCount - 1);
      body.vertices.push_back(vertex);
    }
  }
  for (int row = 0; row + 1 < rowCount; ++row) {
    for (int column = 0; column + 1 < columnCount; ++column) {
      const int topLeft = row * columnCount + column;
      const int topRight = topLeft + 1;
      const int bottomLeft = topLeft + columnCount;
      const int bottomRight = bottomLeft + 1;
      body.triangles.push_back({topLeft, topRight, bottomRight});
      body.triangles.push_back({topLeft, bottomRight, bottomLeft});
    }
  }
  body.center = origin;
  body.springs.clear();
  const auto addSpring = [&body](int a, int b) {
    SoftBodySpring spring{};
    spring.a = a;
    spring.b = b;
    spring.rest = (body.vertices[static_cast<std::size_t>(b)].rest - body.vertices[static_cast<std::size_t>(a)].rest).length();
    spring.stiffness = body.settings.stiffness;
    body.springs.push_back(spring);
  };
  for (int row = 0; row < rowCount; ++row) {
    for (int column = 0; column < columnCount; ++column) {
      const int index = row * columnCount + column;
      if (column + 1 < columnCount) addSpring(index, index + 1);
      if (row + 1 < rowCount) addSpring(index, index + columnCount);
    }
  }
  body.area = polygonArea(body.vertices, body.triangles);
  bodies_.push_back(body);
  return body.id;
}

bool SoftBodySystem::remove(const std::string& id) {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const SoftBody& body) { return body.id == id; });
  if (found == bodies_.end()) return false;
  bodies_.erase(found);
  return true;
}

void SoftBodySystem::clear() { bodies_.clear(); }

SoftBody* SoftBodySystem::body(const std::string& id) {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const SoftBody& entry) { return entry.id == id; });
  return found == bodies_.end() ? nullptr : &*found;
}

void SoftBodySystem::applyForce(const std::string& id, const Vec2& force) {
  SoftBody* entry = body(id);
  if (entry == nullptr) return;
  for (auto& vertex : entry->vertices) vertex.acceleration += force;
}

void SoftBodySystem::applyForceAt(const std::string& id, const Vec2& point, Scalar radius, const Vec2& force) {
  SoftBody* entry = body(id);
  if (entry == nullptr || radius <= Scalar{0}) return;
  const Scalar radiusSquared = radius * radius;
  for (auto& vertex : entry->vertices) {
    const Scalar distance = b2dDistanceSquared(vertex.position, point);
    if (distance > radiusSquared) continue;
    const Scalar falloff = Scalar{1} - std::sqrtf(distance) / radius;
    vertex.acceleration += force * falloff;
  }
}

void SoftBodySystem::pin(const std::string& id, int index, const Vec2& position) {
  SoftBody* entry = body(id);
  if (entry == nullptr || index < 0 || index >= static_cast<int>(entry->vertices.size())) return;
  SoftBodyVertex& vertex = entry->vertices[static_cast<std::size_t>(index)];
  vertex.pinned = true;
  vertex.position = position;
  vertex.previous = position;
}

Vec2 SoftBodySystem::centroid(const std::string& id) const {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const SoftBody& entry) { return entry.id == id; });
  if (found == bodies_.end() || found->vertices.empty()) return Vec2{};
  Vec2 total{};
  for (const auto& vertex : found->vertices) total += vertex.position;
  return total / static_cast<Scalar>(found->vertices.size());
}

Rect SoftBodySystem::bounds(const std::string& id) const {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const SoftBody& entry) { return entry.id == id; });
  if (found == bodies_.end() || found->vertices.empty()) return Rect{};
  Scalar minX = found->vertices.front().position.x;
  Scalar minY = found->vertices.front().position.y;
  Scalar maxX = minX;
  Scalar maxY = minY;
  for (const auto& vertex : found->vertices) {
    minX = minOf(minX, vertex.position.x);
    minY = minOf(minY, vertex.position.y);
    maxX = maxOf(maxX, vertex.position.x);
    maxY = maxOf(maxY, vertex.position.y);
  }
  return Rect{minX, minY, maxX - minX, maxY - minY};
}

bool SoftBodySystem::contains(const std::string& id, const Vec2& point) const {
  const auto found = std::find_if(bodies_.begin(), bodies_.end(), [&id](const SoftBody& entry) { return entry.id == id; });
  if (found == bodies_.end()) return false;
  for (const auto& triangle : found->triangles) {
    const Vec2 a = found->vertices[static_cast<std::size_t>(triangle[0])].position;
    const Vec2 b = found->vertices[static_cast<std::size_t>(triangle[1])].position;
    const Vec2 c = found->vertices[static_cast<std::size_t>(triangle[2])].position;
    if (pointInTriangle(point, a, b, c)) return true;
  }
  return false;
}

void SoftBodySystem::collide(SoftBody& body_) {
  for (auto& vertex : body_.vertices) {
    if (vertex.pinned) continue;
    if (vertex.position.x < bounds_.x) vertex.position.x = bounds_.x;
    if (vertex.position.x > bounds_.right()) vertex.position.x = bounds_.right();
    if (vertex.position.y < bounds_.y) vertex.position.y = bounds_.y;
    if (vertex.position.y > bounds_.bottom()) vertex.position.y = bounds_.bottom();
  }
}

void SoftBodySystem::solve(SoftBody& body_, Scalar deltaTime) {
  if (body_.vertices.empty()) return;
  const Scalar gravity = body_.settings.gravity;
  const Scalar damping = clamp01(body_.settings.damping);
  for (auto& vertex : body_.vertices) {
    if (vertex.pinned) {
      vertex.previous = vertex.position;
      vertex.acceleration = Vec2{};
      continue;
    }
    const Vec2 velocity = (vertex.position - vertex.previous) * damping;
    vertex.previous = vertex.position;
    vertex.position += velocity + (vertex.acceleration + Vec2{Scalar{0}, gravity}) * (deltaTime * deltaTime);
    vertex.acceleration = Vec2{};
  }
  const int iterations = maxOf(body_.settings.iterations, 1);
  for (int pass = 0; pass < iterations; ++pass) {
    for (auto& spring : body_.springs) {
      SoftBodyVertex& a = body_.vertices[static_cast<std::size_t>(spring.a)];
      SoftBodyVertex& b = body_.vertices[static_cast<std::size_t>(spring.b)];
      const Vec2 delta = b.position - a.position;
      const Scalar distance = delta.length();
      if (distance <= epsilon) continue;
      const Scalar difference = (distance - spring.rest) / distance * clamp01(spring.stiffness);
      if (!a.pinned && !b.pinned) {
        a.position += delta * (difference * Scalar{0.5f});
        b.position -= delta * (difference * Scalar{0.5f});
      } else if (!a.pinned) {
        a.position += delta * difference;
      } else if (!b.pinned) {
        b.position -= delta * difference;
      }
    }
    if (body_.settings.preserveVolume && body_.area > Scalar{0}) {
      const Scalar currentArea = polygonArea(body_.vertices, body_.triangles);
      if (currentArea > Scalar{0.0001f}) {
        const Scalar ratio = std::sqrtf(body_.area / currentArea);
        Vec2 center{};
        int movable = 0;
        for (const auto& vertex : body_.vertices) {
          center += vertex.position;
          if (!vertex.pinned) ++movable;
        }
        if (movable > 0) {
          center = center / static_cast<Scalar>(body_.vertices.size());
          const Scalar strength = clamp01(body_.settings.pressure) * Scalar{0.5f};
          for (auto& vertex : body_.vertices) {
            if (vertex.pinned) continue;
            vertex.position = center + (vertex.position - center) * (Scalar{1} + (ratio - Scalar{1}) * strength);
          }
        }
      }
    }
    if (body_.settings.collision) collide(body_);
  }
}

void SoftBodySystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  const Scalar step = minOf(deltaTime, Scalar{1.0f / 30.0f});
  for (auto& body_ : bodies_) solve(body_, step);
}

void SoftBodySystem::draw(DrawList& list) const {
  for (const auto& body_ : bodies_) {
    if (body_.vertices.empty()) continue;
    for (const auto& triangle : body_.triangles) {
      std::vector<Vec2> points{body_.vertices[static_cast<std::size_t>(triangle[0])].position, body_.vertices[static_cast<std::size_t>(triangle[1])].position,
                               body_.vertices[static_cast<std::size_t>(triangle[2])].position};
      list.polygon(points, body_.color);
    }
  }
}

SaveValue SoftBodySystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& body_ : bodies_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(body_.id);
    item["iterations"] = SaveValue::makeNumber(body_.settings.iterations);
    item["gravity"] = SaveValue::makeNumber(body_.settings.gravity);
    item["pressure"] = SaveValue::makeNumber(body_.settings.pressure);
    item["area"] = SaveValue::makeNumber(body_.area);
    SaveValue vertices = SaveValue::makeArray();
    for (const auto& vertex : body_.vertices) {
      SaveValue point = SaveValue::makeObject();
      point["x"] = SaveValue::makeNumber(vertex.position.x);
      point["y"] = SaveValue::makeNumber(vertex.position.y);
      point["rx"] = SaveValue::makeNumber(vertex.rest.x);
      point["ry"] = SaveValue::makeNumber(vertex.rest.y);
      point["pinned"] = SaveValue::makeBool(vertex.pinned);
      vertices.push(point);
    }
    item["vertices"] = vertices;
    SaveValue springs = SaveValue::makeArray();
    for (const auto& spring : body_.springs) {
      SaveValue entry = SaveValue::makeObject();
      entry["a"] = SaveValue::makeNumber(spring.a);
      entry["b"] = SaveValue::makeNumber(spring.b);
      entry["rest"] = SaveValue::makeNumber(spring.rest);
      entry["stiffness"] = SaveValue::makeNumber(spring.stiffness);
      springs.push(entry);
    }
    item["springs"] = springs;
    SaveValue triangles = SaveValue::makeArray();
    for (const auto& triangle : body_.triangles) {
      SaveValue entry = SaveValue::makeArray();
      entry.push(SaveValue::makeNumber(triangle[0]));
      entry.push(SaveValue::makeNumber(triangle[1]));
      entry.push(SaveValue::makeNumber(triangle[2]));
      triangles.push(entry);
    }
    item["triangles"] = triangles;
    list.push(item);
  }
  value["bodies"] = list;
  return value;
}

bool SoftBodySystem::deserialize(const SaveValue& value) {
  if (!value.isObject() || !value.has("bodies")) return false;
  clear();
  for (const auto& item : value["bodies"].array) {
    SoftBody body_{};
    body_.id = item["id"].asString();
    if (body_.id.empty()) continue;
    body_.settings = settings_;
    body_.settings.iterations = static_cast<int>(item["iterations"].asNumber(body_.settings.iterations));
    body_.settings.gravity = static_cast<Scalar>(item["gravity"].asNumber(body_.settings.gravity));
    body_.settings.pressure = static_cast<Scalar>(item["pressure"].asNumber(body_.settings.pressure));
    body_.area = static_cast<Scalar>(item["area"].asNumber(0));
    if (item.has("vertices") && item["vertices"].isArray()) {
      for (const auto& point : item["vertices"].array) {
        SoftBodyVertex vertex{};
        vertex.position = Vec2{static_cast<Scalar>(point["x"].asNumber(0)), static_cast<Scalar>(point["y"].asNumber(0))};
        vertex.previous = vertex.position;
        vertex.rest = Vec2{static_cast<Scalar>(point["rx"].asNumber(0)), static_cast<Scalar>(point["ry"].asNumber(0))};
        vertex.pinned = point["pinned"].asBool(false);
        body_.vertices.push_back(vertex);
      }
    }
    if (item.has("springs") && item["springs"].isArray()) {
      for (const auto& entry : item["springs"].array) {
        SoftBodySpring spring{};
        spring.a = static_cast<int>(entry["a"].asNumber(0));
        spring.b = static_cast<int>(entry["b"].asNumber(0));
        spring.rest = static_cast<Scalar>(entry["rest"].asNumber(0));
        spring.stiffness = static_cast<Scalar>(entry["stiffness"].asNumber(1.0));
        body_.springs.push_back(spring);
      }
    }
    if (item.has("triangles") && item["triangles"].isArray()) {
      for (const auto& entry : item["triangles"].array) {
        if (entry.array.size() != 3) continue;
        body_.triangles.push_back({static_cast<int>(entry.array[0].asNumber(0)), static_cast<int>(entry.array[1].asNumber(0)),
                                   static_cast<int>(entry.array[2].asNumber(0))});
      }
    }
    if (body_.vertices.empty()) continue;
    bodies_.push_back(body_);
  }
  return true;
}

}
