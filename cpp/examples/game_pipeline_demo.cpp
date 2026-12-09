#include "b2d/core/game_pipeline.hpp"
#include "b2d/ecs/components.hpp"

#include <iostream>
#include <memory>

namespace {

class BallComponent : public b2d::Component {
 public:
  b2d::Vec2 velocity{140, -220};
  int bounces = 0;
};

}

int main() {
  b2d::GamePipeline pipeline;
  pipeline.setResolution(b2d::Vec2{960, 540});
  pipeline.config().fixedStep = b2d::Scalar{1.0f / 60.0f};
  pipeline.config().maxFixedStepsPerFrame = 4;

  auto scene = std::make_unique<b2d::Scene>("level");
  b2d::Scene* level = scene.get();
  (void)pipeline.scenes().registerScene(std::move(scene));
  (void)pipeline.scenes().push("level");

  b2d::GameObject paddle = level->create("paddle", b2d::Transform::fromPosition(480, 500));
  b2d::GameObject ball = level->create("ball", b2d::Transform::fromPosition(480, 300));
  (void)paddle.addTag("player");
  (void)paddle.addToGroup("dynamic");
  (void)ball.addToGroup("dynamic");
  BallComponent* ballData = ball.addComponent<BallComponent>();

  const std::uint32_t paddleBody = pipeline.physics().createStatic(b2d::ColliderShape::box(120, 16), b2d::Vec2{480, 500});
  const std::uint32_t ballBody = pipeline.physics().createDynamic(b2d::ColliderShape::circle(10), b2d::Vec2{480, 300}, b2d::Scalar{1});
  (void)pipeline.bindBody("ball", ballBody);
  (void)pipeline.bindBody("paddle", paddleBody);
  pipeline.physics().setGravity(b2d::Vec2{0, 0});
  if (b2d::PhysicsBody* dynamicBody = pipeline.physics().body(ballBody); dynamicBody != nullptr) {
    dynamicBody->setVelocity(ballData->velocity);
    dynamicBody->setRestitution(b2d::Scalar{1});
  }

  pipeline.camera().setPosition(b2d::Vec2{480, 300});
  pipeline.camera().setSmoothing(b2d::Scalar{6});
  pipeline.camera().follow(ball.position(), b2d::Scalar{0.016f});

  b2d::LayerStack& layers = pipeline.layers();
  (void)layers.add("background", 0);
  (void)layers.add("gameplay", 10);
  (void)layers.add("effects", 20);
  (void)layers.setOpacity("effects", b2d::Scalar{0.8f});

  b2d::Light2D lamp;
  lamp.name = "ball_glow";
  lamp.type = b2d::LightType::Point;
  lamp.position = b2d::Vec2{480, 300};
  lamp.radius = b2d::Scalar{220};
  lamp.color = b2d::Color::rgb(0x66ccff);
  const std::uint32_t light = pipeline.lighting().addLight(lamp);
  pipeline.lighting().setAmbient(b2d::Color::rgb(0x101820), b2d::Scalar{0.35f});

  const b2d::Occluder2D wall = b2d::Occluder2D::box(b2d::Vec2{480, 520}, b2d::Vec2{240, 24}, "wall");
  (void)pipeline.lighting().addOccluder(wall);

  b2d::ParticleSystemSettings sparkSettings;
  sparkSettings.maxParticles = 256;
  sparkSettings.emissionRate = b2d::Scalar{24};
  sparkSettings.lifetime = b2d::Scalar{0.6f};
  sparkSettings.startSpeed = b2d::Scalar{80};
  sparkSettings.gravityY = b2d::Scalar{180};
  pipeline.particles().configure(sparkSettings);
  pipeline.particles().setPosition(ball.position());
  pipeline.particles().start();

  b2d::UiDocument hudDocument;
  hudDocument.setResolution(b2d::Vec2{960, 540});
  (void)hudDocument.addPanel("hud", "", b2d::UiAnchor::preset(b2d::UiAnchorPreset::TopLeft));
  (void)hudDocument.addLabel("score", "hud", "SCORE 0", b2d::UiAnchor::absolute(24, 16, 200, 32));
  (void)hudDocument.addBar("energy", "hud", b2d::UiAnchor::absolute(24, 56, 180, 12));
  pipeline.ui().setDocument(&hudDocument);

  b2d::InputActionDefinition moveLeft;
  moveLeft.name = "MoveLeft";
  moveLeft.keys = {b2d::KeyCode::KeyA, b2d::KeyCode::ArrowLeft};
  pipeline.input().defineAction(moveLeft);
  b2d::InputActionDefinition moveRight;
  moveRight.name = "MoveRight";
  moveRight.keys = {b2d::KeyCode::KeyD, b2d::KeyCode::ArrowRight};
  pipeline.input().defineAction(moveRight);

  b2d::InputManager& manager = pipeline.input().manager();
  manager.injectKeyDown(b2d::KeyCode::KeyD);

  b2d::ResourceManager& resources = pipeline.resources();
  b2d::SoundResource beep;
  beep.sampleRate = 22050;
  beep.channels = 1;
  beep.samples.assign(2205, 0.4f);
  beep.duration = 0.1;
  const b2d::ResourceHandle beepHandle = resources.importSound("beep", beep);
  const b2d::ImageData atlas = b2d::ImageCodec::checkerboard(32, 32, 8, b2d::Color::white(), b2d::Color::rgb(0x223344));
  const b2d::ResourceHandle ballTexture = resources.importTexture("ball_tex", atlas, b2d::ImportSettings{});
  pipeline.textures().set("ball_tex", atlas.width, atlas.height, atlas.pixels);
  b2d::SpriteComponent* sprite = ball.addComponent<b2d::SpriteComponent>();
  (void)ballData;
  if (sprite != nullptr) sprite->setTexture("ball_tex");

  const std::uint32_t mover = pipeline.scripts().createScript("mover", "paddle movement", b2d::ScriptLanguage::Lua);
  int scriptTicks = 0;
  b2d::PhysicsBody* paddleBodyRef = pipeline.physics().body(paddleBody);
  (void)pipeline.scripts().bindFunction(mover, b2d::ScriptEvent::OnUpdate,
                                        [&pipeline, &scriptTicks, paddleBodyRef](b2d::ScriptContext&, const b2d::ScriptArgs&) {
                                          ++scriptTicks;
                                          const b2d::Vec2 axis = pipeline.input().moveVector("MoveRight", "MoveLeft");
                                          if (axis.x == b2d::Scalar{0} || paddleBodyRef == nullptr) return b2d::ScriptValue::nil();
                                          paddleBodyRef->addVelocity(b2d::Vec2{axis.x * b2d::Scalar{240}, b2d::Scalar{0}});
                                          return b2d::ScriptValue::of(static_cast<double>(axis.x));
                                        });
  (void)pipeline.scripts().start(mover);

  int updates = 0;
  int draws = 0;
  b2d::PipelineCallbacks callbacks;
  callbacks.onUpdate = [&updates, &pipeline, ballData, ballBody](b2d::FrameContext& context) {
    ++updates;
    if (context.frame == 1) std::cout << "first update frame=" << context.frame << " dt=" << context.deltaTime << "\n";
    const b2d::PhysicsBody* body = pipeline.physics().body(ballBody);
    if (body == nullptr) return;
    const b2d::Vec2 velocity = body->velocity();
    if (velocity.y < b2d::Scalar{0} && body->position().y > b2d::Scalar{200}) ++ballData->bounces;
  };
  callbacks.onDraw = [&pipeline, &draws, level](b2d::FrameContext&) {
    ++draws;
    pipeline.drawList().rect(b2d::Rect{0, 520, 960, 20}, b2d::Color::rgb(0x334455));
    const b2d::GameObject target = level->find("ball");
    if (target.valid()) pipeline.drawList().circle(target.position(), b2d::Scalar{10}, b2d::Color::rgb(0x66ccff));
  };
  pipeline.setCallbacks(callbacks);

  for (int index = 0; index < 60; ++index) {
    pipeline.frame(b2d::Scalar{1.0f / 60.0f});
    if (index == 20) {
      pipeline.lighting().setLightIntensity(light, b2d::Scalar{1.6f});
      pipeline.particles().burst(12);
      manager.injectKeyUp(b2d::KeyCode::KeyD);
    }
  }

  const b2d::PipelineStats stats = pipeline.stats();
  const b2d::PipelineTimings& timings = pipeline.timings();
  std::cout << "frames=" << stats.frames << " fixed=" << stats.fixedSteps << " updates=" << updates << " draws=" << draws << "\n";
  std::cout << "entities=" << stats.entities << " textures=" << stats.textures << " lights=" << stats.lights
            << " particles=" << stats.particles << " scripts=" << stats.scripts << " widgets=" << stats.widgets << "\n";
  std::cout << "assets=" << stats.assetBytes << " reloads=" << stats.reloads
            << " beep=" << beepHandle.id << " ballTex=" << ballTexture.id << "\n";
  std::cout << "timings total=" << timings.total << " fixedUpdate=" << timings.fixedUpdate()
            << " draw=" << timings.draw() << " scripts=" << timings.scripts << "\n";
  std::cout << "timer avgFrame=" << pipeline.timer().averageFrameTime() << " avgFps=" << stats.averageFps
            << " smoothed=" << pipeline.timer().smoothed(0.02f) << "\n";
  std::cout << "ball=" << ball.position().x << "," << ball.position().y
            << " bounces=" << ball.getComponent<BallComponent>()->bounces
            << " scriptTicks=" << scriptTicks << "\n";
  std::cout << "camera=" << pipeline.camera().position().x << "," << pipeline.camera().position().y
            << " zoom=" << pipeline.camera().zoom() << "\n";
  std::cout << "drawList=" << pipeline.drawList().size() << " visible=" << pipeline.drawList().visibleCount() << "\n";
  std::cout << "timeScale=" << pipeline.timeScale() << " paused=" << (pipeline.paused() ? 1 : 0)
            << " totalTime=" << pipeline.totalTime() << "\n";
  return 0;
}
