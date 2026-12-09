#include "b2d/core/engine.hpp"

#include "breakout.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

const char* uiPathFromArguments(int argc, char** argv) {
  for (int index = 1; index < argc; ++index) {
    const std::string argument = argv[index];
    const std::string prefix = "--ui=";
    if (argument.rfind(prefix, 0) == 0) return argv[index] + prefix.size();
  }
  return nullptr;
}

int headlessFrames(int argc, char** argv) {
  for (int index = 1; index < argc; ++index) {
    const std::string argument = argv[index];
    const std::string prefix = "--frames=";
    if (argument.rfind(prefix, 0) == 0) return std::atoi(argv[index] + prefix.size());
  }
  return 0;
}

}

int main(int argc, char** argv) {
  b2d::EngineConfig config;
  config.title = "B2D Breakout";
  config.width = 1024;
  config.height = 720;
  config.clearColor = b2d::Color::rgb(0x0b1016);
  config.gravity = b2d::Vec2{0, 0};

  b2d::Engine engine(config);
  engine.initialize();
  engine.log().info("breakout example started");

  const char* uiPath = uiPathFromArguments(argc, argv);
  b2d::BreakoutGame game(engine, uiPath == nullptr ? std::string{} : std::string{uiPath});
  game.start();

  const int frames = headlessFrames(argc, argv);
  if (frames > 0) {
    for (int frame = 0; frame < frames; ++frame) {
      engine.frame(1.0 / 60.0);
      if (frame == 40) engine.input().injectKeyDown(b2d::KeyCode::Space);
      if (frame == 42) engine.input().injectKeyUp(b2d::KeyCode::Space);
      if (frame % 180 == 0 && frame > 0) engine.input().injectKeyDown(b2d::KeyCode::ArrowLeft);
      if (frame % 180 == 90) engine.input().injectKeyUp(b2d::KeyCode::ArrowLeft);
    }
    std::printf("frames=%d score=%d lives=%d fps=%.1f drawCalls=%zu\n", frames, game.score(), game.lives(),
                engine.time().averageFps(), engine.renderer()->stats().drawCalls);
    engine.shutdown();
    return 0;
  }

  engine.run();
  return 0;
}
