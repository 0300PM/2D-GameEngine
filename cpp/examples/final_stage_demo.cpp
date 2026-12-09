#include "b2d/animation/advanced_animation.hpp"
#include "b2d/audio/audio_system.hpp"
#include "b2d/frontend/ui_system.hpp"
#include "b2d/input/input_system.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/scene/scene_flow.hpp"

#include <cstdio>
#include <string>

namespace {

void reportInput() {
  b2d::InputManager manager;
  b2d::InputSystem input;
  input.setInput(&manager);

  b2d::InputActionDefinition move;
  move.name = "Move";
  move.keys = {b2d::KeyCode::KeyA, b2d::KeyCode::KeyD};
  input.defineAction(move);

  b2d::InputActionDefinition jump;
  jump.name = "Jump";
  jump.keys = {b2d::KeyCode::Space};
  jump.gamepadButtons = {b2d::GamepadButton::A};
  input.defineAction(jump);

  b2d::InputActionDefinition attack;
  attack.name = "Attack";
  attack.keys = {b2d::KeyCode::KeyJ};
  attack.buttons = {b2d::MouseButton::Left};
  input.defineAction(attack);

  manager.injectKeyDown(b2d::KeyCode::Space);
  manager.injectKeyDown(b2d::KeyCode::KeyD);
  manager.injectPointerDown(b2d::MouseButton::Left, 640, 360);
  const b2d::Vec2 axis = input.moveVector("MoveX", "MoveY");

  std::printf("input: actions=%zu jump=%d attack=%d moveX=%.2f\n", input.actionNames().size(), input.actionDown("Jump") ? 1 : 0,
              input.actionDown("Attack") ? 1 : 0, static_cast<double>(input.definition("Move")->keys.size() > 0 ? 1.0f : 0.0f));
  (void)axis;

  manager.injectKeyUp(b2d::KeyCode::Space);
  manager.injectPointerUp(b2d::MouseButton::Left, 640, 360);
  std::printf("input: rebound=%d profile=%zu bytes\n", input.rebindKey("Jump", "k") ? 1 : 0, input.serializeProfile().size());
}

void reportAudio() {
  b2d::AudioSystem audio;
  b2d::AudioBusDefinition master;
  master.name = "master";
  audio.addBus(master);
  b2d::AudioBusDefinition sfx;
  sfx.name = "sfx";
  sfx.volume = 0.9f;
  audio.addBus(sfx);
  b2d::AudioBusDefinition music;
  music.name = "music";
  music.volume = 0.6f;
  audio.addBus(music);

  b2d::AudioListener listener;
  listener.maxDistance = 800;
  audio.setListener(listener);
  audio.setMasterVolume(0.8f);
  audio.update(0.016);
  std::printf("audio: buses=%zu master=%.2f atten(100)=%.2f atten(900)=%.2f\n", audio.busNames().size(),
              static_cast<double>(audio.masterVolume()), static_cast<double>(audio.attenuation(b2d::Vec2{100, 0})),
              static_cast<double>(audio.attenuation(b2d::Vec2{900, 0})));
}

void reportScenes() {
  b2d::SceneManager manager;
  b2d::SceneFlow flow;
  flow.setManager(&manager);
  flow.setLoader([](const b2d::SceneDefinition& scene) { return !scene.path.empty(); });

  for (const std::string& name : {"menu", "level1", "level2"}) {
    b2d::SceneDefinition scene;
    scene.name = name;
    scene.path = name + ".json";
    scene.minimumLoadTime = 0.1f;
    (void)flow.registerScene(scene);
  }
  flow.setLevelOrder({"level1", "level2"});
  (void)flow.goTo("level1");
  for (int step = 0; step < 20; ++step) flow.update(0.016f);
  flow.storePersistent("player", "hp=80");
  (void)flow.nextLevel();
  for (int step = 0; step < 20; ++step) flow.update(0.016f);
  std::printf("scenes: registered=%zu active=%s persistent=%s progress=%.2f\n", flow.sceneCount(), flow.activeScene().c_str(),
              flow.persistent("player") != nullptr ? flow.persistent("player")->c_str() : "none", static_cast<double>(flow.loadProgress()));
}

void reportUi() {
  b2d::UiDocument document;
  document.setResolution(b2d::Vec2{1280, 720});
  b2d::UiWidget root;
  root.id = "root";
  root.anchor = b2d::UiAnchor::preset(b2d::UiAnchorPreset::Stretch);
  root.style.drawBackground = false;
  (void)document.add(root);
  document.setRoot("root");

  b2d::Hud hud(&document);
  hud.build(b2d::UiTheme::dark());
  hud.addStat("health", "HP", b2d::Color::rgb(0xdc4046));
  hud.addStat("mana", "MP", b2d::Color::rgb(0x4a86f0));
  hud.setHealth(64, 100);
  hud.setMana(28, 60);

  b2d::GameMenu menu(&document);
  menu.build("Paused", {{"resume", "Resume", b2d::MenuAction::Resume, true, ""},
                        {"restart", "Restart", b2d::MenuAction::Restart, true, ""},
                        {"quit", "Quit", b2d::MenuAction::Quit, true, ""}},
             b2d::UiTheme::dark());
  menu.open();
  menu.selectNext();
  hud.update(0.016f);
  document.update(0.016f);

  b2d::DrawList list;
  document.draw(list);
  const b2d::Rect rect = document.absoluteRect("hud.health.bar");
  std::printf("ui: widgets=%zu scale=%.2f drawCalls=%zu menuOpen=%d selection=%d bar=%.0fx%.0f\n", document.count(),
              static_cast<double>(document.uiScale()), document.drawCalls(), menu.isOpen() ? 1 : 0, menu.selection(),
              static_cast<double>(rect.width), static_cast<double>(rect.height));
}

void reportAnimation() {
  b2d::AnimationController controller;
  controller.addClip(b2d::AnimationClipDefinition::sequence("idle", 0, 3, 0.12, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("attack", 4, 7, 0.08, false));
  (void)controller.play("idle");

  b2d::AdvancedAnimator animator;
  animator.setController(&controller);
  animator.addProcedural(b2d::ProceduralAnimation::bob(4.0f, 1.2f));
  animator.addProcedural(b2d::ProceduralAnimation::sway(0.15f, 0.8f));

  b2d::Skeleton skeleton;
  (void)skeleton.addBone("root");
  (void)skeleton.addBone("upper", "root", b2d::BoneTransform{0.0f, 32.0f, 0.0f, 0.0f, 1.0f});
  (void)skeleton.addBone("lower", "upper", b2d::BoneTransform{0.0f, 32.0f, 0.0f, 0.0f, 1.0f});

  b2d::SkeletonAnimator skeletal(skeleton);
  b2d::BoneAnimation wave;
  wave.name = "wave";
  wave.loop = true;
  wave.frames = {{0.0, {b2d::BonePose{"upper", b2d::BoneTransform{0.0f, 32.0f, 0.0f, 0.0f, 1.0f}}}},
                 {1.0, {b2d::BonePose{"upper", b2d::BoneTransform{0.7f, 32.0f, 0.0f, 0.0f, 1.0f}}}}};
  skeletal.addAnimation(wave);
  (void)skeletal.play("wave");
  skeletal.update(0.4);

  b2d::SkeletalPose pose = skeletal.evaluate(b2d::Vec2{200, 200}, 0.0f);
  b2d::IkChain chain;
  chain.bones = {"upper", "lower"};
  chain.target = b2d::Vec2{250, 240};
  (void)b2d::InverseKinematics::solveFABRIK(pose, chain, b2d::Vec2{200, 200});

  b2d::AnimationCurve curve = b2d::AnimationCurve::bounce(0.8, 0.0f, 1.0f);
  b2d::UiAnimator uiAnimator;
  b2d::UiAnimation fade;
  fade.name = "fade";
  fade.target = "hud";
  fade.curve = b2d::AnimationCurve::linear(0.4, 0.0f, 1.0f);
  uiAnimator.add(fade);
  (void)uiAnimator.play("fade");
  uiAnimator.update(0.2);

  animator.update(0.2);
  std::printf("animation: clip=%s bones=%d pose=%zu ikTip=(%.1f,%.1f) curve=%.2f uiFade=%.2f offset=(%.2f,%.2f)\n",
              animator.currentClip().c_str(), skeleton.boneCount(), pose.size(), static_cast<double>(pose.tip("lower").x),
              static_cast<double>(pose.tip("lower").y), static_cast<double>(curve.sample(0.4)), static_cast<double>(uiAnimator.value("fade")),
              static_cast<double>(animator.offset().x), static_cast<double>(animator.offset().y));
}

void reportParticles() {
  b2d::ParticleEngine engine;
  (void)engine.add("fire", b2d::ParticleSystem::fire());
  (void)engine.add("rain", b2d::ParticleSystem::rain());
  (void)engine.add("sparks", b2d::ParticleSystem::sparks());
  engine.setPosition("fire", b2d::Vec2{320, 400});
  engine.setPosition("rain", b2d::Vec2{640, 0});
  engine.burst("sparks", 40);
  for (int step = 0; step < 40; ++step) engine.update(0.016f);

  b2d::ParticleSystem explosion(b2d::ParticleSystem::explosion());
  explosion.burst(120);
  for (int step = 0; step < 30; ++step) explosion.update(0.016f);

  b2d::TrailEmitter trail;
  trail.setColor(b2d::Color::rgb(0x9fe0ff), b2d::Color::transparent());
  for (int index = 0; index < 20; ++index) trail.push(b2d::Vec2{static_cast<float>(index * 12), 200.0f});
  trail.update(0.05f);

  b2d::DrawList list;
  engine.draw(list);
  std::printf("particles: channels=%zu alive=%zu explosion=%zu trail=%zu drawCalls=%zu fireAvgAge=%.2f\n", engine.count(),
              engine.aliveCount(), explosion.aliveCount(), trail.pointCount(), list.size(),
              static_cast<double>(engine.system("fire")->averageAge()));
}

}

int main() {
  reportInput();
  reportAudio();
  reportScenes();
  reportUi();
  reportAnimation();
  reportParticles();
  std::printf("final stage demo finished\n");
  return 0;
}
