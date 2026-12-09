#pragma once

#include "b2d/ai/behavior_tree.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct DialogueChoice {
  std::string text;
  std::string next;
  std::function<bool()> condition;
  std::function<void()> onSelect;
  std::string requiresFlag;
  std::string setsFlag;
  bool once = false;
};

struct DialogueLine {
  std::string speaker;
  std::string text;
  std::string portrait;
  std::string next;
  Scalar duration = Scalar{0};
  std::string emotion;
  std::function<void()> onEnter;
};

struct DialogueNode {
  std::string id;
  std::vector<DialogueLine> lines;
  std::vector<DialogueChoice> choices;
  std::string autoNext;
  std::function<void()> onEnter;
  std::function<void()> onExit;
};

struct DialogueContext {
  std::string speaker;
  std::string listener;
  std::string currentLine;
  std::unordered_map<std::string, bool> flags;
  std::unordered_map<std::string, Scalar> variables;
  std::unordered_map<std::string, std::string> strings;

  [[nodiscard]] bool flag(const std::string& key, bool fallback = false) const;
  void setFlag(const std::string& key, bool value);
  [[nodiscard]] Scalar variable(const std::string& key, Scalar fallback = Scalar{0}) const;
  void setVariable(const std::string& key, Scalar value);
};

struct DialogueStats {
  std::size_t conversations = 0;
  std::size_t linesSeen = 0;
  std::size_t choicesMade = 0;
  std::string lastNode;
};

class DialogueSystem {
 public:
  bool addConversation(const std::string& id);
  bool hasConversation(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> conversations() const;
  bool removeConversation(const std::string& id);

  bool addNode(const std::string& conversation, const DialogueNode& node);
  bool addLine(const std::string& conversation, const std::string& nodeId, const DialogueLine& line);
  bool addChoice(const std::string& conversation, const std::string& nodeId, const DialogueChoice& choice);
  [[nodiscard]] DialogueNode* node(const std::string& conversation, const std::string& nodeId);
  [[nodiscard]] const DialogueNode* node(const std::string& conversation, const std::string& nodeId) const;
  [[nodiscard]] std::size_t nodeCount(const std::string& conversation) const;

  bool start(const std::string& conversation, const std::string& nodeId);
  bool start(const std::string& conversation);
  void stop();
  [[nodiscard]] bool active() const noexcept { return active_; }
  [[nodiscard]] const std::string& conversationId() const noexcept { return conversation_; }
  [[nodiscard]] const std::string& currentNodeId() const noexcept { return currentNode_; }

  bool advance();
  bool choose(std::size_t index);
  bool chooseByText(const std::string& text);
  [[nodiscard]] std::vector<DialogueChoice> availableChoices() const;
  [[nodiscard]] const DialogueLine* currentLine() const;
  [[nodiscard]] std::size_t lineIndex() const noexcept { return lineIndex_; }
  [[nodiscard]] bool finished() const noexcept { return finished_; }

  void setVariable(const std::string& key, Scalar value);
  void setFlag(const std::string& key, bool value);
  [[nodiscard]] bool flag(const std::string& key, bool fallback = false) const;
  [[nodiscard]] Scalar variable(const std::string& key, Scalar fallback = Scalar{0}) const;
  [[nodiscard]] DialogueContext& context() noexcept { return context_; }
  [[nodiscard]] const DialogueContext& context() const noexcept { return context_; }

  void setOnNodeEnter(std::function<void(const std::string&)> handler) { onNodeEnter_ = std::move(handler); }
  void setOnFinish(std::function<void()> handler) { onFinish_ = std::move(handler); }
  void setOnLine(std::function<void(const DialogueLine&)> handler) { onLine_ = std::move(handler); }
  [[nodiscard]] const DialogueStats& stats() const noexcept { return stats_; }

 private:
  bool enterNode(const std::string& nodeId);

  std::unordered_map<std::string, std::unordered_map<std::string, DialogueNode>> conversations_;
  std::vector<std::string> conversationOrder_;
  std::string conversation_;
  std::string currentNode_;
  std::size_t lineIndex_ = 0;
  bool active_ = false;
  bool finished_ = false;
  DialogueContext context_{};
  DialogueStats stats_{};
  std::function<void(const std::string&)> onNodeEnter_;
  std::function<void()> onFinish_;
  std::function<void(const DialogueLine&)> onLine_;
};

enum class InteractionKind : std::uint8_t { Talk = 0, Examine = 1, Pickup = 2, Door = 3, Trigger = 4, Custom = 5 };

struct Interactable {
  std::uint32_t id = 0;
  std::string name;
  InteractionKind kind = InteractionKind::Talk;
  Vec2 position{};
  Scalar radius = Scalar{48};
  bool enabled = true;
  bool consumed = false;
  int priority = 0;
  std::string prompt = "Press E";
  std::string payload;
  std::function<void(const std::string&)> onInteract;
  std::function<bool()> canInteract;
};

class InteractionSystem {
 public:
  std::uint32_t add(const Interactable& interactable);
  bool remove(std::uint32_t id);
  void clear();
  [[nodiscard]] Interactable* find(std::uint32_t id);
  [[nodiscard]] std::size_t count() const noexcept { return order_.size(); }

  void setProbe(const Vec2& position, Scalar radius = Scalar{0});
  [[nodiscard]] std::uint32_t focused() const noexcept { return focused_; }
  [[nodiscard]] const Interactable* focusedEntry() const;
  [[nodiscard]] std::string prompt() const;

  bool interact();
  bool interact(std::uint32_t id);
  [[nodiscard]] std::vector<std::uint32_t> nearby() const;
  [[nodiscard]] std::size_t consumedCount() const;
  void setOnInteract(std::function<void(const Interactable&)> handler) { onInteract_ = std::move(handler); }

 private:
  [[nodiscard]] bool reachable(const Interactable& interactable) const;

  std::unordered_map<std::uint32_t, Interactable> entries_;
  std::vector<std::uint32_t> order_;
  Vec2 probe_{};
  Scalar probeRadius_ = Scalar{0};
  std::uint32_t focused_ = 0;
  std::uint32_t nextId_ = 1;
  std::function<void(const Interactable&)> onInteract_;
};

struct NpcBehaviorSettings {
  Scalar arriveDistance = Scalar{8};
  Scalar chaseDistance = Scalar{240};
  Scalar attackDistance = Scalar{32};
  Scalar fleeHealth = Scalar{0.25f};
  Scalar patrolSpeed = Scalar{60};
  Scalar chaseSpeed = Scalar{140};
  Scalar idleTime = Scalar{1.5f};
};

class NpcBrain {
 public:
  NpcBrain() = default;

  void configure(const NpcBehaviorSettings& settings) { settings_ = settings; }
  [[nodiscard]] const NpcBehaviorSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] NpcBehaviorSettings& settings() noexcept { return settings_; }

  void setRoute(PatrolRoute route) { route_ = std::move(route); }
  [[nodiscard]] PatrolRoute& route() noexcept { return route_; }
  void setStateMachine(StateMachine machine) { machine_ = std::move(machine); }
  [[nodiscard]] StateMachine& stateMachine() noexcept { return machine_; }
  void setPerception(PerceptionState perception) { perception_ = std::move(perception); }
  [[nodiscard]] PerceptionState& perception() noexcept { return perception_; }

  void update(AiContext& context);
  [[nodiscard]] Vec2 desiredDirection() const noexcept { return direction_; }
  [[nodiscard]] Scalar speed() const noexcept { return speed_; }
  [[nodiscard]] bool attacking() const noexcept { return attacking_; }
  [[nodiscard]] bool chasing() const noexcept { return chasing_; }
  [[nodiscard]] bool fleeing() const noexcept { return fleeing_; }
  [[nodiscard]] const std::string& state() const noexcept { return machine_.current(); }

 private:
  NpcBehaviorSettings settings_{};
  PatrolRoute route_{};
  StateMachine machine_{};
  PerceptionState perception_{};
  Vec2 direction_{};
  Scalar speed_ = Scalar{0};
  bool attacking_ = false;
  bool chasing_ = false;
  bool fleeing_ = false;
};

}
