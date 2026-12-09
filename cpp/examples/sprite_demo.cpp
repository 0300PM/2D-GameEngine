#include "b2d/assets/asset_pipeline.hpp"
#include "b2d/math/color.hpp"
#include "b2d/render/render_types.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/render/sprite_renderer.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

b2d::ImageData buildAtlas(int cellWidth, int cellHeight, int columns, int rows) {
  b2d::ImageData image;
  image.width = cellWidth * columns;
  image.height = cellHeight * rows;
  image.channels = 4;
  image.pixels.resize(static_cast<std::size_t>(image.width) * static_cast<std::size_t>(image.height));
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < columns; ++column) {
      const b2d::Color color = b2d::Color::fromHsl(static_cast<b2d::Scalar>(column) / static_cast<b2d::Scalar>(columns),
                                                   b2d::Scalar{0.7f}, static_cast<b2d::Scalar>(0.35f + 0.15f * static_cast<float>(row)));
      const std::uint32_t packed = b2d::Color::packRgba(color);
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

}

int main() {
  const b2d::ImageData atlas = buildAtlas(32, 32, 4, 2);
  b2d::SpriteSheetLibrary library;
  (void)library.addSheet("hero", b2d::SpriteSheetLibrary::fromGrid("hero", 32, 32, 4, 2));
  (void)library.addAnimation("hero", b2d::SpriteSheetLibrary::fromRows("run", 1, 4, b2d::Scalar{0.1f}));

  b2d::SpriteAnimator animator;
  animator.setLibrary(&library);
  animator.setSheet("hero");
  animator.play("run");

  b2d::LayerStack layers = b2d::LayerStack::createDefault();
  (void)layers.setTint("entities", b2d::Color::rgba(0x38bdf8, b2d::Scalar{0.6f}));

  b2d::Camera2D camera(b2d::Vec2{640, 360});
  camera.setZoom(b2d::Scalar{1.5f});
  camera.setPosition(b2d::Vec2{320, 180});

  b2d::CameraController controller;
  controller.setCamera(&camera);
  controller.setBounds(b2d::Aabb::fromMinMax(b2d::Vec2{0, 0}, b2d::Vec2{1280, 720}));
  controller.snapTo(b2d::Vec2{400, 220});
  controller.shake().start(b2d::Scalar{3}, b2d::Scalar{0.4f});

  b2d::SceneGraph2D scene;
  const int root = scene.createNode("root");
  const int hero = scene.createNode("hero");
  (void)scene.attach(hero, root);
  b2d::SceneGraph2D::Node* heroNode = scene.node(hero);
  if (heroNode != nullptr) {
    heroNode->textureId = "hero";
    heroNode->useSource = true;
    heroNode->source = animator.sourceRect();
    heroNode->transform.position = b2d::Vec2{120, 90};
    heroNode->transform.rotation = b2d::Scalar{0.15f};
    heroNode->transform.scale = b2d::Vec2{2, 2};
    heroNode->layer = layers.layerFor("entities");
    heroNode->effects = b2d::VisualEffects::glow(b2d::Color::cyan(), b2d::Scalar{8}, b2d::Scalar{0.5f});
  }

  b2d::ShaderLibrary shaders;
  (void)shaders.add(b2d::ShaderLibrary::glowProgram());
  (void)shaders.add(b2d::ShaderLibrary::blurProgram());

  b2d::DrawList list;
  scene.submit(list);

  std::printf("atlas=%dx%d frames=%d animation=%s frame=%d source=%.0fx%.0f\n", atlas.width, atlas.height,
              library.sheet("hero") != nullptr ? library.sheet("hero")->frameCount() : 0, animator.current().c_str(), animator.frameIndex(),
              static_cast<double>(animator.sourceRect().width), static_cast<double>(animator.sourceRect().height));
  std::printf("layers=%zu entities=%d shaders=%zu\n", layers.size(), layers.layerFor("entities"), shaders.size());
  std::printf("camera zoom=%.2f position=%.1f,%.1f\n", static_cast<double>(controller.zoom()), static_cast<double>(controller.position().x),
              static_cast<double>(controller.position().y));
  std::printf("drawCommands=%zu first=%.0fx%.0f rotation=%.2f glow=%.1f\n", list.size(),
              list.empty() ? 0.0 : static_cast<double>(list.commands().front().sprite.destination.width),
              list.empty() ? 0.0 : static_cast<double>(list.commands().front().sprite.destination.height),
              list.empty() ? 0.0 : static_cast<double>(list.commands().front().transform.rotation),
              list.empty() ? 0.0 : static_cast<double>(list.commands().front().tint.a));
  return 0;
}
