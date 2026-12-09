#include "b2d/frontend/game_ui.hpp"

#include <utility>

namespace b2d {

GameUi::GameUi(Engine& engine) : engine_(engine) {}

bool GameUi::load(const std::string& markup) {
  if (!runtime_.load(markup)) return false;
  runtime_.setViewport(Vec2{static_cast<Scalar>(engine_.config().width), static_cast<Scalar>(engine_.config().height)});
  runtime_.captureBase();
  bindEvents();
  return true;
}

void GameUi::attach() {
  if (attached_) return;
  attached_ = true;
  engine_.setUiHandler([this](DrawList& list, const InputManager& input, Scalar deltaTime) {
    runtime_.update(input, deltaTime);
    runtime_.render(list);
  });
}

void GameUi::detach() {
  if (!attached_) return;
  attached_ = false;
  engine_.setUiHandler(nullptr);
}

void GameUi::bindEvents() {
  runtime_.addClickListener("#play", [this] {
    paused_ = false;
    setPaused(false);
    if (onPlay_) onPlay_();
  });
  runtime_.addClickListener("#restart", [this] {
    paused_ = false;
    setPaused(false);
    if (onRestart_) onRestart_();
  });
  runtime_.addClickListener("#quit", [this] {
    quit_ = true;
    if (onQuit_) onQuit_();
  });
  runtime_.addClickListener("#pause", [this] { setPaused(!paused_); });
}

void GameUi::refresh(const GameUiState& state) {
  state_ = state;
  runtime_.setText("#score-value", std::to_string(state.score));
  runtime_.setText("#best-value", std::to_string(state.best));
  runtime_.setText("#lives-value", std::to_string(state.lives));
  runtime_.setText("#level-value", std::to_string(state.level));
  if (LayoutNode* overlay = runtime_.find("#overlay")) {
    runtime_.setClass(overlay, "visible", !state.running || state.paused);
  }
  if (LayoutNode* status = runtime_.find("#status")) {
    runtime_.setText("#status", state.running ? (state.paused ? "PAUSED" : "PLAYING") : "GAME OVER");
    runtime_.setClass(status, "danger", !state.running);
  }
  if (LayoutNode* start = runtime_.find("#play")) runtime_.setClass(start, "hidden", state.running && !state.paused);
}

void GameUi::setPaused(bool paused) {
  paused_ = paused;
  GameUiState state = state_;
  state.paused = paused;
  state.running = !paused;
  refresh(state);
}

}
