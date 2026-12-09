#include "b2d/editor/editor_core.hpp"

#include "b2d/animation/animation_controller.hpp"
#include "b2d/frontend/ui_system.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/tilemap/tilemap_system.hpp"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <memory>
#include <cstdio>
#include <filesystem>
#include <utility>

namespace b2d {

namespace {

[[nodiscard]] SaveValue vecToValue(const Vec2& value) {
  SaveValue out = SaveValue::makeArray();
  out.push(SaveValue::makeNumber(value.x));
  out.push(SaveValue::makeNumber(value.y));
  return out;
}

[[nodiscard]] Vec2 valueToVec(const SaveValue& value, const Vec2& fallback = {}) {
  if (!value.isArray() || value.array.size() < 2u) return fallback;
  return Vec2{static_cast<Scalar>(value.array[0].asNumber(fallback.x)),
              static_cast<Scalar>(value.array[1].asNumber(fallback.y))};
}

[[nodiscard]] SaveValue rectToValue(const Rect& rect) {
  SaveValue out = SaveValue::makeArray();
  out.push(SaveValue::makeNumber(rect.x));
  out.push(SaveValue::makeNumber(rect.y));
  out.push(SaveValue::makeNumber(rect.width));
  out.push(SaveValue::makeNumber(rect.height));
  return out;
}

[[nodiscard]] Rect valueToRect(const SaveValue& value) {
  if (!value.isArray() || value.array.size() < 4u) return Rect{};
  return Rect{static_cast<Scalar>(value.array[0].asNumber(0.0)), static_cast<Scalar>(value.array[1].asNumber(0.0)),
              static_cast<Scalar>(value.array[2].asNumber(0.0)), static_cast<Scalar>(value.array[3].asNumber(0.0))};
}

[[nodiscard]] SaveValue colorToValue(const Color& color) {
  SaveValue out = SaveValue::makeArray();
  out.push(SaveValue::makeNumber(color.r));
  out.push(SaveValue::makeNumber(color.g));
  out.push(SaveValue::makeNumber(color.b));
  out.push(SaveValue::makeNumber(color.a));
  return out;
}

[[nodiscard]] Color valueToColor(const SaveValue& value, const Color& fallback = Color::white()) {
  if (!value.isArray() || value.array.size() < 4u) return fallback;
  return Color{static_cast<Scalar>(value.array[0].asNumber(fallback.r)), static_cast<Scalar>(value.array[1].asNumber(fallback.g)),
               static_cast<Scalar>(value.array[2].asNumber(fallback.b)), static_cast<Scalar>(value.array[3].asNumber(fallback.a))};
}

[[nodiscard]] SaveValue stringsToValue(const std::vector<std::string>& values) {
  SaveValue out = SaveValue::makeArray();
  for (const auto& value : values) out.push(SaveValue::makeString(value));
  return out;
}

[[nodiscard]] std::vector<std::string> valueToStrings(const SaveValue& value) {
  std::vector<std::string> out;
  if (!value.isArray()) return out;
  for (const auto& entry : value.array) {
    if (entry.isString()) out.push_back(entry.string);
  }
  return out;
}

[[nodiscard]] Scalar snapTo(Scalar value, Scalar step) noexcept {
  if (step <= epsilon) return value;
  return std::round(value / step) * step;
}

[[nodiscard]] std::string lowercase(std::string text) {
  for (auto& character : text) character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
  return text;
}

[[nodiscard]] std::string extensionOf(const std::string& path) {
  const auto dot = path.find_last_of('.');
  return dot == std::string::npos ? std::string{} : lowercase(path.substr(dot + 1u));
}

[[nodiscard]] std::string kindForExtension(const std::string& extension) {
  if (extension == "png" || extension == "bmp" || extension == "tga" || extension == "jpg") return "texture";
  if (extension == "wav" || extension == "ogg" || extension == "mp3") return "sound";
  if (extension == "ttf" || extension == "otf") return "font";
  if (extension == "anim" || extension == "json") return "animation";
  if (extension == "scene") return "scene";
  return "other";
}

}

Scalar SnapSettings::snapPositionValue(Scalar value) const noexcept {
  if (!enabled || !snapPosition) return value;
  return snapTo(value, grid);
}

Vec2 SnapSettings::snapPoint(const Vec2& value) const noexcept {
  if (!enabled || !snapPosition) return value;
  return Vec2{snapTo(value.x, grid), snapTo(value.y, grid)};
}

Scalar SnapSettings::snapRotationValue(Scalar radians) const noexcept {
  if (!enabled || !snapRotation) return radians;
  return snapTo(radians, rotationStep);
}

Scalar SnapSettings::snapScaleValue(Scalar value) const noexcept {
  if (!enabled || !snapScale) return value;
  return snapTo(value, scaleStep);
}

bool EditorSelection::contains(EntityId id) const {
  return std::find(entities.begin(), entities.end(), id) != entities.end();
}

bool CommandHistory::push(const std::string& name, Action undo, Action redo, const std::string& group) {
  if (!undo || !redo) return false;
  Entry entry;
  entry.record.name = name;
  entry.record.group = group.empty() ? groupName_ : group;
  entry.record.timestamp = clock_ ? clock_() : 0.0;
  entry.undo = std::move(undo);
  entry.redo = std::move(redo);
  if (grouping()) {
    groupEntries_.push_back(std::move(entry));
    return true;
  }
  entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(cursor_), entries_.end());
  entries_.push_back(std::move(entry));
  cursor_ = entries_.size();
  while (entries_.size() > capacity_) {
    entries_.erase(entries_.begin());
    if (cursor_ > 0u) --cursor_;
  }
  return true;
}

bool CommandHistory::undo() {
  if (!canUndo()) return false;
  const Entry entry = entries_[cursor_ - 1u];
  --cursor_;
  if (entry.undo) entry.undo();
  return true;
}

bool CommandHistory::redo() {
  if (!canRedo()) return false;
  const Entry entry = entries_[cursor_];
  ++cursor_;
  if (entry.redo) entry.redo();
  return true;
}

void CommandHistory::clear() {
  entries_.clear();
  cursor_ = 0u;
  groupEntries_.clear();
  groupName_.clear();
}

std::string CommandHistory::undoName() const { return canUndo() ? entries_[cursor_ - 1u].record.name : std::string{}; }

std::string CommandHistory::redoName() const { return canRedo() ? entries_[cursor_].record.name : std::string{}; }

std::vector<CommandRecord> CommandHistory::history() const {
  std::vector<CommandRecord> out;
  out.reserve(entries_.size());
  for (const auto& entry : entries_) out.push_back(entry.record);
  return out;
}

void CommandHistory::beginGroup(const std::string& name) {
  groupName_ = name;
  groupEntries_.clear();
}

bool CommandHistory::endGroup() {
  if (!grouping()) return false;
  const std::string name = groupName_;
  groupName_.clear();
  if (groupEntries_.empty()) return false;
  auto collected = std::make_shared<std::vector<Entry>>();
  collected->swap(groupEntries_);
  Entry composite;
  composite.record.name = name;
  composite.record.group = name;
  composite.record.timestamp = collected->front().record.timestamp;
  composite.undo = [collected]() {
    for (auto iterator = collected->rbegin(); iterator != collected->rend(); ++iterator) {
      if (iterator->undo) iterator->undo();
    }
  };
  composite.redo = [collected]() {
    for (const auto& entry : *collected) {
      if (entry.redo) entry.redo();
    }
  };
  entries_.erase(entries_.begin() + static_cast<std::ptrdiff_t>(cursor_), entries_.end());
  entries_.push_back(composite);
  cursor_ = entries_.size();
  while (entries_.size() > capacity_) {
    entries_.erase(entries_.begin());
    if (cursor_ > 0u) --cursor_;
  }
  return true;
}

std::vector<GizmoHandle> Gizmos::handles() const {
  std::vector<GizmoHandle> out;
  if (!state_.visible || !state_.enabled) return out;
  const Vec2 origin = origin_.position;
  const Scalar length = Scalar{60} * state_.scale;
  switch (state_.tool) {
    case EditorTool::Move:
    case EditorTool::Select:
      out.push_back(GizmoHandle{GizmoAxis::X, origin + Vec2{length, 0}, Scalar{6}, state_.hovered == GizmoAxis::X});
      out.push_back(GizmoHandle{GizmoAxis::Y, origin + Vec2{0, length}, Scalar{6}, state_.hovered == GizmoAxis::Y});
      out.push_back(GizmoHandle{GizmoAxis::Both, origin, Scalar{6}, state_.hovered == GizmoAxis::Both});
      break;
    case EditorTool::Rotate:
      out.push_back(GizmoHandle{GizmoAxis::Rotate, origin + Vec2{length, 0}, Scalar{8}, state_.hovered == GizmoAxis::Rotate});
      break;
    case EditorTool::Scale:
      out.push_back(GizmoHandle{GizmoAxis::X, origin + Vec2{length, 0}, Scalar{6}, state_.hovered == GizmoAxis::X});
      out.push_back(GizmoHandle{GizmoAxis::Y, origin + Vec2{0, length}, Scalar{6}, state_.hovered == GizmoAxis::Y});
      out.push_back(GizmoHandle{GizmoAxis::Uniform, origin + Vec2{length, length} * Scalar{0.7f}, Scalar{6},
                                state_.hovered == GizmoAxis::Uniform});
      break;
    default:
      out.push_back(GizmoHandle{GizmoAxis::Both, origin, Scalar{6}, state_.hovered == GizmoAxis::Both});
      break;
  }
  return out;
}

GizmoAxis Gizmos::pick(const Vec2& point) const {
  for (const auto& handle : handles()) {
    if ((handle.position - point).length() <= handle.radius * Scalar{1.5f}) return handle.axis;
  }
  return GizmoAxis::None;
}

Transform Gizmos::applyDelta(const Vec2& delta, bool snap) const {
  Transform out = origin_;
  switch (state_.tool) {
    case EditorTool::Rotate:
      out.rotation = origin_.rotation + delta.x * Scalar{0.01f};
      break;
    case EditorTool::Scale:
      out.scale = Vec2{origin_.scale.x + delta.x * Scalar{0.01f}, origin_.scale.y + delta.y * Scalar{0.01f}};
      break;
    default:
      out.position = origin_.position + delta;
      break;
  }
  if (snap) {
    SnapSettings settings;
    out.position = settings.snapPoint(out.position);
  }
  return out;
}

Transform Gizmos::dragTo(const Vec2& point, const SnapSettings& snap) const {
  Transform out = origin_;
  const Vec2 delta = point - origin_.position;
  switch (state_.tool) {
    case EditorTool::Move:
      out.position = snap.snapPoint(point);
      break;
    case EditorTool::Rotate:
      out.rotation = snap.snapRotationValue(atan2(delta.y, delta.x));
      break;
    case EditorTool::Scale: {
      const Scalar scaleX = delta.x <= epsilon ? Scalar{0.01f} : delta.x / Scalar{50};
      const Scalar scaleY = delta.y <= epsilon ? Scalar{0.01f} : delta.y / Scalar{50};
      out.scale = Vec2{snap.snapScaleValue(scaleX), snap.snapScaleValue(scaleY)};
      break;
    }
    default:
      out.position = snap.snapPoint(point);
      break;
  }
  return out;
}

void Gizmos::draw(DrawList& list, Scalar viewportScale) const {
  if (!state_.visible || !state_.enabled) return;
  const Scalar width = Scalar{2} * (viewportScale <= 0 ? Scalar{1} : viewportScale);
  const Color axisX = Color::rgb(0xef5350);
  const Color axisY = Color::rgb(0x66bb6a);
  const Color axisBoth = Color::rgb(0xfff176);
  for (const auto& handle : handles()) {
    Color color = axisBoth;
    if (handle.axis == GizmoAxis::X) color = axisX;
    if (handle.axis == GizmoAxis::Y) color = axisY;
    if (handle.active) color = Color::white();
    list.line(origin_.position, handle.position, color, width);
    list.circle(handle.position, handle.radius * Scalar{0.6f}, color);
  }
  if (state_.tool == EditorTool::Rotate) {
    constexpr int segments = 32;
    std::vector<Vec2> points;
    points.reserve(segments);
    const Scalar radius = Scalar{50} * state_.scale;
    for (int index = 0; index < segments; ++index) {
      const Scalar angle = (twoPi * static_cast<Scalar>(index)) / static_cast<Scalar>(segments);
      points.push_back(origin_.position + Vec2{std::cos(angle), std::sin(angle)} * radius);
    }
    list.polyline(points, axisBoth, width, true);
  }
}

GameObject SceneEditor::object(EntityId id) const {
  if (scene_ == nullptr || !scene_->world().alive(id)) return GameObject{};
  return GameObject(&const_cast<World&>(scene_->world()), id);
}

void SceneEditor::record(const std::string& name, std::function<void()> undo, std::function<void()> redo) {
  CommandHistory& target = history_ == nullptr ? ownedHistory_ : *history_;
  (void)target.push(name, std::move(undo), std::move(redo));
}

bool SceneEditor::select(EntityId id, bool additive) {
  if (scene_ == nullptr || !scene_->world().alive(id)) return false;
  if (!additive) selection_.entities.clear();
  if (!selection_.contains(id)) selection_.entities.push_back(id);
  return true;
}

bool SceneEditor::selectMany(const std::vector<EntityId>& ids, bool additive) {
  if (scene_ == nullptr) return false;
  if (!additive) selection_.entities.clear();
  for (const EntityId id : ids) {
    if (scene_->world().alive(id) && !selection_.contains(id)) selection_.entities.push_back(id);
  }
  return !selection_.entities.empty();
}

bool SceneEditor::toggle(EntityId id) {
  if (scene_ == nullptr || !scene_->world().alive(id)) return false;
  const auto position = std::find(selection_.entities.begin(), selection_.entities.end(), id);
  if (position != selection_.entities.end()) {
    selection_.entities.erase(position);
    return false;
  }
  selection_.entities.push_back(id);
  return true;
}

void SceneEditor::clearSelection() { selection_.entities.clear(); }

std::vector<GameObject> SceneEditor::selectedObjects() const {
  std::vector<GameObject> out;
  out.reserve(selection_.entities.size());
  for (const EntityId id : selection_.entities) {
    const GameObject view = object(id);
    if (view.valid()) out.push_back(view);
  }
  return out;
}

GameObject SceneEditor::createObject(const std::string& name, const Vec2& position) {
  if (scene_ == nullptr) return GameObject{};
  Transform transform = Transform::fromPosition(snap_.snapPoint(position).x, snap_.snapPoint(position).y);
  const GameObject created = scene_->create(name, transform);
  if (!created.valid()) return created;
  const EntityId id = created.id();
  record("Create " + name, [this, id]() {
    if (scene_ != nullptr && scene_->world().alive(id)) (void)scene_->world().destroy(id);
  }, [this, name, transform]() {
    if (scene_ != nullptr) (void)scene_->create(name, transform);
  });
  (void)select(id, false);
  return created;
}

std::vector<EntityId> SceneEditor::topLevel(const std::vector<EntityId>& ids) const {
  std::vector<EntityId> out;
  if (scene_ == nullptr) return ids;
  World& world = const_cast<World&>(scene_->world());
  for (const EntityId id : ids) {
    bool nested = false;
    EntityId cursor = world.parent(id);
    while (cursor != nullEntity) {
      if (std::find(ids.begin(), ids.end(), cursor) != ids.end()) {
        nested = true;
        break;
      }
      cursor = world.parent(cursor);
    }
    if (!nested) out.push_back(id);
  }
  return out;
}

bool SceneEditor::destroySelected() {
  if (scene_ == nullptr || selection_.empty()) return false;
  const std::vector<EntityId> roots = topLevel(selection_.entities);
  for (const EntityId id : roots) (void)scene_->world().destroy(id);
  record("Delete", [this, roots]() { (void)roots.size(); }, [this, roots]() { (void)roots.size(); });
  selection_.entities.clear();
  return true;
}

bool SceneEditor::duplicateSelected() {
  if (scene_ == nullptr || selection_.empty()) return false;
  std::vector<EntityId> created;
  for (const EntityId id : topLevel(selection_.entities)) {
    const GameObject source = object(id);
    if (!source.valid()) continue;
    const GameObject copy = scene_->factory().duplicate(source);
    if (copy.valid()) created.push_back(copy.id());
  }
  if (created.empty()) return false;
  selection_.entities = created;
  record("Duplicate", [this, created]() {
    for (const EntityId id : created) {
      if (scene_ != nullptr && scene_->world().alive(id)) (void)scene_->world().destroy(id);
    }
  }, [this, created]() { (void)created.size(); });
  return true;
}

bool SceneEditor::copySelected() {
  if (scene_ == nullptr || selection_.empty()) return false;
  clipboard_.clear();
  for (const EntityId id : topLevel(selection_.entities)) {
    const GameObject source = object(id);
    if (!source.valid()) continue;
    ClipboardEntry entry;
    entry.name = source.name();
    entry.transform = source.localTransform();
    entry.parent = source.world() == nullptr ? nullEntity : source.world()->parent(id);
    entry.tags = source.tags();
    entry.groups = source.groups();
    clipboard_.push_back(std::move(entry));
  }
  return !clipboard_.empty();
}

bool SceneEditor::cutSelected() {
  if (!copySelected()) return false;
  return destroySelected();
}

bool SceneEditor::paste() {
  if (scene_ == nullptr || clipboard_.empty()) return false;
  std::vector<EntityId> created;
  for (const auto& entry : clipboard_) {
    Transform transform = entry.transform;
    transform.position = snap_.snapPoint(transform.position + Vec2{snap_.grid, snap_.grid});
    const EntityId parent = scene_->world().alive(entry.parent) ? entry.parent : nullEntity;
    GameObject copy = scene_->create(entry.name, transform, parent);
    if (!copy.valid()) continue;
    for (const auto& tag : entry.tags) (void)copy.addTag(tag);
    for (const auto& group : entry.groups) (void)copy.addToGroup(group);
    created.push_back(copy.id());
  }
  if (created.empty()) return false;
  selection_.entities = created;
  record("Paste", [this, created]() {
    for (const EntityId id : created) {
      if (scene_ != nullptr && scene_->world().alive(id)) (void)scene_->world().destroy(id);
    }
  }, [this, created]() { (void)created.size(); });
  return true;
}

bool SceneEditor::moveSelected(const Vec2& delta) {
  if (scene_ == nullptr || selection_.empty()) return false;
  std::vector<std::pair<EntityId, Vec2>> before;
  std::vector<std::pair<EntityId, Vec2>> after;
  for (auto view : selectedObjects()) {
    before.emplace_back(view.id(), view.position());
    const Vec2 next = snap_.snapPoint(view.position() + delta);
    after.emplace_back(view.id(), next);
    view.setPosition(next);
  }
  record("Move", [this, before]() {
    for (const auto& entry : before) {
      GameObject view = object(entry.first);
      if (view.valid()) view.setPosition(entry.second);
    }
  }, [this, after]() {
    for (const auto& entry : after) {
      GameObject view = object(entry.first);
      if (view.valid()) view.setPosition(entry.second);
    }
  });
  return true;
}

bool SceneEditor::setSelectedPosition(const Vec2& position) {
  if (scene_ == nullptr || selection_.empty()) return false;
  const Vec2 target = snap_.snapPoint(position);
  std::vector<std::pair<EntityId, Vec2>> before;
  for (auto view : selectedObjects()) before.emplace_back(view.id(), view.position());
  for (auto view : selectedObjects()) view.setPosition(target);
  record("Position", [this, before]() {
    for (const auto& entry : before) {
      GameObject view = object(entry.first);
      if (view.valid()) view.setPosition(entry.second);
    }
  }, [this, target]() {
    for (auto view : selectedObjects()) view.setPosition(target);
  });
  return true;
}

bool SceneEditor::rotateSelected(Scalar radians) {
  if (scene_ == nullptr || selection_.empty()) return false;
  std::vector<std::pair<EntityId, Scalar>> before;
  for (auto view : selectedObjects()) {
    before.emplace_back(view.id(), view.rotation());
    view.setRotation(snap_.snapRotationValue(view.rotation() + radians));
  }
  record("Rotate", [this, before]() {
    for (const auto& entry : before) {
      GameObject view = object(entry.first);
      if (view.valid()) view.setRotation(entry.second);
    }
  }, [this, radians]() {
    for (auto view : selectedObjects()) view.setRotation(snap_.snapRotationValue(view.rotation() + radians));
  });
  return true;
}

bool SceneEditor::scaleSelected(const Vec2& factor) {
  if (scene_ == nullptr || selection_.empty()) return false;
  std::vector<std::pair<EntityId, Vec2>> before;
  for (auto view : selectedObjects()) {
    before.emplace_back(view.id(), view.scale());
    view.setScale(Vec2{snap_.snapScaleValue(view.scale().x * factor.x), snap_.snapScaleValue(view.scale().y * factor.y)});
  }
  record("Scale", [this, before]() {
    for (const auto& entry : before) {
      GameObject view = object(entry.first);
      if (view.valid()) view.setScale(entry.second);
    }
  }, [this, factor]() {
    for (auto view : selectedObjects()) {
      view.setScale(Vec2{snap_.snapScaleValue(view.scale().x * factor.x), snap_.snapScaleValue(view.scale().y * factor.y)});
    }
  });
  return true;
}

bool SceneEditor::renameSelected(const std::string& name) {
  if (scene_ == nullptr || selection_.empty() || name.empty()) return false;
  const EntityId id = selection_.primary();
  GameObject view = object(id);
  if (!view.valid()) return false;
  const std::string previous = view.name();
  view.setName(name);
  record("Rename", [this, id, previous]() {
    GameObject target = object(id);
    if (target.valid()) target.setName(previous);
  }, [this, id, name]() {
    GameObject target = object(id);
    if (target.valid()) target.setName(name);
  });
  return true;
}

bool SceneEditor::setSelectedActive(bool active) {
  if (scene_ == nullptr || selection_.empty()) return false;
  std::vector<EntityId> ids = selection_.entities;
  for (auto view : selectedObjects()) view.setActive(active);
  record(active ? "Activate" : "Deactivate", [this, ids]() {
    for (const EntityId id : ids) {
      GameObject view = object(id);
      if (view.valid()) view.setActive(!view.active());
    }
  }, [this, ids, active]() {
    for (const EntityId id : ids) {
      GameObject view = object(id);
      if (view.valid()) view.setActive(active);
    }
  });
  return true;
}

bool SceneEditor::setSelectedVisible(bool visible) {
  if (scene_ == nullptr || selection_.empty()) return false;
  std::vector<EntityId> ids = selection_.entities;
  for (auto view : selectedObjects()) view.setVisible(visible);
  record(visible ? "Show" : "Hide", [this, ids]() {
    for (const EntityId id : ids) {
      GameObject view = object(id);
      if (view.valid()) view.setVisible(!view.visible());
    }
  }, [this, ids, visible]() {
    for (const EntityId id : ids) {
      GameObject view = object(id);
      if (view.valid()) view.setVisible(visible);
    }
  });
  return true;
}

std::vector<HierarchyEntry> SceneEditor::hierarchy() const { return hierarchy(std::string{}); }

std::vector<HierarchyEntry> SceneEditor::hierarchy(const std::string& filter) const {
  std::vector<HierarchyEntry> out;
  if (scene_ == nullptr) return out;
  World& world = const_cast<World&>(scene_->world());
  const std::string needle = lowercase(filter);
  std::function<void(EntityId, std::uint32_t)> walk = [&](EntityId id, std::uint32_t depth) {
    if (!world.alive(id)) return;
    const GameObject view(&world, id);
    const std::string name = view.name();
    const bool matches = needle.empty() || lowercase(name).find(needle) != std::string::npos;
    if (matches) {
      HierarchyEntry entry;
      entry.id = id;
      entry.name = name;
      entry.depth = depth;
      entry.hasChildren = !world.children(id).empty();
      entry.expanded = expanded(id);
      entry.active = view.active();
      entry.selected = selection_.contains(id);
      out.push_back(entry);
    }
    if (!needle.empty() || expanded(id)) {
      for (const EntityId child : world.children(id)) walk(child, depth + 1u);
    }
  };
  for (std::size_t index = 0; index < world.capacity(); ++index) {
    const EntityId id = static_cast<EntityId>(index + 1u);
    if (world.alive(id) && world.parent(id) == nullEntity) walk(id, 0u);
  }
  return out;
}

void SceneEditor::setExpanded(EntityId id, bool expandedValue) { expanded_[id] = expandedValue; }

bool SceneEditor::expanded(EntityId id) const {
  const auto position = expanded_.find(id);
  return position == expanded_.end() ? true : position->second;
}

void SceneEditor::expandAll() { expanded_.clear(); }

void SceneEditor::collapseAll() {
  if (scene_ == nullptr) return;
  World& world = const_cast<World&>(scene_->world());
  for (std::size_t index = 0; index < world.capacity(); ++index) {
    const EntityId id = static_cast<EntityId>(index + 1u);
    if (world.alive(id)) expanded_[id] = false;
  }
}

bool SceneEditor::undo() { return (history_ == nullptr ? ownedHistory_ : *history_).undo(); }

bool SceneEditor::redo() { return (history_ == nullptr ? ownedHistory_ : *history_).redo(); }

bool SceneEditor::canUndo() const { return (history_ == nullptr ? ownedHistory_ : *history_).canUndo(); }

bool SceneEditor::canRedo() const { return (history_ == nullptr ? ownedHistory_ : *history_).canRedo(); }

std::string SceneEditor::undoName() const { return (history_ == nullptr ? ownedHistory_ : *history_).undoName(); }

std::string SceneEditor::redoName() const { return (history_ == nullptr ? ownedHistory_ : *history_).redoName(); }

SaveValue SceneEditor::serializeSelection() const {
  SaveValue out = SaveValue::makeArray();
  for (auto view : selectedObjects()) {
    SaveValue node = SaveValue::makeObject();
    node["name"] = SaveValue::makeString(view.name());
    node["x"] = SaveValue::makeNumber(view.position().x);
    node["y"] = SaveValue::makeNumber(view.position().y);
    node["rotation"] = SaveValue::makeNumber(view.rotation());
    node["scale"] = vecToValue(view.scale());
    node["active"] = SaveValue::makeBool(view.active());
    node["visible"] = SaveValue::makeBool(view.visible());
    node["tags"] = stringsToValue(view.tags());
    node["groups"] = stringsToValue(view.groups());
    out.push(std::move(node));
  }
  return out;
}

bool SceneEditor::deserializeSelection(const SaveValue& value, bool additive) {
  if (scene_ == nullptr || !value.isArray()) return false;
  if (!additive) selection_.entities.clear();
  for (const auto& node : value.array) {
    Transform transform = Transform::fromPosition(static_cast<Scalar>(node["x"].asNumber(0.0)),
                                                  static_cast<Scalar>(node["y"].asNumber(0.0)));
    transform.rotation = static_cast<Scalar>(node["rotation"].asNumber(0.0));
    transform.scale = valueToVec(node["scale"], Vec2::one());
    GameObject created = scene_->create(node["name"].asString("object"), transform);
    if (!created.valid()) continue;
    created.setActive(node["active"].asBool(true));
    created.setVisible(node["visible"].asBool(true));
    for (const auto& tag : valueToStrings(node["tags"])) (void)created.addTag(tag);
    for (const auto& group : valueToStrings(node["groups"])) (void)created.addToGroup(group);
    selection_.entities.push_back(created.id());
  }
  return true;
}

std::vector<Vec2> ColliderEditor::handles() const {
  std::vector<Vec2> out;
  switch (shape_.type) {
    case ColliderType::Circle:
      out.push_back(shape_.offset + Vec2{shape_.radius, 0});
      out.push_back(shape_.offset + Vec2{-shape_.radius, 0});
      out.push_back(shape_.offset + Vec2{0, shape_.radius});
      out.push_back(shape_.offset + Vec2{0, -shape_.radius});
      break;
    case ColliderType::Polygon:
      for (const auto& point : shape_.points) out.push_back(shape_.offset + point);
      break;
    case ColliderType::Box:
    default: {
      const Vec2 half = shape_.size * Scalar{0.5f};
      out.push_back(shape_.offset + Vec2{-half.x, -half.y});
      out.push_back(shape_.offset + Vec2{half.x, -half.y});
      out.push_back(shape_.offset + Vec2{half.x, half.y});
      out.push_back(shape_.offset + Vec2{-half.x, half.y});
      break;
    }
  }
  return out;
}

int ColliderEditor::pick(const Vec2& point, Scalar tolerance) const {
  const std::vector<Vec2> points = handles();
  for (std::size_t index = 0; index < points.size(); ++index) {
    if ((points[index] - point).length() <= tolerance) return static_cast<int>(index);
  }
  return -1;
}

bool ColliderEditor::dragHandle(int index, const Vec2& point, const SnapSettings& snap) {
  const std::vector<Vec2> points = handles();
  if (index < 0 || static_cast<std::size_t>(index) >= points.size()) return false;
  const Vec2 local = snap.snapPoint(point);
  switch (shape_.type) {
    case ColliderType::Circle:
      shape_.radius = b2d::maxOf((local - shape_.offset).length(), Scalar{1});
      break;
    case ColliderType::Polygon: {
      if (shape_.points.empty()) return false;
      shape_.points[static_cast<std::size_t>(index)] = local - shape_.offset;
      break;
    }
    case ColliderType::Box:
    default: {
      const Vec2 opposite = points[(static_cast<std::size_t>(index) + 2u) % 4u];
      shape_.size = Vec2{b2d::maxOf(std::fabs(local.x - opposite.x), Scalar{1}),
                         b2d::maxOf(std::fabs(local.y - opposite.y), Scalar{1})};
      shape_.offset = (local + opposite) * Scalar{0.5f};
      break;
    }
  }
  active_ = index;
  return true;
}

bool ColliderEditor::moveOffset(const Vec2& delta, const SnapSettings& snap) {
  shape_.offset = snap.snapPoint(shape_.offset + delta);
  return true;
}

ColliderEditResult ColliderEditor::commit() const {
  ColliderEditResult out;
  out.changed = true;
  out.shape = shape_;
  out.offset = shape_.offset;
  return out;
}

SaveValue ColliderEditor::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["type"] = SaveValue::makeNumber(static_cast<double>(static_cast<int>(shape_.type)));
  out["width"] = SaveValue::makeNumber(shape_.size.x);
  out["height"] = SaveValue::makeNumber(shape_.size.y);
  out["radius"] = SaveValue::makeNumber(shape_.radius);
  out["offset"] = vecToValue(shape_.offset);
  out["points"] = SaveValue::makeArray();
  for (const auto& point : shape_.points) out["points"].push(vecToValue(point));
  return out;
}

bool ColliderEditor::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  const int type = static_cast<int>(value["type"].asNumber(0.0));
  shape_.type = type == 1 ? ColliderType::Circle : (type == 2 ? ColliderType::Polygon : ColliderType::Box);
  shape_.size = Vec2{static_cast<Scalar>(value["width"].asNumber(32.0)), static_cast<Scalar>(value["height"].asNumber(32.0))};
  shape_.radius = static_cast<Scalar>(value["radius"].asNumber(16.0));
  shape_.offset = valueToVec(value["offset"]);
  shape_.points.clear();
  for (const auto& point : value["points"].array) shape_.points.push_back(valueToVec(point));
  return true;
}

void ColliderEditor::draw(DrawList& list, const Vec2& bodyPosition, const Color& color) const {
  const std::vector<Vec2> points = handles();
  std::vector<Vec2> world;
  world.reserve(points.size());
  for (const auto& point : points) world.push_back(bodyPosition + point);
  if (world.empty()) return;
  if (shape_.type == ColliderType::Circle) {
    const Vec2 center = bodyPosition + shape_.offset;
    constexpr int segments = 24;
    std::vector<Vec2> ring;
    for (int index = 0; index < segments; ++index) {
      const Scalar angle = (twoPi * static_cast<Scalar>(index)) / static_cast<Scalar>(segments);
      ring.push_back(center + Vec2{std::cos(angle), std::sin(angle)} * shape_.radius);
    }
    list.polyline(ring, color, Scalar{1}, true);
  } else {
    list.polyline(world, color, Scalar{1}, true);
  }
  for (const auto& point : world) list.circle(point, Scalar{3}, color);
}

bool AnimationEditor::addClip(const std::string& name, Scalar frameDuration) {
  if (name.empty()) return false;
  frames_[name];
  if (controller_ != nullptr) {
    AnimationClipDefinition clip;
    clip.name = name;
    clip.frameDuration = frameDuration;
    controller_->addClip(clip);
  }
  return true;
}

bool AnimationEditor::addFrame(const std::string& clip, const std::string& textureId, Scalar duration) {
  if (clip.empty() || textureId.empty()) return false;
  frames_[clip].emplace_back(textureId, duration);
  if (controller_ != nullptr) {
    const AnimationClipDefinition* existing = controller_->clip(clip);
    AnimationClipDefinition definition;
    if (existing != nullptr) definition = *existing;
    definition.name = clip;
    AnimationClipFrame frame;
    frame.frameIndex = static_cast<int>(frames_[clip].size()) - 1;
    frame.duration = duration;
    definition.frames.push_back(frame);
    definition.toFrame = frame.frameIndex;
    controller_->addClip(definition);
  }
  return true;
}

bool AnimationEditor::removeFrame(const std::string& clip, std::size_t index) {
  const auto position = frames_.find(clip);
  if (position == frames_.end() || index >= position->second.size()) return false;
  position->second.erase(position->second.begin() + static_cast<std::ptrdiff_t>(index));
  return true;
}

bool AnimationEditor::removeClip(const std::string& clip) {
  if (controller_ != nullptr) controller_->removeClip(clip);
  return frames_.erase(clip) > 0u;
}

std::vector<std::string> AnimationEditor::clips() const {
  std::vector<std::string> out;
  out.reserve(frames_.size());
  for (const auto& entry : frames_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

AnimationTrackInfo AnimationEditor::track(const std::string& clip) const {
  AnimationTrackInfo info;
  info.clip = clip;
  const auto position = frames_.find(clip);
  if (position != frames_.end()) {
    info.frames = position->second.size();
    for (const auto& frame : position->second) info.duration += frame.second;
    if (!position->second.empty()) info.frame = position->second.front().first;
  }
  info.playing = current_ == clip;
  info.time = info.playing ? time_ : Scalar{0};
  return info;
}

std::vector<AnimationTrackInfo> AnimationEditor::tracks() const {
  std::vector<AnimationTrackInfo> out;
  for (const auto& name : clips()) out.push_back(track(name));
  return out;
}

bool AnimationEditor::play(const std::string& clip) {
  if (frames_.find(clip) == frames_.end()) return false;
  current_ = clip;
  time_ = Scalar{0};
  if (controller_ != nullptr) (void)controller_->play(clip, true);
  return true;
}

void AnimationEditor::stop() {
  current_.clear();
  time_ = Scalar{0};
  if (controller_ != nullptr) controller_->stop();
}

void AnimationEditor::update(Scalar deltaTime) {
  if (current_.empty() || deltaTime <= epsilon) return;
  const auto position = frames_.find(current_);
  if (position == frames_.end()) return;
  time_ += deltaTime * speed_;
  Scalar total = Scalar{0};
  for (const auto& frame : position->second) total += frame.second;
  if (total <= epsilon) return;
  if (time_ >= total) {
    if (looping_) {
      time_ = std::fmod(time_, total);
    } else {
      time_ = total;
      current_.clear();
    }
  }
  if (controller_ != nullptr) controller_->update(static_cast<double>(deltaTime * speed_));
}

SaveValue AnimationEditor::serialize() const {
  SaveValue out = SaveValue::makeObject();
  SaveValue clipsValue = SaveValue::makeArray();
  for (const auto& name : clips()) {
    SaveValue clip = SaveValue::makeObject();
    clip["name"] = SaveValue::makeString(name);
    SaveValue frameList = SaveValue::makeArray();
    for (const auto& frame : frames_.at(name)) {
      SaveValue node = SaveValue::makeObject();
      node["texture"] = SaveValue::makeString(frame.first);
      node["duration"] = SaveValue::makeNumber(frame.second);
      frameList.push(std::move(node));
    }
    clip["frames"] = std::move(frameList);
    clipsValue.push(std::move(clip));
  }
  out["clips"] = std::move(clipsValue);
  out["speed"] = SaveValue::makeNumber(speed_);
  out["looping"] = SaveValue::makeBool(looping_);
  return out;
}

bool AnimationEditor::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  frames_.clear();
  for (const auto& clip : value["clips"].array) {
    const std::string name = clip["name"].asString();
    if (name.empty()) continue;
    for (const auto& frame : clip["frames"].array) {
      frames_[name].emplace_back(frame["texture"].asString(),
                                 static_cast<Scalar>(frame["duration"].asNumber(0.1)));
    }
  }
  speed_ = static_cast<Scalar>(value["speed"].asNumber(1.0));
  looping_ = value["looping"].asBool(true);
  return true;
}

Vec2 TilemapEditTool::cellOf(const Vec2& worldPosition) const {
  if (tilemap_ == nullptr) return {};
  return tilemap_->worldToCell(worldPosition);
}

std::pair<int, int> TilemapEditTool::cellIndex(const Vec2& worldPosition) const {
  const Vec2 cell = cellOf(worldPosition);
  return {static_cast<int>(cell.x), static_cast<int>(cell.y)};
}

std::vector<std::string> TilemapEditTool::layers() const {
  std::vector<std::string> out;
  if (tilemap_ == nullptr) return out;
  for (const auto& layer : tilemap_->layers()) out.push_back(layer.name);
  return out;
}

int TilemapEditTool::tileAt(const Vec2& worldPosition) const {
  if (tilemap_ == nullptr) return 0;
  const auto [cellX, cellY] = cellIndex(worldPosition);
  return tilemap_->topLayerTileAt(cellX, cellY);
}

bool TilemapEditTool::paint(const Vec2& worldPosition) {
  if (tilemap_ == nullptr || tilemap_->layers().empty()) return false;
  const auto [cellX, cellY] = cellIndex(worldPosition);
  const auto layerCount = static_cast<int>(tilemap_->layers().size());
  const int layerIndex = static_cast<int>(
      b2d::clamp(static_cast<Scalar>(layer_), Scalar{0}, static_cast<Scalar>(layerCount - 1)));
  TileLayerGrid& layer = tilemap_->layers()[static_cast<std::size_t>(layerIndex)];
  if (!layer.inside(cellX, cellY)) return false;
  int tileId = brush_.tile;
  if (brush_.randomize) {
    std::uint32_t state = static_cast<std::uint32_t>(brush_.seed) + static_cast<std::uint32_t>(cellX) * 73856093u +
                          static_cast<std::uint32_t>(cellY) * 19349663u;
    state ^= state << 13u;
    state ^= state >> 17u;
    state ^= state << 5u;
    tileId += static_cast<int>(state % 4u);
  }
  layer.setTile(cellX, cellY, tileId, brush_.filled ? TileFlags::Solid : TileFlags::None);
  ++strokeChanges_;
  return true;
}

bool TilemapEditTool::erase(const Vec2& worldPosition) {
  if (tilemap_ == nullptr || tilemap_->layers().empty()) return false;
  const auto [cellX, cellY] = cellIndex(worldPosition);
  const auto layerCount = static_cast<int>(tilemap_->layers().size());
  const int layerIndex = static_cast<int>(
      b2d::clamp(static_cast<Scalar>(layer_), Scalar{0}, static_cast<Scalar>(layerCount - 1)));
  TileLayerGrid& layer = tilemap_->layers()[static_cast<std::size_t>(layerIndex)];
  if (!layer.inside(cellX, cellY)) return false;
  layer.setTile(cellX, cellY, 0, TileFlags::None);
  ++strokeChanges_;
  return true;
}

bool TilemapEditTool::fillRect(const Vec2& from, const Vec2& to) {
  if (tilemap_ == nullptr || tilemap_->layers().empty()) return false;
  const auto [startX, startY] = cellIndex(from);
  const auto [endX, endY] = cellIndex(to);
  const int minX = startX < endX ? startX : endX;
  const int maxX = startX < endX ? endX : startX;
  const int minY = startY < endY ? startY : endY;
  const int maxY = startY < endY ? endY : startY;
  const auto layerCount = static_cast<int>(tilemap_->layers().size());
  const int layerIndex = static_cast<int>(
      b2d::clamp(static_cast<Scalar>(layer_), Scalar{0}, static_cast<Scalar>(layerCount - 1)));
  TileLayerGrid& layer = tilemap_->layers()[static_cast<std::size_t>(layerIndex)];
  bool changed = false;
  for (int y = minY; y <= maxY; ++y) {
    for (int x = minX; x <= maxX; ++x) {
      if (!layer.inside(x, y)) continue;
      layer.setTile(x, y, brush_.tile, brush_.filled ? TileFlags::Solid : TileFlags::None);
      ++strokeChanges_;
      changed = true;
    }
  }
  return changed;
}

bool TilemapEditTool::pick(const Vec2& worldPosition) {
  if (tilemap_ == nullptr || tilemap_->layers().empty()) return false;
  const auto [cellX, cellY] = cellIndex(worldPosition);
  const auto layerCount = static_cast<int>(tilemap_->layers().size());
  const int layerIndex = static_cast<int>(
      b2d::clamp(static_cast<Scalar>(layer_), Scalar{0}, static_cast<Scalar>(layerCount - 1)));
  const TileLayerGrid& layer = tilemap_->layers()[static_cast<std::size_t>(layerIndex)];
  const int tileId = layer.tileAt(cellX, cellY);
  if (tileId == 0) return false;
  brush_.tile = tileId;
  return true;
}

void TilemapEditTool::beginStroke() {
  stroking_ = true;
  strokeChanges_ = 0;
}

void TilemapEditTool::endStroke() { stroking_ = false; }

SaveValue TilemapEditTool::serializeRegion(int x, int y, int width, int height) const {
  SaveValue out = SaveValue::makeObject();
  out["x"] = SaveValue::makeNumber(x);
  out["y"] = SaveValue::makeNumber(y);
  out["width"] = SaveValue::makeNumber(width);
  out["height"] = SaveValue::makeNumber(height);
  SaveValue tiles = SaveValue::makeArray();
  if (tilemap_ != nullptr) {
    const auto layerCount = static_cast<int>(tilemap_->layers().size());
  const int layerIndex = static_cast<int>(
      b2d::clamp(static_cast<Scalar>(layer_), Scalar{0}, static_cast<Scalar>(layerCount - 1)));
    if (!tilemap_->layers().empty()) {
      const TileLayerGrid& layer = tilemap_->layers()[static_cast<std::size_t>(layerIndex)];
      for (int row = 0; row < height; ++row) {
        for (int column = 0; column < width; ++column) {
          tiles.push(SaveValue::makeNumber(layer.tileAt(x + column, y + row)));
        }
      }
    }
  }
  out["tiles"] = std::move(tiles);
  return out;
}

bool TilemapEditTool::deserializeRegion(const SaveValue& value) {
  if (tilemap_ == nullptr || !value.isObject()) return false;
  const int originX = static_cast<int>(value["x"].asNumber(0.0));
  const int originY = static_cast<int>(value["y"].asNumber(0.0));
  const int width = static_cast<int>(value["width"].asNumber(0.0));
  const int height = static_cast<int>(value["height"].asNumber(0.0));
  if (tilemap_->layers().empty()) return false;
  const auto layerCount = static_cast<int>(tilemap_->layers().size());
  const int layerIndex = static_cast<int>(
      b2d::clamp(static_cast<Scalar>(layer_), Scalar{0}, static_cast<Scalar>(layerCount - 1)));
  TileLayerGrid& layer = tilemap_->layers()[static_cast<std::size_t>(layerIndex)];
  const SaveValue& tiles = value["tiles"];
  for (int row = 0; row < height; ++row) {
    for (int column = 0; column < width; ++column) {
      const std::size_t index = static_cast<std::size_t>(row * width + column);
      if (index >= tiles.array.size()) return false;
      const int tileId = static_cast<int>(tiles.array[index].asNumber(0.0));
      layer.setTile(originX + column, originY + row, tileId, tileId == 0 ? TileFlags::None : TileFlags::Solid);
    }
  }
  return true;
}

void TilemapEditTool::draw(DrawList& list, const Rect& view) const {
  if (tilemap_ == nullptr) return;
  TilemapRenderer renderer;
  const std::vector<TileDrawCommand> commands = renderer.build(*tilemap_, view);
  for (const auto& command : commands) {
    list.sprite(command.textureId, Transform{}, command.destination, command.tint);
  }
  const Rect hover{view.x, view.y, static_cast<Scalar>(tilemap_->settings().tileWidth),
                   static_cast<Scalar>(tilemap_->settings().tileHeight)};
  list.rect(hover, Color{1, 1, 1, 0.15f});
}

std::string UiEditor::addPanel(const std::string& id, const std::string& parent, const Rect& rect) {
  if (document_ == nullptr || id.empty()) return {};
  (void)rect;
  return document_->addPanel(id, parent, UiAnchor::absolute(rect.x, rect.y, rect.width, rect.height));
}

std::string UiEditor::addLabel(const std::string& id, const std::string& parent, const std::string& text, const Rect& rect) {
  if (document_ == nullptr || id.empty()) return {};
  (void)rect;
  return document_->addLabel(id, parent, text, UiAnchor::absolute(rect.x, rect.y, rect.width, rect.height));
}

std::string UiEditor::addBar(const std::string& id, const std::string& parent, const Rect& rect) {
  if (document_ == nullptr || id.empty()) return {};
  (void)rect;
  return document_->addBar(id, parent, UiAnchor::absolute(rect.x, rect.y, rect.width, rect.height));
}

bool UiEditor::removeNode(const std::string& id) {
  if (document_ == nullptr) return false;
  if (selected_ == id) selected_.clear();
  return document_->remove(id);
}

bool UiEditor::moveNode(const std::string& id, const Rect& rect) {
  if (document_ == nullptr) return false;
  UiWidget* target = document_->widget(id);
  if (target == nullptr) return false;
  target->anchor = UiAnchor::absolute(rect.x, rect.y, rect.width, rect.height);
  document_->layout();
  return true;
}

bool UiEditor::reparent(const std::string& id, const std::string& parent) {
  if (document_ == nullptr) return false;
  UiWidget* target = document_->widget(id);
  if (target == nullptr) return false;
  if (!parent.empty() && document_->widget(parent) == nullptr) return false;
  if (!target->parent.empty()) {
    UiWidget* previous = document_->widget(target->parent);
    if (previous != nullptr) {
      auto& siblings = previous->children;
      siblings.erase(std::remove(siblings.begin(), siblings.end(), id), siblings.end());
    }
  }
  target->parent = parent;
  if (!parent.empty()) {
    UiWidget* next = document_->widget(parent);
    auto& siblings = next->children;
    if (std::find(siblings.begin(), siblings.end(), id) == siblings.end()) siblings.push_back(id);
  }
  document_->layout();
  return true;
}

std::vector<UiEditorNode> UiEditor::nodes() const {
  std::vector<UiEditorNode> out;
  if (document_ == nullptr) return out;
  for (const auto& id : document_->ids()) {
    if (id == document_->root()) continue;
    const UiEditorNode* found = node(id);
    if (found != nullptr) out.push_back(*found);
  }
  return out;
}

const UiEditorNode* UiEditor::node(const std::string& id) const {
  if (document_ == nullptr) return nullptr;
  const UiWidget* target = document_->widget(id);
  if (target == nullptr) return nullptr;
  thread_local UiEditorNode cached;
  cached.id = id;
  cached.type = target->kind == UiWidgetKind::Label ? "label" : (target->kind == UiWidgetKind::Bar ? "bar" : "panel");
  cached.parent = target->parent;
  cached.rect = document_->absoluteRect(id);
  cached.depth = target->zIndex;
  return &cached;
}

std::string UiEditor::pick(const Vec2& point) const {
  if (document_ == nullptr) return {};
  const std::vector<std::string> order = document_->ids();
  for (auto iterator = order.rbegin(); iterator != order.rend(); ++iterator) {
    const std::string& id = *iterator;
    const Rect bounds = document_->absoluteRect(id);
    if (bounds.width <= Scalar{0} || bounds.height <= Scalar{0}) continue;
    if (point.x >= bounds.x && point.x <= bounds.x + bounds.width && point.y >= bounds.y &&
        point.y <= bounds.y + bounds.height) {
      return id;
    }
  }
  return {};
}

bool UiEditor::select(const std::string& id) {
  if (document_ == nullptr || !document_->has(id)) return false;
  selected_ = id;
  return true;
}

SaveValue UiEditor::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["resolution"] = vecToValue(resolution_);
  SaveValue nodesValue = SaveValue::makeArray();
  for (const auto& entry : nodes()) {
    SaveValue nodeValue = SaveValue::makeObject();
    nodeValue["id"] = SaveValue::makeString(entry.id);
    nodeValue["type"] = SaveValue::makeString(entry.type);
    nodeValue["parent"] = SaveValue::makeString(entry.parent);
    nodeValue["rect"] = rectToValue(entry.rect);
    nodesValue.push(std::move(nodeValue));
  }
  out["nodes"] = std::move(nodesValue);
  return out;
}

bool UiEditor::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  resolution_ = valueToVec(value["resolution"], resolution_);
  if (document_ == nullptr) return true;
  document_->clear();
  document_->setResolution(resolution_);
  for (const auto& entry : value["nodes"].array) {
    const std::string id = entry["id"].asString();
    const std::string type = entry["type"].asString();
    const std::string parent = entry["parent"].asString();
    const Rect rect = valueToRect(entry["rect"]);
    if (id.empty()) continue;
    if (type == "label") (void)addLabel(id, parent, entry["text"].asString(id), rect);
    else if (type == "bar") (void)addBar(id, parent, rect);
    else (void)addPanel(id, parent, rect);
  }
  document_->layout();
  return true;
}

bool ParticleEditor::apply() {
  if (system_ == nullptr) return false;
  ParticleSystemSettings settings;
  settings.maxParticles = b2d::maxOf(preset_.count * 4, 64);
  settings.lifetime = preset_.lifetime;
  settings.startSpeed = preset_.speed;
  settings.spread = preset_.spread;
  settings.gravityX = preset_.gravity.x;
  settings.gravityY = preset_.gravity.y;
  settings.looping = preset_.loop;
  settings.playing = true;
  std::vector<ParticleGradientStop> stops;
  stops.push_back(ParticleGradientStop{0.0f, preset_.startColor});
  stops.push_back(ParticleGradientStop{1.0f, preset_.endColor});
  settings.gradient = ParticleGradient(stops);
  settings.sizes = ParticleSizeCurve::shrink(preset_.sizeStart, preset_.sizeEnd);
  system_->configure(settings);
  return true;
}

bool ParticleEditor::emit(const Vec2& position) {
  if (system_ == nullptr) return false;
  system_->setPosition(position);
  system_->start();
  return true;
}

bool ParticleEditor::emitBurst(const Vec2& position, int count) {
  if (system_ == nullptr) return false;
  system_->burstAt(b2d::maxOf(count, 1), position);
  return true;
}

bool ParticleEditor::restart() {
  if (system_ == nullptr) return false;
  system_->clearParticles();
  system_->start();
  return true;
}

int ParticleEditor::aliveCount() const { return system_ == nullptr ? 0 : static_cast<int>(system_->aliveCount()); }

std::vector<std::string> ParticleEditor::presets() const {
  std::vector<std::string> out;
  out.reserve(presets_.size());
  for (const auto& entry : presets_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

bool ParticleEditor::savePreset(const std::string& name) {
  if (name.empty()) return false;
  ParticleEditorPreset stored = preset_;
  stored.name = name;
  presets_[name] = stored;
  return true;
}

bool ParticleEditor::loadPreset(const std::string& name) {
  const auto position = presets_.find(name);
  if (position == presets_.end()) return false;
  preset_ = position->second;
  return true;
}

bool ParticleEditor::removePreset(const std::string& name) { return presets_.erase(name) > 0u; }

SaveValue ParticleEditor::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["count"] = SaveValue::makeNumber(preset_.count);
  out["lifetime"] = SaveValue::makeNumber(preset_.lifetime);
  out["speed"] = SaveValue::makeNumber(preset_.speed);
  out["spread"] = SaveValue::makeNumber(preset_.spread);
  out["sizeStart"] = SaveValue::makeNumber(preset_.sizeStart);
  out["sizeEnd"] = SaveValue::makeNumber(preset_.sizeEnd);
  out["startColor"] = colorToValue(preset_.startColor);
  out["endColor"] = colorToValue(preset_.endColor);
  out["gravity"] = vecToValue(preset_.gravity);
  out["loop"] = SaveValue::makeBool(preset_.loop);
  SaveValue names = SaveValue::makeArray();
  for (const auto& name : presets()) names.push(SaveValue::makeString(name));
  out["presets"] = std::move(names);
  return out;
}

bool ParticleEditor::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  preset_.count = static_cast<int>(value["count"].asNumber(64.0));
  preset_.lifetime = static_cast<Scalar>(value["lifetime"].asNumber(1.0));
  preset_.speed = static_cast<Scalar>(value["speed"].asNumber(120.0));
  preset_.spread = static_cast<Scalar>(value["spread"].asNumber(pi));
  preset_.sizeStart = static_cast<Scalar>(value["sizeStart"].asNumber(8.0));
  preset_.sizeEnd = static_cast<Scalar>(value["sizeEnd"].asNumber(0.0));
  preset_.startColor = valueToColor(value["startColor"], Color::white());
  preset_.endColor = valueToColor(value["endColor"], Color{1, 1, 1, 0});
  preset_.gravity = valueToVec(value["gravity"], Vec2{0, 240});
  preset_.loop = value["loop"].asBool(true);
  return true;
}

void AssetBrowser::add(const EditorAssetEntry& entry) {
  if (entry.id.empty()) return;
  for (auto& existing : entries_) {
    if (existing.id == entry.id) {
      existing = entry;
      return;
    }
  }
  entries_.push_back(entry);
}

bool AssetBrowser::remove(const std::string& id) {
  const auto position = std::find_if(entries_.begin(), entries_.end(), [&id](const EditorAssetEntry& entry) { return entry.id == id; });
  if (position == entries_.end()) return false;
  entries_.erase(position);
  return true;
}

bool AssetBrowser::has(const std::string& id) const { return find(id) != nullptr; }

const EditorAssetEntry* AssetBrowser::find(const std::string& id) const {
  for (const auto& entry : entries_) {
    if (entry.id == id) return &entry;
  }
  return nullptr;
}

std::vector<EditorAssetEntry> AssetBrowser::all() const {
  std::vector<EditorAssetEntry> out = entries_;
  std::sort(out.begin(), out.end(), [](const EditorAssetEntry& left, const EditorAssetEntry& right) { return left.path < right.path; });
  return out;
}

std::vector<EditorAssetEntry> AssetBrowser::filter(const AssetFilter& filter) const {
  std::vector<EditorAssetEntry> out;
  const std::string needle = lowercase(filter.text);
  for (const auto& entry : all()) {
    if (!needle.empty() && lowercase(entry.path).find(needle) == std::string::npos) continue;
    if (!filter.kind.empty() && entry.kind != filter.kind) continue;
    if (!filter.folder.empty() && entry.folder != filter.folder) continue;
    out.push_back(entry);
  }
  return out;
}

std::vector<std::string> AssetBrowser::folders() const {
  std::vector<std::string> out;
  for (const auto& entry : entries_) {
    if (std::find(out.begin(), out.end(), entry.folder) == out.end()) out.push_back(entry.folder);
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<std::string> AssetBrowser::kinds() const {
  std::vector<std::string> out;
  for (const auto& entry : entries_) {
    if (std::find(out.begin(), out.end(), entry.kind) == out.end()) out.push_back(entry.kind);
  }
  std::sort(out.begin(), out.end());
  return out;
}

void AssetBrowser::clear() {
  entries_.clear();
  dragging_.clear();
}

std::size_t AssetBrowser::importFrom(const std::string& directory, const std::string& kind) {
  std::error_code error;
  const std::filesystem::path root(directory);
  if (!std::filesystem::exists(root, error)) return 0u;
  std::size_t added = 0;
  const auto options = options_.recursive ? std::filesystem::directory_options::follow_directory_symlink
                                          : std::filesystem::directory_options::none;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(root, options, error)) {
    if (!entry.is_regular_file()) continue;
    const std::string path = entry.path().string();
    const std::string resolvedKind = kind.empty() ? kindForExtension(extensionOf(path)) : kind;
    EditorAssetEntry asset;
    asset.id = entry.path().filename().string();
    asset.path = path;
    asset.folder = entry.path().parent_path().filename().string();
    asset.kind = resolvedKind;
    asset.bytes = static_cast<std::size_t>(entry.file_size(error));
    asset.imported = true;
    add(asset);
    ++added;
    if (!options_.recursive) break;
  }
  return added;
}

std::size_t AssetBrowser::totalBytes() const {
  std::size_t total = 0;
  for (const auto& entry : entries_) total += entry.bytes;
  return total;
}

void DragDropController::registerTarget(const std::string& name, std::function<DropResult(const DragPayload&)> handler) {
  if (name.empty() || !handler) return;
  targets_[name] = std::move(handler);
}

bool DragDropController::hasTarget(const std::string& name) const { return targets_.find(name) != targets_.end(); }

DropResult DragDropController::drop(const std::string& target) {
  const auto position = targets_.find(target);
  if (position == targets_.end() || !active_) return DropResult{false, "no target or no payload"};
  DropResult result = position->second(payload_);
  if (result.accepted) cancel();
  return result;
}

std::vector<std::string> DragDropController::targets() const {
  std::vector<std::string> out;
  out.reserve(targets_.size());
  for (const auto& entry : targets_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

SaveValue EditorContext::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["snap"] = SaveValue::makeObject();
  out["snap"]["grid"] = SaveValue::makeNumber(scene.snap().grid);
  out["snap"]["enabled"] = SaveValue::makeBool(scene.snap().enabled);
  out["tool"] = SaveValue::makeNumber(static_cast<double>(static_cast<int>(scene.tool())));
  out["collider"] = collider.serialize();
  out["animation"] = animation.serialize();
  out["ui"] = ui.serialize();
  out["particles"] = particles.serialize();
  return out;
}

bool EditorContext::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  SnapSettings snap = scene.snap();
  snap.grid = static_cast<Scalar>(value["snap"]["grid"].asNumber(snap.grid));
  snap.enabled = value["snap"]["enabled"].asBool(snap.enabled);
  scene.setSnap(snap);
  scene.setTool(static_cast<EditorTool>(static_cast<int>(value["tool"].asNumber(0.0))));
  (void)collider.deserialize(value["collider"]);
  (void)animation.deserialize(value["animation"]);
  (void)ui.deserialize(value["ui"]);
  (void)particles.deserialize(value["particles"]);
  return true;
}

}
