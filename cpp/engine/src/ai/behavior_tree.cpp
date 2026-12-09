#include "b2d/ai/behavior_tree.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

Scalar AiContext::number(const std::string& key, Scalar fallback) const {
  const auto found = numbers.find(key);
  return found == numbers.end() ? fallback : found->second;
}

bool AiContext::flag(const std::string& key, bool fallback) const {
  const auto found = flags.find(key);
  return found == flags.end() ? fallback : found->second;
}

std::string AiContext::text(const std::string& key) const {
  const auto found = strings.find(key);
  return found == strings.end() ? std::string{} : found->second;
}

void AiContext::setNumber(const std::string& key, Scalar value) { numbers[key] = value; }

void AiContext::setFlag(const std::string& key, bool value) { flags[key] = value; }

void AiContext::setText(const std::string& key, std::string value) { strings[key] = std::move(value); }

Scalar AiContext::distanceToTarget() const { return (target - position).length(); }

BehaviorNode::BehaviorNode(std::string name) : name_(std::move(name)) {}

BehaviorStatus BehaviorNode::tick(AiContext& context) {
  ++ticks_;
  status_ = onTick(context);
  return status_;
}

void BehaviorNode::reset() {
  status_ = BehaviorStatus::Success;
  ticks_ = 0;
  onReset();
  for (const std::unique_ptr<BehaviorNode>& child : children_) child->reset();
}

BehaviorNode& BehaviorNode::addChild(std::unique_ptr<BehaviorNode> child) {
  children_.push_back(std::move(child));
  return *children_.back();
}

void BehaviorNode::clearChildren() { children_.clear(); }

std::string BehaviorNode::describe(int depth) const {
  std::string result(static_cast<std::size_t>(depth) * 2, ' ');
  result += name_;
  for (const std::unique_ptr<BehaviorNode>& child : children_) {
    result += '\n';
    result += child->describe(depth + 1);
  }
  return result;
}

BehaviorStatus SequenceNode::onTick(AiContext& context) {
  while (index_ < children_.size()) {
    const BehaviorStatus result = children_[index_]->tick(context);
    if (result == BehaviorStatus::Running) return BehaviorStatus::Running;
    if (result == BehaviorStatus::Failure) {
      index_ = 0;
      return BehaviorStatus::Failure;
    }
    ++index_;
  }
  index_ = 0;
  return BehaviorStatus::Success;
}

void SequenceNode::onReset() { index_ = 0; }

BehaviorStatus SelectorNode::onTick(AiContext& context) {
  while (index_ < children_.size()) {
    const BehaviorStatus result = children_[index_]->tick(context);
    if (result == BehaviorStatus::Running) return BehaviorStatus::Running;
    if (result == BehaviorStatus::Success) {
      index_ = 0;
      return BehaviorStatus::Success;
    }
    ++index_;
  }
  index_ = 0;
  return BehaviorStatus::Failure;
}

void SelectorNode::onReset() { index_ = 0; }

BehaviorStatus ParallelNode::onTick(AiContext& context) {
  int successes = 0;
  int failures = 0;
  int running = 0;
  for (const std::unique_ptr<BehaviorNode>& child : children_) {
    switch (child->tick(context)) {
      case BehaviorStatus::Success: ++successes; break;
      case BehaviorStatus::Failure: ++failures; break;
      case BehaviorStatus::Running: ++running; break;
    }
  }
  if (requireAll_) {
    if (failures > 0) return BehaviorStatus::Failure;
    if (running > 0) return BehaviorStatus::Running;
    return BehaviorStatus::Success;
  }
  if (successes > 0) return BehaviorStatus::Success;
  if (running > 0) return BehaviorStatus::Running;
  return BehaviorStatus::Failure;
}

BehaviorStatus InverterNode::onTick(AiContext& context) {
  if (children_.empty()) return BehaviorStatus::Failure;
  const BehaviorStatus result = children_.front()->tick(context);
  if (result == BehaviorStatus::Success) return BehaviorStatus::Failure;
  if (result == BehaviorStatus::Failure) return BehaviorStatus::Success;
  return BehaviorStatus::Running;
}

BehaviorStatus RepeatNode::onTick(AiContext& context) {
  if (children_.empty()) return BehaviorStatus::Failure;
  if (times_ > 0 && completed_ >= times_) return BehaviorStatus::Success;
  const BehaviorStatus result = children_.front()->tick(context);
  if (result == BehaviorStatus::Running) return BehaviorStatus::Running;
  if (result == BehaviorStatus::Failure) return BehaviorStatus::Failure;
  ++completed_;
  if (times_ > 0 && completed_ >= times_) return BehaviorStatus::Success;
  return BehaviorStatus::Running;
}

void RepeatNode::onReset() { completed_ = 0; }

BehaviorStatus WaitNode::onTick(AiContext& context) {
  elapsed_ += context.deltaTime;
  if (elapsed_ >= duration_) {
    elapsed_ = Scalar{0};
    return BehaviorStatus::Success;
  }
  return BehaviorStatus::Running;
}

void WaitNode::onReset() { elapsed_ = Scalar{0}; }

BehaviorStatus ConditionNode::onTick(AiContext& context) {
  if (!predicate_) return BehaviorStatus::Failure;
  return predicate_(context) ? BehaviorStatus::Success : BehaviorStatus::Failure;
}

BehaviorStatus ActionNode::onTick(AiContext& context) {
  if (!action_) return BehaviorStatus::Failure;
  return action_(context);
}

BehaviorStatus BehaviorTree::tick(AiContext& context) {
  if (root_ == nullptr) {
    status_ = BehaviorStatus::Failure;
    return status_;
  }
  status_ = root_->tick(context);
  return status_;
}

void BehaviorTree::reset() {
  if (root_ != nullptr) root_->reset();
  status_ = BehaviorStatus::Success;
}

std::string BehaviorTree::describe() const { return root_ == nullptr ? std::string{"<empty>"} : root_->describe(); }

std::unique_ptr<BehaviorNode> BehaviorTree::sequence(const std::string& name) { return std::make_unique<SequenceNode>(name); }

std::unique_ptr<BehaviorNode> BehaviorTree::selector(const std::string& name) { return std::make_unique<SelectorNode>(name); }

std::unique_ptr<BehaviorNode> BehaviorTree::condition(std::function<bool(const AiContext&)> predicate, const std::string& name) {
  return std::make_unique<ConditionNode>(std::move(predicate), name);
}

std::unique_ptr<BehaviorNode> BehaviorTree::action(std::function<BehaviorStatus(AiContext&)> action, const std::string& name) {
  return std::make_unique<ActionNode>(std::move(action), name);
}

std::unique_ptr<BehaviorNode> BehaviorTree::wait(Scalar duration, const std::string& name) {
  return std::make_unique<WaitNode>(duration, name);
}

std::unique_ptr<BehaviorNode> BehaviorTree::inverter(const std::string& name) { return std::make_unique<InverterNode>(name); }

bool StateMachine::addState(const std::string& name, const StateAction& action) {
  if (name.empty() || states_.find(name) != states_.end()) return false;
  StateEntry entry;
  entry.name = name;
  entry.action = action;
  states_[name] = entry;
  order_.push_back(name);
  return true;
}

bool StateMachine::removeState(const std::string& name) {
  if (states_.erase(name) == 0) return false;
  order_.erase(std::remove(order_.begin(), order_.end(), name), order_.end());
  transitions_.erase(std::remove_if(transitions_.begin(), transitions_.end(),
                                    [&name](const StateTransition& transition) {
                                      return transition.from == name || transition.to == name;
                                    }),
                     transitions_.end());
  if (current_ == name) {
    current_.clear();
    previous_.clear();
  }
  return true;
}

bool StateMachine::hasState(const std::string& name) const { return states_.find(name) != states_.end(); }

std::vector<std::string> StateMachine::states() const { return order_; }

void StateMachine::addTransition(const StateTransition& transition) { transitions_.push_back(transition); }

void StateMachine::addTransition(const std::string& from, const std::string& to, std::function<bool(const AiContext&)> guard,
                                 int priority) {
  StateTransition transition;
  transition.from = from;
  transition.to = to;
  transition.guard = std::move(guard);
  transition.priority = priority;
  transitions_.push_back(std::move(transition));
}

void StateMachine::clearTransitions() { transitions_.clear(); }

bool StateMachine::setState(const std::string& name) {
  if (states_.find(name) == states_.end()) return false;
  if (current_ == name) return true;
  previous_ = current_;
  current_ = name;
  timeInState_ = 0.0;
  ++transitionsSeen_;
  return true;
}

BehaviorStatus StateMachine::update(AiContext& context) {
  if (current_.empty()) return lastStatus_ = BehaviorStatus::Failure;
  const auto& entries = states_[current_];
  if (entries.action.onUpdate != nullptr) {
    lastStatus_ = entries.action.onUpdate(context);
  } else {
    lastStatus_ = BehaviorStatus::Success;
  }
  timeInState_ += static_cast<double>(context.deltaTime);

  const StateTransition* chosen = nullptr;
  for (const StateTransition& transition : transitions_) {
    if (transition.from != current_ && transition.from != "*") continue;
    if (transition.guard != nullptr && !transition.guard(context)) continue;
    if (chosen == nullptr || transition.priority > chosen->priority) chosen = &transition;
  }
  if (chosen != nullptr) {
    const std::string next = chosen->to;
    if (states_.find(next) != states_.end() && next != current_) {
      const StateEntry& leaving = states_[current_];
      if (leaving.action.onExit != nullptr) leaving.action.onExit(context);
      previous_ = current_;
      current_ = next;
      timeInState_ = 0.0;
      ++transitionsSeen_;
      const StateEntry& entering = states_[current_];
      if (entering.action.onEnter != nullptr) entering.action.onEnter(context);
    }
  }
  return lastStatus_;
}

void StateMachine::reset() {
  current_.clear();
  previous_.clear();
  timeInState_ = 0.0;
  transitionsSeen_ = 0;
  lastStatus_ = BehaviorStatus::Success;
}

PatrolRoute PatrolRoute::linear(std::vector<Vec2> waypoints, bool loop) {
  PatrolRoute route;
  route.waypoints = std::move(waypoints);
  route.loop = loop;
  return route;
}

PatrolRoute PatrolRoute::pingPongRoute(std::vector<Vec2> waypoints) {
  PatrolRoute route;
  route.waypoints = std::move(waypoints);
  route.loop = false;
  route.pingPong = true;
  return route;
}

Vec2 PatrolRoute::target() const {
  if (waypoints.empty()) return Vec2{};
  if (current >= waypoints.size()) return waypoints.back();
  return waypoints[current];
}

bool PatrolRoute::finished() const {
  if (waypoints.empty()) return true;
  if (loop || pingPong) return false;
  return current + 1 >= waypoints.size();
}

void PatrolRoute::advance() {
  if (waypoints.empty()) return;
  if (pingPong) {
    if (current + 1 >= waypoints.size()) {
      direction = -1;
    } else if (current == 0 && direction < 0) {
      direction = 1;
    }
    const int next = static_cast<int>(current) + direction;
    if (next < 0) {
      current = 0;
      direction = 1;
    } else if (next >= static_cast<int>(waypoints.size())) {
      current = waypoints.size() - 1;
      direction = -1;
    } else {
      current = static_cast<std::size_t>(next);
    }
    return;
  }
  if (current + 1 < waypoints.size()) {
    ++current;
  } else if (loop) {
    current = 0;
  }
  waited = Scalar{0};
}

void PatrolRoute::update(Scalar deltaTime) {
  if (waitTime > Scalar{0} && waiting()) {
    waited += deltaTime;
  }
}

void PatrolRoute::reset() {
  current = 0;
  direction = 1;
  waited = Scalar{0};
}

void PerceptionState::update(Scalar deltaTime) {
  (void)deltaTime;
  primaryTarget.clear();
  Scalar bestScore = Scalar{-1};
  for (auto& entry : targets) {
    PerceptionTarget& target = entry.second;
    const Vec2 delta = target.position - position;
    target.distance = delta.length();
    const Scalar facingAngle = std::atan2(facing.y, facing.x);
    const Scalar targetAngle = std::atan2(delta.y, delta.x);
    Scalar offset = targetAngle - facingAngle;
    while (offset > Scalar{3.1415927f}) offset -= Scalar{6.2831853f};
    while (offset < -Scalar{3.1415927f}) offset += Scalar{6.2831853f};
    target.angleOffset = offset;
    const bool inRange = target.distance <= settings.viewRadius;
    const bool inPeripheral = target.distance <= settings.peripheralRadius;
    const bool inCone = std::abs(offset) <= settings.viewAngle * Scalar{0.5f};
    bool clear = true;
    if (settings.requireLineOfSight && lineOfSight != nullptr) clear = lineOfSight(position, target.position);
    target.visible = (inPeripheral || (inRange && inCone)) && clear;
    if (target.visible) {
      target.lastSeen = Scalar{0};
      target.lastKnownPosition = target.position;
    } else {
      target.lastSeen += deltaTime;
      if (target.lastSeen > settings.memoryDuration) target.heard = false;
    }
    if (!target.visible && !target.heard) continue;
    const Scalar score = target.visible ? (settings.viewRadius - target.distance) : Scalar{0};
    if (score > bestScore) {
      bestScore = score;
      primaryTarget = entry.first;
    }
  }
}

void PerceptionState::observe(const std::string& id, const Vec2& targetPosition) {
  PerceptionTarget& target = targets[id];
  target.id = id;
  target.position = targetPosition;
}

void PerceptionState::hear(const std::string& id, const Vec2& origin) {
  PerceptionTarget& target = targets[id];
  target.id = id;
  if ((origin - position).length() <= settings.hearingRadius) target.heard = true;
}

bool PerceptionState::sees(const std::string& id) const {
  const auto found = targets.find(id);
  return found != targets.end() && found->second.visible;
}

bool PerceptionState::detects(const std::string& id) const {
  const auto found = targets.find(id);
  if (found == targets.end()) return false;
  return found->second.visible || found->second.heard;
}

Vec2 PerceptionState::lastKnown(const std::string& id) const {
  const auto found = targets.find(id);
  return found == targets.end() ? Vec2{} : found->second.lastKnownPosition;
}

const PerceptionTarget* PerceptionState::best() const {
  if (primaryTarget.empty()) return nullptr;
  const auto found = targets.find(primaryTarget);
  return found == targets.end() ? nullptr : &found->second;
}

std::size_t PerceptionState::visibleCount() const {
  std::size_t count = 0;
  for (const auto& entry : targets) {
    if (entry.second.visible) ++count;
  }
  return count;
}

void PerceptionState::forget(const std::string& id) { targets.erase(id); }

void PerceptionState::clear() {
  targets.clear();
  primaryTarget.clear();
}

bool FieldOfView::contains(const Vec2& origin, const Vec2& facing, const Vec2& point) const {
  const Vec2 delta = point - origin;
  const Scalar distance = delta.length();
  if (distance > settings_.radius) return false;
  if (distance <= Scalar{0.0001f}) return true;
  const Scalar facingAngle = std::atan2(facing.y, facing.x);
  const Scalar pointAngle = std::atan2(delta.y, delta.x);
  Scalar offset = pointAngle - facingAngle;
  while (offset > Scalar{3.1415927f}) offset -= Scalar{6.2831853f};
  while (offset < -Scalar{3.1415927f}) offset += Scalar{6.2831853f};
  return std::abs(offset) <= settings_.angle * Scalar{0.5f};
}

std::vector<Vec2> FieldOfView::polygon(const Vec2& origin, const Vec2& facing,
                                       const std::vector<std::vector<Vec2>>& occluders) const {
  std::vector<Vec2> result;
  const int rays = settings_.rays < 3 ? 3 : settings_.rays;
  const Scalar facingAngle = std::atan2(facing.y, facing.x);
  const Scalar halfAngle = settings_.angle * Scalar{0.5f};
  std::vector<std::pair<Vec2, Vec2>> edges;
  for (const std::vector<Vec2>& occluder : occluders) {
    for (std::size_t index = 0; index < occluder.size(); ++index) {
      edges.emplace_back(occluder[index], occluder[(index + 1) % occluder.size()]);
    }
  }
  result.reserve(static_cast<std::size_t>(rays) + 1);
  for (int ray = 0; ray < rays; ++ray) {
    const Scalar t = static_cast<Scalar>(ray) / static_cast<Scalar>(rays - 1);
    const Scalar angle = facingAngle - halfAngle + settings_.angle * t;
    const Vec2 direction{std::cos(angle), std::sin(angle)};
    Scalar nearest = settings_.radius;
    for (const auto& edge : edges) {
      const Vec2 a = edge.first;
      const Vec2 b = edge.second;
      const Vec2 r = direction;
      const Vec2 s = b - a;
      const Scalar denominator = r.cross(s);
      if (denominator > -Scalar{0.000001f} && denominator < Scalar{0.000001f}) continue;
      const Vec2 delta = a - origin;
      const Scalar rayT = delta.cross(s) / denominator;
      const Scalar edgeU = delta.cross(r) / denominator;
      if (rayT < Scalar{0} || edgeU < Scalar{0} || edgeU > Scalar{1}) continue;
      const Scalar distance = rayT;
      if (distance < nearest) nearest = distance;
    }
    result.push_back(origin + direction * nearest);
  }
  return result;
}

void FieldOfView::draw(DrawList& list, const Vec2& origin, const Vec2& facing,
                       const std::vector<std::vector<Vec2>>& occluders, const Color& color) const {
  std::vector<Vec2> points = polygon(origin, facing, occluders);
  if (points.size() < 3) return;
  list.polygon(points, color, Color::transparent());
}

}
