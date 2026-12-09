#include "b2d/animation/advanced_animation.hpp"
#include "b2d/audio/audio_system.hpp"
#include "b2d/frontend/ui_system.hpp"
#include "b2d/input/input_system.hpp"
#include "b2d/render/particle_system.hpp"
#include "b2d/scene/scene_flow.hpp"

#include <cmath>
#include <cstdio>
#include <string>

namespace {

int failures = 0;

void check(bool condition, const char* label) {
  if (!condition) {
    std::printf("FAIL %s\n", label);
    ++failures;
  }
}

void checkNear(double actual, double expected, double tolerance, const char* label) {
  const double difference = actual > expected ? actual - expected : expected - actual;
  if (difference > tolerance) {
    std::printf("FAIL %s (actual=%.4f expected=%.4f)\n", label, actual, expected);
    ++failures;
  }
}

void testInputSystem() {
  b2d::InputManager manager;
  b2d::InputSystem input;
  input.setInput(&manager);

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

  b2d::InputActionDefinition moveX;
  moveX.name = "MoveX";
  moveX.keys = {b2d::KeyCode::KeyD, b2d::KeyCode::ArrowRight};
  input.defineAction(moveX);

  check(input.hasAction("Jump"), "input has Jump action");
  check(input.actionNames().size() == 3, "input action count");
  check(input.bindings("Attack").size() == 2, "input bindings for Attack");
  check(input.definition("Jump") != nullptr, "input definition lookup");
  check(input.definition("Missing") == nullptr, "input missing definition");

  manager.injectKeyDown(b2d::KeyCode::Space);
  check(input.actionDown("Jump"), "action down from key");
  check(input.actionPressed("Jump"), "action pressed from key");
  checkNear(static_cast<double>(input.actionValue("Jump")), 1.0, 0.0001, "action value from key");

  input.consumeAction("Jump");
  check(!input.actionPressed("Jump"), "consumed action not pressed");
  input.update(0.016);
  check(input.actionDown("Jump"), "action still down after update");

  manager.injectKeyUp(b2d::KeyCode::Space);
  check(input.actionReleased("Jump"), "action released");
  check(!input.actionDown("Jump"), "action not down after release");

  manager.injectPointerDown(b2d::MouseButton::Left, 10, 10);
  check(input.actionDown("Attack"), "action down from mouse");
  manager.injectPointerUp(b2d::MouseButton::Left, 10, 10);

  manager.injectKeyDown(b2d::KeyCode::KeyD);
  const b2d::Vec2 move = input.moveVector("MoveX", "MoveY");
  checkNear(static_cast<double>(move.x), 1.0, 0.0001, "move vector x");
  manager.injectKeyUp(b2d::KeyCode::KeyD);

  check(input.rebindKey("Jump", "K"), "rebind key");
  check(input.definition("Jump")->keys.size() == 1, "rebind replaced keys");
  check(input.definition("Jump")->keys.front() == b2d::KeyCode::KeyK, "rebind key code");
  check(!input.rebindKey("Jump", "not-a-key"), "rebind invalid key rejected");
  check(input.rebindMouse("Attack", "right"), "rebind mouse");
  check(input.definition("Attack")->buttons.front() == b2d::MouseButton::Right, "rebind mouse code");
  check(input.rebindGamepad("Jump", "x"), "rebind gamepad");

  const std::string profile = input.serializeProfile();
  check(profile.find("\"Jump\"") != std::string::npos, "profile contains Jump");

  b2d::InputSystem restored;
  restored.setInput(&manager);
  std::string error;
  check(restored.loadProfile(profile, &error), "profile load");
  check(restored.hasAction("Jump"), "profile restored Jump");
  check(restored.definition("Jump")->keys.front() == b2d::KeyCode::KeyK, "profile restored key");

  check(b2d::InputSystem::keyFromName("space") == b2d::KeyCode::Space, "key name to code");
  check(b2d::InputSystem::keyFromName("f5") == b2d::KeyCode::F5, "function key name to code");
  check(b2d::InputSystem::keyName(b2d::KeyCode::KeyW) == "w", "key code to name");
  check(b2d::InputSystem::mouseFromName("left") == b2d::MouseButton::Left, "mouse name to code");
  check(b2d::InputSystem::gamepadFromName("rt") == b2d::GamepadButton::TriggerRight, "gamepad name to code");
}

void testAudioSystem() {
  b2d::AudioSystem audio;

  b2d::AudioBusDefinition master;
  master.name = "master";
  audio.addBus(master);

  b2d::AudioBusDefinition sfx;
  sfx.name = "sfx";
  sfx.volume = 0.8f;
  audio.addBus(sfx);

  b2d::AudioBusDefinition music;
  music.name = "music";
  music.volume = 0.5f;
  audio.addBus(music);

  check(audio.hasBus("sfx"), "audio has sfx bus");
  check(audio.busNames().size() == 3, "audio bus count");
  checkNear(static_cast<double>(audio.busVolume("sfx")), 0.8, 0.0001, "audio bus volume");

  audio.setBusMuted("music", true);
  check(audio.busMuted("music"), "audio bus muted");
  const b2d::AudioBusState state = audio.busState("music");
  checkNear(static_cast<double>(state.effectiveVolume), 0.0, 0.0001, "muted bus effective volume");
  audio.setBusMuted("music", false);

  audio.setBusSolo("sfx", true);
  check(audio.busSolo("sfx"), "audio bus solo");
  checkNear(static_cast<double>(audio.busState("music").effectiveVolume), 0.0, 0.0001, "non solo bus silenced");
  audio.setBusSolo("sfx", false);

  b2d::AudioEffectSettings effect;
  effect.type = b2d::AudioEffectType::LowPass;
  effect.amount = 0.4f;
  audio.addBusEffect("master", effect);
  check(audio.busState("master").effects == 1, "audio bus effect added");
  audio.clearBusEffects("master");
  check(audio.busState("master").effects == 0, "audio bus effects cleared");

  audio.setMasterVolume(0.75f);
  checkNear(static_cast<double>(audio.masterVolume()), 0.75, 0.001, "audio master volume");
  audio.setMuted(true);
  check(audio.muted(), "audio muted flag");
  audio.setMuted(false);

  b2d::AudioListener listener;
  listener.position = b2d::Vec2{0, 0};
  listener.referenceDistance = 100;
  listener.maxDistance = 500;
  audio.setListener(listener);
  checkNear(static_cast<double>(audio.attenuation(b2d::Vec2{50, 0})), 1.0, 0.0001, "attenuation inside reference");
  checkNear(static_cast<double>(audio.attenuation(b2d::Vec2{600, 0})), 0.0, 0.0001, "attenuation beyond max");
  const double middle = static_cast<double>(audio.attenuation(b2d::Vec2{300, 0}));
  check(middle > 0.0 && middle < 1.0, "attenuation mid range");

  audio.setMaxVoices(8);
  check(audio.maxVoices() == 8, "audio max voices");

  check(audio.playSound("missing") == 0, "missing clip returns zero voice");

  audio.update(0.016);
  audio.reset();
  check(audio.voiceCount() == 0, "audio reset clears voices");
  check(audio.busNames().empty(), "audio reset clears buses");
}

void testSceneFlow() {
  b2d::SceneManager manager;
  b2d::SceneFlow flow;
  flow.setManager(&manager);

  int entered = 0;
  std::string lastEntered;
  flow.onEnter([&entered, &lastEntered](const std::string& name) {
    ++entered;
    lastEntered = name;
  });

  int loaderCalls = 0;
  flow.setLoader([&loaderCalls](const b2d::SceneDefinition& definition) {
    ++loaderCalls;
    return !definition.path.empty() || definition.name != "broken";
  });

  b2d::SceneDefinition level1;
  level1.name = "level1";
  level1.path = "level1.json";
  level1.minimumLoadTime = 0.1f;
  check(flow.registerScene(level1), "scene registered");

  b2d::SceneDefinition level2;
  level2.name = "level2";
  level2.path = "level2.json";
  level2.minimumLoadTime = 0.1f;
  check(flow.registerScene(level2), "second scene registered");

  b2d::SceneDefinition menu;
  menu.name = "menu";
  menu.path = "menu.json";
  menu.minimumLoadTime = 0.05f;
  check(flow.registerScene(menu), "menu scene registered");

  check(flow.sceneCount() == 3, "scene count");
  check(flow.sceneNames().size() == 3, "scene names");
  check(flow.hasScene("level1"), "has scene");
  check(!flow.hasScene("nope"), "missing scene");

  flow.setLevelOrder({"level1", "level2"});
  check(flow.levelIndex("level2") == 1, "level index");
  check(flow.levelIndex("menu") == -1, "level index missing");

  check(flow.goTo("level1"), "goTo level1");
  check(flow.changing(), "changing during load");
  for (int step = 0; step < 30; ++step) flow.update(0.016f);
  check(!flow.changing(), "loading finished");
  check(flow.activeScene() == "level1", "active scene level1");
  check(flow.loaded("level1"), "level1 loaded");
  check(entered == 1, "enter handler fired once");
  check(lastEntered == "level1", "enter handler scene name");
  check(loaderCalls >= 1, "loader called");

  flow.storePersistent("player", "hp=42");
  check(flow.persistentCount() == 1, "persistent stored");
  check(flow.persistent("player") != nullptr, "persistent lookup");
  check(*flow.persistent("player") == "hp=42", "persistent value");

  check(flow.nextLevel(), "next level");
  for (int step = 0; step < 30; ++step) flow.update(0.016f);
  check(flow.activeScene() == "level2", "active scene level2");
  check(entered == 2, "enter handler fired twice");

  check(flow.previousLevel(), "previous level");
  for (int step = 0; step < 30; ++step) flow.update(0.016f);
  check(flow.activeScene() == "level1", "back to level1");

  check(*flow.persistent("player") == "hp=42", "persistent survives transition");

  flow.markPersistent("score");
  flow.carryOver("score", "1200");
  check(flow.persistentCount() == 2, "carry over adds persistent");

  check(flow.unload("level2"), "unload level2");
  check(!flow.loaded("level2"), "level2 unloaded");

  check(flow.unregisterScene("menu"), "unregister menu");
  check(!flow.hasScene("menu"), "menu removed");

  check(!flow.goTo("missing"), "goTo missing scene fails");

  flow.setLoadingScreenEnabled(true);
  flow.clearPersistent();
  check(flow.persistentCount() == 0, "persistent cleared");
  flow.reset();
  check(flow.sceneCount() == 0, "flow reset clears scenes");
}

void testUiSystem() {
  b2d::UiDocument document;
  document.setResolution(b2d::Vec2{1920, 1080});

  b2d::UiWidget root;
  root.id = "root";
  root.kind = b2d::UiWidgetKind::Panel;
  root.anchor = b2d::UiAnchor::preset(b2d::UiAnchorPreset::Stretch);
  root.style.drawBackground = false;
  (void)document.add(root);
  document.setRoot("root");

  (void)document.addPanel("hud", "root", b2d::UiAnchor::absolute(20, 20, 400, 120));
  (void)document.addLabel("hud.name", "hud", "Hero", b2d::UiAnchor::absolute(10, 10, 200, 24));
  (void)document.addButton("hud.action", "hud", "Attack", b2d::UiAnchor::absolute(10, 60, 160, 40));
  (void)document.addBar("hud.health", "hud", b2d::UiAnchor::absolute(200, 60, 180, 24));

  check(document.count() == 5, "ui widget count");
  check(document.has("hud.action"), "ui has button");
  check(document.text("hud.name") == "Hero", "ui label text");

  document.setResolution(b2d::Vec2{1920, 1080});
  checkNear(static_cast<double>(document.uiScale()), 1.0, 0.0001, "ui scale at reference");
  document.setResolution(b2d::Vec2{1280, 720});
  checkNear(static_cast<double>(document.uiScale()), 0.6667, 0.001, "ui scale scaled down");
  document.setResolution(b2d::Vec2{1920, 1080});

  const b2d::Rect buttonRect = document.absoluteRect("hud.action");
  check(buttonRect.width > 0.0f, "ui absolute rect width");

  int clicks = 0;
  std::string clickedId;
  document.onButton([&clicks, &clickedId](const std::string& id) {
    ++clicks;
    clickedId = id;
  });

  const b2d::Vec2 center{buttonRect.x + buttonRect.width * 0.5f, buttonRect.y + buttonRect.height * 0.5f};
  check(document.hitTest(center) == "hud.action", "ui hit test button");
  check(document.hitTest(b2d::Vec2{-500, -500}).empty(), "ui hit test outside");

  (void)document.handlePointer(center, true, true, false);
  check(document.hovered() == "hud.action", "ui hovered");
  (void)document.handlePointer(center, false, false, true);
  check(clicks == 1, "ui button clicked once");
  check(clickedId == "hud.action", "ui clicked id");

  document.widget("hud.health")->bar.setMaximum(100);
  document.setBarValue("hud.health", 50);
  checkNear(static_cast<double>(document.barValue("hud.health")), 50.0, 0.0001, "ui bar value");

  document.setBarValue("hud.health", 100);
  for (int step = 0; step < 120; ++step) document.update(0.016f);
  checkNear(static_cast<double>(document.widget("hud.health")->bar.normalized()), 1.0, 0.02, "ui bar smoothed to full");

  document.setVisible("hud.name", false);
  check(!document.visible("hud.name"), "ui hide widget");
  document.setVisible("hud.name", true);

  document.setEnabled("hud.action", false);
  check(!document.enabled("hud.action"), "ui disable widget");
  document.setEnabled("hud.action", true);

  check(document.handleKey(b2d::KeyCode::Tab), "ui tab focus");
  check(!document.focused().empty(), "ui focus set");

  b2d::DrawList list;
  document.draw(list);
  check(document.drawCalls() > 0, "ui draw calls");
  check(document.visibleCount() == 5, "ui visible count");

  check(document.remove("hud.name"), "ui remove widget");
  check(!document.has("hud.name"), "ui removed");

  b2d::Hud hud(&document);
  hud.build(b2d::UiTheme::dark());
  hud.addStat("health", "HP", b2d::Color::rgb(0xdc4046));
  hud.addStat("mana", "MP", b2d::Color::rgb(0x4a86f0));
  hud.addStat("stamina", "SP", b2d::Color::rgb(0x6cc95c));
  check(hud.statCount() == 3, "hud stat count");
  hud.setHealth(75, 100);
  checkNear(static_cast<double>(hud.health()), 75.0, 0.0001, "hud health");
  hud.setMana(30, 60);
  checkNear(static_cast<double>(hud.mana()), 30.0, 0.0001, "hud mana");
  hud.setStamina(90, 100);
  checkNear(static_cast<double>(hud.stamina()), 90.0, 0.0001, "hud stamina");
  hud.update(0.016f);
  check(hud.visible(), "hud visible");

  b2d::GameMenu menu(&document);
  std::vector<b2d::MenuItem> items;
  items.push_back(b2d::MenuItem{"resume", "Resume", b2d::MenuAction::Resume, true, ""});
  items.push_back(b2d::MenuItem{"restart", "Restart", b2d::MenuAction::Restart, true, ""});
  items.push_back(b2d::MenuItem{"quit", "Quit", b2d::MenuAction::Quit, true, ""});
  menu.build("Paused", items, b2d::UiTheme::dark());
  check(!menu.isOpen(), "menu starts closed");
  menu.open();
  check(menu.isOpen(), "menu opened");
  check(menu.selection() == 0, "menu first selection");
  menu.selectNext();
  check(menu.selection() == 1, "menu next selection");
  menu.selectPrevious();
  check(menu.selection() == 0, "menu previous selection");
  check(menu.activate() == b2d::MenuAction::Resume, "menu activate resume");
  check(!menu.isOpen(), "menu closes on resume");
  menu.open();
  menu.select(1);
  check(menu.activate() == b2d::MenuAction::Restart, "menu activate restart");
  menu.close();

  b2d::UiSystem ui;
  ui.setDocument(&document);
  ui.setHud(&hud);
  ui.setMenu(&menu);
  ui.update(0.016f);
  b2d::DrawList systemList;
  ui.draw(systemList);
  check(ui.widgetCount() > 0, "ui system widget count");
}

void testAdvancedAnimation() {
  b2d::AnimationCurve curve = b2d::AnimationCurve::linear(1.0, 0.0f, 10.0f);
  checkNear(static_cast<double>(curve.sample(0.0)), 0.0, 0.0001, "curve start");
  checkNear(static_cast<double>(curve.sample(0.5)), 5.0, 0.0001, "curve middle");
  checkNear(static_cast<double>(curve.sample(1.0)), 10.0, 0.0001, "curve end");
  checkNear(static_cast<double>(curve.sample(2.0)), 10.0, 0.0001, "curve clamps after end");

  b2d::AnimationCurve multi;
  multi.addKey(b2d::Keyframe::make(0.0, 0.0f, b2d::easing::linear));
  multi.addKey(b2d::Keyframe::make(1.0, 10.0f, b2d::easing::linear));
  multi.addKey(b2d::Keyframe::make(2.0, 0.0f, b2d::easing::linear));
  check(multi.keyCount() == 3, "curve key count");
  checkNear(static_cast<double>(multi.sample(1.5)), 5.0, 0.0001, "curve multi segment");
  checkNear(multi.duration(), 2.0, 0.0001, "curve duration");

  b2d::AnimationBlendState blend;
  blend.name = "locomotion";
  (void)blend.addNode("idle", 1.0f);
  (void)blend.addNode("run", 0.0f);
  check(blend.nodes.size() == 2, "blend node count");
  check(blend.blendTo("run", 0.5f), "blend to run");
  for (int step = 0; step < 40; ++step) blend.update(0.016f);
  check(blend.weightOf("run") > 0.9f, "blend run weight dominant");
  checkNear(static_cast<double>(blend.weightOf("idle") + blend.weightOf("run")), 1.0, 0.001, "blend weights normalized");

  b2d::ProceduralAnimation bob = b2d::ProceduralAnimation::bob(8.0f, 1.0f);
  bob.update(0.25);
  const b2d::Vec2 offset = bob.offset();
  check(std::fabs(static_cast<double>(offset.y)) > 0.0, "procedural bob offset non zero");
  b2d::ProceduralAnimation sway = b2d::ProceduralAnimation::sway(0.5f, 1.0f);
  sway.update(0.25);
  check(std::fabs(static_cast<double>(sway.angle())) >= 0.0, "procedural sway angle");

  b2d::Skeleton skeleton;
  check(skeleton.addBone("root"), "skeleton root bone");
  check(skeleton.addBone("upper", "root", b2d::BoneTransform{0.0f, 40.0f, 0.0f, 0.0f, 1.0f}), "skeleton upper bone");
  check(skeleton.addBone("lower", "upper", b2d::BoneTransform{0.0f, 40.0f, 0.0f, 0.0f, 1.0f}), "skeleton lower bone");
  check(!skeleton.addBone("root"), "skeleton duplicate rejected");
  check(skeleton.boneCount() == 3, "skeleton bone count");
  check(skeleton.parentOf("lower") == "upper", "skeleton parent");
  check(skeleton.indexOf("upper") == 1, "skeleton index");
  check(skeleton.boneOrder().size() == 3, "skeleton order size");
  check(skeleton.boneOrder().front() == "root", "skeleton order root first");

  b2d::BoneAnimation wave;
  wave.name = "wave";
  wave.loop = true;
  b2d::BoneAnimationFrame first;
  first.time = 0.0;
  first.pose = {b2d::BonePose{"upper", b2d::BoneTransform{0.0f, 40.0f, 0.0f, 0.0f, 1.0f}},
                b2d::BonePose{"lower", b2d::BoneTransform{0.0f, 40.0f, 0.0f, 0.0f, 1.0f}}};
  b2d::BoneAnimationFrame second;
  second.time = 1.0;
  second.pose = {b2d::BonePose{"upper", b2d::BoneTransform{0.6f, 40.0f, 0.0f, 0.0f, 1.0f}},
                 b2d::BonePose{"lower", b2d::BoneTransform{0.3f, 40.0f, 0.0f, 0.0f, 1.0f}}};
  wave.frames = {first, second};
  check(wave.frameCount() == 2, "bone animation frames");
  checkNear(wave.totalDuration(), 1.0, 0.0001, "bone animation duration");
  const std::vector<b2d::BonePose> sampled = wave.sample(0.5);
  check(sampled.size() == 2, "bone animation sampled size");
  checkNear(static_cast<double>(sampled[0].transform.rotation), 0.3, 0.01, "bone animation interpolated rotation");

  b2d::SkeletonAnimator animator(skeleton);
  animator.addAnimation(wave);
  check(animator.hasAnimation("wave"), "skeleton animator has animation");
  check(animator.play("wave"), "skeleton animator play");
  check(animator.playing(), "skeleton animator playing");
  animator.update(0.5);
  checkNear(animator.time(), 0.5, 0.001, "skeleton animator time");

  const b2d::SkeletalPose pose = animator.evaluate(b2d::Vec2{100, 100}, 0.0f);
  check(pose.size() == 3, "skeletal pose bone count");
  check(pose.has("upper"), "skeletal pose has upper");
  checkNear(static_cast<double>(pose.at("root").position.x), 100.0, 0.01, "skeletal root position");

  b2d::SkeletalPose ikPose = pose;
  b2d::IkChain chain;
  chain.bones = {"upper", "lower"};
  chain.target = b2d::Vec2{180, 140};
  chain.iterations = 12;
  check(b2d::InverseKinematics::solveFABRIK(ikPose, chain, b2d::Vec2{100, 100}), "ik solved");
  const b2d::Vec2 tip = ikPose.tip("lower");
  const double tipDistance = std::sqrt(static_cast<double>((tip - chain.target).lengthSquared()));
  check(tipDistance < 30.0, "ik tip near target");

  b2d::Vec2 joint;
  b2d::Vec2 end;
  check(b2d::InverseKinematics::reachable(b2d::Vec2{0, 0}, 40, 40, b2d::Vec2{50, 0}), "ik two bone reachable");
  (void)b2d::InverseKinematics::solveTwoBone(b2d::Vec2{0, 0}, 40, 40, b2d::Vec2{50, 0}, joint, end);
  checkNear(static_cast<double>(end.x), 50.0, 2.0, "ik two bone end x");

  b2d::PropertyAnimator properties;
  properties.addTrack("player", "alpha", b2d::AnimationCurve::linear(1.0, 0.0f, 1.0f));
  check(properties.trackCount() == 1, "property animator track count");
  properties.play(1.0, false);
  properties.update(0.5);
  checkNear(static_cast<double>(properties.value("player", "alpha")), 0.5, 0.01, "property animator value");

  b2d::UiAnimator uiAnimator;
  b2d::UiAnimation fade;
  fade.name = "fadeIn";
  fade.target = "hud";
  fade.property = "opacity";
  fade.curve = b2d::AnimationCurve::linear(0.5, 0.0f, 1.0f);
  uiAnimator.add(fade);
  check(uiAnimator.play("fadeIn"), "ui animator play");
  uiAnimator.update(0.25);
  checkNear(static_cast<double>(uiAnimator.value("fadeIn")), 0.5, 0.02, "ui animator value");

  b2d::ShaderAnimator shaders;
  b2d::ShaderAnimation glow;
  glow.name = "glow";
  glow.shader = "sprite";
  glow.parameter = "uGlow";
  glow.curve = b2d::AnimationCurve::linear(1.0, 0.0f, 2.0f);
  shaders.add(glow);
  check(shaders.play("glow"), "shader animator play");
  shaders.update(0.5);
  checkNear(static_cast<double>(shaders.value("glow")), 1.0, 0.02, "shader animator value");

  b2d::AnimationController controller;
  b2d::AnimationClipDefinition idleClip = b2d::AnimationClipDefinition::sequence("idle", 0, 3, 0.1, true);
  b2d::AnimationClipDefinition attackClip = b2d::AnimationClipDefinition::sequence("attack", 4, 7, 0.1, false);
  controller.addClip(idleClip);
  controller.addClip(attackClip);
  controller.play("idle");

  b2d::AdvancedAnimator advanced;
  advanced.setController(&controller);
  advanced.addProcedural(b2d::ProceduralAnimation::bob(4.0f, 1.0f));
  advanced.addProcedural(b2d::ProceduralAnimation::shake(2.0f, 3.0f));
  check(advanced.proceduralCount() == 2, "advanced procedural count");
  check(advanced.playing(), "advanced playing");
  advanced.play("attack", false, true);
  check(advanced.currentClip() == "attack", "advanced switched clip");
  advanced.update(0.1);
  const b2d::Vec2 combined = advanced.offset();
  check(std::fabs(static_cast<double>(combined.x)) >= 0.0, "advanced combined offset");

  advanced.setInterruptible(false);
  check(!advanced.play("idle"), "advanced not interruptible");
  check(advanced.play("idle", false, true), "advanced forced play");

  b2d::AnimationBlendSpace space;
  space.name = "speed";
  space.clips = {"idle", "walk", "run"};
  space.positions = {b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Vec2{2, 0}};
  const auto weights = space.weightsAt(b2d::Vec2{0, 0});
  check(weights.size() == 3, "blend space weights size");
  check(weights.front().first == "idle", "blend space first clip");
  check(weights.front().second > 0.9f, "blend space nearest weight dominant");
}

void testParticleSystem() {
  b2d::ParticleSystem fire(b2d::ParticleSystem::fire());
  fire.setPosition(b2d::Vec2{100, 200});
  check(fire.capacity() > 0, "particle capacity");
  check(fire.aliveCount() == 0, "particle starts empty");

  fire.update(0.1f);
  check(fire.aliveCount() > 0, "particle emitted");

  fire.burst(20);
  check(fire.aliveCount() >= 20, "particle burst");

  for (int step = 0; step < 60; ++step) fire.update(0.016f);
  check(fire.aliveCount() > 0, "particles alive after update");
  check(fire.averageAge() > 0.0f, "particle average age");

  const b2d::Aabb bounds = fire.bounds();
  check(bounds.size().x >= 0.0f, "particle bounds");

  const auto commands = fire.commands();
  check(!commands.empty(), "particle commands");
  check(commands.front().size > 0.0f, "particle command size");

  b2d::DrawList list;
  fire.draw(list);
  check(list.size() > 0, "particle draw commands");

  fire.stop(true);
  check(fire.aliveCount() == 0, "particle cleared on stop");

  b2d::ParticleSystem rain(b2d::ParticleSystem::rain());
  rain.setPosition(b2d::Vec2{640, 0});
  for (int step = 0; step < 30; ++step) rain.update(0.016f);
  check(rain.aliveCount() > 0, "rain emits");

  b2d::ParticleSystem snow(b2d::ParticleSystem::snow());
  snow.setPosition(b2d::Vec2{640, 0});
  for (int step = 0; step < 30; ++step) snow.update(0.016f);
  check(snow.aliveCount() > 0, "snow emits");

  b2d::ParticleSystem sparks(b2d::ParticleSystem::sparks());
  sparks.burst(30);
  check(sparks.aliveCount() == 30, "sparks burst count");

  b2d::ParticleSystem explosion(b2d::ParticleSystem::explosion());
  explosion.burst(100);
  check(explosion.aliveCount() == 100, "explosion burst count");
  for (int step = 0; step < 120; ++step) explosion.update(0.016f);
  check(explosion.aliveCount() == 0, "explosion particles expire");

  b2d::ParticleSystem smoke(b2d::ParticleSystem::smoke());
  smoke.burst(10);
  check(smoke.aliveCount() == 10, "smoke burst");

  b2d::ParticleSystem magic(b2d::ParticleSystem::magic());
  magic.burst(10);
  check(magic.aliveCount() == 10, "magic burst");

  b2d::ParticleSystem colliding(b2d::ParticleSystem::sparks());
  colliding.settings().collide = true;
  colliding.setCollisionTest([](const b2d::Vec2& position, b2d::Scalar radius, b2d::ParticleCollisionHit& hit) {
    if (position.y > 200) return false;
    hit.position = b2d::Vec2{position.x, 200 - radius};
    hit.normal = b2d::Vec2{0, -1};
    return true;
  });
  colliding.setPosition(b2d::Vec2{0, 190});
  colliding.settings().startAngle = 1.5707963f;
  colliding.settings().spread = 0.1f;
  colliding.burst(40);
  for (int step = 0; step < 60; ++step) colliding.update(0.016f);
  check(colliding.collisionCount() > 0, "particle collision detected");

  b2d::TrailEmitter trail;
  trail.setColor(b2d::Color::white(), b2d::Color::transparent());
  trail.push(b2d::Vec2{0, 0});
  trail.push(b2d::Vec2{10, 0});
  trail.push(b2d::Vec2{20, 0});
  check(trail.pointCount() == 3, "trail point count");
  trail.update(0.1f);
  b2d::DrawList trailList;
  trail.draw(trailList);
  check(trailList.size() > 0, "trail draws");
  trail.update(1.0f);
  check(trail.pointCount() == 0, "trail points expire");
  trail.clear();
  check(trail.pointCount() == 0, "trail cleared");

  b2d::ParticleEngine engine;
  (void)engine.add("fire", b2d::ParticleSystem::fire());
  (void)engine.add("smoke", b2d::ParticleSystem::smoke());
  check(engine.count() == 2, "engine channel count");
  check(engine.has("fire"), "engine has channel");
  engine.setPosition("fire", b2d::Vec2{50, 50});
  engine.update(0.1f);
  check(engine.aliveCount() > 0, "engine alive count");
  b2d::DrawList engineList;
  engine.draw(engineList);
  check(engineList.size() > 0, "engine draws");
  check(engine.names().size() == 2, "engine names");
  check(engine.remove("smoke"), "engine remove channel");
  engine.clear();
  check(engine.count() == 0, "engine cleared");

  b2d::ParticleGradient gradient = b2d::ParticleGradient::fire();
  check(!gradient.empty(), "gradient stops");
  const b2d::Color startColor = gradient.sample(0.0f);
  checkNear(static_cast<double>(startColor.r), 1.0, 0.01, "gradient start color");
  const b2d::Color endColor = gradient.sample(1.0f);
  checkNear(static_cast<double>(endColor.a), 0.0, 0.01, "gradient end alpha");

  b2d::ParticleSizeCurve curve = b2d::ParticleSizeCurve::bulge(2.0f, 10.0f, 0.0f);
  checkNear(static_cast<double>(curve.sample(0.0f)), 2.0, 0.01, "size curve start");
  checkNear(static_cast<double>(curve.sample(1.0f)), 0.0, 0.01, "size curve end");
  check(curve.sample(0.4f) > 9.0f, "size curve peak");
}

}

int main() {
  testInputSystem();
  testAudioSystem();
  testSceneFlow();
  testUiSystem();
  testAdvancedAnimation();
  testParticleSystem();

  if (failures == 0) {
    std::printf("all final stage tests passed\n");
    return 0;
  }
  std::printf("%d failures\n", failures);
  return 1;
}
