#include "b2d/core/event_bus.hpp"

#include <algorithm>
#include <exception>

namespace b2d {

void EventBus::invoke(const TypedHandler& entry, const void* payload) {
  try {
    entry.handler(payload);
  } catch (const std::exception& error) {
    if (errorHandler_) errorHandler_(entry.event, error.what());
  } catch (...) {
    if (errorHandler_) errorHandler_(entry.event, "unknown error");
  }
}

bool EventBus::off(const std::string& event, EventId id) {
  const auto iterator = handlers_.find(event);
  if (iterator == handlers_.end()) return false;
  auto& list = iterator->second;
  const auto position = std::find_if(list.begin(), list.end(), [id](const TypedHandler& entry) { return entry.id == id; });
  if (position == list.end()) return false;
  list.erase(position);
  return true;
}

void EventBus::off(EventId id) {
  for (auto& [name, list] : handlers_) {
    const auto position = std::find_if(list.begin(), list.end(), [id](const TypedHandler& entry) { return entry.id == id; });
    if (position != list.end()) list.erase(position);
  }
}

void EventBus::offAll(const std::string& event) { handlers_.erase(event); }

void EventBus::emitRaw(const std::string& event, const void* payload) {
  const auto iterator = handlers_.find(event);
  if (iterator == handlers_.end() || iterator->second.empty()) return;
  std::vector<TypedHandler> snapshot = iterator->second;
  for (const auto& entry : snapshot) {
    invoke(entry, payload);
    if (entry.once) (void)off(event, entry.id);
  }
}

void EventBus::emitRawCancelable(const std::string& event, const void* payload, bool& cancelled) {
  const auto iterator = handlers_.find(event);
  if (iterator == handlers_.end() || iterator->second.empty()) return;
  std::vector<TypedHandler> snapshot = iterator->second;
  for (const auto& entry : snapshot) {
    if (cancelled) break;
    invoke(entry, payload);
    if (entry.once) (void)off(event, entry.id);
  }
}

void EventBus::update() {
  if (queue_.empty()) return;
  const std::vector<std::string> queued = queue_;
  queue_.clear();
  for (const auto& event : queued) emitRaw(event, nullptr);
}

void EventBus::clear() {
  handlers_.clear();
  pending_.clear();
  queue_.clear();
  names_.clear();
}

void EventBus::clearPrefix(const std::string& prefix) {
  for (auto iterator = handlers_.begin(); iterator != handlers_.end();) {
    if (iterator->first.rfind(prefix, 0) == 0) {
      iterator = handlers_.erase(iterator);
    } else {
      ++iterator;
    }
  }
}

std::size_t EventBus::listenerCount(const std::string& event) const {
  const auto iterator = handlers_.find(event);
  return iterator == handlers_.end() ? 0u : iterator->second.size();
}

std::size_t EventBus::totalListeners() const noexcept {
  std::size_t total = 0;
  for (const auto& [name, list] : handlers_) total += list.size();
  return total;
}

}
