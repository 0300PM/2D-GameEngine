#pragma once

#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <limits>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class NavCell : std::uint8_t { Blocked = 0, Walkable = 1, Slow = 2, Water = 3 };

struct NavGridSettings {
  int width = 0;
  int height = 0;
  Scalar cellSize = Scalar{32};
  Vec2 origin{};
  bool diagonal = true;
  Scalar diagonalCost = Scalar{1.41421356f};
  Scalar slowCost = Scalar{2};
  Scalar waterCost = Scalar{4};
};

struct NavPath {
  std::vector<Vec2> points;
  Scalar cost = Scalar{0};
  bool complete = false;
  bool empty() const noexcept { return points.empty(); }
  std::size_t size() const noexcept { return points.size(); }
};

struct NavGridStats {
  int width = 0;
  int height = 0;
  int walkable = 0;
  int blocked = 0;
  int components = 0;
  std::uint32_t revision = 0;
};

class NavGrid {
 public:
  NavGrid() = default;
  explicit NavGrid(const NavGridSettings& settings) { resize(settings); }

  void resize(const NavGridSettings& settings);
  [[nodiscard]] const NavGridSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] NavGridSettings& settings() noexcept { return settings_; }
  [[nodiscard]] int width() const noexcept { return settings_.width; }
  [[nodiscard]] int height() const noexcept { return settings_.height; }
  [[nodiscard]] bool valid() const noexcept { return settings_.width > 0 && settings_.height > 0; }

  void clear();
  void setCell(int x, int y, NavCell value);
  [[nodiscard]] NavCell cell(int x, int y) const;
  [[nodiscard]] bool walkable(int x, int y) const;
  void setWalkable(int x, int y, bool value);
  void blockRect(const Rect& area, NavCell value = NavCell::Blocked);
  void setBorderBlocked();

  [[nodiscard]] Vec2 cellCenter(int x, int y) const;
  [[nodiscard]] Vec2 cellToWorld(int x, int y) const { return cellCenter(x, y); }
  [[nodiscard]] Vec2 worldToCell(const Vec2& world) const;
  [[nodiscard]] bool worldWalkable(const Vec2& world) const;

  [[nodiscard]] NavPath findPath(const Vec2& from, const Vec2& to) const;
  [[nodiscard]] NavPath findPathCells(int startX, int startY, int goalX, int goalY) const;
  [[nodiscard]] Vec2 nearestWalkable(const Vec2& world, int maxRadius = 8) const;

  [[nodiscard]] bool lineOfSight(const Vec2& from, const Vec2& to) const;
  NavPath smooth(const NavPath& path) const;

  void computeComponents();
  [[nodiscard]] int component(int x, int y) const;
  [[nodiscard]] bool connected(const Vec2& from, const Vec2& to) const;
  [[nodiscard]] NavGridStats stats() const;
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }

 private:
  [[nodiscard]] int index(int x, int y) const noexcept { return y * settings_.width + x; }
  [[nodiscard]] bool inside(int x, int y) const noexcept { return x >= 0 && y >= 0 && x < settings_.width && y < settings_.height; }
  [[nodiscard]] Scalar cellCost(int x, int y) const;

  NavGridSettings settings_{};
  std::vector<NavCell> cells_;
  std::vector<int> components_;
  std::uint32_t revision_ = 0;
  int componentCount_ = 0;
};

struct NavMeshNode {
  Vec2 position{};
  std::vector<int> neighbors;
  std::vector<Scalar> costs;
  std::vector<Vec2> portal;
};

class NavMesh2D {
 public:
  int addNode(const Vec2& position);
  void connect(int from, int to, Scalar cost = Scalar{0});
  void connectTwoWay(int from, int to, Scalar cost = Scalar{0});
  bool removeNode(int index);
  void clear();
  [[nodiscard]] int nodeCount() const noexcept { return static_cast<int>(nodes_.size()); }
  [[nodiscard]] const NavMeshNode* node(int index) const;
  [[nodiscard]] Vec2 position(int index) const;
  [[nodiscard]] int nearestNode(const Vec2& point) const;
  [[nodiscard]] NavPath findPath(const Vec2& from, const Vec2& to) const;
  [[nodiscard]] NavPath findPathNodes(int start, int goal) const;
  [[nodiscard]] NavMesh2D triangulateRect(const Rect& area, Scalar spacing) const;
  void setObstacle(std::function<bool(const Vec2&)> test) { obstacle_ = std::move(test); }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }

 private:
  std::vector<NavMeshNode> nodes_;
  std::function<bool(const Vec2&)> obstacle_;
  std::uint32_t revision_ = 0;
};

struct AvoidanceAgent {
  int id = 0;
  Vec2 position{};
  Vec2 velocity{};
  Scalar radius = Scalar{16};
  Scalar maxSpeed = Scalar{120};
  Scalar neighborDistance = Scalar{64};
  Vec2 target{};
  bool enabled = true;
};

class ObstacleAvoidance {
 public:
  int addAgent(const AvoidanceAgent& agent);
  bool removeAgent(int id);
  void clear();
  [[nodiscard]] AvoidanceAgent* agent(int id);
  [[nodiscard]] const AvoidanceAgent* agent(int id) const;
  [[nodiscard]] std::size_t agentCount() const noexcept { return agents_.size(); }
  void setTarget(int id, const Vec2& target);
  void update(Scalar deltaTime);
  [[nodiscard]] Vec2 steer(int id) const;
  [[nodiscard]] Vec2 avoid(int id, const std::vector<Rect>& obstacles) const;
  void setObstacles(std::vector<Rect> obstacles) { obstacles_ = std::move(obstacles); }
  [[nodiscard]] const std::vector<Rect>& obstacles() const noexcept { return obstacles_; }
  [[nodiscard]] bool collides(const Vec2& position, Scalar radius) const;

 private:
  std::vector<AvoidanceAgent> agents_;
  std::vector<Rect> obstacles_;
  int nextId_ = 1;
};

}
