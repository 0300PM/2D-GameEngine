#include "b2d/assets/asset_pipeline.hpp"
#include "b2d/math/color.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/render/software_renderer.hpp"
#include "b2d/render/sprite_renderer.hpp"
#include "b2d/render/render_types.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

b2d::ImageData makeSheet(int cellWidth, int cellHeight, int columns, int rows) {
  b2d::ImageData image;
  image.width = cellWidth * columns;
  image.height = cellHeight * rows;
  image.channels = 4;
  image.pixels.resize(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height));
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < columns; ++column) {
      const std::uint8_t red = static_cast<std::uint8_t>(32 + column * 48);
      const std::uint8_t green = static_cast<std::uint8_t>(64 + row * 64);
      const std::uint32_t packed = b2d::Color::packRgba(b2d::Color::fromBytes(red, green, 128, row == 0 ? 255 : 128));
      for (int y = 0; y < cellHeight; ++y) {
        for (int x = 0; x < cellWidth; ++x) {
          const int targetX = column * cellWidth + x;
          const int targetY = row * cellHeight + y;
          image.pixels[static_cast<std::size_t>(targetY) * static_cast<std::size_t>(image.width) + static_cast<std::size_t>(targetX)] = packed;
        }
      }
    }
  }
  return image;
}

void testImageCodecs() {
  const b2d::ImageData source = b2d::ImageCodec::solid(8, 4, b2d::Color::fromBytes(10, 20, 30, 200));
  expect(source.valid(), "solid image valid");
  expect(source.width == 8 && source.height == 4, "solid image size");
  expect(source.pixels.size() == 32, "solid image pixels");
  const b2d::Color pixel = b2d::Color::unpackRgba(source.pixels.front());
  expect(std::fabs(pixel.a - b2d::Scalar{200} / b2d::Scalar{255}) < b2d::Scalar{0.01f}, "alpha channel preserved");

  const b2d::ImageData checker = b2d::ImageCodec::checkerboard(16, 16, 4, b2d::Color::white(), b2d::Color::black());
  expect(checker.valid(), "checkerboard valid");
  expect(checker.pixels.front() != checker.pixels[4], "checkerboard alternates");
}

void testSpriteSheet() {
  b2d::SpriteSheet sheet = b2d::SpriteSheetLibrary::fromGrid("hero", 32, 32, 4, 2);
  expect(sheet.frameCount() == 8, "sprite sheet frame count");
  const b2d::SpriteSheetCell first = sheet.cell(0);
  expect(first.x == 0 && first.y == 0 && first.width == 32, "first cell origin");
  const b2d::SpriteSheetCell fifth = sheet.cell(4);
  expect(fifth.column == 0 && fifth.row == 1, "wrapped cell row");
  expect(fifth.y == 32, "wrapped cell offset");
  const b2d::Rect rect = sheet.frameRect(5);
  expect(rect.x == 32 && rect.y == 32, "frame rect position");

  b2d::SpriteSheet spaced = b2d::SpriteSheetLibrary::fromGrid("atlas", 16, 16, 3, 3);
  spaced.margin = 2;
  spaced.spacing = 4;
  spaced.offsetX = 8;
  const b2d::SpriteSheetCell offset = spaced.cell(2, 1);
  expect(offset.x == 8 + 2 + 2 * 20, "cell with spacing and offset");
  expect(offset.y == 2 + 20, "cell row with spacing");
}

void testAnimations() {
  b2d::SpriteSheetLibrary library = b2d::SpriteSheetLibrary::createDefault();
  expect(library.sheetCount() == 2, "default library sheets");
  expect(library.hasSheet("hero"), "default library hero");
  const b2d::SpriteSheet* hero = library.sheet("hero");
  expect(hero != nullptr && hero->textureId == "hero", "sheet texture id");

  const b2d::SpriteAnimation* run = library.animation("hero", "run");
  expect(run != nullptr, "run animation exists");
  expect(run != nullptr && run->frames.size() == 4, "run animation frames");
  expect(run != nullptr && std::fabs(static_cast<float>(run->duration()) - 0.4f) < 0.001f, "run animation duration");

  b2d::SpriteAnimator animator;
  animator.setLibrary(&library);
  animator.setSheet("hero");
  animator.play("run");
  expect(animator.playing(), "animator playing");
  expect(animator.frameIndex() == 4, "animator first frame");
  animator.update(b2d::Scalar{0.1f});
  expect(animator.frameIndex() == 5, "animator advances");
  animator.update(b2d::Scalar{0.1f});
  animator.update(b2d::Scalar{0.1f});
  expect(animator.frameIndex() == 7, "animator third frame");
  animator.update(b2d::Scalar{0.1f});
  expect(animator.frameIndex() == 4, "animator loops");

  animator.play("idle");
  animator.update(b2d::Scalar{0.4f});
  expect(animator.frameIndex() == 1, "idle second frame");
  animator.pause();
  animator.update(b2d::Scalar{1.0f});
  expect(animator.frameIndex() == 1, "paused animator holds frame");
  animator.resume();
  animator.update(b2d::Scalar{0.4f});
  expect(animator.frameIndex() == 0, "resumed animator loops");

  b2d::SpriteAnimation once = b2d::SpriteSheetLibrary::sequence("once", 0, 2, b2d::Scalar{0.1f});
  once.loop = false;
  expect(library.addAnimation("hero", once), "non looping animation added");
  animator.play("once");
  animator.update(b2d::Scalar{1.0f});
  expect(animator.finished(), "non looping animation finishes");
  expect(!animator.playing(), "finished animation stops");

  b2d::SpriteAnimation ping = b2d::SpriteSheetLibrary::sequence("ping", 0, 2, b2d::Scalar{0.1f});
  ping.yoyo = true;
  expect(library.addAnimation("hero", ping), "yoyo animation added");
  animator.play("ping");
  animator.update(b2d::Scalar{0.3f});
  expect(animator.frameIndex() == 2, "yoyo reaches last frame");
  animator.update(b2d::Scalar{0.1f});
  expect(animator.frameIndex() == 1, "yoyo reverses");

  const b2d::Rect source = animator.sourceRect();
  expect(source.width > b2d::Scalar{0}, "source rect from animator");
}

void testLayers() {
  b2d::LayerStack stack = b2d::LayerStack::createDefault();
  expect(stack.size() == 6, "default layer count");
  expect(stack.orderOf("ui") == 100, "layer order ui");
  expect(stack.layerFor("entities") == 10, "layer lookup by name");
  expect(stack.nameFor(20) == "foreground", "layer name by order");
  expect(stack.setVisible("effects", false), "layer visibility set");
  expect(!stack.visible(30), "hidden layer reports invisible");
  expect(std::fabs(static_cast<float>(stack.opacityFor(30))) < 0.001f, "hidden layer has zero opacity");
  expect(stack.setOpacity("world", b2d::Scalar{0.5f}), "layer opacity set");
  expect(std::fabs(static_cast<float>(stack.opacityFor(0)) - 0.5f) < 0.001f, "layer opacity value");
  expect(stack.setTint("world", b2d::Color::red()), "layer tint set");
  expect(stack.tintFor(0).r > b2d::Scalar{0.9f}, "layer tint value");
  expect(stack.setBlend("ui", b2d::BlendMode::Additive), "layer blend set");
  expect(stack.blendFor(100) == b2d::BlendMode::Additive, "layer blend value");

  const int count = stack.add("overlay", 50);
  expect(count == 50, "layer add returns order");
  expect(stack.size() == 7, "layer added");
  const std::vector<b2d::RenderLayer> layers = stack.layers();
  expect(layers.size() == 7 && layers.back().name == "ui", "layers sorted by order");
  expect(stack.remove("overlay"), "layer removed");
  expect(!stack.has("overlay"), "removed layer gone");
}

void testCamera() {
  b2d::Camera2D camera(b2d::Vec2{800, 600});
  camera.setPosition(b2d::Vec2{100, 50});
  camera.setZoom(b2d::Scalar{2});
  expect(std::fabs(static_cast<float>(camera.zoom()) - 2.0f) < 0.001f, "camera zoom set");
  camera.move(b2d::Vec2{20, 10});
  expect(std::fabs(static_cast<float>(camera.position().x) - 120.0f) < 0.001f, "camera pans");

  const b2d::Vec2 screen = camera.worldToScreen(b2d::Vec2{120, 60});
  const b2d::Vec2 back = camera.screenToWorld(screen);
  expect(std::fabs(static_cast<float>(back.x) - 120.0f) < 0.01f, "camera round trip x");
  expect(std::fabs(static_cast<float>(back.y) - 60.0f) < 0.01f, "camera round trip y");

  const b2d::Aabb view = camera.visibleBounds();
  expect(view.width() > b2d::Scalar{0} && view.height() > b2d::Scalar{0}, "camera visible bounds");

  b2d::Camera2D bounded(b2d::Vec2{400, 300});
  b2d::CameraController boundedController;
  boundedController.setCamera(&bounded);
  boundedController.setBounds(b2d::Aabb::fromMinMax(b2d::Vec2{0, 0}, b2d::Vec2{1000, 1000}));
  boundedController.snapTo(b2d::Vec2{-500, -500});
  expect(bounded.position().x >= b2d::Scalar{199}, "camera clamped to bounds");

  b2d::CameraController controller;
  controller.setCamera(&camera);
  controller.setBounds(b2d::Aabb::fromMinMax(b2d::Vec2{0, 0}, b2d::Vec2{2000, 2000}));
  controller.setZoomLimits(b2d::Scalar{0.5f}, b2d::Scalar{4});
  controller.setZoom(b2d::Scalar{10});
  expect(std::fabs(static_cast<float>(controller.zoom()) - 4.0f) < 0.001f, "zoom limit clamps high");
  controller.setZoom(b2d::Scalar{0.1f});
  expect(std::fabs(static_cast<float>(controller.zoom()) - 0.5f) < 0.001f, "zoom limit clamps low");
  controller.setZoom(b2d::Scalar{1});
  controller.follow(b2d::Vec2{400, 400}, b2d::Scalar{0.5f});
  expect(controller.position().x > b2d::Scalar{100}, "follow moves camera toward target");
  controller.snapTo(b2d::Vec2{600, 600});
  expect(std::fabs(static_cast<float>(controller.position().x) - 600.0f) < 0.01f, "snap to target");

  b2d::CameraShake shake;
  shake.start(b2d::Scalar{8}, b2d::Scalar{1});
  expect(shake.active(), "shake active");
  shake.update(b2d::Scalar{0.25f});
  expect(shake.offset().length() > b2d::Scalar{0}, "shake offsets camera");
  shake.update(b2d::Scalar{2});
  expect(!shake.active(), "shake expires");
}

void testEffectsAndShaders() {
  const b2d::VisualEffects glow = b2d::VisualEffects::glow(b2d::Color::cyan(), b2d::Scalar{12}, b2d::Scalar{0.8f});
  expect(!glow.empty(), "glow effect not empty");
  expect(std::fabs(static_cast<float>(glow.glowRadius) - 12.0f) < 0.001f, "glow radius");
  const b2d::VisualEffects blur = b2d::VisualEffects::blur(b2d::Scalar{4});
  expect(blur.blurRadius > b2d::Scalar{3}, "blur radius");
  const b2d::VisualEffects tint = b2d::VisualEffects::tinted(b2d::Color::red(), b2d::Scalar{1});
  const b2d::Color tinted = tint.applyTint(b2d::Color::white());
  expect(tinted.r > b2d::Scalar{0.9f} && tinted.g < b2d::Scalar{0.1f}, "tint applied");
  const b2d::VisualEffects opaque;
  expect(opaque.empty(), "default effects empty");
  expect(b2d::VisualEffects::blur(b2d::Scalar{2}).applyTint(b2d::Color::white()).a > b2d::Scalar{0.9f}, "effects keep alpha");

  b2d::ShaderLibrary library;
  expect(library.add(b2d::ShaderLibrary::glowProgram()), "glow shader added");
  expect(library.add(b2d::ShaderLibrary::blurProgram()), "blur shader added");
  expect(library.add(b2d::ShaderLibrary::tintProgram()), "tint shader added");
  expect(library.size() == 3, "shader count");
  const b2d::ShaderProgram* glowShader = library.find("glow");
  expect(glowShader != nullptr, "glow shader found");
  expect(glowShader != nullptr && glowShader->blend == b2d::BlendMode::Additive, "glow shader additive");
  expect(glowShader != nullptr && glowShader->uniform("radius") != nullptr, "glow shader uniform");
  expect(library.names().size() == 3 && library.names().front() == "blur", "shader names sorted");
  expect(library.remove("blur"), "shader removed");
  expect(!library.has("blur"), "removed shader gone");
}

void testSceneGraph() {
  b2d::SceneGraph2D graph;
  const int root = graph.createNode("root");
  const int player = graph.createNode("player");
  const int weapon = graph.createNode("weapon");
  expect(graph.size() == 3, "graph node count");
  expect(graph.root() == root, "graph root");
  expect(graph.attach(player, root), "attach player");
  expect(graph.attach(weapon, player), "attach weapon");
  expect(!graph.attach(root, weapon), "cycle rejected");

  b2d::SceneGraph2D::Node* node = graph.node(player);
  expect(node != nullptr, "graph node lookup");
  if (node != nullptr) {
    node->transform.position = b2d::Vec2{100, 50};
    node->textureId = "hero";
    node->useSource = true;
    node->source = b2d::Rect{0, 0, 32, 32};
  }
  b2d::SceneGraph2D::Node* child = graph.node(weapon);
  if (child != nullptr) {
    child->transform.position = b2d::Vec2{16, 0};
    child->textureId = "sword";
  }
  const b2d::Transform world = graph.worldTransform(weapon);
  expect(std::fabs(static_cast<float>(world.position.x) - 116.0f) < 0.01f, "world transform accumulates");

  graph.setZIndex(player, b2d::Scalar{5});
  graph.setZIndex(weapon, b2d::Scalar{-1});
  const std::vector<int> order = graph.sortedDrawOrder();
  expect(order.size() == 3 && order.front() == weapon, "z index sorting");
  graph.setLayer(weapon, 3);
  graph.setZIndex(weapon, b2d::Scalar{0});
  const std::vector<int> layered = graph.sortedDrawOrder();
  expect(!layered.empty() && layered.back() == weapon, "layer overrides z index");

  b2d::DrawList list;
  graph.submit(list);
  expect(list.size() == 2, "scene graph submits sprites");
  bool found = false;
  for (const b2d::DrawCommand& command : list.commands()) {
    if (command.name == "player") found = command.sprite.destination.width > b2d::Scalar{31};
  }
  expect(found, "sprite destination from source size");

  expect(graph.visibleInHierarchy(weapon), "hierarchy visible");
  if (node != nullptr) node->visible = false;
  expect(!graph.visibleInHierarchy(weapon), "hidden parent hides child");
  if (node != nullptr) node->visible = true;

  expect(graph.removeNode(weapon), "remove node");
  expect(!graph.has(weapon), "removed node gone");
  expect(!graph.removeNode(root), "root cannot be removed");
}

void testSoftwareRendering() {
  b2d::SoftwareRenderer renderer(160, 120);
  const b2d::ImageData sheet = makeSheet(16, 16, 4, 2);
  renderer.loadTexture("hero", sheet.pixels.data(), sheet.width, sheet.height);

  b2d::Camera2D camera(b2d::Vec2{160, 120});
  b2d::RenderTarget target;
  target.width = 160;
  target.height = 120;
  b2d::Camera cameraView;
  cameraView.setViewportSize(b2d::Vec2{160, 120});
  renderer.beginFrame(cameraView, target);
  renderer.clear(b2d::Color::black());

  b2d::DrawList list;
  b2d::DrawCommand& command = list.begin(b2d::DrawCommandType::Sprite);
  command.sprite.textureId = "hero";
  command.sprite.destination = b2d::Rect{10, 10, 32, 32};
  command.sprite.useSource = true;
  command.sprite.source = b2d::Rect{0, 0, 16, 16};
  command.alpha = b2d::Scalar{0.5f};
  for (const b2d::DrawCommand& item : list.commands()) renderer.submit(item);
  renderer.endFrame();
  expect(renderer.pixel(20, 20) != 0u, "sprite rendered to framebuffer");
  expect(renderer.checksum() != 0u, "framebuffer checksum");
  expect(renderer.supports("software"), "software renderer reports capability");

  b2d::Camera zoomView;
  zoomView.setViewportSize(b2d::Vec2{160, 120});
  zoomView.setZoom(b2d::Scalar{2});
  zoomView.setPosition(b2d::Vec2{20, 20});
  renderer.beginFrame(zoomView, target);
  renderer.clear(b2d::Color::black());
  for (const b2d::DrawCommand& item : list.commands()) renderer.submit(item);
  renderer.endFrame();
  expect(renderer.pixel(0, 0) != 0u, "camera zoom scales sprites");
}

}

int main() {
  testImageCodecs();
  testSpriteSheet();
  testAnimations();
  testLayers();
  testCamera();
  testEffectsAndShaders();
  testSceneGraph();
  testSoftwareRendering();
  if (failures == 0) {
    std::printf("sprite rendering tests passed\n");
    return 0;
  }
  std::printf("%d sprite rendering tests failed\n", failures);
  return 1;
}
