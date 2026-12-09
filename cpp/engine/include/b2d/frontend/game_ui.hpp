#pragma once

#include "b2d/core/engine.hpp"
#include "b2d/frontend/ui_tree.hpp"

#include <string>

namespace b2d {

struct GameUiState {
  int score = 0;
  int best = 0;
  int lives = 3;
  int level = 1;
  bool paused = false;
  bool running = true;
};

class GameUi {
 public:
  explicit GameUi(Engine& engine);

  bool load(const std::string& markup);
  void attach();
  void detach();
  void refresh(const GameUiState& state);
  void setPaused(bool paused);

  [[nodiscard]] FrontendRuntime& runtime() noexcept { return runtime_; }
  [[nodiscard]] const FrontendRuntime& runtime() const noexcept { return runtime_; }
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  [[nodiscard]] bool quitRequested() const noexcept { return quit_; }

  void onPlay(std::function<void()> handler) { onPlay_ = std::move(handler); }
  void onRestart(std::function<void()> handler) { onRestart_ = std::move(handler); }
  void onQuit(std::function<void()> handler) { onQuit_ = std::move(handler); }

 private:
  void bindEvents();

  Engine& engine_;
  FrontendRuntime runtime_;
  GameUiState state_{};
  bool paused_ = false;
  bool quit_ = false;
  bool attached_ = false;
  std::function<void()> onPlay_;
  std::function<void()> onRestart_;
  std::function<void()> onQuit_;
};

}
