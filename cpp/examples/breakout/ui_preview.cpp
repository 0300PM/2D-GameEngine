#include "b2d/core/engine.hpp"
#include "b2d/frontend/ui_tree.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

int main(int argc, char** argv) {
  const std::string uiPath = argc > 1 ? argv[1] : "cpp/examples/breakout/ui/breakout.ui.html";
  const int frames = argc > 2 ? std::atoi(argv[2]) : 60;

  b2d::EngineConfig config;
  config.title = "B2D UI Preview";
  config.width = 1024;
  config.height = 720;
  config.clearColor = b2d::Color::rgb(0x0b1016);

  b2d::Engine engine(config);
  engine.initialize();

  b2d::FrontendRuntime runtime;
  if (!runtime.loadFile(uiPath)) {
    std::printf("cannot load ui: %s\n", uiPath.c_str());
    return 1;
  }
  runtime.setViewport(b2d::Vec2{1024, 720});
  runtime.captureBase();

  int clicks = 0;
  runtime.addClickListener("#play", [&clicks] { ++clicks; });

  engine.setUiHandler([&runtime](b2d::DrawList& list, const b2d::InputManager& input, b2d::Scalar deltaTime) {
    runtime.update(input, deltaTime);
    runtime.render(list);
  });

  b2d::LayoutNode* play = runtime.find("#play");
  for (int frame = 0; frame < frames; ++frame) {
    if (play != nullptr && frame == 20) {
      const b2d::Vec2 center = play->frame.center();
      engine.input().injectPointerDown(b2d::MouseButton::Left, center.x, center.y);
    }
    if (play != nullptr && frame == 24) {
      const b2d::Vec2 center = play->frame.center();
      engine.input().injectPointerUp(b2d::MouseButton::Left, center.x, center.y);
    }
    engine.frame(1.0 / 60.0);
  }

  std::printf("nodes=%zu rendered=%zu clicks=%d drawCalls=%zu diagnostics=%zu\n", runtime.nodeCount(),
              runtime.renderer().renderedNodes(), clicks, engine.renderer()->stats().drawCalls, runtime.diagnostics().parse.size());
  return 0;
}
