#include "b2d/ai/navigation.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_set>

namespace b2d {

namespace {

constexpr Scalar infinityCost = Scalar{1e30f};

[[nodiscard]] Scalar heuristic(int x0, int y0, int x1, int y1) {
  const Scalar dx = static_cast<Scalar>(x0 - x1);
  const Scalar dy = static_cast<Scalar>(y0 - y1);
  return std::sqrt(dx * dx + dy * dy);
}

}

void NavGrid::resize(const NavGridSettings& settings) {
  settings_ = settings;
  if (settings_.width < 0) settings_.width = 0;
  if (settings_.height < 0) settings_.height = 0;
  cells_.assign(static_cast<std::size_t>(settings_.width) * static_cast<std::size_t>(settings_.height), NavCell::Walkable);
  components_.assign(cells_.size(), 0);
  componentCount_ = 0;
  ++revision_;
}

void NavGrid::clear() {
  std::fill(cells_.begin(), cells_.end(), NavCell::Walkable);
  ++revision_;
}

void NavGrid::setCell(int x, int y, NavCell value) {
  if (!inside(x, y)) return;
  cells_[static_cast<std::size_t>(index(x, y))] = value;
  ++revision_;
}

NavCell NavGrid::cell(int x, int y) const {
  if (!inside(x, y)) return NavCell::Blocked;
  return cells_[static_cast<std::size_t>(index(x, y))];
}

bool NavGrid::walkable(int x, int y) const { return cell(x, y) != NavCell::Blocked; }

void NavGrid::setWalkable(int x, int y, bool value) { setCell(x, y, value ? NavCell::Walkable : NavCell::Blocked); }

void NavGrid::blockRect(const Rect& area, NavCell value) {
  for (int y = 0; y < settings_.height; ++y) {
    for (int x = 0; x < settings_.width; ++x) {
      const Vec2 center = cellCenter(x, y);
      if (center.x < area.x || center.y < area.y || center.x > area.x + area.width || center.y > area.y + area.height) continue;
      setCell(x, y, value);
    }
  }
}

void NavGrid::setBorderBlocked() {
  for (int x = 0; x < settings_.width; ++x) {
    setCell(x, 0, NavCell::Blocked);
    setCell(x, settings_.height - 1, NavCell::Blocked);
  }
  for (int y = 0; y < settings_.height; ++y) {
    setCell(0, y, NavCell::Blocked);
    setCell(settings_.width - 1, y, NavCell::Blocked);
  }
}

Vec2 NavGrid::cellCenter(int x, int y) const {
  return Vec2{settings_.origin.x + (static_cast<Scalar>(x) + Scalar{0.5f}) * settings_.cellSize,
              settings_.origin.y + (static_cast<Scalar>(y) + Scalar{0.5f}) * settings_.cellSize};
}

Vec2 NavGrid::worldToCell(const Vec2& world) const {
  if (settings_.cellSize <= Scalar{0}) return Vec2{};
  return Vec2{(world.x - settings_.origin.x) / settings_.cellSize, (world.y - settings_.origin.y) / settings_.cellSize};
}

bool NavGrid::worldWalkable(const Vec2& world) const {
  const Vec2 cellPosition = worldToCell(world);
  return walkable(static_cast<int>(std::floor(cellPosition.x)), static_cast<int>(std::floor(cellPosition.y)));
}

Scalar NavGrid::cellCost(int x, int y) const {
  switch (cell(x, y)) {
    case NavCell::Slow: return settings_.slowCost;
    case NavCell::Water: return settings_.waterCost;
    case NavCell::Blocked: return infinityCost;
    default: return Scalar{1};
  }
}

NavPath NavGrid::findPath(const Vec2& from, const Vec2& to) const {
  const Vec2 startCell = worldToCell(from);
  const Vec2 goalCell = worldToCell(to);
  return findPathCells(static_cast<int>(std::floor(startCell.x)), static_cast<int>(std::floor(startCell.y)),
                       static_cast<int>(std::floor(goalCell.x)), static_cast<int>(std::floor(goalCell.y)));
}

NavPath NavGrid::findPathCells(int startX, int startY, int goalX, int goalY) const {
  NavPath path;
  if (!valid()) return path;
  if (!inside(startX, startY) || !inside(goalX, goalY)) return path;
  const int goalIndex = index(goalX, goalY);
  int searchGoalX = goalX;
  int searchGoalY = goalY;
  if (!walkable(goalX, goalY)) {
    const Vec2 nearest = nearestWalkable(cellCenter(goalX, goalY), 8);
    const Vec2 cellPosition = worldToCell(nearest);
    searchGoalX = static_cast<int>(std::floor(cellPosition.x));
    searchGoalY = static_cast<int>(std::floor(cellPosition.y));
    if (!walkable(searchGoalX, searchGoalY)) return path;
  }
  int searchStartX = startX;
  int searchStartY = startY;
  if (!walkable(startX, startY)) {
    const Vec2 nearest = nearestWalkable(cellCenter(startX, startY), 8);
    const Vec2 cellPosition = worldToCell(nearest);
    searchStartX = static_cast<int>(std::floor(cellPosition.x));
    searchStartY = static_cast<int>(std::floor(cellPosition.y));
    if (!walkable(searchStartX, searchStartY)) return path;
  }
  (void)goalIndex;

  const std::size_t total = cells_.size();
  std::vector<Scalar> gScore(total, infinityCost);
  std::vector<int> cameFrom(total, -1);
  std::vector<bool> closed(total, false);

  struct Entry {
    Scalar score = 0;
    int node = 0;
  };
  struct Compare {
    bool operator()(const Entry& left, const Entry& right) const { return left.score > right.score; }
  };
  std::priority_queue<Entry, std::vector<Entry>, Compare> open;

  const int startIndex = index(searchStartX, searchStartY);
  const int goalSearchIndex = index(searchGoalX, searchGoalY);
  gScore[static_cast<std::size_t>(startIndex)] = Scalar{0};
  open.push(Entry{heuristic(searchStartX, searchStartY, searchGoalX, searchGoalY), startIndex});

  bool found = false;
  while (!open.empty()) {
    const Entry current = open.top();
    open.pop();
    if (closed[static_cast<std::size_t>(current.node)]) continue;
    closed[static_cast<std::size_t>(current.node)] = true;
    if (current.node == goalSearchIndex) {
      found = true;
      break;
    }
    const int x = current.node % settings_.width;
    const int y = current.node / settings_.width;
    for (int offsetY = -1; offsetY <= 1; ++offsetY) {
      for (int offsetX = -1; offsetX <= 1; ++offsetX) {
        if (offsetX == 0 && offsetY == 0) continue;
        const bool diagonalStep = offsetX != 0 && offsetY != 0;
        if (diagonalStep && !settings_.diagonal) continue;
        const int nextX = x + offsetX;
        const int nextY = y + offsetY;
        if (!inside(nextX, nextY) || !walkable(nextX, nextY)) continue;
        if (diagonalStep && (!walkable(x + offsetX, y) || !walkable(x, y + offsetY))) continue;
        const int nextIndex = index(nextX, nextY);
        if (closed[static_cast<std::size_t>(nextIndex)]) continue;
        const Scalar stepCost = (diagonalStep ? settings_.diagonalCost : Scalar{1}) * cellCost(nextX, nextY);
        const Scalar tentative = gScore[static_cast<std::size_t>(current.node)] + stepCost;
        if (tentative >= gScore[static_cast<std::size_t>(nextIndex)]) continue;
        gScore[static_cast<std::size_t>(nextIndex)] = tentative;
        cameFrom[static_cast<std::size_t>(nextIndex)] = current.node;
        open.push(Entry{tentative + heuristic(nextX, nextY, searchGoalX, searchGoalY), nextIndex});
      }
    }
  }

  if (!found) return path;
  std::vector<int> reversed;
  int cursor = goalSearchIndex;
  while (cursor != -1) {
    reversed.push_back(cursor);
    if (cursor == startIndex) break;
    cursor = cameFrom[static_cast<std::size_t>(cursor)];
  }
  if (reversed.empty() || reversed.back() != startIndex) return path;
  std::reverse(reversed.begin(), reversed.end());
  path.points.reserve(reversed.size());
  for (int node : reversed) {
    const int x = node % settings_.width;
    const int y = node / settings_.width;
    path.points.push_back(cellCenter(x, y));
  }
  path.cost = gScore[static_cast<std::size_t>(goalSearchIndex)];
  path.complete = true;
  return path;
}

Vec2 NavGrid::nearestWalkable(const Vec2& world, int maxRadius) const {
  const Vec2 cellPosition = worldToCell(world);
  const int originX = static_cast<int>(std::floor(cellPosition.x));
  const int originY = static_cast<int>(std::floor(cellPosition.y));
  if (walkable(originX, originY)) return cellCenter(originX, originY);
  for (int radius = 1; radius <= maxRadius; ++radius) {
    for (int offsetY = -radius; offsetY <= radius; ++offsetY) {
      for (int offsetX = -radius; offsetX <= radius; ++offsetX) {
        if (std::abs(offsetX) != radius && std::abs(offsetY) != radius) continue;
        const int x = originX + offsetX;
        const int y = originY + offsetY;
        if (walkable(x, y)) return cellCenter(x, y);
      }
    }
  }
  return world;
}

bool NavGrid::lineOfSight(const Vec2& from, const Vec2& to) const {
  const Vec2 start = worldToCell(from);
  const Vec2 end = worldToCell(to);
  int x0 = static_cast<int>(std::floor(start.x));
  int y0 = static_cast<int>(std::floor(start.y));
  const int x1 = static_cast<int>(std::floor(end.x));
  const int y1 = static_cast<int>(std::floor(end.y));
  const int dx = std::abs(x1 - x0);
  const int dy = std::abs(y1 - y0);
  const int stepX = x0 < x1 ? 1 : -1;
  const int stepY = y0 < y1 ? 1 : -1;
  int error = dx - dy;
  while (true) {
    if (!walkable(x0, y0)) return false;
    if (x0 == x1 && y0 == y1) return true;
    const int doubled = error * 2;
    if (doubled > -dy) {
      error -= dy;
      x0 += stepX;
    }
    if (doubled < dx) {
      error += dx;
      y0 += stepY;
    }
  }
}

NavPath NavGrid::smooth(const NavPath& path) const {
  NavPath result;
  if (path.points.size() < 3) {
    result = path;
    return result;
  }
  result.points.push_back(path.points.front());
  std::size_t anchor = 0;
  while (anchor + 1 < path.points.size()) {
    std::size_t furthest = anchor + 1;
    for (std::size_t probe = anchor + 2; probe < path.points.size(); ++probe) {
      if (lineOfSight(path.points[anchor], path.points[probe])) {
        furthest = probe;
      } else {
        break;
      }
    }
    result.points.push_back(path.points[furthest]);
    anchor = furthest;
  }
  result.complete = path.complete;
  result.cost = path.cost;
  return result;
}

void NavGrid::computeComponents() {
  components_.assign(cells_.size(), 0);
  componentCount_ = 0;
  if (!valid()) return;
  std::vector<bool> visited(cells_.size(), false);
  for (int y = 0; y < settings_.height; ++y) {
    for (int x = 0; x < settings_.width; ++x) {
      const std::size_t startIndex = static_cast<std::size_t>(index(x, y));
      if (visited[startIndex] || !walkable(x, y)) continue;
      ++componentCount_;
      std::vector<std::pair<int, int>> stack{{x, y}};
      visited[startIndex] = true;
      while (!stack.empty()) {
        const auto [currentX, currentY] = stack.back();
        stack.pop_back();
        components_[static_cast<std::size_t>(index(currentX, currentY))] = componentCount_;
        for (int offsetY = -1; offsetY <= 1; ++offsetY) {
          for (int offsetX = -1; offsetX <= 1; ++offsetX) {
            if (offsetX == 0 && offsetY == 0) continue;
            const int nextX = currentX + offsetX;
            const int nextY = currentY + offsetY;
            if (!inside(nextX, nextY) || !walkable(nextX, nextY)) continue;
            const std::size_t nextIndex = static_cast<std::size_t>(index(nextX, nextY));
            if (visited[nextIndex]) continue;
            visited[nextIndex] = true;
            stack.emplace_back(nextX, nextY);
          }
        }
      }
    }
  }
}

int NavGrid::component(int x, int y) const {
  if (!inside(x, y) || components_.empty()) return 0;
  return components_[static_cast<std::size_t>(index(x, y))];
}

bool NavGrid::connected(const Vec2& from, const Vec2& to) const {
  const Vec2 start = worldToCell(from);
  const Vec2 end = worldToCell(to);
  const int startComponent = component(static_cast<int>(std::floor(start.x)), static_cast<int>(std::floor(start.y)));
  const int endComponent = component(static_cast<int>(std::floor(end.x)), static_cast<int>(std::floor(end.y)));
  return startComponent != 0 && startComponent == endComponent;
}

NavGridStats NavGrid::stats() const {
  NavGridStats result;
  result.width = settings_.width;
  result.height = settings_.height;
  result.revision = revision_;
  for (NavCell value : cells_) {
    if (value == NavCell::Blocked) {
      ++result.blocked;
    } else {
      ++result.walkable;
    }
  }
  result.components = componentCount_;
  return result;
}

int NavMesh2D::addNode(const Vec2& position) {
  NavMeshNode node;
  node.position = position;
  nodes_.push_back(node);
  ++revision_;
  return static_cast<int>(nodes_.size()) - 1;
}

void NavMesh2D::connect(int from, int to, Scalar cost) {
  if (from < 0 || to < 0 || from >= static_cast<int>(nodes_.size()) || to >= static_cast<int>(nodes_.size())) return;
  if (from == to) return;
  NavMeshNode& node = nodes_[static_cast<std::size_t>(from)];
  if (std::find(node.neighbors.begin(), node.neighbors.end(), to) != node.neighbors.end()) return;
  node.neighbors.push_back(to);
  node.costs.push_back(cost > Scalar{0} ? cost : (nodes_[static_cast<std::size_t>(to)].position - node.position).length());
  ++revision_;
}

void NavMesh2D::connectTwoWay(int from, int to, Scalar cost) {
  connect(from, to, cost);
  connect(to, from, cost);
}

bool NavMesh2D::removeNode(int index) {
  if (index < 0 || index >= static_cast<int>(nodes_.size())) return false;
  nodes_.erase(nodes_.begin() + index);
  for (NavMeshNode& node : nodes_) {
    std::vector<int> neighbors;
    std::vector<Scalar> costs;
    for (std::size_t entry = 0; entry < node.neighbors.size(); ++entry) {
      int neighbor = node.neighbors[entry];
      if (neighbor == index) continue;
      if (neighbor > index) --neighbor;
      neighbors.push_back(neighbor);
      costs.push_back(node.costs[entry]);
    }
    node.neighbors = std::move(neighbors);
    node.costs = std::move(costs);
  }
  ++revision_;
  return true;
}

void NavMesh2D::clear() {
  nodes_.clear();
  ++revision_;
}

const NavMeshNode* NavMesh2D::node(int index) const {
  if (index < 0 || index >= static_cast<int>(nodes_.size())) return nullptr;
  return &nodes_[static_cast<std::size_t>(index)];
}

Vec2 NavMesh2D::position(int index) const {
  const NavMeshNode* found = node(index);
  return found == nullptr ? Vec2{} : found->position;
}

int NavMesh2D::nearestNode(const Vec2& point) const {
  int best = -1;
  Scalar bestDistance = infinityCost;
  for (std::size_t index = 0; index < nodes_.size(); ++index) {
    const Scalar distance = (nodes_[index].position - point).lengthSquared();
    if (distance < bestDistance) {
      bestDistance = distance;
      best = static_cast<int>(index);
    }
  }
  return best;
}

NavPath NavMesh2D::findPath(const Vec2& from, const Vec2& to) const {
  const int start = nearestNode(from);
  const int goal = nearestNode(to);
  return findPathNodes(start, goal);
}

NavPath NavMesh2D::findPathNodes(int start, int goal) const {
  NavPath path;
  if (start < 0 || goal < 0 || start >= static_cast<int>(nodes_.size()) || goal >= static_cast<int>(nodes_.size())) return path;
  const std::size_t total = nodes_.size();
  std::vector<Scalar> gScore(total, infinityCost);
  std::vector<int> cameFrom(total, -1);
  std::vector<bool> closed(total, false);

  struct Entry {
    Scalar score = 0;
    int node = 0;
  };
  struct Compare {
    bool operator()(const Entry& left, const Entry& right) const { return left.score > right.score; }
  };
  std::priority_queue<Entry, std::vector<Entry>, Compare> open;
  gScore[static_cast<std::size_t>(start)] = Scalar{0};
  open.push(Entry{(nodes_[static_cast<std::size_t>(start)].position - nodes_[static_cast<std::size_t>(goal)].position).length(), start});

  bool found = false;
  while (!open.empty()) {
    const Entry current = open.top();
    open.pop();
    if (closed[static_cast<std::size_t>(current.node)]) continue;
    closed[static_cast<std::size_t>(current.node)] = true;
    if (current.node == goal) {
      found = true;
      break;
    }
    const NavMeshNode& nodeValue = nodes_[static_cast<std::size_t>(current.node)];
    for (std::size_t index = 0; index < nodeValue.neighbors.size(); ++index) {
      const int next = nodeValue.neighbors[index];
      if (next < 0 || next >= static_cast<int>(nodes_.size()) || closed[static_cast<std::size_t>(next)]) continue;
      const Scalar tentative = gScore[static_cast<std::size_t>(current.node)] + nodeValue.costs[index];
      if (tentative >= gScore[static_cast<std::size_t>(next)]) continue;
      gScore[static_cast<std::size_t>(next)] = tentative;
      cameFrom[static_cast<std::size_t>(next)] = current.node;
      const Scalar heuristicValue = (nodes_[static_cast<std::size_t>(next)].position - nodes_[static_cast<std::size_t>(goal)].position).length();
      open.push(Entry{tentative + heuristicValue, next});
    }
  }
  if (!found) return path;
  std::vector<int> reversed;
  int cursor = goal;
  while (cursor != -1) {
    reversed.push_back(cursor);
    if (cursor == start) break;
    cursor = cameFrom[static_cast<std::size_t>(cursor)];
  }
  if (reversed.empty() || reversed.back() != start) return path;
  std::reverse(reversed.begin(), reversed.end());
  for (int nodeIndex : reversed) path.points.push_back(nodes_[static_cast<std::size_t>(nodeIndex)].position);
  path.cost = gScore[static_cast<std::size_t>(goal)];
  path.complete = true;
  return path;
}

NavMesh2D NavMesh2D::triangulateRect(const Rect& area, Scalar spacing) const {
  NavMesh2D mesh;
  if (spacing <= Scalar{0}) return mesh;
  const int columns = static_cast<int>(area.width / spacing) + 1;
  const int rows = static_cast<int>(area.height / spacing) + 1;
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < columns; ++column) {
      const Vec2 position{area.x + static_cast<Scalar>(column) * spacing, area.y + static_cast<Scalar>(row) * spacing};
      if (obstacle_ && obstacle_(position)) continue;
      (void)mesh.addNode(position);
    }
  }
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < columns; ++column) {
      const int current = row * columns + column;
      if (current >= mesh.nodeCount()) continue;
      if (column + 1 < columns && current + 1 < mesh.nodeCount()) mesh.connectTwoWay(current, current + 1);
      if (row + 1 < rows && current + columns < mesh.nodeCount()) mesh.connectTwoWay(current, current + columns);
    }
  }
  return mesh;
}

int ObstacleAvoidance::addAgent(const AvoidanceAgent& agent) {
  AvoidanceAgent copy = agent;
  copy.id = nextId_++;
  agents_.push_back(copy);
  return copy.id;
}

bool ObstacleAvoidance::removeAgent(int id) {
  const auto found = std::find_if(agents_.begin(), agents_.end(), [id](const AvoidanceAgent& agent) { return agent.id == id; });
  if (found == agents_.end()) return false;
  agents_.erase(found);
  return true;
}

void ObstacleAvoidance::clear() { agents_.clear(); }

AvoidanceAgent* ObstacleAvoidance::agent(int id) {
  for (AvoidanceAgent& entry : agents_) {
    if (entry.id == id) return &entry;
  }
  return nullptr;
}

const AvoidanceAgent* ObstacleAvoidance::agent(int id) const {
  for (const AvoidanceAgent& entry : agents_) {
    if (entry.id == id) return &entry;
  }
  return nullptr;
}

void ObstacleAvoidance::setTarget(int id, const Vec2& target) {
  AvoidanceAgent* target_agent = agent(id);
  if (target_agent != nullptr) target_agent->target = target;
}

Vec2 ObstacleAvoidance::steer(int id) const {
  const AvoidanceAgent* self = agent(id);
  if (self == nullptr || !self->enabled) return Vec2{};
  Vec2 separation{};
  Vec2 alignment{};
  Vec2 cohesion{};
  int neighbors = 0;
  for (const AvoidanceAgent& other : agents_) {
    if (other.id == id || !other.enabled) continue;
    const Vec2 delta = self->position - other.position;
    const Scalar distance = delta.length();
    if (distance >= self->neighborDistance || distance <= Scalar{0.0001f}) continue;
    separation = separation + delta * (Scalar{1} / distance) * (Scalar{1} - distance / self->neighborDistance);
    alignment = alignment + other.velocity;
    cohesion = cohesion + other.position;
    ++neighbors;
  }
  const Vec2 desired = self->target - self->position;
  const Scalar desiredLength = desired.length();
  Vec2 seek = desiredLength > Scalar{0.0001f} ? desired * (Scalar{1} / desiredLength) : Vec2{};
  if (desiredLength < Scalar{4}) seek = Vec2{};
  Vec2 result = seek;
  if (neighbors > 0) {
    const Scalar inverse = Scalar{1} / static_cast<Scalar>(neighbors);
    const Vec2 averageVelocity = alignment * inverse;
    const Vec2 averagePosition = cohesion * inverse;
    result = result + separation * Scalar{1.6f} + averageVelocity * Scalar{0.2f} + (averagePosition - self->position) * Scalar{0.1f};
  }
  const Scalar length = result.length();
  if (length > Scalar{1}) result = result * (Scalar{1} / length);
  return result;
}

Vec2 ObstacleAvoidance::avoid(int id, const std::vector<Rect>& obstacles) const {
  const AvoidanceAgent* self = agent(id);
  if (self == nullptr) return Vec2{};
  Vec2 push{};
  for (const Rect& obstacle : obstacles) {
    const Vec2 nearest{clamp(self->position.x, obstacle.x, obstacle.x + obstacle.width),
                       clamp(self->position.y, obstacle.y, obstacle.y + obstacle.height)};
    const Vec2 delta = self->position - nearest;
    const Scalar distance = delta.length();
    if (distance > self->radius || distance <= Scalar{0.0001f}) continue;
    push = push + delta * (Scalar{1} / distance) * (self->radius - distance);
  }
  return push;
}

void ObstacleAvoidance::update(Scalar deltaTime) {
  for (AvoidanceAgent& entry : agents_) {
    if (!entry.enabled) continue;
    Vec2 direction = steer(entry.id) + avoid(entry.id, obstacles_);
    const Scalar length = direction.length();
    if (length > Scalar{1}) direction = direction * (Scalar{1} / length);
    const Vec2 desired = direction * entry.maxSpeed;
    entry.velocity = entry.velocity + (desired - entry.velocity) * minOf(Scalar{1}, deltaTime * Scalar{6});
    const Vec2 next = entry.position + entry.velocity * deltaTime;
    if (!collides(next, entry.radius)) {
      entry.position = next;
    } else {
      entry.velocity = entry.velocity * Scalar{-0.2f};
    }
  }
}

bool ObstacleAvoidance::collides(const Vec2& position, Scalar radius) const {
  for (const Rect& obstacle : obstacles_) {
    const Vec2 nearest{clamp(position.x, obstacle.x, obstacle.x + obstacle.width),
                       clamp(position.y, obstacle.y, obstacle.y + obstacle.height)};
    if ((position - nearest).lengthSquared() < radius * radius) return true;
  }
  return false;
}

}
