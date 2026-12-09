#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/core/serialization.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/physics/physics_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/scene/game_object.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace b2d {

class AnimationController;
class Tilemap;
class UiDocument;
class ParticleSystem;

using SelectionId = std::uint64_t;

enum class EditorTool : std::uint8_t {
  Select = 0,
  Move = 1,
  Rotate = 2,
  Scale = 3,
  TilePaint = 4,
  TileErase = 5,
  Collider = 6,
  Particle = 7,
  Ui = 8
};

enum class GizmoAxis : std::uint8_t { None = 0, X = 1, Y = 2, Both = 3, Rotate = 4, Uniform = 5 };

enum class ClipboardMode : std::uint8_t { Copy = 0, Cut = 1 };

struct SnapSettings {
  bool enabled = true;
  Scalar grid = Scalar{16};
  Scalar rotationStep = pi / Scalar{12};
  Scalar scaleStep = Scalar{0.1f};
  bool snapPosition = true;
  bool snapRotation = true;
  bool snapScale = true;

  [[nodiscard]] Scalar snapPositionValue(Scalar value) const noexcept;
  [[nodiscard]] Vec2 snapPoint(const Vec2& value) const noexcept;
  [[nodiscard]] Scalar snapRotationValue(Scalar radians) const noexcept;
  [[nodiscard]] Scalar snapScaleValue(Scalar value) const noexcept;
};

struct EditorSelection {
  std::vector<EntityId> entities;
  [[nodiscard]] bool empty() const noexcept { return entities.empty(); }
  [[nodiscard]] std::size_t size() const noexcept { return entities.size(); }
  [[nodiscard]] bool contains(EntityId id) const;
  [[nodiscard]] EntityId primary() const noexcept { return entities.empty() ? nullEntity : entities.front(); }
};

struct HierarchyEntry {
  EntityId id = nullEntity;
  std::string name;
  std::uint32_t depth = 0;
  bool hasChildren = false;
  bool expanded = true;
  bool active = true;
  bool selected = false;
};

struct EditorAssetEntry {
  std::string id;
  std::string path;
  std::string folder;
  std::string kind;
  std::size_t bytes = 0;
  bool imported = false;
};

struct AssetFilter {
  std::string text;
  std::string kind;
  std::string folder;
};

struct CommandRecord {
  std::string name;
  std::string group;
  double timestamp = 0.0;
};

class CommandHistory {
 public:
  using Action = std::function<void()>;

  void setCapacity(std::size_t capacity) noexcept { capacity_ = capacity < 4u ? 4u : capacity; }
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

  [[nodiscard]] bool push(const std::string& name, Action undo, Action redo, const std::string& group = {});
  [[nodiscard]] bool undo();
  [[nodiscard]] bool redo();
  void clear();

  [[nodiscard]] bool canUndo() const noexcept { return cursor_ > 0u; }
  [[nodiscard]] bool canRedo() const noexcept { return cursor_ < entries_.size(); }
  [[nodiscard]] std::size_t undoCount() const noexcept { return cursor_; }
  [[nodiscard]] std::size_t redoCount() const noexcept { return entries_.size() - cursor_; }
  [[nodiscard]] std::string undoName() const;
  [[nodiscard]] std::string redoName() const;
  [[nodiscard]] std::vector<CommandRecord> history() const;
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }

  void beginGroup(const std::string& name);
  [[nodiscard]] bool endGroup();
  [[nodiscard]] bool grouping() const noexcept { return !groupName_.empty(); }

  void setMergeWindow(double seconds) noexcept { mergeWindow_ = seconds; }
  [[nodiscard]] double mergeWindow() const noexcept { return mergeWindow_; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }

 private:
  struct Entry {
    CommandRecord record;
    Action undo;
    Action redo;
  };

  std::vector<Entry> entries_;
  std::size_t cursor_ = 0;
  std::size_t capacity_ = 256;
  std::string groupName_;
  std::vector<Entry> groupEntries_;
  double mergeWindow_ = 0.0;
  std::function<double()> clock_;
};

struct GizmoHandle {
  GizmoAxis axis = GizmoAxis::None;
  Vec2 position{};
  Scalar radius = Scalar{6};
  bool active = false;
};

struct GizmoState {
  bool visible = true;
  bool enabled = true;
  EditorTool tool = EditorTool::Move;
  GizmoAxis hovered = GizmoAxis::None;
  GizmoAxis dragging = GizmoAxis::None;
  Vec2 origin{};
  Scalar scale = Scalar{1};
};

class Gizmos {
 public:
  void configure(const GizmoState& state) { state_ = state; }
  [[nodiscard]] const GizmoState& state() const noexcept { return state_; }
  [[nodiscard]] GizmoState& state() noexcept { return state_; }
  void setTool(EditorTool tool) noexcept { state_.tool = tool; }
  void setVisible(bool visible) noexcept { state_.visible = visible; }

  void setTransform(const Transform& transform) noexcept { origin_ = transform; }
  [[nodiscard]] const Transform& transform() const noexcept { return origin_; }

  [[nodiscard]] std::vector<GizmoHandle> handles() const;
  [[nodiscard]] GizmoAxis pick(const Vec2& point) const;
  void setHovered(GizmoAxis axis) noexcept { state_.hovered = axis; }
  void beginDrag(GizmoAxis axis) noexcept { state_.dragging = axis; }
  void endDrag() noexcept { state_.dragging = GizmoAxis::None; }
  [[nodiscard]] bool dragging() const noexcept { return state_.dragging != GizmoAxis::None; }

  [[nodiscard]] Transform applyDelta(const Vec2& delta, bool snap = true) const;
  [[nodiscard]] Transform dragTo(const Vec2& point, const SnapSettings& snap) const;
  void draw(DrawList& list, Scalar viewportScale = Scalar{1}) const;

 private:
  GizmoState state_{};
  Transform origin_{};
};

class SceneEditor {
 public:
  SceneEditor() = default;

  void setScene(Scene* scene) noexcept { scene_ = scene; }
  [[nodiscard]] Scene* scene() const noexcept { return scene_; }
  void setHistory(CommandHistory* history) noexcept { history_ = history; }
  [[nodiscard]] CommandHistory* history() const noexcept { return history_; }
  void setSnap(const SnapSettings& snap) noexcept { snap_ = snap; }
  [[nodiscard]] const SnapSettings& snap() const noexcept { return snap_; }
  [[nodiscard]] SnapSettings& snap() noexcept { return snap_; }
  void setTool(EditorTool tool) noexcept { tool_ = tool; }
  [[nodiscard]] EditorTool tool() const noexcept { return tool_; }

  [[nodiscard]] const EditorSelection& selection() const noexcept { return selection_; }
  [[nodiscard]] bool select(EntityId id, bool additive = false);
  [[nodiscard]] bool selectMany(const std::vector<EntityId>& ids, bool additive = false);
  [[nodiscard]] bool toggle(EntityId id);
  void clearSelection();
  [[nodiscard]] bool isSelected(EntityId id) const { return selection_.contains(id); }
  [[nodiscard]] std::vector<GameObject> selectedObjects() const;

  [[nodiscard]] GameObject createObject(const std::string& name, const Vec2& position = {});
  [[nodiscard]] bool destroySelected();
  [[nodiscard]] bool duplicateSelected();
  [[nodiscard]] bool copySelected();
  [[nodiscard]] bool cutSelected();
  [[nodiscard]] bool paste();
  [[nodiscard]] std::size_t clipboardSize() const noexcept { return clipboard_.size(); }

  [[nodiscard]] bool moveSelected(const Vec2& delta);
  [[nodiscard]] bool setSelectedPosition(const Vec2& position);
  [[nodiscard]] bool rotateSelected(Scalar radians);
  [[nodiscard]] bool scaleSelected(const Vec2& factor);
  [[nodiscard]] bool renameSelected(const std::string& name);
  [[nodiscard]] bool setSelectedActive(bool active);
  [[nodiscard]] bool setSelectedVisible(bool visible);

  [[nodiscard]] std::vector<HierarchyEntry> hierarchy() const;
  [[nodiscard]] std::vector<HierarchyEntry> hierarchy(const std::string& filter) const;
  void setExpanded(EntityId id, bool expanded);
  [[nodiscard]] bool expanded(EntityId id) const;
  void expandAll();
  void collapseAll();

  [[nodiscard]] bool undo();
  [[nodiscard]] bool redo();
  [[nodiscard]] bool canUndo() const;
  [[nodiscard]] bool canRedo() const;
  [[nodiscard]] std::string undoName() const;
  [[nodiscard]] std::string redoName() const;

  [[nodiscard]] SaveValue serializeSelection() const;
  [[nodiscard]] bool deserializeSelection(const SaveValue& value, bool additive = false);

 private:
  struct ClipboardEntry {
    std::string name;
    Transform transform{};
    EntityId parent = nullEntity;
    std::vector<std::string> tags;
    std::vector<std::string> groups;
  };

  [[nodiscard]] GameObject object(EntityId id) const;
  [[nodiscard]] std::vector<EntityId> topLevel(const std::vector<EntityId>& ids) const;
  void record(const std::string& name, std::function<void()> undo, std::function<void()> redo);

  Scene* scene_ = nullptr;
  CommandHistory* history_ = nullptr;
  CommandHistory ownedHistory_{};
  EditorSelection selection_{};
  SnapSettings snap_{};
  EditorTool tool_ = EditorTool::Select;
  std::vector<ClipboardEntry> clipboard_;
  std::unordered_map<EntityId, bool> expanded_;
};

struct ColliderEditResult {
  bool changed = false;
  ColliderShape shape{};
  Vec2 offset{};
};

class ColliderEditor {
 public:
  void setShape(const ColliderShape& shape) { shape_ = shape; }
  [[nodiscard]] const ColliderShape& shape() const noexcept { return shape_; }
  [[nodiscard]] ColliderShape& shape() noexcept { return shape_; }
  void setOffset(const Vec2& offset) noexcept { shape_.offset = offset; }
  [[nodiscard]] Vec2 offset() const noexcept { return shape_.offset; }

  void setShapeType(ColliderType type) noexcept { shape_.type = type; }
  [[nodiscard]] ColliderType shapeType() const noexcept { return shape_.type; }
  void setSize(const Vec2& size) noexcept { shape_.size = size; }
  void setRadius(Scalar radius) noexcept { shape_.radius = radius; }
  void setPoints(std::vector<Vec2> points) { shape_.points = std::move(points); }

  [[nodiscard]] std::vector<Vec2> handles() const;
  [[nodiscard]] int pick(const Vec2& point, Scalar tolerance = Scalar{8}) const;
  [[nodiscard]] bool dragHandle(int index, const Vec2& point, const SnapSettings& snap);
  [[nodiscard]] bool moveOffset(const Vec2& delta, const SnapSettings& snap);
  [[nodiscard]] ColliderEditResult commit() const;

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void draw(DrawList& list, const Vec2& bodyPosition, const Color& color) const;

 private:
  ColliderShape shape_{};
  int active_ = -1;
};

struct AnimationTrackInfo {
  std::string clip;
  std::string frame;
  Scalar duration = Scalar{0};
  bool playing = false;
  Scalar time = Scalar{0};
  std::size_t frames = 0;
};

class AnimationEditor {
 public:
  void setController(AnimationController* controller) noexcept { controller_ = controller; }
  [[nodiscard]] AnimationController* controller() const noexcept { return controller_; }

  [[nodiscard]] bool addClip(const std::string& name, Scalar frameDuration = Scalar{0.1f});
  [[nodiscard]] bool addFrame(const std::string& clip, const std::string& textureId, Scalar duration = Scalar{0.1f});
  [[nodiscard]] bool removeFrame(const std::string& clip, std::size_t index);
  [[nodiscard]] bool removeClip(const std::string& clip);
  [[nodiscard]] std::vector<std::string> clips() const;
  [[nodiscard]] std::vector<AnimationTrackInfo> tracks() const;
  [[nodiscard]] AnimationTrackInfo track(const std::string& clip) const;

  [[nodiscard]] bool play(const std::string& clip);
  void stop();
  void setSpeed(Scalar speed) noexcept { speed_ = speed; }
  [[nodiscard]] Scalar speed() const noexcept { return speed_; }
  void setLooping(bool looping) noexcept { looping_ = looping; }
  [[nodiscard]] bool looping() const noexcept { return looping_; }
  void update(Scalar deltaTime);
  [[nodiscard]] bool playing() const noexcept { return !current_.empty(); }
  [[nodiscard]] const std::string& current() const noexcept { return current_; }
  [[nodiscard]] Scalar time() const noexcept { return time_; }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  AnimationController* controller_ = nullptr;
  std::unordered_map<std::string, std::vector<std::pair<std::string, Scalar>>> frames_;
  std::string current_;
  Scalar time_ = Scalar{0};
  Scalar speed_ = Scalar{1};
  bool looping_ = true;
};

struct TileBrush {
  int tileset = 0;
  int tile = 0;
  int layer = 0;
  bool filled = true;
  bool randomize = false;
  int seed = 0;
};

class TilemapEditTool {
 public:
  void setTilemap(Tilemap* tilemap) noexcept { tilemap_ = tilemap; }
  [[nodiscard]] Tilemap* tilemap() const noexcept { return tilemap_; }

  void setBrush(const TileBrush& brush) { brush_ = brush; }
  [[nodiscard]] const TileBrush& brush() const noexcept { return brush_; }
  [[nodiscard]] TileBrush& brush() noexcept { return brush_; }

  [[nodiscard]] bool paint(const Vec2& worldPosition);
  [[nodiscard]] bool erase(const Vec2& worldPosition);
  [[nodiscard]] bool fillRect(const Vec2& from, const Vec2& to);
  [[nodiscard]] bool pick(const Vec2& worldPosition);
  [[nodiscard]] Vec2 cellOf(const Vec2& worldPosition) const;
  [[nodiscard]] std::pair<int, int> cellIndex(const Vec2& worldPosition) const;

  void setCurrentLayer(int layer) noexcept { layer_ = layer; }
  [[nodiscard]] int currentLayer() const noexcept { return layer_; }
  [[nodiscard]] std::vector<std::string> layers() const;
  [[nodiscard]] int tileAt(const Vec2& worldPosition) const;

  void beginStroke();
  void endStroke();
  [[nodiscard]] bool stroking() const noexcept { return stroking_; }
  [[nodiscard]] std::size_t strokeChanges() const noexcept { return strokeChanges_; }

  [[nodiscard]] SaveValue serializeRegion(int x, int y, int width, int height) const;
  [[nodiscard]] bool deserializeRegion(const SaveValue& value);
  void draw(DrawList& list, const Rect& view) const;

 private:
  Tilemap* tilemap_ = nullptr;
  TileBrush brush_{};
  int layer_ = 0;
  bool stroking_ = false;
  std::size_t strokeChanges_ = 0;
};

struct UiEditorNode {
  std::string id;
  std::string type;
  std::string parent;
  Rect rect{};
  int depth = 0;
};

class UiEditor {
 public:
  void setDocument(UiDocument* document) noexcept { document_ = document; }
  [[nodiscard]] UiDocument* document() const noexcept { return document_; }
  void setResolution(const Vec2& resolution) noexcept { resolution_ = resolution; }
  [[nodiscard]] Vec2 resolution() const noexcept { return resolution_; }

  [[nodiscard]] std::string addPanel(const std::string& id, const std::string& parent, const Rect& rect);
  [[nodiscard]] std::string addLabel(const std::string& id, const std::string& parent, const std::string& text, const Rect& rect);
  [[nodiscard]] std::string addBar(const std::string& id, const std::string& parent, const Rect& rect);
  [[nodiscard]] bool removeNode(const std::string& id);
  [[nodiscard]] bool moveNode(const std::string& id, const Rect& rect);
  [[nodiscard]] bool reparent(const std::string& id, const std::string& parent);

  [[nodiscard]] std::vector<UiEditorNode> nodes() const;
  [[nodiscard]] const UiEditorNode* node(const std::string& id) const;
  [[nodiscard]] std::string pick(const Vec2& point) const;
  [[nodiscard]] bool select(const std::string& id);
  [[nodiscard]] const std::string& selected() const noexcept { return selected_; }
  void clearSelection() { selected_.clear(); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  UiDocument* document_ = nullptr;
  Vec2 resolution_{1280, 720};
  std::string selected_;
};

struct ParticleEditorPreset {
  std::string name;
  int count = 64;
  Scalar lifetime = Scalar{1};
  Scalar speed = Scalar{120};
  Scalar spread = pi;
  Scalar sizeStart = Scalar{8};
  Scalar sizeEnd = Scalar{0};
  Color startColor = Color::white();
  Color endColor = Color{1, 1, 1, 0};
  Vec2 gravity{0, 240};
  bool loop = true;
};

class ParticleEditor {
 public:
  void setSystem(ParticleSystem* system) noexcept { system_ = system; }
  [[nodiscard]] ParticleSystem* system() const noexcept { return system_; }

  void setPreset(const ParticleEditorPreset& preset) { preset_ = preset; }
  [[nodiscard]] const ParticleEditorPreset& preset() const noexcept { return preset_; }
  [[nodiscard]] ParticleEditorPreset& preset() noexcept { return preset_; }

  [[nodiscard]] bool apply();
  [[nodiscard]] bool emit(const Vec2& position);
  [[nodiscard]] bool emitBurst(const Vec2& position, int count);
  [[nodiscard]] bool restart();
  [[nodiscard]] int aliveCount() const;

  [[nodiscard]] std::vector<std::string> presets() const;
  [[nodiscard]] bool savePreset(const std::string& name);
  [[nodiscard]] bool loadPreset(const std::string& name);
  [[nodiscard]] bool removePreset(const std::string& name);

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  ParticleSystem* system_ = nullptr;
  ParticleEditorPreset preset_{};
  std::unordered_map<std::string, ParticleEditorPreset> presets_;
};

struct AssetBrowserOptions {
  bool recursive = true;
  bool showFolders = true;
  std::string root;
};

class AssetBrowser {
 public:
  void configure(const AssetBrowserOptions& options) { options_ = options; }
  [[nodiscard]] const AssetBrowserOptions& options() const noexcept { return options_; }

  void add(const EditorAssetEntry& entry);
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const EditorAssetEntry* find(const std::string& id) const;
  [[nodiscard]] std::vector<EditorAssetEntry> all() const;
  [[nodiscard]] std::vector<EditorAssetEntry> filter(const AssetFilter& filter) const;
  [[nodiscard]] std::vector<std::string> folders() const;
  [[nodiscard]] std::vector<std::string> kinds() const;
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
  void clear();
  [[nodiscard]] std::size_t importFrom(const std::string& directory, const std::string& kind = {});
  [[nodiscard]] std::size_t totalBytes() const;
  void setDragPayload(const std::string& id) { dragging_ = id; }
  [[nodiscard]] const std::string& dragPayload() const noexcept { return dragging_; }
  void clearDragPayload() { dragging_.clear(); }

 private:
  std::vector<EditorAssetEntry> entries_;
  AssetBrowserOptions options_{};
  std::string dragging_;
};

struct DragPayload {
  std::string id;
  std::string kind;
  Vec2 position{};
  Vec2 offset{};
};

struct DropResult {
  bool accepted = false;
  std::string message;
};

class DragDropController {
 public:
  void begin(const DragPayload& payload) noexcept {
    payload_ = payload;
    active_ = true;
  }
  [[nodiscard]] bool active() const noexcept { return active_; }
  [[nodiscard]] const DragPayload& payload() const noexcept { return payload_; }
  void update(const Vec2& position) noexcept { payload_.position = position; }
  void cancel() noexcept {
    active_ = false;
    payload_ = DragPayload{};
  }

  void registerTarget(const std::string& name, std::function<DropResult(const DragPayload&)> handler);
  [[nodiscard]] bool hasTarget(const std::string& name) const;
  [[nodiscard]] DropResult drop(const std::string& target);
  [[nodiscard]] std::vector<std::string> targets() const;

 private:
  std::unordered_map<std::string, std::function<DropResult(const DragPayload&)>> targets_;
  DragPayload payload_{};
  bool active_ = false;
};

class EditorContext {
 public:
  SceneEditor scene;
  AssetBrowser assets;
  DragDropController dragDrop;
  CommandHistory history;
  Gizmos gizmos;
  ColliderEditor collider;
  AnimationEditor animation;
  TilemapEditTool tilemap;
  UiEditor ui;
  ParticleEditor particles;

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
};

}
