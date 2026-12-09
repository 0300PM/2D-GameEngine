#include "b2d/plugin/plugin.hpp"

#include <algorithm>
#include <utility>

namespace b2d {

void PluginContext::log(const std::string& message) {
  events_->emit("plugin.log", message);
}

bool PluginManager::registerPlugin(std::unique_ptr<Plugin> plugin) {
  if (plugin == nullptr) return false;
  PluginInfo info = plugin->info();
  if (info.id.empty() || has(info.id)) return false;
  PluginEntry entry;
  entry.info = std::move(info);
  entry.instance = std::move(plugin);
  entry.state = PluginState::Registered;
  entries_.push_back(std::move(entry));
  sortByPriority();
  return true;
}

bool PluginManager::unregisterPlugin(const std::string& id) {
  const auto found = std::find_if(entries_.begin(), entries_.end(), [&id](const PluginEntry& entry) { return entry.info.id == id; });
  if (found == entries_.end()) return false;
  if (found->state == PluginState::Started || found->state == PluginState::Initialized) found->instance->onShutdown(context_);
  entries_.erase(found);
  return true;
}

bool PluginManager::has(const std::string& id) const { return find(id) != nullptr; }

PluginEntry* PluginManager::find(const std::string& id) noexcept {
  for (auto& entry : entries_) {
    if (entry.info.id == id) return &entry;
  }
  return nullptr;
}

const PluginEntry* PluginManager::find(const std::string& id) const noexcept {
  for (const auto& entry : entries_) {
    if (entry.info.id == id) return &entry;
  }
  return nullptr;
}

void PluginManager::sortByPriority() {
  std::stable_sort(entries_.begin(), entries_.end(), [](const PluginEntry& left, const PluginEntry& right) {
    return left.info.priority > right.info.priority;
  });
}

bool PluginManager::dependenciesReady(const PluginInfo& info) const {
  for (const auto& dependency : info.dependencies) {
    const PluginEntry* entry = find(dependency);
    if (entry == nullptr) return false;
    if (entry->state != PluginState::Initialized && entry->state != PluginState::Started) return false;
  }
  return true;
}

bool PluginManager::initializeAll() {
  bool ok = true;
  for (auto& entry : entries_) {
    if (entry.state != PluginState::Registered) continue;
    if (!dependenciesReady(entry.info)) {
      entry.state = PluginState::Failed;
      entry.error = "missing dependency";
      ok = false;
      continue;
    }
    if (entry.instance->onInitialize(context_)) {
      entry.state = PluginState::Initialized;
    } else {
      entry.state = PluginState::Failed;
      entry.error = "initialize failed";
      ok = false;
    }
  }
  return ok;
}

void PluginManager::startAll() {
  for (auto& entry : entries_) {
    if (entry.state != PluginState::Initialized) continue;
    entry.instance->onStart(context_);
    entry.state = PluginState::Started;
  }
}

void PluginManager::stopAll() {
  for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
    if (it->state != PluginState::Started) continue;
    it->instance->onStop(context_);
    it->state = PluginState::Stopped;
  }
}

void PluginManager::updateAll(Scalar deltaTime) {
  for (auto& entry : entries_) {
    if (entry.state != PluginState::Started) continue;
    entry.instance->onUpdate(context_, deltaTime);
  }
}

void PluginManager::shutdownAll() {
  for (auto it = entries_.rbegin(); it != entries_.rend(); ++it) {
    if (it->state == PluginState::Registered || it->state == PluginState::Failed) continue;
    it->instance->onShutdown(context_);
    it->state = PluginState::Stopped;
  }
}

Plugin* PluginManager::plugin(const std::string& id) noexcept {
  PluginEntry* entry = find(id);
  return entry == nullptr ? nullptr : entry->instance.get();
}

PluginState PluginManager::state(const std::string& id) const {
  const PluginEntry* entry = find(id);
  return entry == nullptr ? PluginState::Registered : entry->state;
}

const std::string& PluginManager::lastError(const std::string& id) const {
  const PluginEntry* entry = find(id);
  return entry == nullptr ? empty_ : entry->error;
}

std::vector<std::string> PluginManager::ids() const {
  std::vector<std::string> out;
  out.reserve(entries_.size());
  for (const auto& entry : entries_) out.push_back(entry.info.id);
  return out;
}

}
