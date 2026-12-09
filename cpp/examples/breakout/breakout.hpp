#pragma once

#include "b2d/core/engine.hpp"
#include "b2d/frontend/game_ui.hpp"
#include "b2d/render/particles.hpp"

#include <string>
#include <vector>

namespace b2d {

class BreakoutGame {
 public:
  explicit BreakoutGame(Engine& engine, const std::string& uiPath = {});
  ~BreakoutGame();

  BreakoutGame(const BreakoutGame&) = delete;
  BreakoutGame& operator=(const BreakoutGame&) = delete;

  void start();
  void stop();

  [[nodiscard]] int score() const noexcept { return score_; }
  [[nodiscard]] int best() const noexcept { return best_; }
  [[nodiscard]] int lives() const noexcept { return lives_; }
  [[nodiscard]] bool gameOver() const noexcept { return gameOver_; }
  [[nodiscard]] bool won() const noexcept { return won_; }
  [[nodiscard]] bool paused() const noexcept { return paused_; }

  void pause(bool value);
  void restart();

 private:
  void buildLevel();
  void spawnBall();
  void resetPaddle();
  void update(Scalar deltaTime);
  void handleInput(Scalar deltaTime);
  void draw(DrawList& list);
  void checkBrickCollisions();
  void syncUi();
  [[nodiscard]] bool pointerOverUi() const;

  Engine& engine_;
  GameUi ui_;
  EntityId paddle_ = nullEntity;
  EntityId ball_ = nullEntity;
  std::vector<EntityId> bricks_;
  std::vector<ParticleEmitter> bursts_;
  int score_ = 0;
  int best_ = 0;
  int lives_ = 3;
  int level_ = 1;
  int remaining_ = 0;
  Scalar ballSpeed_ = Scalar{320};
  bool gameOver_ = false;
  bool won_ = false;
  bool paused_ = false;
  bool attached_ = true;
};

}
