#include "b2d/frontend/markup_registry.hpp"

#include <algorithm>
#include <cctype>

namespace b2d {

namespace {

const MarkupTagDefinition builtinTags[] = {
    {"game", MarkupCategory::Semantic, false, false, false, {}},
    {"scene", MarkupCategory::Semantic, false, false, false, {}},
    {"layer", MarkupCategory::Semantic, false, false, false, {}},
    {"camera", MarkupCategory::Semantic, true, false, false, {}},
    {"view", MarkupCategory::Semantic, false, false, false, {}},
    {"sprite", MarkupCategory::Semantic, true, false, false, {}},
    {"spritesheet", MarkupCategory::Semantic, true, false, false, {"sprite-sheet"}},
    {"animation", MarkupCategory::Semantic, true, false, false, {}},
    {"shape", MarkupCategory::Semantic, true, false, false, {"rect", "circle", "polygon", "line"}},
    {"panel", MarkupCategory::Semantic, false, false, false, {}},
    {"dialog", MarkupCategory::Semantic, false, false, false, {}},
    {"hud", MarkupCategory::Semantic, false, false, false, {}},
    {"menu", MarkupCategory::Semantic, false, false, false, {}},
    {"overlay", MarkupCategory::Semantic, false, false, false, {}},
    {"timer", MarkupCategory::Semantic, true, false, false, {}},
    {"spawn", MarkupCategory::Semantic, true, false, false, {}},
    {"prefab", MarkupCategory::Semantic, false, false, false, {}},
    {"particles", MarkupCategory::Semantic, true, false, false, {"particle-emitter"}},
    {"sound", MarkupCategory::Semantic, true, false, false, {}},
    {"music", MarkupCategory::Semantic, true, false, false, {}},
    {"script", MarkupCategory::Style, false, true, false, {}},
    {"style", MarkupCategory::Style, false, true, false, {}},
    {"template", MarkupCategory::Data, false, false, true, {}},
    {"slot", MarkupCategory::Data, true, false, false, {}},
    {"component", MarkupCategory::Custom, false, false, false, {}},
    {"text", MarkupCategory::Text, false, false, false, {}},
    {"label", MarkupCategory::Text, false, false, false, {}},
    {"value", MarkupCategory::Text, false, false, false, {}},
    {"h1", MarkupCategory::Text, false, false, false, {}},
    {"h2", MarkupCategory::Text, false, false, false, {}},
    {"h3", MarkupCategory::Text, false, false, false, {}},
    {"p", MarkupCategory::Text, false, false, false, {}},
    {"span", MarkupCategory::Text, false, false, false, {}},
    {"row", MarkupCategory::Layout, false, false, false, {}},
    {"column", MarkupCategory::Layout, false, false, false, {}},
    {"grid", MarkupCategory::Layout, false, false, false, {}},
    {"flex", MarkupCategory::Layout, false, false, false, {}},
    {"group", MarkupCategory::Layout, false, false, false, {}},
    {"button", MarkupCategory::Widget, false, false, false, {}},
    {"input", MarkupCategory::Widget, true, false, false, {}},
    {"slider", MarkupCategory::Widget, true, false, false, {}},
    {"progress", MarkupCategory::Widget, true, false, false, {}},
    {"list", MarkupCategory::Widget, false, false, false, {}},
    {"item", MarkupCategory::Widget, false, false, false, {}},
    {"stat", MarkupCategory::Widget, false, false, false, {}},
    {"score", MarkupCategory::Widget, false, false, false, {}},
    {"lives", MarkupCategory::Widget, false, false, false, {}},
    {"level", MarkupCategory::Widget, false, false, false, {}},
    {"timer-text", MarkupCategory::Widget, false, false, false, {}},
    {"absolute", MarkupCategory::Control, false, false, false, {}},
    {"fixed", MarkupCategory::Control, false, false, false, {}},
    {"if", MarkupCategory::Control, false, false, false, {}},
    {"for", MarkupCategory::Control, false, false, false, {}},
};

std::string lowered(const std::string& value) {
  std::string out = value;
  std::transform(out.begin(), out.end(), out.begin(),
                 [](char character) { return static_cast<char>(std::tolower(static_cast<unsigned char>(character))); });
  return out;
}

}

MarkupRegistry::MarkupRegistry() {
  for (const auto& definition : builtinTags) addBuiltin(definition);
}

MarkupRegistry MarkupRegistry::withBuiltins() { return MarkupRegistry{}; }

std::string MarkupRegistry::normalize(const std::string& name) const { return lowercaseTags_ ? lowered(name) : name; }

void MarkupRegistry::addBuiltin(MarkupTagDefinition definition) {
  if (definition.name.empty()) return;
  MarkupTagDefinition stored = std::move(definition);
  stored.name = lowered(stored.name);
  const std::string key = stored.name;
  const auto existing = index_.find(key);
  if (existing != index_.end()) {
    definitions_[existing->second] = stored;
    return;
  }
  index_[key] = definitions_.size();
  for (const std::string& alias : stored.aliases) index_[lowered(alias)] = definitions_.size();
  definitions_.push_back(std::move(stored));
}

bool MarkupRegistry::define(MarkupTagDefinition definition) {
  if (definition.name.empty()) return false;
  MarkupTagDefinition stored = std::move(definition);
  stored.name = lowered(stored.name);
  stored.category = stored.category == MarkupCategory::Unknown ? MarkupCategory::Custom : stored.category;
  const auto existing = index_.find(stored.name);
  if (existing != index_.end()) {
    definitions_[existing->second] = stored;
    return true;
  }
  index_[stored.name] = definitions_.size();
  for (const std::string& alias : stored.aliases) index_[lowered(alias)] = definitions_.size();
  definitions_.push_back(std::move(stored));
  ++customCount_;
  return true;
}

bool MarkupRegistry::undefine(const std::string& name) {
  const auto found = index_.find(lowered(name));
  if (found == index_.end()) return false;
  const std::size_t position = found->second;
  const std::string removedName = definitions_[position].name;
  std::vector<std::string> keys;
  keys.reserve(index_.size());
  for (const auto& entry : index_) {
    if (entry.second == position) keys.push_back(entry.first);
  }
  for (const std::string& key : keys) index_.erase(key);
  definitions_.erase(definitions_.begin() + static_cast<std::ptrdiff_t>(position));
  for (auto& entry : index_) {
    if (entry.second > position) --entry.second;
  }
  if (removedName == lowered(name)) --customCount_;
  return true;
}

bool MarkupRegistry::has(const std::string& name) const { return index_.find(normalize(name)) != index_.end(); }

const MarkupTagDefinition* MarkupRegistry::find(const std::string& name) const {
  const auto found = index_.find(normalize(name));
  return found == index_.end() ? nullptr : &definitions_[found->second];
}

MarkupCategory MarkupRegistry::category(const std::string& name) const {
  const MarkupTagDefinition* definition = find(name);
  return definition == nullptr ? MarkupCategory::Unknown : definition->category;
}

std::vector<std::string> MarkupRegistry::voidTags() const {
  std::vector<std::string> tags;
  for (const auto& definition : definitions_) {
    if (!definition.voidTag) continue;
    tags.push_back(definition.name);
    for (const std::string& alias : definition.aliases) tags.push_back(alias);
  }
  return tags;
}

std::vector<std::string> MarkupRegistry::rawTextTags() const {
  std::vector<std::string> tags;
  for (const auto& definition : definitions_) {
    if (definition.rawText) tags.push_back(definition.name);
  }
  return tags;
}

std::vector<std::string> MarkupRegistry::selfClosingTags() const { return voidTags(); }

}
