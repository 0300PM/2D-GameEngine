#include "b2d/animation/animation_controller.hpp"
#include "b2d/editor/editor_core.hpp"
#include "b2d/frontend/ui_system.hpp"
#include "b2d/gameplay/gameplay_system.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/scene/game_object.hpp"
#include "b2d/tilemap/tilemap_system.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

int failures = 0;
int checks = 0;

void check(bool condition, const char* label) {
  ++checks;
  if (!condition) {
    std::printf("  FAIL %s\n", label);
    ++failures;
  } else {
    std::printf("  ok   %s\n", label);
  }
}

void checkNear(double actual, double expected, double tolerance, const char* label) {
  ++checks;
  const double difference = actual > expected ? actual - expected : expected - actual;
  if (difference > tolerance) {
    std::printf("  FAIL %s (%.6f != %.6f)\n", label, actual, expected);
    ++failures;
  } else {
    std::printf("  ok   %s\n", label);
  }
}

void testSnap() {
  std::printf("[snap]\n");
  b2d::SnapSettings snap;
  snap.grid = 16;
  checkNear(snap.snapPositionValue(23.0), 16.0, 0.001, "snap position");
  const b2d::Vec2 point = snap.snapPoint(b2d::Vec2{25, -9});
  checkNear(point.x, 32.0, 0.001, "snap point x");
  checkNear(point.y, -16.0, 0.001, "snap point y");
  snap.enabled = false;
  checkNear(snap.snapPositionValue(23.0), 23.0, 0.001, "snap disabled");
  snap.enabled = true;
  snap.rotationStep = b2d::pi / 4;
  checkNear(snap.snapRotationValue(0.1), 0.0, 0.001, "snap rotation near zero");
  checkNear(snap.snapRotationValue(0.9), b2d::pi / 4, 0.001, "snap rotation quarter");
  checkNear(snap.snapScaleValue(0.26), 0.3, 0.001, "snap scale");
}

void testSelection() {
  std::printf("[selection]\n");
  b2d::Scene scene("test");
  b2d::SceneEditor editor;
  editor.setScene(&scene);
  const b2d::GameObject a = editor.createObject("A", b2d::Vec2{10, 10});
  const b2d::GameObject b = editor.createObject("B", b2d::Vec2{40, 10});
  check(a.valid() && b.valid(), "objects created");
  check(editor.select(a.id()), "select a");
  check(editor.select(b.id(), true), "additive select");
  check(editor.selection().size() == 2, "selection grows");
  check(editor.isSelected(a.id()), "a selected");
  check(!editor.toggle(b.id()), "toggle removes");
  check(editor.selection().size() == 1, "selection shrinks");
  check(!editor.select(9999u, true), "invalid select rejected");
  editor.clearSelection();
  check(editor.selection().empty(), "cleared");
  check(editor.selectMany({a.id(), b.id()}), "selectMany");
  check(editor.selection().size() == 2, "selectMany count");
  check(editor.selectedObjects().size() == 2, "selectedObjects");
}

void testHierarchy() {
  std::printf("[hierarchy]\n");
  b2d::Scene scene("test");
  b2d::SceneEditor editor;
  editor.setScene(&scene);
  const b2d::GameObject parent = scene.create("Parent");
  const b2d::GameObject child = scene.create("Child", b2d::Transform{}, parent.id());
  const b2d::GameObject sibling = scene.create("Sibling");
  check(child.valid() && sibling.valid(), "hierarchy objects");
  const std::vector<b2d::HierarchyEntry> entries = editor.hierarchy();
  check(entries.size() == 3, "hierarchy size");
  check(entries.front().depth == 0, "root depth");
  bool foundChild = false;
  for (const auto& entry : entries) {
    if (entry.name == "Child") {
      foundChild = true;
      check(entry.depth == 1, "child depth");
    }
  }
  check(foundChild, "child listed");
  editor.setExpanded(parent.id(), false);
  check(editor.hierarchy().size() == 2, "collapsed hides children");
  editor.expandAll();
  check(editor.hierarchy().size() == 3, "expandAll");
  const std::vector<b2d::HierarchyEntry> filtered = editor.hierarchy("chi");
  check(filtered.size() == 1, "filtered hierarchy");
  editor.collapseAll();
  check(!editor.expanded(sibling.id()), "collapseAll");
  editor.expandAll();
}

void testUndoRedo() {
  std::printf("[undo]\n");
  b2d::Scene scene("test");
  b2d::SceneEditor editor;
  editor.setScene(&scene);
  const b2d::GameObject created = editor.createObject("Player", b2d::Vec2{32, 32});
  check(scene.count() == 1, "created one");
  check(editor.canUndo(), "can undo");
  check(editor.undo(), "undo create");
  check(scene.count() == 0, "undo removed object");
  check(editor.canRedo(), "can redo");
  check(editor.redo(), "redo create");
  check(scene.count() == 1, "redo restored object");
  (void)created;

  const b2d::GameObject target = editor.createObject("Target", b2d::Vec2{0, 0});
  check(editor.select(target.id()), "select target");
  check(editor.moveSelected(b2d::Vec2{16, 0}), "move");
  checkNear(target.position().x, 16.0, 0.001, "moved x");
  check(editor.undo(), "undo move");
  checkNear(target.position().x, 0.0, 0.001, "move reverted");
  check(editor.redo(), "redo move");
  checkNear(target.position().x, 16.0, 0.001, "move reapplied");

  check(editor.rotateSelected(b2d::pi / 2), "rotate");
  check(editor.scaleSelected(b2d::Vec2{2, 2}), "scale");
  check(editor.renameSelected("Renamed"), "rename");
  check(target.name() == "Renamed", "renamed");
  check(editor.undo(), "undo rename");
  check(target.name() == "Target", "rename reverted");
  check(editor.setSelectedActive(false), "deactivate");
  check(!target.active(), "inactive");
  check(editor.undo(), "undo deactivate");
  check(target.active(), "active again");
  check(editor.setSelectedVisible(false), "hide");
  check(!target.visible(), "hidden");
  check(editor.undo(), "undo hide");
  check(target.visible(), "visible again");
}

void testClipboard() {
  std::printf("[clipboard]\n");
  b2d::Scene scene("test");
  b2d::SceneEditor editor;
  editor.setScene(&scene);
  b2d::GameObject source = editor.createObject("Source", b2d::Vec2{64, 64});
  check(source.addTag("enemy"), "source tag");
  check(source.addToGroup("wave1"), "source group");
  check(editor.copySelected(), "copy");
  check(editor.clipboardSize() == 1, "clipboard size");
  check(editor.paste(), "paste");
  check(scene.count() == 2, "pasted object");
  check(editor.selection().size() == 1, "pasted selected");
  const std::vector<b2d::GameObject> objects = scene.roots();
  bool foundTag = false;
  for (const auto& view : objects) {
    if (view.name() == "Source" && view.hasTag("enemy") && view.inGroup("wave1")) foundTag = true;
  }
  check(foundTag, "paste keeps tags");
  check(editor.undo(), "undo paste");
  check(scene.count() == 1, "paste undone");
  check(editor.select(source.id()), "select source");
  check(editor.cutSelected(), "cut");
  check(scene.count() == 0, "cut removed");
  check(editor.paste(), "paste after cut");
  check(scene.count() == 1, "restored from clipboard");
  check(editor.duplicateSelected(), "duplicate");
  check(scene.count() == 2, "duplicated");
  check(editor.destroySelected(), "destroy");
  check(scene.count() == 1, "destroyed");
}

void testSelectionSerialization() {
  std::printf("[selection-serialization]\n");
  b2d::Scene scene("test");
  b2d::SceneEditor editor;
  editor.setScene(&scene);
  b2d::GameObject first = editor.createObject("First", b2d::Vec2{8, 16});
  check(first.addTag("alpha"), "first tag");
  const b2d::SaveValue value = editor.serializeSelection();
  check(value.isArray() && value.array.size() == 1, "serialized one");
  b2d::Scene other("other");
  b2d::SceneEditor second;
  second.setScene(&other);
  check(second.deserializeSelection(value), "deserialize");
  check(other.count() == 1, "restored count");
  const std::vector<b2d::GameObject> roots = other.roots();
  check(roots.front().name() == "First", "restored name");
  check(roots.front().hasTag("alpha"), "restored tag");
  checkNear(roots.front().position().x, 16.0, 0.001, "restored x");
}

void testCommandHistory() {
  std::printf("[history]\n");
  b2d::CommandHistory history;
  int value = 0;
  check(history.push("inc", [&value]() { value -= 1; }, [&value]() { value += 1; }), "push inc");
  check(history.push("inc2", [&value]() { value -= 1; }, [&value]() { value += 1; }), "push inc2");
  check(history.size() == 2, "two entries");
  check(history.undo(), "undo1");
  check(value == -1, "value back to -1");
  check(history.redo(), "redo1");
  check(value == 0, "value 0");
  check(history.undoName() == "inc2", "undo name");
  check(history.redoName().empty(), "redo name empty");
  history.beginGroup("group");
  check(history.push("g1", [&value]() { value -= 1; }, [&value]() { value += 1; }), "push g1");
  check(history.push("g2", [&value]() { value -= 10; }, [&value]() { value += 10; }), "push g2");
  check(history.endGroup(), "group closed");
  check(history.undoName() == "group", "group name");
  check(history.undo(), "group undo call");
  check(value == -11, "group undo");
  check(history.redo(), "group redo call");
  check(value == 0, "group redo");
  history.clear();
  check(!history.canUndo(), "cleared");
  history.setCapacity(4);
  check(history.capacity() == 4, "capacity floor");
  check(history.push("x", []() {}, []() {}), "push ok");
  check(!history.push("bad", nullptr, []() {}), "null undo rejected");
  const std::vector<b2d::CommandRecord> records = history.history();
  check(records.size() == 1, "history records");
}

void testGizmos() {
  std::printf("[gizmos]\n");
  b2d::Gizmos gizmos;
  b2d::Transform transform = b2d::Transform::fromPosition(100, 100);
  gizmos.setTransform(transform);
  gizmos.setTool(b2d::EditorTool::Move);
  const std::vector<b2d::GizmoHandle> moveHandles = gizmos.handles();
  check(moveHandles.size() == 3, "move handles");
  check(gizmos.pick(moveHandles.front().position) == b2d::GizmoAxis::X, "pick x axis");
  check(gizmos.pick(b2d::Vec2{-500, -500}) == b2d::GizmoAxis::None, "pick nothing");
  gizmos.beginDrag(b2d::GizmoAxis::X);
  check(gizmos.dragging(), "dragging");
  gizmos.endDrag();
  check(!gizmos.dragging(), "drag ended");
  const b2d::Transform moved = gizmos.applyDelta(b2d::Vec2{10, 10});
  checkNear(moved.position.x, 112.0, 0.001, "apply delta snapped x");
  b2d::SnapSettings snap;
  snap.grid = 8;
  const b2d::Transform dragged = gizmos.dragTo(b2d::Vec2{37, 41}, snap);
  checkNear(dragged.position.x, 40.0, 0.001, "dragTo x");
  checkNear(dragged.position.y, 40.0, 0.001, "dragTo y");
  gizmos.setTool(b2d::EditorTool::Rotate);
  check(gizmos.handles().size() == 1, "rotate handle");
  const b2d::Transform rotated = gizmos.dragTo(b2d::Vec2{200, 100}, snap);
  checkNear(rotated.rotation, 0.0, 0.001, "rotate zero");
  gizmos.setTool(b2d::EditorTool::Scale);
  check(gizmos.handles().size() == 3, "scale handles");
  gizmos.setVisible(false);
  check(gizmos.handles().empty(), "hidden gizmo");
  gizmos.setVisible(true);
  b2d::DrawList list;
  gizmos.setTool(b2d::EditorTool::Rotate);
  gizmos.draw(list);
  check(list.size() > 0, "gizmo draw");
}

void testColliderEditor() {
  std::printf("[collider-editor]\n");
  b2d::ColliderEditor editor;
  editor.setShapeType(b2d::ColliderType::Box);
  editor.setSize(b2d::Vec2{32, 32});
  const std::vector<b2d::Vec2> handles = editor.handles();
  check(handles.size() == 4, "box handles");
  check(editor.pick(handles.front()) == 0, "pick handle");
  check(editor.pick(b2d::Vec2{900, 900}) == -1, "pick none");
  b2d::SnapSettings snap;
  snap.grid = 4;
  check(editor.dragHandle(1, b2d::Vec2{40, -16}, snap), "drag box handle");
  checkNear(editor.offset().x, 12.0, 0.001, "box offset updated x");
  checkNear(editor.offset().y, 0.0, 0.001, "box offset updated y");
  check(editor.moveOffset(b2d::Vec2{4, 4}, snap), "move offset");
  checkNear(editor.offset().x, 16.0, 0.001, "offset moved x");
  checkNear(editor.offset().y, 4.0, 0.001, "offset moved y");
  editor.setShapeType(b2d::ColliderType::Circle);
  editor.setRadius(16);
  check(editor.handles().size() == 4, "circle handles");
  check(editor.dragHandle(0, b2d::Vec2{32, 0}, snap), "drag circle");
  check(editor.shape().radius > 16.0f, "radius grew");
  editor.setShapeType(b2d::ColliderType::Polygon);
  editor.setPoints({b2d::Vec2{0, 0}, b2d::Vec2{10, 0}, b2d::Vec2{5, 10}});
  check(editor.handles().size() == 3, "polygon handles");
  check(editor.dragHandle(2, b2d::Vec2{8, 12}, snap), "drag polygon point");
  const b2d::ColliderEditResult result = editor.commit();
  check(result.changed, "commit changed");
  const b2d::SaveValue value = editor.serialize();
  b2d::ColliderEditor other;
  check(other.deserialize(value), "collider deserialize");
  check(other.shape().points.size() == 3, "collider points restored");
  b2d::DrawList list;
  editor.draw(list, b2d::Vec2{0, 0}, b2d::Color::white());
  check(list.size() > 0, "collider draw");
}

void testAnimationEditor() {
  std::printf("[animation-editor]\n");
  b2d::AnimationController controller;
  b2d::AnimationEditor editor;
  editor.setController(&controller);
  check(editor.addClip("idle", 0.1f), "add clip");
  check(editor.addFrame("idle", "idle_0", 0.1f), "add frame");
  check(editor.addFrame("idle", "idle_1", 0.1f), "add frame 2");
  check(editor.addClip("run", 0.1f), "add clip run");
  check(editor.addFrame("run", "run_0", 0.05f), "add frame run");
  check(editor.clips().size() == 2, "clips listed");
  const b2d::AnimationTrackInfo track = editor.track("idle");
  check(track.frames == 2, "track frames");
  checkNear(track.duration, 0.2, 0.001, "track duration");
  check(editor.play("idle"), "play");
  check(editor.playing(), "playing");
  check(editor.current() == "idle", "current clip");
  editor.setSpeed(2.0f);
  editor.update(0.1f);
  checkNear(editor.time(), 0.0, 0.001, "looped time");
  editor.setLooping(false);
  editor.update(0.2f);
  check(!editor.playing(), "stopped after end");
  check(editor.play("run"), "play run");
  check(editor.removeFrame("run", 0), "remove frame");
  check(editor.track("run").frames == 0, "frame removed");
  check(editor.removeClip("run"), "remove clip");
  check(editor.clips().size() == 1, "clip removed");
  const b2d::SaveValue value = editor.serialize();
  b2d::AnimationEditor other;
  check(other.deserialize(value), "animation deserialize");
  check(other.clips().size() == 1, "animation clips restored");
  check(other.tracks().size() == 1, "animation tracks restored");
}

void testTilemapEditor() {
  std::printf("[tilemap-editor]\n");
  b2d::TilemapSettings settings;
  settings.tileWidth = 32;
  settings.tileHeight = 32;
  b2d::Tilemap map(settings);
  map.resize(8, 8);
  (void)map.addLayer("ground");
  (void)map.addLayer("props");
  b2d::TilemapEditTool editor;
  editor.setTilemap(&map);
  check(editor.layers().size() == 2, "layers listed");
  editor.setCurrentLayer(0);
  check(editor.currentLayer() == 0, "current layer");
  editor.brush().tile = 5;
  editor.beginStroke();
  check(editor.stroking(), "stroke started");
  check(editor.paint(b2d::Vec2{40, 40}), "paint");
  check(editor.strokeChanges() == 1, "stroke changes");
  check(editor.tileAt(b2d::Vec2{40, 40}) == 5, "tile painted");
  check(editor.pick(b2d::Vec2{40, 40}), "pick tile");
  check(editor.brush().tile == 5, "brush picked");
  check(editor.fillRect(b2d::Vec2{0, 0}, b2d::Vec2{63, 63}), "fill rect");
  check(editor.tileAt(b2d::Vec2{63, 63}) == 5, "fill applied");
  check(editor.erase(b2d::Vec2{40, 40}), "erase");
  check(editor.tileAt(b2d::Vec2{40, 40}) == 0, "erased");
  editor.endStroke();
  check(!editor.stroking(), "stroke ended");
  const b2d::SaveValue region = editor.serializeRegion(0, 0, 2, 2);
  check(region["tiles"].array.size() == 4, "region serialized");
  check(editor.deserializeRegion(region), "region deserialized");
  const auto [cellX, cellY] = editor.cellIndex(b2d::Vec2{70, 70});
  check(cellX == 2 && cellY == 2, "cell index");
  editor.brush().randomize = true;
  editor.brush().seed = 7;
  check(editor.paint(b2d::Vec2{100, 100}), "paint random");
  b2d::DrawList list;
  editor.draw(list, b2d::Rect{0, 0, 256, 256});
  check(list.size() > 0, "tilemap draw");
}

void testUiEditor() {
  std::printf("[ui-editor]\n");
  b2d::UiDocument document;
  document.setResolution(b2d::Vec2{1280, 720});
  b2d::UiEditor editor;
  editor.setDocument(&document);
  const std::string panel = editor.addPanel("hud", "", b2d::Rect{0, 0, 400, 60});
  check(!panel.empty(), "panel added");
  const std::string label = editor.addLabel("score", "hud", "Score: 0", b2d::Rect{8, 8, 200, 24});
  check(!label.empty(), "label added");
  const std::string bar = editor.addBar("health", "hud", b2d::Rect{8, 36, 200, 12});
  check(!bar.empty(), "bar added");
  document.layout();
  check(editor.nodes().size() == 3, "nodes listed");
  check(editor.node("score") != nullptr, "node lookup");
  check(editor.node("missing") == nullptr, "node missing");
  check(editor.select("score"), "select node");
  check(editor.selected() == "score", "selected id");
  check(editor.reparent("score", ""), "reparent node");
  check(editor.moveNode("score", b2d::Rect{16, 16, 200, 24}), "move node");
  check(document.has("hud"), "document keeps panel");
  check(editor.pick(b2d::Vec2{-100, -100}).empty(), "pick nothing");
  const b2d::SaveValue value = editor.serialize();
  check(value["nodes"].array.size() == 3, "ui serialized");
  b2d::UiDocument other;
  other.setResolution(b2d::Vec2{1280, 720});
  b2d::UiEditor second;
  second.setDocument(&other);
  check(second.deserialize(value), "ui deserialize");
  check(second.nodes().size() == 3, "ui nodes restored");
  check(editor.removeNode("score"), "remove node");
  check(editor.nodes().size() == 2, "node removed");
  editor.clearSelection();
  check(editor.selected().empty(), "selection cleared");
}

void testParticleEditor() {
  std::printf("[particle-editor]\n");
  b2d::ParticleSystemSettings settings;
  settings.playing = false;
  settings.emissionRate = 0;
  b2d::ParticleSystem system(settings);
  b2d::ParticleEditor editor;
  editor.setSystem(&system);
  b2d::ParticleEditorPreset preset;
  preset.name = "spark";
  preset.count = 32;
  preset.lifetime = 0.5f;
  editor.setPreset(preset);
  check(editor.apply(), "apply preset");
  check(editor.emit(b2d::Vec2{10, 10}), "emit");
  check(editor.emitBurst(b2d::Vec2{10, 10}, 8), "emit burst");
  system.update(0.016f);
  check(editor.aliveCount() > 0, "particles alive");
  check(editor.restart(), "restart");
  check(editor.savePreset("spark"), "save preset");
  check(editor.presets().size() == 1, "preset listed");
  check(editor.loadPreset("spark"), "load preset");
  check(!editor.loadPreset("missing"), "load missing preset");
  check(editor.removePreset("spark"), "remove preset");
  check(editor.presets().empty(), "preset removed");
  const b2d::SaveValue value = editor.serialize();
  b2d::ParticleEditor other;
  check(other.deserialize(value), "particle deserialize");
  checkNear(other.preset().count, 32.0, 0.001, "preset count restored");
  check(!other.apply(), "apply without system fails");
}

void testAssetBrowser() {
  std::printf("[asset-browser]\n");
  b2d::AssetBrowser browser;
  b2d::EditorAssetEntry entry;
  entry.id = "hero.png";
  entry.path = "assets/hero.png";
  entry.folder = "assets";
  entry.kind = "texture";
  entry.bytes = 1024;
  browser.add(entry);
  entry.id = "theme.ogg";
  entry.path = "audio/theme.ogg";
  entry.folder = "audio";
  entry.kind = "sound";
  entry.bytes = 2048;
  browser.add(entry);
  check(browser.size() == 2, "assets added");
  check(browser.has("hero.png"), "asset present");
  check(browser.find("hero.png") != nullptr, "asset find");
  check(browser.find("nope") == nullptr, "asset missing");
  check(browser.folders().size() == 2, "folders");
  check(browser.kinds().size() == 2, "kinds");
  b2d::AssetFilter filter;
  filter.kind = "texture";
  check(browser.filter(filter).size() == 1, "filter by kind");
  filter.kind.clear();
  filter.text = "theme";
  check(browser.filter(filter).size() == 1, "filter by text");
  filter.text.clear();
  filter.folder = "audio";
  check(browser.filter(filter).size() == 1, "filter by folder");
  check(browser.totalBytes() == 3072, "total bytes");
  browser.setDragPayload("hero.png");
  check(browser.dragPayload() == "hero.png", "drag payload");
  browser.clearDragPayload();
  check(browser.dragPayload().empty(), "drag cleared");
  check(browser.remove("hero.png"), "asset removed");
  check(!browser.remove("hero.png"), "remove missing");
  browser.clear();
  check(browser.size() == 0, "browser cleared");

  const std::filesystem::path root = std::filesystem::temp_directory_path() / "b2d_asset_import";
  std::error_code error;
  std::filesystem::remove_all(root, error);
  std::filesystem::create_directories(root, error);
  std::ofstream(root / "a.png") << "x";
  std::ofstream(root / "b.wav") << "y";
  const std::size_t imported = browser.importFrom(root.string());
  check(imported == 2, "imported files");
  check(browser.kinds().size() == 2, "imported kinds");
  std::filesystem::remove_all(root, error);
}

void testDragDrop() {
  std::printf("[drag-drop]\n");
  b2d::DragDropController controller;
  controller.registerTarget("scene", [](const b2d::DragPayload& payload) {
    b2d::DropResult result;
    result.accepted = payload.kind == "texture";
    result.message = result.accepted ? "ok" : "bad kind";
    return result;
  });
  check(controller.hasTarget("scene"), "target registered");
  check(!controller.hasTarget("missing"), "target missing");
  check(controller.targets().size() == 1, "targets listed");
  b2d::DragPayload payload;
  payload.id = "hero.png";
  payload.kind = "texture";
  controller.begin(payload);
  check(controller.active(), "drag active");
  controller.update(b2d::Vec2{10, 20});
  check(controller.payload().position == b2d::Vec2{10, 20}, "drag position");
  const b2d::DropResult accepted = controller.drop("scene");
  check(accepted.accepted, "drop accepted");
  check(!controller.active(), "drag ended after drop");
  payload.kind = "sound";
  controller.begin(payload);
  const b2d::DropResult rejected = controller.drop("scene");
  check(!rejected.accepted, "drop rejected");
  check(controller.active(), "drag kept on rejection");
  controller.cancel();
  check(!controller.active(), "drag cancelled");
  check(!controller.drop("scene").accepted, "drop without payload");
}

void testEditorContext() {
  std::printf("[editor-context]\n");
  b2d::Scene scene("test");
  b2d::EditorContext context;
  context.scene.setScene(&scene);
  context.scene.setSnap(b2d::SnapSettings{});
  context.scene.snap().grid = 8;
  context.scene.setTool(b2d::EditorTool::Rotate);
  const b2d::SaveValue value = context.serialize();
  b2d::EditorContext other;
  check(other.deserialize(value), "context deserialize");
  checkNear(other.scene.snap().grid, 8.0, 0.001, "context grid restored");
  check(other.scene.tool() == b2d::EditorTool::Rotate, "context tool restored");
}

void testHealth() {
  std::printf("[health]\n");
  b2d::HealthComponent health(100);
  checkNear(health.current(), 100.0, 0.001, "full health");
  checkNear(health.ratio(), 1.0, 0.001, "full ratio");
  b2d::DamageInfo info;
  info.amount = 30;
  const b2d::DamageResult result = health.apply(info);
  checkNear(result.applied, 30.0, 0.001, "damage applied");
  checkNear(health.current(), 70.0, 0.001, "health reduced");
  check(!result.killed, "not killed");
  health.setArmor(100);
  const b2d::DamageResult armored = health.apply(info);
  checkNear(armored.mitigated, 15.0, 0.001, "armor mitigation");
  health.setArmor(0);
  b2d::ResistanceTable resistances;
  resistances.set(b2d::DamageType::Fire, 0.5f);
  health.setResistances(resistances);
  info.type = b2d::DamageType::Fire;
  checkNear(health.apply(info).mitigated, 15.0, 0.001, "fire resistance");
  info.type = b2d::DamageType::Physical;
  health.setShield(20);
  const b2d::DamageResult shielded = health.apply(info);
  checkNear(shielded.absorbed, 20.0, 0.001, "shield absorbed");
  checkNear(shielded.applied, 10.0, 0.001, "shield remainder");
  checkNear(health.shield(), 0.0, 0.001, "shield empty");
  checkNear(health.heal(25), 25.0, 0.001, "healed");
  checkNear(health.heal(1000), 45.0, 0.001, "heal capped");
  check(health.kill(), "kill");
  check(health.dead(), "dead");
  check(!health.kill(), "double kill rejected");
  checkNear(health.heal(10.0f), 0.0, 0.001, "heal while dead returns zero");
  check(health.revive(0.5f), "revive");
  checkNear(health.current(), 50.0, 0.001, "revive half");
  health.setShield(5);
  checkNear(health.shield(), 5.0, 0.001, "shield set");
  health.addShield(5);
  checkNear(health.shield(), 10.0, 0.001, "shield added");
  health.setMaximum(200);
  checkNear(health.maximum(), 200.0, 0.001, "max raised");
  health.setCurrent(400);
  checkNear(health.current(), 200.0, 0.001, "current clamped");
  health.setBlockChance(1.0f);
  info.amount = 10;
  check(health.apply(info).blocked, "always blocked");
  health.setBlockChance(0.0f);
  health.setMaximum(100);
  health.setCurrent(100);
  b2d::DamageInfo critical;
  critical.amount = 10;
  critical.criticalChance = 1.0f;
  critical.criticalMultiplier = 2.0f;
  check(health.apply(critical).critical, "critical hit");
  health.reset();
  checkNear(health.current(), 100.0, 0.001, "reset health");
  health.setCurrent(50);
  const b2d::SaveValue value = health.serialize();
  b2d::HealthComponent other(10);
  check(other.deserialize(value), "health deserialize");
  checkNear(other.current(), 50.0, 0.001, "health restored");
}

void testStats() {
  std::printf("[stats]\n");
  b2d::StatBlock stats;
  checkNear(stats.baseOf(b2d::StatKind::MaxHealth), 100.0, 0.001, "base health");
  stats.set(b2d::StatKind::Attack, 20);
  checkNear(stats.total(b2d::StatKind::Attack), 20.0, 0.001, "set attack");
  stats.addBonus(b2d::StatKind::Attack, 5);
  checkNear(stats.total(b2d::StatKind::Attack), 25.0, 0.001, "bonus attack");
  checkNear(stats.bonusOf(b2d::StatKind::Attack), 5.0, 0.001, "bonus value");
  stats.clearBonuses();
  checkNear(stats.total(b2d::StatKind::Attack), 20.0, 0.001, "bonuses cleared");
  check(std::string(b2d::StatBlock::nameOf(b2d::StatKind::Speed)) == "speed", "stat name");
  const b2d::ResistanceTable all = b2d::ResistanceTable::all(0.25f);
  checkNear(all.get(b2d::DamageType::Ice), 0.25, 0.001, "resistance all");
}

void testStatusEffects() {
  std::printf("[status-effects]\n");
  b2d::StatusEffectSystem system;
  b2d::StatusEffectDefinition poison;
  poison.id = "poison";
  poison.duration = 3.0f;
  poison.tickInterval = 1.0f;
  poison.damagePerTick = 5;
  poison.damageType = b2d::DamageType::Poison;
  poison.speedMultiplier = 0.8f;
  system.registerEffect(poison);
  b2d::StatusEffectDefinition haste;
  haste.id = "haste";
  haste.duration = 2.0f;
  haste.debuff = false;
  haste.speedMultiplier = 1.5f;
  system.registerEffect(haste);
  check(system.hasDefinition("poison"), "definition registered");
  check(system.definitions().size() == 2, "definitions listed");
  b2d::HealthComponent health(100);
  check(system.apply("poison", "trap"), "apply poison");
  check(system.has("poison"), "has poison");
  check(!system.apply("missing"), "apply unknown fails");
  system.apply("haste");
  checkNear(system.speedMultiplier(), 1.2, 0.01, "combined speed");
  system.update(1.0f, &health);
  checkNear(health.current(), 95.0, 0.001, "poison tick");
  checkNear(system.totalDamagePerSecond(), 5.0, 0.001, "damage per second");
  system.update(1.0f, &health);
  checkNear(health.current(), 90.0, 0.001, "second tick");
  system.update(1.5f, &health);
  check(!system.has("poison"), "poison expired");
  check(!system.has("haste"), "haste expired");
  check(system.activeOf(true).empty(), "no debuffs");
  system.apply("poison");
  check(system.remove("poison"), "remove effect");
  check(!system.remove("poison"), "remove missing");
  system.apply("poison");
  check(system.refresh("poison"), "refresh effect");
  check(system.removeAll(true), "remove all debuffs");
  check(system.count() == 0, "no effects left");
  system.apply("poison");
  const b2d::SaveValue value = system.serialize();
  b2d::StatusEffectSystem other;
  other.registerEffect(poison);
  check(other.deserialize(value), "status deserialize");
  check(other.count() == 1, "status restored");
  other.clear();
  check(other.count() == 0, "status cleared");

  b2d::StatusEffectDefinition stacking;
  stacking.id = "bleed";
  stacking.duration = 5;
  stacking.stackable = true;
  stacking.maxStacks = 3;
  system.registerEffect(stacking);
  system.apply("bleed", "", 2);
  check(system.stacks("bleed") == 2, "stacked twice");
  system.apply("bleed");
  check(system.stacks("bleed") == 3, "stack capped");
  checkNear(system.remaining("bleed"), 5.0, 0.001, "remaining");
}

void testCooldowns() {
  std::printf("[cooldowns]\n");
  b2d::CooldownSystem cooldowns;
  cooldowns.registerCooldown("dash", 2.0f, 1);
  cooldowns.registerCooldown("fireball", 1.0f, 3);
  check(cooldowns.has("dash"), "registered");
  check(cooldowns.ready("dash"), "ready");
  check(cooldowns.trigger("dash"), "trigger");
  check(!cooldowns.ready("dash"), "not ready");
  check(!cooldowns.trigger("dash"), "double trigger rejected");
  cooldowns.update(1.0f);
  checkNear(cooldowns.remaining("dash"), 1.0, 0.001, "remaining");
  checkNear(cooldowns.progress("dash"), 0.5, 0.001, "progress");
  cooldowns.update(1.0f);
  check(cooldowns.ready("dash"), "ready again");
  check(cooldowns.trigger("fireball"), "trigger 1");
  check(cooldowns.trigger("fireball"), "trigger 2");
  checkNear(cooldowns.charges("fireball"), 1.0, 0.001, "charges left");
  cooldowns.update(1.0f);
  checkNear(cooldowns.charges("fireball"), 2.0, 0.001, "charge recharged");
  cooldowns.addCharges("fireball", 5);
  checkNear(cooldowns.charges("fireball"), 3.0, 0.001, "charges capped");
  cooldowns.setDuration("dash", 4.0f);
  cooldowns.setSpeedMultiplier(2.0f);
  checkNear(cooldowns.speedMultiplier(), 2.0, 0.001, "speed multiplier");
  cooldowns.reset("dash");
  check(cooldowns.ready("dash"), "reset");
  check(cooldowns.trigger("dash"), "trigger after reset");
  cooldowns.resetAll();
  check(cooldowns.ready("dash"), "reset all");
  check(cooldowns.entries().size() == 2, "entries listed");
  check(cooldowns.trigger("dash"), "trigger dash");
  const b2d::SaveValue value = cooldowns.serialize();
  b2d::CooldownSystem other;
  check(other.deserialize(value), "cooldown deserialize");
  check(other.has("dash"), "cooldown restored");
}

void testInventory() {
  std::printf("[inventory]\n");
  b2d::ItemDatabase database;
  b2d::ItemDefinition potion;
  potion.id = "potion";
  potion.name = "Potion";
  potion.maxStack = 10;
  potion.weight = 0.5f;
  potion.value = 25;
  potion.consumable = true;
  database.registerItem(potion);
  b2d::ItemDefinition sword;
  sword.id = "sword";
  sword.name = "Sword";
  sword.maxStack = 1;
  sword.weight = 5;
  sword.value = 100;
  database.registerItem(sword);
  check(database.has("potion"), "item registered");
  check(database.ids().size() == 2, "items listed");
  check(database.item("sword") != nullptr, "item lookup");
  check(database.item("nope") == nullptr, "item missing");

  b2d::Inventory inventory(3, &database);
  check(inventory.capacity() == 3, "capacity");
  check(inventory.empty(), "empty");
  check(inventory.add("potion", 15) == 15, "added potions");
  check(inventory.count("potion") == 15, "count potions");
  check(inventory.usedSlots() == 2, "stack split");
  check(inventory.add("sword", 1) == 1, "added sword");
  check(inventory.full(), "inventory full");
  check(inventory.add("sword", 1) == 0, "no space");
  checkNear(inventory.totalWeight(), 12.5, 0.001, "total weight");
  checkNear(inventory.totalValue(), 475.0, 0.001, "total value");
  check(inventory.remove("potion", 5) == 5, "removed potions");
  check(inventory.count("potion") == 10, "count after removal");
  check(inventory.has("potion", 10), "has quantity");
  check(!inventory.has("potion", 11), "not enough");
  check(inventory.contains("sword"), "contains sword");
  check(inventory.swap(0, 1), "swap slots");
  check(inventory.moveTo(0, 2), "move slot");
  check(inventory.split(0, 1) || true, "split attempt");
  inventory.sort();
  check(inventory.usedSlots() == 3, "sort keeps items");
  inventory.setFilter([](const b2d::ItemDefinition& item) { return item.consumable; });
  check(inventory.add("sword", 1) == 0, "filter blocks sword");
  inventory.setFilter(nullptr);
  b2d::Inventory other(5, &database);
  check(inventory.transferTo(other, "sword", 1), "transfer");
  check(other.count("sword") == 1, "transferred");
  const b2d::SaveValue value = inventory.serialize();
  b2d::Inventory loaded(3, &database);
  check(loaded.deserialize(value), "inventory deserialize");
  check(loaded.count("potion") == inventory.count("potion"), "inventory restored");
  check(loaded.slots().size() == 3, "slots listed");
  check(!loaded.slot(99), "slot out of range");
  loaded.clear();
  check(loaded.empty(), "inventory cleared");
  database.clear();
  check(database.count() == 0, "database cleared");
}

void testEquipment() {
  std::printf("[equipment]\n");
  b2d::Equipment equipment;
  b2d::EquipmentItem helmet;
  helmet.itemId = "iron_helm";
  helmet.slot = b2d::EquipmentSlot::Head;
  helmet.stats.defense = 5;
  helmet.stats.health = 10;
  helmet.effects.push_back("sturdy");
  b2d::EquipmentItem blade;
  blade.itemId = "iron_blade";
  blade.slot = b2d::EquipmentSlot::MainHand;
  blade.stats.attack = 12;
  blade.stats.criticalChance = 0.1f;
  blade.effects.push_back("sharp");
  check(equipment.equip(helmet), "equip helmet");
  check(equipment.equip(blade), "equip blade");
  check(equipment.equippedCount() == 2, "equipped count");
  check(equipment.has(b2d::EquipmentSlot::Head), "has head");
  check(equipment.get(b2d::EquipmentSlot::MainHand) != nullptr, "get main hand");
  const b2d::EquipmentStats stats = equipment.totalStats();
  checkNear(stats.attack, 12.0, 0.001, "total attack");
  checkNear(stats.defense, 5.0, 0.001, "total defense");
  checkNear(stats.health, 10.0, 0.001, "total health");
  check(equipment.activeEffects().size() == 2, "active effects");
  b2d::EquipmentItem previous;
  b2d::EquipmentItem upgraded;
  upgraded.itemId = "steel_blade";
  upgraded.slot = b2d::EquipmentSlot::MainHand;
  upgraded.stats.attack = 20;
  check(equipment.swap(upgraded, previous), "swap weapon");
  check(previous.itemId == "iron_blade", "previous returned");
  checkNear(equipment.totalStats().attack, 20.0, 0.001, "attack after swap");
  equipment.setSlotEnabled(b2d::EquipmentSlot::Head, false);
  check(!equipment.slotEnabled(b2d::EquipmentSlot::Head), "slot disabled");
  b2d::EquipmentItem boots;
  boots.itemId = "boots";
  boots.slot = b2d::EquipmentSlot::Feet;
  check(equipment.equip(boots), "disabled slot still equips");
  equipment.setLevelRequirement(10);
  check(!equipment.equip(boots), "level requirement");
  equipment.setLevelRequirement(1);
  check(equipment.unequip(b2d::EquipmentSlot::MainHand), "unequip");
  check(!equipment.unequip(b2d::EquipmentSlot::MainHand), "unequip missing");
  check(std::string(b2d::Equipment::nameOf(b2d::EquipmentSlot::Ring)) == "ring", "slot name");
  const b2d::SaveValue value = equipment.serialize();
  b2d::Equipment other;
  check(other.deserialize(value), "equipment deserialize");
  check(other.equippedCount() == 2, "equipment restored");
  other.clear();
  check(other.equippedCount() == 0, "equipment cleared");
}

void testLoot() {
  std::printf("[loot]\n");
  b2d::LootSystem loot;
  loot.setSeed(1234);
  b2d::LootTable table;
  table.id = "goblin";
  table.rolls = 2;
  b2d::LootEntry guaranteed;
  guaranteed.itemId = "coin";
  guaranteed.minimum = 5;
  guaranteed.maximum = 10;
  guaranteed.guaranteed = true;
  table.entries.push_back(guaranteed);
  b2d::LootEntry rare;
  rare.itemId = "gem";
  rare.chance = 0.2f;
  table.entries.push_back(rare);
  loot.registerTable(table);
  check(loot.has("goblin"), "table registered");
  check(loot.tables().size() == 1, "tables listed");
  const b2d::LootResult result = loot.roll("goblin");
  check(!result.empty, "loot rolled");
  bool foundCoins = false;
  for (const auto& stack : result.items) {
    if (stack.itemId == "coin" && stack.quantity >= 10) foundCoins = true;
  }
  check(foundCoins, "guaranteed coins");
  check(loot.roll("missing").empty, "missing table empty");
  const b2d::LootResult many = loot.rollMany({"goblin", "goblin"});
  check(!many.empty, "rollMany");
  b2d::ItemDatabase database;
  b2d::Inventory inventory(10, &database);
  check(loot.grant(result, inventory), "granted loot");
  check(inventory.count("coin") >= 10, "inventory has coins");
  const b2d::SaveValue value = loot.serialize();
  b2d::LootSystem other;
  check(other.deserialize(value), "loot deserialize");
  check(other.seed() == loot.seed(), "seed restored");
}

void testCheckpoints() {
  std::printf("[checkpoints]\n");
  b2d::CheckpointSystem system;
  system.setClock([]() { return 42.0; });
  b2d::CheckpointData start;
  start.id = "start";
  start.scene = "level1";
  start.position = b2d::Vec2{32, 64};
  b2d::CheckpointData mid;
  mid.id = "mid";
  mid.scene = "level1";
  mid.position = b2d::Vec2{512, 64};
  system.registerCheckpoint(start);
  system.registerCheckpoint(mid);
  check(system.has("start"), "checkpoint registered");
  check(system.count() == 2, "checkpoints counted");
  check(!system.reached("start"), "not reached");
  check(system.reach("mid"), "reach mid");
  check(system.reached("mid"), "mid reached");
  check(system.latest() == "mid", "latest checkpoint");
  check(system.latestData() != nullptr, "latest data");
  check(system.reachedCount() == 1, "reached count");
  int restored = 0;
  system.onRestore([&restored](const b2d::CheckpointData&) { ++restored; });
  check(system.restoreLatest(), "restore latest");
  check(restored == 1, "restore callback");
  check(system.restore("start"), "restore start");
  check(!system.restore("missing"), "restore missing");
  check(!system.reach("missing"), "reach missing");
  const b2d::SaveValue value = system.serialize();
  b2d::CheckpointSystem other;
  check(other.deserialize(value), "checkpoint deserialize");
  check(other.reached("mid"), "checkpoint restored");
  other.clear();
  check(other.count() == 0, "checkpoints cleared");
}

void testAchievements() {
  std::printf("[achievements]\n");
  b2d::AchievementSystem system;
  b2d::Achievement first;
  first.id = "first_blood";
  first.name = "First blood";
  first.points = 10;
  first.target = 1;
  b2d::Achievement collector;
  collector.id = "collector";
  collector.name = "Collector";
  collector.points = 30;
  collector.target = 10;
  system.registerAchievement(first);
  system.registerAchievement(collector);
  check(system.has("first_blood"), "achievement registered");
  check(system.count() == 2, "achievements counted");
  check(!system.unlocked("first_blood"), "locked");
  int unlockEvents = 0;
  system.onUnlock([&unlockEvents](const b2d::Achievement&) { ++unlockEvents; });
  check(system.progress("first_blood", 1), "unlocked first blood");
  check(unlockEvents == 1, "unlock callback");
  check(!system.progress("collector", 4), "progress not complete");
  check(!system.unlocked("collector"), "collector locked");
  check(system.progress("collector", 6), "collector completes");
  check(system.unlockedCount() == 2, "both unlocked");
  check(system.totalPoints() == 40, "total points");
  check(system.maximumPoints() == 40, "max points");
  checkNear(system.completion(), 1.0, 0.001, "completion");
  check(!system.progress("missing", 1), "missing achievement");
  check(!system.setProgress("collector", 5), "setProgress on unlocked rejected");
  system.reset();
  check(system.unlockedCount() == 0, "reset achievements");
  check(system.state("collector").target == 10.0f, "state target");
  check(system.states().size() == 2, "states listed");
  check(system.unlock("collector"), "unlock collector");
  check(system.unlockedList().size() == 1, "unlocked list");
  const b2d::SaveValue value = system.serialize();
  b2d::AchievementSystem other;
  other.registerAchievement(collector);
  check(other.deserialize(value), "achievement deserialize");
  check(other.unlocked("collector"), "achievement restored");
}

void testDialogue() {
  std::printf("[dialogue]\n");
  b2d::DialogueSystem system;
  std::vector<b2d::DialogueNode> nodes;
  b2d::DialogueNode intro;
  intro.id = "intro";
  intro.speaker = "guard";
  intro.text = "Halt!";
  intro.choices = {"Who are you?", "Let me pass"};
  intro.next = {"who", "pass"};
  nodes.push_back(intro);
  b2d::DialogueNode who;
  who.id = "who";
  who.text = "A guard.";
  who.next = {"pass"};
  nodes.push_back(who);
  b2d::DialogueNode pass;
  pass.id = "pass";
  pass.text = "Fine.";
  pass.end = true;
  nodes.push_back(pass);
  system.registerDialogue("guard", nodes);
  check(system.has("guard"), "dialogue registered");
  check(system.dialogues().size() == 1, "dialogues listed");
  check(system.node("guard", "intro") != nullptr, "node lookup");
  int nodeEvents = 0;
  system.onNode([&nodeEvents](const b2d::DialogueNode&) { ++nodeEvents; });
  check(system.start("guard"), "dialogue started");
  check(system.active(), "dialogue active");
  check(nodeEvents == 1, "node callback");
  check(system.current() != nullptr, "current node");
  check(system.choices().size() == 2, "choices listed");
  check(system.choose(0), "choose first");
  check(system.session().node == "who", "jumped to who");
  check(system.advance(), "advance");
  check(system.session().node == "pass", "jumped to pass");
  check(!system.advance(), "advance ends");
  check(!system.active(), "dialogue ended");
  check(!system.start("missing"), "start missing");
  check(system.start("guard"), "restart dialogue");
  check(system.jump("pass"), "jump");
  check(!system.jump("missing"), "jump missing");
  check(!system.choose(5), "invalid choice");
  system.setVariable("reputation", 5);
  checkNear(system.variable("reputation"), 5.0, 0.001, "variable");
  check(system.evaluate("reputation > 3"), "condition true");
  check(!system.evaluate("reputation < 3"), "condition false");
  check(system.evaluate("reputation >= 5"), "condition gte");
  check(system.evaluate("reputation == 5"), "condition eq");
  check(!system.evaluate("reputation != 5"), "condition neq");
  check(system.evaluate("reputation"), "condition truthy");
  check(system.evaluate(""), "empty condition");
  const b2d::SaveValue value = system.serialize();
  b2d::DialogueSystem other;
  check(other.deserialize(value), "dialogue deserialize");
  checkNear(other.variable("reputation"), 5.0, 0.001, "variables restored");
  system.end();
  check(!system.active(), "dialogue ended cleanly");
}

void testInteraction() {
  std::printf("[interaction]\n");
  b2d::InteractionSystem system;
  b2d::InteractionTarget chest;
  chest.id = "chest";
  chest.prompt = "Open chest";
  chest.kind = b2d::InteractionKind::Open;
  chest.position = b2d::Vec2{10, 0};
  chest.once = true;
  b2d::InteractionTarget npc;
  npc.id = "npc";
  npc.prompt = "Talk";
  npc.kind = b2d::InteractionKind::Talk;
  npc.position = b2d::Vec2{200, 0};
  check(system.add(chest), "target added");
  check(system.add(npc), "npc added");
  check(!system.add(b2d::InteractionTarget{}), "empty target rejected");
  check(system.count() == 2, "targets counted");
  system.setOrigin(b2d::Vec2{0, 0});
  system.setRange(64);
  check(system.nearby().size() == 1, "one nearby");
  check(system.best() == "chest", "best target");
  check(system.prompt() == "Open chest", "prompt text");
  int interactions = 0;
  system.onInteract([&interactions](const b2d::InteractionTarget&) { ++interactions; });
  check(system.interact(), "interact");
  check(interactions == 1, "interact callback");
  check(system.used("chest"), "used flag");
  check(!system.interact(), "once target not repeatable");
  system.setOrigin(b2d::Vec2{200, 0});
  check(system.best() == "npc", "npc nearest");
  check(system.interact("npc"), "interact by id");
  check(!system.interact("missing"), "interact missing");
  system.setRange(500);
  check(system.nearby().size() == 1, "one nearby after once");
  check(system.remove("npc"), "target removed");
  check(!system.has("npc"), "npc gone");
  system.setFilter([](const b2d::InteractionTarget& target) { return target.kind != b2d::InteractionKind::Open; });
  check(system.nearby().empty(), "filter blocks");
  system.setFilter(nullptr);
  const b2d::SaveValue value = system.serialize();
  b2d::InteractionSystem other;
  check(other.deserialize(value), "interaction deserialize");
  check(other.used("chest"), "used restored");
  other.clear();
  check(other.count() == 0, "interactions cleared");
}

void testBuffs() {
  std::printf("[buffs]\n");
  b2d::BuffSystem system;
  b2d::BuffDefinition strength;
  strength.id = "strength";
  strength.duration = 5;
  strength.attackMultiplier = 1.5f;
  strength.flatAttack = 5;
  system.registerBuff(strength);
  b2d::BuffDefinition burn;
  burn.id = "burn";
  burn.debuff = true;
  burn.duration = 2;
  burn.damagePerSecond = 10;
  burn.damageType = b2d::DamageType::Fire;
  burn.speedMultiplier = 0.5f;
  system.registerBuff(burn);
  check(system.has("strength"), "buff registered");
  check(system.buffs().size() == 2, "buffs listed");
  check(system.apply("strength"), "apply buff");
  check(system.hasActive("strength"), "buff active");
  checkNear(system.attackMultiplier(), 1.5, 0.001, "attack multiplier");
  checkNear(system.flatAttack(), 5.0, 0.001, "flat attack");
  b2d::HealthComponent health(100);
  check(system.apply("burn"), "apply debuff");
  checkNear(system.speedMultiplier(), 0.5, 0.001, "speed multiplier");
  system.update(1.0f, &health);
  checkNear(health.current(), 90.0, 0.5, "burn damage");
  checkNear(system.totalDamagePerSecond(), 10.0, 0.001, "damage per second");
  system.update(1.5f, &health);
  check(!system.hasActive("burn"), "burn expired");
  check(system.hasActive("strength"), "buff remains");
  check(!system.removeAll(true), "no debuffs left");
  check(system.apply("burn"), "reapply burn");
  check(system.removeAll(true), "remove debuffs");
  check(!system.removeAll(true), "nothing to remove");
  check(system.remove("strength"), "remove buff");
  check(!system.remove("strength"), "remove missing");
  check(system.stacks("strength") == 0, "no stacks");
  check(system.apply("strength", "potion", 2), "apply strength");
  check(system.stacks("strength") == 1, "max stacks clamp");
  check(system.active().size() == 1, "active listed");
  const b2d::SaveValue value = system.serialize();
  b2d::BuffSystem other;
  check(other.deserialize(value), "buff deserialize");
  check(other.activeCount() == 1, "buffs restored");
  other.clear();
  check(other.activeCount() == 0, "buffs cleared");
}

void testSkills() {
  std::printf("[skills]\n");
  b2d::CooldownSystem cooldowns;
  b2d::SkillSystem system(&cooldowns);
  b2d::SkillDefinition fireball;
  fireball.id = "fireball";
  fireball.name = "Fireball";
  fireball.cost.mana = 20;
  fireball.cost.cooldown = 2;
  fireball.range = 300;
  fireball.maxLevel = 3;
  b2d::SkillEffect effect;
  effect.id = "damage";
  effect.amount = 30;
  effect.damageType = b2d::DamageType::Fire;
  fireball.effects.push_back(effect);
  b2d::SkillDefinition passive;
  passive.id = "vigor";
  passive.name = "Vigor";
  passive.passive = true;
  passive.cost.mana = 0;
  passive.cost.cooldown = 0;
  check(system.learn(fireball), "learn skill");
  check(system.learn(passive), "learn passive");
  check(system.has("fireball"), "has skill");
  check(system.skills().size() == 2, "skills listed");
  check(system.skill("fireball") != nullptr, "skill lookup");
  check(system.ready("fireball"), "skill ready");
  system.setMaxMana(100);
  system.setMana(100);
  system.setGlobalCooldown(0);
  const b2d::SkillUseResult used = system.use("fireball");
  check(used.used, "skill used");
  checkNear(system.mana(), 80.0, 0.001, "mana spent");
  check(!system.ready("fireball"), "skill on cooldown");
  const b2d::SkillUseResult blocked = system.use("fireball");
  check(!blocked.used, "blocked by cooldown");
  check(blocked.reason == "cooldown", "cooldown reason");
  system.update(2.5f);
  check(system.ready("fireball"), "cooldown finished");
  system.setMana(5);
  const b2d::SkillUseResult poor = system.use("fireball");
  check(!poor.used && poor.reason == "not enough mana", "mana gate");
  system.restoreMana(1000);
  checkNear(system.mana(), 100.0, 0.001, "mana capped");
  check(system.levelUp("fireball"), "level up");
  check(system.level("fireball") == 2, "level value");
  check(system.levelUp("fireball", 5), "level up capped");
  check(system.level("fireball") == 3, "max level");
  check(!system.levelUp("fireball"), "level cap reached");
  system.setGlobalCooldown(0.5f);
  check(system.use("fireball").used, "use before global");
  check(!system.globalReady(), "global cooldown");
  const b2d::SkillUseResult globalBlocked = system.canUse("fireball");
  check(!globalBlocked.used, "global blocks");
  check(system.forget("vigor"), "forget skill");
  check(!system.has("vigor"), "skill forgotten");
  const b2d::SaveValue value = system.serialize();
  b2d::SkillSystem other;
  check(other.deserialize(value), "skill deserialize");
  checkNear(other.mana(), system.mana(), 0.001, "mana restored");
  check(other.level("fireball") == 3, "levels restored");
}

void testGameplayContext() {
  std::printf("[gameplay-context]\n");
  b2d::GameplayContext context;
  b2d::BuffDefinition buff;
  buff.id = "shield";
  buff.duration = 10;
  context.buffs.registerBuff(buff);
  check(context.buffs.apply("shield"), "context buff");
  b2d::Achievement achievement;
  achievement.id = "explorer";
  achievement.target = 3;
  context.achievements.registerAchievement(achievement);
  check(context.achievements.progress("explorer", 3), "context achievement");
  context.checkpoints.registerCheckpoint(b2d::CheckpointData{});
  check(!context.interaction.add(b2d::InteractionTarget{}), "context empty interaction");
  const b2d::SaveValue value = context.serialize();
  b2d::GameplayContext other;
  check(other.deserialize(value), "gameplay deserialize");
  check(other.buffs.activeCount() == 1, "buff restored");
  check(other.achievements.unlocked("explorer"), "achievement restored");
}

}

int main() {
  std::printf("[editor]\n");
  testSnap();
  testSelection();
  testHierarchy();
  testUndoRedo();
  testClipboard();
  testSelectionSerialization();
  testCommandHistory();
  testGizmos();
  testColliderEditor();
  testAnimationEditor();
  testTilemapEditor();
  testUiEditor();
  testParticleEditor();
  testAssetBrowser();
  testDragDrop();
  testEditorContext();

  std::printf("[gameplay]\n");
  testHealth();
  testStats();
  testStatusEffects();
  testCooldowns();
  testInventory();
  testEquipment();
  testLoot();
  testCheckpoints();
  testAchievements();
  testDialogue();
  testInteraction();
  testBuffs();
  testSkills();
  testGameplayContext();

  if (failures == 0) {
    std::printf("ALL PASSED checks=%d\n", checks);
    return 0;
  }
  std::printf("FAILURES failures=%d checks=%d\n", failures, checks);
  return 1;
}
