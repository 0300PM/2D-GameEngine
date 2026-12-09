#include "breakout.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace b2d {

namespace {

constexpr Scalar paddleWidth = Scalar{112};
constexpr Scalar paddleHeight = Scalar{16};
constexpr Scalar ballRadius = Scalar{9};
constexpr int brickColumns = 11;
constexpr int brickRows = 5;
constexpr Scalar brickWidth = Scalar{74};
constexpr Scalar brickHeight = Scalar{24};
constexpr Scalar brickGap = Scalar{8};
constexpr Scalar hudHeight = Scalar{64};

Color brickColor(int row) {
  switch (row % 5) {
    case 0: return Color::rgb(0xff5f6d);
    case 1: return Color::rgb(0xffb85c);
    case 2: return Color::rgb(0x4ade80);
    case 3: return Color::rgb(0x38bdf8);
    default: return Color::rgb(0xa78bfa);
  }
}

}

BreakoutGame::BreakoutGame(Engine& engine, const std::string& uiPath) : engine_(engine), ui_(engine) {
  if (!uiPath.empty()) ui_.load(uiPath);
  ui_.onPlay([this] { pause(false); });
  ui_.onRestart([this] { restart(); });
  ui_.onQuit([this] { engine_.quit(); });
}

BreakoutGame::~BreakoutGame() { stop(); }

void BreakoutGame::start() {
  engine_.world().clear();
  engine_.physics().clear();
  bricks_.clear();
  bursts_.clear();
  score_ = 0;
  lives_ = 3;
  level_ = 1;
  gameOver_ = false;
  won_ = false;
  paused_ = false;
  attached_ = true;

  const auto& config = engine_.config();
  engine_.physics().setWorldBounds(Aabb{Vec2{0, hudHeight}, Vec2{static_cast<Scalar>(config.width), static_cast<Scalar>(config.height)}});
  engine_.physics().setGravity(Scalar{0}, Scalar{0});
  engine_.camera().lookAt(Vec2{static_cast<Scalar>(config.width) * Scalar{0.5f}, static_cast<Scalar>(config.height) * Scalar{0.5f}});
  engine_.camera().setZoom(Scalar{1});

  resetPaddle();
  spawnBall();
  buildLevel();

  engine_.setUpdateHandler([this](Scalar deltaTime) { update(deltaTime); });
  engine_.setRenderHandler([this](DrawList& list) { draw(list); });
  ui_.attach();
  syncUi();
}

void BreakoutGame::stop() {
  engine_.setUpdateHandler(nullptr);
  engine_.setRenderHandler(nullptr);
  ui_.detach();
}

void BreakoutGame::pause(bool value) {
  if (gameOver_ && !value) return;
  paused_ = value;
  syncUi();
}

void BreakoutGame::restart() { start(); }

void BreakoutGame::resetPaddle() {
  const auto& config = engine_.config();
  const Vec2 position{static_cast<Scalar>(config.width) * Scalar{0.5f}, static_cast<Scalar>(config.height) - Scalar{48}};
  paddle_ = engine_.world().create();
  engine_.world().setName(paddle_, "paddle");
  engine_.world().setPosition(paddle_, position.x, position.y);

  BodyDef definition;
  definition.type = BodyType::Kinematic;
  definition.shape = Shape::box(paddleWidth, paddleHeight);
  definition.friction = Scalar{0};
  definition.restitution = Scalar{0};
  (void)engine_.physics().addBody(definition, position, paddle_);
}

void BreakoutGame::spawnBall() {
  const auto& config = engine_.config();
  const Vec2 position{static_cast<Scalar>(config.width) * Scalar{0.5f}, static_cast<Scalar>(config.height) - Scalar{80}};
  if (ball_ == nullEntity || !engine_.world().alive(ball_)) {
    ball_ = engine_.world().create();
    engine_.world().setName(ball_, "ball");
  }
  engine_.world().setPosition(ball_, position.x, position.y);
  BodyDef definition;
  definition.type = BodyType::Dynamic;
  definition.shape = Shape::circle(ballRadius);
  definition.restitution = Scalar{1};
  definition.friction = Scalar{0};
  definition.collideWorldBounds = true;
  definition.maxSpeed = Scalar{760};
  definition.gravityScale = Scalar{0};
  (void)engine_.physics().addBody(definition, position, ball_);
  attached_ = true;
  ballSpeed_ = Scalar{320} + static_cast<Scalar>(level_ - 1) * Scalar{24};
}

void BreakoutGame::buildLevel() {
  const auto& config = engine_.config();
  const Scalar totalWidth = static_cast<Scalar>(brickColumns) * brickWidth + static_cast<Scalar>(brickColumns - 1) * brickGap;
  const Scalar startX = (static_cast<Scalar>(config.width) - totalWidth) * Scalar{0.5f} + brickWidth * Scalar{0.5f};
  const Scalar startY = hudHeight + Scalar{56};
  bricks_.clear();
  remaining_ = 0;
  for (int row = 0; row < brickRows; ++row) {
    for (int column = 0; column < brickColumns; ++column) {
      const Vec2 position{startX + static_cast<Scalar>(column) * (brickWidth + brickGap),
                          startY + static_cast<Scalar>(row) * (brickHeight + brickGap)};
      const EntityId brick = engine_.world().create();
      engine_.world().setName(brick, "brick");
      engine_.world().setPosition(brick, position.x, position.y);
      BodyDef definition;
      definition.type = BodyType::Static;
      definition.shape = Shape::box(brickWidth, brickHeight);
      definition.friction = Scalar{0};
      definition.restitution = Scalar{1};
      (void)engine_.physics().addBody(definition, position, brick);
      bricks_.push_back(brick);
      ++remaining_;
    }
  }
}

bool BreakoutGame::pointerOverUi() const {
  const LayoutNode* node = ui_.runtime().hitTest(engine_.input().pointer().position);
  return node != nullptr && node->source != nullptr && node->source->tag() != "hud";
}

void BreakoutGame::handleInput(Scalar deltaTime) {
  const auto& config = engine_.config();
  const Vec2 axis = engine_.input().actionVector("move-left", "move-right", "move-up", "move-down");
  Body* paddle = engine_.physics().bodyByOwner(paddle_);
  if (paddle == nullptr) return;
  const Scalar speed = Scalar{620};
  Vec2 position = paddle->position();
  position.x = clamp(position.x + axis.x * speed * deltaTime, paddleWidth * Scalar{0.5f} + Scalar{8},
                     static_cast<Scalar>(config.width) - paddleWidth * Scalar{0.5f} - Scalar{8});
  paddle->setPosition(position);
  engine_.world().setPosition(paddle_, position.x, position.y);

  if (!attached_) return;
  Body* ball = engine_.physics().bodyByOwner(ball_);
  if (ball == nullptr) return;
  ball->setPosition(Vec2{position.x, position.y - paddleHeight * Scalar{0.5f} - ballRadius - Scalar{2}});
  const bool launch = engine_.input().isActionPressed("jump") || engine_.input().isActionPressed("interact") ||
                      engine_.input().isMousePressed(MouseButton::Left);
  if (!launch || pointerOverUi()) return;
  attached_ = false;
  const Scalar drift = axis.x * Scalar{0.5f};
  ball->setVelocity(Vec2::fromAngle(-1.4f + drift) * ballSpeed_);
}

void BreakoutGame::checkBrickCollisions() {
  Body* ball = engine_.physics().bodyByOwner(ball_);
  if (ball == nullptr) return;
  bool destroyed = false;
  for (const EntityId brick : bricks_) {
    Body* body = engine_.physics().bodyByOwner(brick);
    if (body == nullptr || !ball->overlaps(*body)) continue;
    ParticleEmitter burst(ParticleEmitter::sparks());
    burst.setPosition(body->position());
    burst.burst(26);
    burst.stop();
    bursts_.push_back(std::move(burst));
    (void)engine_.physics().removeBody(body->id());
    (void)engine_.world().destroy(brick);
    ++score_;
    --remaining_;
    destroyed = true;
  }
  if (!destroyed) return;
  best_ = maxOf(best_, score_);
  bricks_.erase(std::remove_if(bricks_.begin(), bricks_.end(), [this](EntityId brick) { return !engine_.world().alive(brick); }),
                bricks_.end());
  if (remaining_ > 0) return;
  won_ = true;
  gameOver_ = true;
  syncUi();
}

void BreakoutGame::update(Scalar deltaTime) {
  for (auto& burst : bursts_) burst.update(deltaTime);
  bursts_.erase(std::remove_if(bursts_.begin(), bursts_.end(),
                               [](const ParticleEmitter& emitter) { return emitter.aliveCount() == 0u && !emitter.emitting(); }),
                bursts_.end());

  if (paused_) {
    if (engine_.input().isActionPressed("pause")) pause(false);
    return;
  }
  if (gameOver_) {
    if (engine_.input().isActionPressed("restart") || engine_.input().isActionPressed("jump")) restart();
    return;
  }
  if (engine_.input().isActionPressed("pause")) {
    pause(true);
    return;
  }

  handleInput(deltaTime);
  checkBrickCollisions();

  Body* ball = engine_.physics().bodyByOwner(ball_);
  if (ball != nullptr && !attached_ && ball->position().y > static_cast<Scalar>(engine_.config().height) + Scalar{32}) {
    --lives_;
    (void)engine_.physics().removeBody(ball->id());
    if (lives_ <= 0) {
      gameOver_ = true;
      syncUi();
      return;
    }
    spawnBall();
  }
  syncUi();
}

void BreakoutGame::syncUi() {
  GameUiState state;
  state.score = score_;
  state.best = best_;
  state.lives = lives_;
  state.level = level_;
  state.paused = paused_;
  state.running = !gameOver_ && !paused_;
  ui_.refresh(state);
}

void BreakoutGame::draw(DrawList& list) {
  const auto& config = engine_.config();
  const Scalar width = static_cast<Scalar>(config.width);
  const Scalar height = static_cast<Scalar>(config.height);

  list.rect(Rect{0, 0, width, hudHeight}, Color::rgba(0x0b1016, Scalar{0.86f}));
  list.rect(Rect{0, hudHeight - Scalar{2}, width, Scalar{2}}, Color::rgba(0x38bdf8, Scalar{0.4f}));

  if (const Body* paddle = engine_.physics().bodyByOwner(paddle_)) {
    list.roundRect(Rect{paddle->position().x - paddleWidth * Scalar{0.5f}, paddle->position().y - paddleHeight * Scalar{0.5f},
                        paddleWidth, paddleHeight},
                   Scalar{8}, Color::rgb(0x38bdf8));
  }
  if (const Body* ball = engine_.physics().bodyByOwner(ball_)) {
    list.circle(ball->position(), ballRadius * Scalar{1.6f}, Color::rgba(0xfff4b0, Scalar{0.18f}));
    list.circle(ball->position(), ballRadius, Color::rgb(0xfff4b0));
  }
  int index = 0;
  for (const EntityId brick : bricks_) {
    const Body* body = engine_.physics().bodyByOwner(brick);
    if (body == nullptr) continue;
    list.roundRect(Rect{body->position().x - brickWidth * Scalar{0.5f}, body->position().y - brickHeight * Scalar{0.5f}, brickWidth,
                        brickHeight},
                   Scalar{5}, brickColor(index / brickColumns));
    ++index;
  }
  for (const auto& burst : bursts_) burst.emit(list);

  if (!gameOver_) return;
  list.rect(Rect{0, hudHeight, width, height - hudHeight}, Color::rgba(0x0b1016, Scalar{0.6f}));
}

}
