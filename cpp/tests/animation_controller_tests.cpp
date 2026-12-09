#include "b2d/animation/animation_controller.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const char* label) {
  if (condition) return;
  std::printf("FAIL: %s\n", label);
  ++failures;
}

void testClips() {
  const b2d::AnimationClipDefinition walk = b2d::AnimationClipDefinition::sequence("walk", 0, 3, 0.1, true);
  expect(walk.frameCount() == 4, "clip frame count");
  expect(walk.totalDuration() > 0.39 && walk.totalDuration() < 0.41, "clip duration");

  bool finished = false;
  expect(walk.frameAt(0.05, finished) == 0 && !finished, "clip frame 0");
  expect(walk.frameAt(0.15, finished) == 1, "clip frame 1");
  expect(walk.frameAt(0.42, finished) == 0, "clip loops");

  const b2d::AnimationClipDefinition once = b2d::AnimationClipDefinition::sequence("hit", 5, 7, 0.05, false);
  expect(once.frameAt(0.2, finished) == 7 && finished, "clip finishes");

  b2d::AnimationController controller;
  controller.addClip(walk);
  controller.addClip(once);
  expect(controller.hasClip("walk"), "controller has clip");
  expect(!controller.hasClip("run"), "controller missing clip");
  expect(controller.clipNames().size() == 2, "controller clip names");
  expect(controller.play("walk"), "controller play");
  expect(controller.currentClip() == "walk", "controller current clip");
  expect(controller.playing(), "controller playing");
  for (int step = 0; step < 3; ++step) controller.update(0.1);
  expect(controller.currentFrame() == 3, "controller frame advance");
  controller.pause();
  expect(!controller.playing() && controller.paused(), "controller paused");
  controller.update(1.0);
  expect(controller.currentFrame() == 3, "controller paused no advance");
  controller.resume();
  controller.update(0.1);
  expect(controller.currentFrame() == 0, "controller loops back");
  expect(!controller.play("nope"), "controller rejects unknown clip");
  controller.setSpeed(2.0);
  expect(controller.speed() == 2.0, "controller speed");
  controller.stop();
  expect(!controller.playing(), "controller stop");
}

void testTransitions() {
  b2d::AnimationController controller;
  controller.addClip(b2d::AnimationClipDefinition::sequence("idle", 0, 1, 0.2, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("run", 2, 5, 0.1, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("jump", 6, 7, 0.1, false));
  controller.play("idle");

  b2d::AnimationTransition toRun;
  toRun.from = "idle";
  toRun.to = "run";
  toRun.condition = [&controller]() { return controller.getBool("moving"); };
  controller.addTransition(toRun);
  expect(controller.transitionCount() == 1, "transition added");

  controller.update(0.1);
  expect(controller.currentClip() == "idle", "transition not fired");
  controller.setBool("moving", true);
  controller.update(0.1);
  expect(controller.currentClip() == "run", "transition fired");
  expect(controller.getBool("moving"), "controller bool state");

  controller.queue("jump");
  expect(controller.queuedClip() == "jump", "controller queue");
  expect(controller.consumeTrigger("land") == false, "controller trigger empty");
  controller.setTrigger("land");
  expect(controller.hasTrigger("land"), "controller trigger set");
  expect(controller.consumeTrigger("land"), "controller trigger consumed");
  expect(!controller.hasTrigger("land"), "controller trigger cleared");

  controller.setFloat("speed", 1.5);
  expect(controller.getFloat("speed") == 1.5, "controller float state");
  expect(controller.getFloat("missing") == 0.0, "controller float default");
}

void testLayers() {
  b2d::AnimationController controller;
  controller.addClip(b2d::AnimationClipDefinition::sequence("walk", 0, 3, 0.1, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("aim", 8, 11, 0.1, true));
  controller.addLayer("base", 0);
  controller.addLayer("upper", 1);
  expect(controller.layerCount() == 2, "controller layers");
  expect(controller.setLayerClip("base", "walk"), "controller base clip");
  expect(controller.setLayerClip("upper", "aim"), "controller upper clip");
  expect(!controller.setLayerClip("missing", "walk"), "controller missing layer");
  controller.setLayerWeight("upper", 0.5);
  const b2d::AnimationLayerState* state = controller.layerState("upper");
  expect(state != nullptr && state->weight == 0.5, "controller layer weight");
  expect(state != nullptr && state->clip == "aim", "controller layer clip");
  expect(controller.layers().size() == 2, "controller layer states");
  controller.setLayerPriority("upper", 5);
  controller.removeLayer("upper");
  expect(controller.layerCount() == 1, "controller layer removed");
}

void testEvents() {
  b2d::AnimationController controller;
  controller.addClip(b2d::AnimationClipDefinition::sequence("attack", 0, 3, 0.1, false));
  controller.addEvent("attack", "hit", 2);
  expect(controller.eventsFor("attack").size() == 1, "controller events");

  std::vector<std::string> fired;
  controller.setEventHandler([&fired](const b2d::AnimationEvent& event) { fired.push_back(event.name); });
  std::string finishedClip;
  controller.setFinishHandler([&finishedClip](const std::string& name) { finishedClip = name; });
  std::vector<int> frames;
  controller.setFrameHandler([&frames](const std::string&, int frame) { frames.push_back(frame); });

  controller.play("attack");
  for (int step = 0; step < 5; ++step) controller.update(0.1);
  expect(!fired.empty() && fired.front() == "hit", "controller event fired");
  expect(finishedClip == "attack", "controller finish handler");
  expect(!frames.empty(), "controller frame handler");
  expect(controller.finished(), "controller finished flag");
}

void testFrameAnimation() {
  b2d::FrameAnimation animation;
  animation.name = "coin";
  animation.fromFrame = 0;
  animation.toFrame = 3;
  animation.frameDuration = 0.1;
  animation.loop = true;
  expect(animation.frameCount() == 4, "frame animation count");
  animation.play();
  expect(animation.playing && animation.frame == 0, "frame animation start");
  for (int step = 0; step < 3; ++step) animation.update(0.1);
  expect(animation.frame == 3, "frame animation advance");
  animation.update(0.1);
  expect(animation.frame == 0, "frame animation loops");

  animation.pingPong = true;
  animation.play();
  for (int step = 0; step < 4; ++step) animation.update(0.1);
  expect(animation.direction == -1, "frame animation ping pong");

  animation.loop = false;
  animation.pingPong = false;
  animation.play();
  for (int step = 0; step < 10; ++step) animation.update(0.1);
  expect(!animation.playing, "frame animation stops");
  expect(animation.frame == 3, "frame animation holds last");
  animation.stop();
  expect(animation.frame == 0, "frame animation reset");
}

void testStateMachine() {
  b2d::AnimationStateMachine machine;
  machine.addState("idle", "idle");
  machine.addState("run", "run");
  machine.addState("jump", "jump");
  expect(machine.states().size() == 3, "state machine states");

  b2d::AnimationController& controller = machine.controller();
  controller.addClip(b2d::AnimationClipDefinition::sequence("idle", 0, 1, 0.2, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("run", 2, 5, 0.1, true));
  controller.addClip(b2d::AnimationClipDefinition::sequence("jump", 6, 7, 0.1, false));

  machine.addTransition("idle", "run", [&controller]() { return controller.getBool("moving"); });
  machine.addTransition("run", "jump", [&controller]() { return controller.hasTrigger("jump"); }, true);

  expect(machine.setState("idle"), "state machine set idle");
  expect(machine.state() == "idle", "state machine state");
  machine.update(0.1);
  expect(machine.state() == "idle", "state machine stays");

  controller.setBool("moving", true);
  machine.update(0.1);
  expect(machine.state() == "run", "state machine transition");
  expect(machine.previousState() == "idle", "state machine previous");

  controller.setTrigger("jump");
  machine.update(0.1);
  expect(machine.state() == "jump", "state machine instant transition");

  expect(!machine.setState("nope"), "state machine rejects unknown");
  machine.clear();
  expect(machine.states().empty(), "state machine clear");
}

}

int main() {
  testClips();
  testTransitions();
  testLayers();
  testEvents();
  testFrameAnimation();
  testStateMachine();
  if (failures == 0) {
    std::printf("animation controller tests passed\n");
    return 0;
  }
  std::printf("%d animation tests failed\n", failures);
  return 1;
}
