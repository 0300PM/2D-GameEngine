#include "b2d/ai/dialogue.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

bool DialogueContext::flag(const std::string& key, bool fallback) const {
  const auto found = flags.find(key);
  return found == flags.end() ? fallback : found->second;
}

void DialogueContext::setFlag(const std::string& key, bool value) { flags[key] = value; }

Scalar DialogueContext::variable(const std::string& key, Scalar fallback) const {
  const auto found = variables.find(key);
  return found == variables.end() ? fallback : found->second;
}

void DialogueContext::setVariable(const std::string& key, Scalar value) { variables[key] = value; }

bool DialogueSystem::addConversation(const std::string& id) {
  if (id.empty() || conversations_.find(id) != conversations_.end()) return false;
  conversations_[id] = {};
  conversationOrder_.push_back(id);
  return true;
}

bool DialogueSystem::hasConversation(const std::string& id) const { return conversations_.find(id) != conversations_.end(); }

std::vector<std::string> DialogueSystem::conversations() const { return conversationOrder_; }

bool DialogueSystem::removeConversation(const std::string& id) {
  if (conversations_.erase(id) == 0) return false;
  conversationOrder_.erase(std::remove(conversationOrder_.begin(), conversationOrder_.end(), id), conversationOrder_.end());
  if (conversation_ == id) stop();
  return true;
}

bool DialogueSystem::addNode(const std::string& conversation, const DialogueNode& node) {
  if (node.id.empty()) return false;
  auto found = conversations_.find(conversation);
  if (found == conversations_.end()) return false;
  if (found->second.find(node.id) != found->second.end()) return false;
  found->second[node.id] = node;
  return true;
}

bool DialogueSystem::addLine(const std::string& conversation, const std::string& nodeId, const DialogueLine& line) {
  DialogueNode* target = node(conversation, nodeId);
  if (target == nullptr) return false;
  target->lines.push_back(line);
  return true;
}

bool DialogueSystem::addChoice(const std::string& conversation, const std::string& nodeId, const DialogueChoice& choice) {
  DialogueNode* target = node(conversation, nodeId);
  if (target == nullptr) return false;
  target->choices.push_back(choice);
  return true;
}

DialogueNode* DialogueSystem::node(const std::string& conversation, const std::string& nodeId) {
  auto found = conversations_.find(conversation);
  if (found == conversations_.end()) return nullptr;
  const auto entry = found->second.find(nodeId);
  return entry == found->second.end() ? nullptr : &entry->second;
}

const DialogueNode* DialogueSystem::node(const std::string& conversation, const std::string& nodeId) const {
  const auto found = conversations_.find(conversation);
  if (found == conversations_.end()) return nullptr;
  const auto entry = found->second.find(nodeId);
  return entry == found->second.end() ? nullptr : &entry->second;
}

std::size_t DialogueSystem::nodeCount(const std::string& conversation) const {
  const auto found = conversations_.find(conversation);
  return found == conversations_.end() ? 0 : found->second.size();
}

bool DialogueSystem::start(const std::string& conversation, const std::string& nodeId) {
  if (conversations_.find(conversation) == conversations_.end()) return false;
  if (conversations_[conversation].find(nodeId) == conversations_[conversation].end()) return false;
  conversation_ = conversation;
  finished_ = false;
  active_ = true;
  ++stats_.conversations;
  return enterNode(nodeId);
}

bool DialogueSystem::start(const std::string& conversation) {
  const auto found = conversations_.find(conversation);
  if (found == conversations_.end() || found->second.empty()) return false;
  return start(conversation, found->second.begin()->first);
}

void DialogueSystem::stop() {
  if (!currentNode_.empty() && !conversation_.empty()) {
    DialogueNode* leaving = node(conversation_, currentNode_);
    if (leaving != nullptr && leaving->onExit != nullptr) leaving->onExit();
  }
  active_ = false;
  finished_ = false;
  currentNode_.clear();
  lineIndex_ = 0;
}

bool DialogueSystem::enterNode(const std::string& nodeId) {
  DialogueNode* target = node(conversation_, nodeId);
  if (target == nullptr) return false;
  currentNode_ = nodeId;
  lineIndex_ = 0;
  stats_.lastNode = nodeId;
  if (target->onEnter != nullptr) target->onEnter();
  if (onNodeEnter_ != nullptr) onNodeEnter_(nodeId);
  if (!target->lines.empty() && onLine_ != nullptr) onLine_(target->lines.front());
  return true;
}

bool DialogueSystem::advance() {
  if (!active_) return false;
  DialogueNode* target = node(conversation_, currentNode_);
  if (target == nullptr) return false;
  if (!target->choices.empty() && lineIndex_ + 1 >= target->lines.size()) {
    if (target->choices.empty()) return false;
    return true;
  }
  if (lineIndex_ + 1 < target->lines.size()) {
    ++lineIndex_;
    ++stats_.linesSeen;
    if (onLine_ != nullptr) onLine_(target->lines[lineIndex_]);
    return true;
  }
  if (!target->autoNext.empty()) {
    const std::string next = target->autoNext;
    if (target->onExit != nullptr) target->onExit();
    return enterNode(next);
  }
  active_ = false;
  finished_ = true;
  if (onFinish_ != nullptr) onFinish_();
  return false;
}

bool DialogueSystem::choose(std::size_t index) {
  if (!active_) return false;
  DialogueNode* target = node(conversation_, currentNode_);
  if (target == nullptr || index >= target->choices.size()) return false;
  DialogueChoice& choice = target->choices[index];
  if (choice.condition != nullptr && !choice.condition()) return false;
  if (!choice.requiresFlag.empty() && !context_.flag(choice.requiresFlag)) return false;
  if (choice.onSelect != nullptr) choice.onSelect();
  if (!choice.setsFlag.empty()) context_.setFlag(choice.setsFlag, true);
  ++stats_.choicesMade;
  if (choice.once) choice.condition = []() { return false; };
  if (target->onExit != nullptr) target->onExit();
  if (choice.next.empty()) {
    active_ = false;
    finished_ = true;
    if (onFinish_ != nullptr) onFinish_();
    return true;
  }
  return enterNode(choice.next);
}

bool DialogueSystem::chooseByText(const std::string& text) {
  const std::vector<DialogueChoice> choices = availableChoices();
  for (std::size_t index = 0; index < choices.size(); ++index) {
    if (choices[index].text == text) return choose(index);
  }
  return false;
}

std::vector<DialogueChoice> DialogueSystem::availableChoices() const {
  std::vector<DialogueChoice> result;
  const DialogueNode* target = node(conversation_, currentNode_);
  if (target == nullptr) return result;
  for (const DialogueChoice& choice : target->choices) {
    if (choice.condition != nullptr && !choice.condition()) continue;
    if (!choice.requiresFlag.empty() && !context_.flag(choice.requiresFlag)) continue;
    result.push_back(choice);
  }
  return result;
}

const DialogueLine* DialogueSystem::currentLine() const {
  const DialogueNode* target = node(conversation_, currentNode_);
  if (target == nullptr || target->lines.empty()) return nullptr;
  if (lineIndex_ >= target->lines.size()) return &target->lines.back();
  return &target->lines[lineIndex_];
}

void DialogueSystem::setVariable(const std::string& key, Scalar value) { context_.setVariable(key, value); }

void DialogueSystem::setFlag(const std::string& key, bool value) { context_.setFlag(key, value); }

bool DialogueSystem::flag(const std::string& key, bool fallback) const { return context_.flag(key, fallback); }

Scalar DialogueSystem::variable(const std::string& key, Scalar fallback) const { return context_.variable(key, fallback); }

std::uint32_t InteractionSystem::add(const Interactable& interactable) {
  Interactable copy = interactable;
  copy.id = nextId_++;
  entries_[copy.id] = copy;
  order_.push_back(copy.id);
  return copy.id;
}

bool InteractionSystem::remove(std::uint32_t id) {
  if (entries_.erase(id) == 0) return false;
  order_.erase(std::remove(order_.begin(), order_.end(), id), order_.end());
  if (focused_ == id) focused_ = 0;
  return true;
}

void InteractionSystem::clear() {
  entries_.clear();
  order_.clear();
  focused_ = 0;
}

Interactable* InteractionSystem::find(std::uint32_t id) {
  const auto found = entries_.find(id);
  return found == entries_.end() ? nullptr : &found->second;
}

bool InteractionSystem::reachable(const Interactable& interactable) const {
  if (!interactable.enabled || interactable.consumed) return false;
  if (interactable.canInteract != nullptr && !interactable.canInteract()) return false;
  const Scalar reach = interactable.radius + probeRadius_;
  return (interactable.position - probe_).lengthSquared() <= reach * reach;
}

void InteractionSystem::setProbe(const Vec2& position, Scalar radius) {
  probe_ = position;
  probeRadius_ = radius;
  std::uint32_t best = 0;
  int bestPriority = -2147483647;
  Scalar bestDistance = Scalar{1e30f};
  for (std::uint32_t id : order_) {
    const auto found = entries_.find(id);
    if (found == entries_.end()) continue;
    const Interactable& entry = found->second;
    if (!reachable(entry)) continue;
    const Scalar distance = (entry.position - probe_).lengthSquared();
    if (entry.priority > bestPriority || (entry.priority == bestPriority && distance < bestDistance)) {
      bestPriority = entry.priority;
      bestDistance = distance;
      best = id;
    }
  }
  focused_ = best;
}

const Interactable* InteractionSystem::focusedEntry() const {
  if (focused_ == 0) return nullptr;
  const auto found = entries_.find(focused_);
  return found == entries_.end() ? nullptr : &found->second;
}

std::string InteractionSystem::prompt() const {
  const Interactable* entry = focusedEntry();
  return entry == nullptr ? std::string{} : entry->prompt;
}

bool InteractionSystem::interact() { return focused_ == 0 ? false : interact(focused_); }

bool InteractionSystem::interact(std::uint32_t id) {
  const auto found = entries_.find(id);
  if (found == entries_.end()) return false;
  Interactable& entry = found->second;
  if (!reachable(entry)) return false;
  if (entry.onInteract != nullptr) entry.onInteract(entry.payload);
  if (onInteract_ != nullptr) onInteract_(entry);
  if (entry.kind == InteractionKind::Pickup || entry.kind == InteractionKind::Door) entry.consumed = true;
  return true;
}

std::vector<std::uint32_t> InteractionSystem::nearby() const {
  std::vector<std::uint32_t> result;
  for (std::uint32_t id : order_) {
    const auto found = entries_.find(id);
    if (found == entries_.end()) continue;
    if (reachable(found->second)) result.push_back(id);
  }
  return result;
}

std::size_t InteractionSystem::consumedCount() const {
  std::size_t count = 0;
  for (const auto& entry : entries_) {
    if (entry.second.consumed) ++count;
  }
  return count;
}

void NpcBrain::update(AiContext& context) {
  if (machine_.stateCount() == 0) {
    machine_.addState("idle");
    machine_.addState("patrol");
    machine_.addState("chase");
    machine_.addState("attack");
    machine_.addState("flee");
    machine_.addTransition("idle", "patrol", [](const AiContext&) { return true; });
    machine_.addTransition("patrol", "chase", [this](const AiContext&) { return perception_.visibleCount() > 0; }, 5);
    machine_.addTransition("chase", "attack",
                           [this, &context](const AiContext&) {
                             return perception_.visibleCount() > 0 &&
                                    context.distanceToTarget() <= settings_.attackDistance;
                           },
                           10);
    machine_.addTransition("chase", "patrol", [this](const AiContext&) { return perception_.visibleCount() == 0; });
    machine_.addTransition("attack", "chase", [this, &context](const AiContext&) {
      return context.distanceToTarget() > settings_.attackDistance;
    });
    machine_.addTransition("*", "flee", [this, &context](const AiContext&) { return context.health <= settings_.fleeHealth; }, 20);
    machine_.addTransition("flee", "patrol", [this, &context](const AiContext&) { return context.health > settings_.fleeHealth; });
    (void)machine_.setState("idle");
  }

  perception_.position = context.position;
  if (context.flags.find("sawTarget") != context.flags.end()) {
    if (context.flag("sawTarget")) perception_.observe("target", context.target);
  }
  perception_.update(context.deltaTime);
  route_.update(context.deltaTime);
  (void)machine_.update(context);

  const std::string& state = machine_.current();
  direction_ = Vec2{};
  speed_ = Scalar{0};
  attacking_ = false;
  chasing_ = false;
  fleeing_ = false;

  if (state == "patrol") {
    const Vec2 waypoint = route_.target();
    const Vec2 delta = waypoint - context.position;
    const Scalar distance = delta.length();
    if (distance <= settings_.arriveDistance) {
      route_.advance();
    } else {
      direction_ = delta * (Scalar{1} / distance);
      speed_ = settings_.patrolSpeed;
    }
  } else if (state == "chase") {
    chasing_ = true;
    const Vec2 delta = context.target - context.position;
    const Scalar distance = delta.length();
    if (distance > Scalar{0.0001f}) direction_ = delta * (Scalar{1} / distance);
    speed_ = settings_.chaseSpeed;
  } else if (state == "attack") {
    attacking_ = true;
    const Vec2 delta = context.target - context.position;
    const Scalar distance = delta.length();
    if (distance > Scalar{0.0001f}) direction_ = delta * (Scalar{1} / distance);
    speed_ = Scalar{0};
  } else if (state == "flee") {
    fleeing_ = true;
    const Vec2 delta = context.position - context.target;
    const Scalar distance = delta.length();
    if (distance > Scalar{0.0001f}) direction_ = delta * (Scalar{1} / distance);
    speed_ = settings_.chaseSpeed;
  }
}

}
