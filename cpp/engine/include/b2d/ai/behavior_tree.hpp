#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class BehaviorStatus : std::uint8_t { Success = 0, Failure = 1, Running = 2 };

struct AiContext {
  std::string self;
  Vec2 position{};
  Vec2 target{};
  Scalar health = Scalar{1};
  Scalar deltaTime = Scalar{0};
  double elapsed = 0.0;
  std::unordered_map<std::string, Scalar> numbers;
  std::unordered_map<std::string, bool> flags;
  std::unordered_map<std::string, std::string> strings;

  [[nodiscard]] Scalar number(const std::string& key, Scalar fallback = Scalar{0}) const;
  [[nodiscard]] bool flag(const std::string& key, bool fallback = false) const;
  [[nodiscard]] std::string text(const std::string& key) const;
  void setNumber(const std::string& key, Scalar value);
  void setFlag(const std::string& key, bool value);
  void setText(const std::string& key, std::string value);
  [[nodiscard]] Scalar distanceToTarget() const;
};

class BehaviorNode {
 public:
  explicit BehaviorNode(std::string name = "");
  virtual ~BehaviorNode() = default;
  BehaviorNode(const BehaviorNode&) = delete;
  BehaviorNode& operator=(const BehaviorNode&) = delete;

  [[nodiscard]] BehaviorStatus tick(AiContext& context);
  [[nodiscard]] const std::string& name() const noexcept { return name_; }
  void setName(std::string name) { name_ = std::move(name); }
  void reset();
  [[nodiscard]] std::size_t tickCount() const noexcept { return ticks_; }
  [[nodiscard]] std::size_t childCount() const noexcept { return children_.size(); }
  [[nodiscard]] const std::vector<std::unique_ptr<BehaviorNode>>& children() const noexcept { return children_; }
  BehaviorNode& addChild(std::unique_ptr<BehaviorNode> child);
  void clearChildren();
  [[nodiscard]] std::string describe(int depth = 0) const;

 protected:
  virtual BehaviorStatus onTick(AiContext& context) = 0;
  virtual void onReset() {}

  BehaviorStatus status_ = BehaviorStatus::Success;
  std::string name_;
  std::vector<std::unique_ptr<BehaviorNode>> children_;
  std::size_t ticks_ = 0;
};

class SequenceNode : public BehaviorNode {
 public:
  explicit SequenceNode(std::string name = "sequence") : BehaviorNode(std::move(name)) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;
  void onReset() override;

 private:
  std::size_t index_ = 0;
};

class SelectorNode : public BehaviorNode {
 public:
  explicit SelectorNode(std::string name = "selector") : BehaviorNode(std::move(name)) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;
  void onReset() override;

 private:
  std::size_t index_ = 0;
};

class ParallelNode : public BehaviorNode {
 public:
  explicit ParallelNode(std::string name = "parallel", bool requireAll = false)
      : BehaviorNode(std::move(name)), requireAll_(requireAll) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;

 private:
  bool requireAll_ = false;
};

class InverterNode : public BehaviorNode {
 public:
  explicit InverterNode(std::string name = "inverter") : BehaviorNode(std::move(name)) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;
};

class RepeatNode : public BehaviorNode {
 public:
  explicit RepeatNode(int times, std::string name = "repeat") : BehaviorNode(std::move(name)), times_(times) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;
  void onReset() override;

 private:
  int times_ = 0;
  int completed_ = 0;
};

class WaitNode : public BehaviorNode {
 public:
  explicit WaitNode(Scalar duration, std::string name = "wait") : BehaviorNode(std::move(name)), duration_(duration) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;
  void onReset() override;

 private:
  Scalar duration_ = Scalar{1};
  Scalar elapsed_ = Scalar{0};
};

class ConditionNode : public BehaviorNode {
 public:
  using Predicate = std::function<bool(const AiContext&)>;

  ConditionNode(Predicate predicate, std::string name = "condition") : BehaviorNode(std::move(name)), predicate_(std::move(predicate)) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;

 private:
  Predicate predicate_;
};

class ActionNode : public BehaviorNode {
 public:
  using Action = std::function<BehaviorStatus(AiContext&)>;

  ActionNode(Action action, std::string name = "action") : BehaviorNode(std::move(name)), action_(std::move(action)) {}

 protected:
  BehaviorStatus onTick(AiContext& context) override;

 private:
  Action action_;
};

class BehaviorTree {
 public:
  BehaviorTree() = default;
  explicit BehaviorTree(std::unique_ptr<BehaviorNode> root) : root_(std::move(root)) {}

  void setRoot(std::unique_ptr<BehaviorNode> root) { root_ = std::move(root); }
  [[nodiscard]] BehaviorNode* root() const noexcept { return root_.get(); }
  [[nodiscard]] BehaviorStatus tick(AiContext& context);
  void reset();
  [[nodiscard]] const BehaviorStatus& lastStatus() const noexcept { return status_; }
  [[nodiscard]] std::string describe() const;

  [[nodiscard]] static std::unique_ptr<BehaviorNode> sequence(const std::string& name = "sequence");
  [[nodiscard]] static std::unique_ptr<BehaviorNode> selector(const std::string& name = "selector");
  [[nodiscard]] static std::unique_ptr<BehaviorNode> condition(std::function<bool(const AiContext&)> predicate,
                                                               const std::string& name = "condition");
  [[nodiscard]] static std::unique_ptr<BehaviorNode> action(std::function<BehaviorStatus(AiContext&)> action,
                                                            const std::string& name = "action");
  [[nodiscard]] static std::unique_ptr<BehaviorNode> wait(Scalar duration, const std::string& name = "wait");
  [[nodiscard]] static std::unique_ptr<BehaviorNode> inverter(const std::string& name = "inverter");

 private:
  std::unique_ptr<BehaviorNode> root_;
  BehaviorStatus status_ = BehaviorStatus::Success;
};

struct StateTransition {
  std::string from;
  std::string to;
  std::function<bool(const AiContext&)> guard;
  int priority = 0;
};

struct StateAction {
  std::function<void(AiContext&)> onEnter;
  std::function<BehaviorStatus(AiContext&)> onUpdate;
  std::function<void(AiContext&)> onExit;
};

class StateMachine {
 public:
  StateMachine() = default;

  bool addState(const std::string& name, const StateAction& action = {});
  bool removeState(const std::string& name);
  [[nodiscard]] bool hasState(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> states() const;
  [[nodiscard]] std::size_t stateCount() const noexcept { return states_.size(); }

  void addTransition(const StateTransition& transition);
  void addTransition(const std::string& from, const std::string& to, std::function<bool(const AiContext&)> guard = {},
                     int priority = 0);
  [[nodiscard]] std::size_t transitionCount() const noexcept { return transitions_.size(); }
  void clearTransitions();

  bool setState(const std::string& name);
  [[nodiscard]] const std::string& current() const noexcept { return current_; }
  [[nodiscard]] const std::string& previous() const noexcept { return previous_; }
  [[nodiscard]] double timeInState() const noexcept { return timeInState_; }
  [[nodiscard]] BehaviorStatus update(AiContext& context);
  [[nodiscard]] BehaviorStatus lastStatus() const noexcept { return lastStatus_; }
  [[nodiscard]] std::size_t transitionCountSeen() const noexcept { return transitionsSeen_; }
  void reset();

 private:
  struct StateEntry {
    std::string name;
    StateAction action;
  };

  std::unordered_map<std::string, StateEntry> states_;
  std::vector<std::string> order_;
  std::vector<StateTransition> transitions_;
  std::string current_;
  std::string previous_;
  double timeInState_ = 0.0;
  BehaviorStatus lastStatus_ = BehaviorStatus::Success;
  std::size_t transitionsSeen_ = 0;
};

struct PatrolRoute {
  std::string name;
  std::vector<Vec2> waypoints;
  bool loop = true;
  bool pingPong = false;
  std::size_t current = 0;
  int direction = 1;
  Scalar waitTime = Scalar{0};
  Scalar waited = Scalar{0};

  [[nodiscard]] static PatrolRoute linear(std::vector<Vec2> waypoints, bool loop = true);
  [[nodiscard]] static PatrolRoute pingPongRoute(std::vector<Vec2> waypoints);
  [[nodiscard]] Vec2 target() const;
  [[nodiscard]] bool finished() const;
  void advance();
  void update(Scalar deltaTime);
  [[nodiscard]] bool waiting() const { return waited < waitTime; }
  void reset();
};

struct PerceptionSettings {
  Scalar viewRadius = Scalar{320};
  Scalar viewAngle = Scalar{1.9f};
  Scalar hearingRadius = Scalar{200};
  bool requireLineOfSight = true;
  Scalar memoryDuration = Scalar{3};
  Scalar peripheralRadius = Scalar{80};
};

struct PerceptionTarget {
  std::string id;
  Vec2 position{};
  bool visible = false;
  bool heard = false;
  Scalar lastSeen = Scalar{0};
  Scalar distance = Scalar{0};
  Scalar angleOffset = Scalar{0};
  Vec2 lastKnownPosition{};
};

struct PerceptionState {
  std::string selfId;
  Vec2 position{};
  Vec2 facing{1, 0};
  PerceptionSettings settings{};
  std::unordered_map<std::string, PerceptionTarget> targets;
  std::string primaryTarget;
  double time = 0.0;
  std::function<bool(const Vec2&, const Vec2&)> lineOfSight;

  void update(Scalar deltaTime);
  void observe(const std::string& id, const Vec2& targetPosition);
  void hear(const std::string& id, const Vec2& origin);
  [[nodiscard]] bool sees(const std::string& id) const;
  [[nodiscard]] bool detects(const std::string& id) const;
  [[nodiscard]] Vec2 lastKnown(const std::string& id) const;
  [[nodiscard]] const PerceptionTarget* best() const;
  [[nodiscard]] std::size_t visibleCount() const;
  void forget(const std::string& id);
  void clear();
};

struct FieldOfViewSettings {
  Scalar radius = Scalar{300};
  Scalar angle = Scalar{1.7f};
  int rays = 64;
  bool smoothEdges = true;
};

class FieldOfView {
 public:
  void configure(const FieldOfViewSettings& settings) { settings_ = settings; }
  [[nodiscard]] const FieldOfViewSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] bool contains(const Vec2& origin, const Vec2& facing, const Vec2& point) const;
  [[nodiscard]] std::vector<Vec2> polygon(const Vec2& origin, const Vec2& facing,
                                          const std::vector<std::vector<Vec2>>& occluders) const;
  void draw(DrawList& list, const Vec2& origin, const Vec2& facing, const std::vector<std::vector<Vec2>>& occluders,
            const Color& color) const;

 private:
  FieldOfViewSettings settings_{};
};

}
