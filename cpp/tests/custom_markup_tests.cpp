#include "b2d/frontend/document.hpp"
#include "b2d/frontend/game_elements.hpp"
#include "b2d/frontend/game_script.hpp"
#include "b2d/frontend/game_ui_runtime.hpp"
#include "b2d/frontend/markup_registry.hpp"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

const char* customMarkup = R"MARKUP(
<game id="game">
  <ui-skin id="skin" background="#0b1220" text="#e2e8f0" accent="#38bdf8" radius="12" shape="pill" fonts="ui-sans, ui-mono" sounds="click, hit"/>
  <panel id="board" width="480" height="320" padding="12px">
    <arcade-button id="start" width="140" height="44" fill="#38bdf8">START</arcade-button>
    <arcade-button id="pause" width="140" height="44" fill="#a78bfa" texture="panel">PAUSE</arcade-button>
    <token id="coin" shape="circle" width="24" height="24" fill="#facc15"/>
    <label id="score">0</label>
  </panel>
  <layer id="playfield" depth="0">
    <sprite id="ball" x="100" y="80" width="16" height="16" vx="120" vy="0" fill="#f97316" solid="true"/>
    <sprite id="paddle" x="100" y="200" width="80" height="12" fill="#22d3ee" solid="true"/>
  </layer>
</game>
)MARKUP";

void testRegistry() {
  b2d::MarkupRegistry registry;
  expect(registry.has("game"), "builtin semantic tag registered");
  expect(registry.category("button") == b2d::MarkupCategory::Widget, "builtin widget category");
  b2d::MarkupTagDefinition definition;
  definition.name = "arcade-button";
  definition.aliases = {"arcadebtn"};
  expect(registry.define(definition), "custom tag defined");
  expect(registry.has("arcadebtn"), "custom alias resolves");
  expect(registry.category("arcade-button") == b2d::MarkupCategory::Custom, "custom category defaults to custom");
  expect(registry.customCount() == 1, "custom counter tracks definitions");
  expect(registry.undefine("arcade-button"), "custom tag removed");
  expect(!registry.has("arcadebtn"), "alias removed with definition");
  expect(registry.undefine("arcade-button") == false, "removing twice reports missing");
  const auto voidTags = registry.voidTags();
  bool hasSprite = false;
  for (const auto& tag : voidTags) hasSprite = hasSprite || tag == "sprite";
  expect(hasSprite, "sprite is a void tag");
}

void testScript() {
  const auto program = b2d::parseGameScript(std::string("set score 1\nadd score 4\nif-below score 10 5\nadd score 100\nset lives 3"));
  expect(program.size() == 5, "script parsed");
  b2d::GameScriptRuntime runtime;
  expect(runtime.run(program), "script executed");
  expect(runtime.run(program), "script re-executed");
  const auto conditional = b2d::parseGameScript(std::vector<std::string>{"set a 2", "if-above a 1 4", "set b 9", "set c 7"});
  b2d::GameScriptRuntime second;
  expect(second.run(conditional), "conditional script executed");
  expect(second.steps() >= 3, "conditional script advanced");
  expect(!b2d::gameScriptRunnable(b2d::GameScriptProgram{}), "empty script is not runnable");
}

void testCustomUi() {
  b2d::MarkupRegistry registry;
  b2d::MarkupTagDefinition button;
  button.name = "arcade-button";
  expect(registry.define(button), "button tag registered");
  b2d::MarkupTagDefinition token;
  token.name = "token";
  expect(registry.define(token), "token tag registered");
  b2d::MarkupTagDefinition skin;
  skin.name = "ui-skin";
  expect(registry.define(skin), "skin tag registered");

  b2d::GameUiRuntime runtime;
  runtime.setRegistry(registry);
  expect(runtime.load(customMarkup), "custom markup loads");
  runtime.setViewport(b2d::Vec2{960, 640});
  expect(runtime.ok(), "custom markup has no diagnostics");

  const auto snapshot = runtime.snapshot();
  expect(snapshot.nodes > 0, "layout produced nodes");
  expect(snapshot.elements >= 3, "custom elements discovered");
  expect(runtime.palette().size() >= 2, "palette collected from custom tags");
  expect(runtime.texturePalette().size() == 1, "textured custom tag separated");
  expect(runtime.fonts().size() == 2, "skin fonts parsed");
  expect(runtime.sounds().size() == 2, "skin sounds parsed");
  expect(runtime.skin().shape == b2d::UiSkinShape::Pill, "skin shape parsed");
  expect(runtime.skin().radius > b2d::Scalar{11}, "skin radius parsed");

  b2d::UiDrawList list;
  runtime.draw(list);
  expect(list.commandCount() > 0, "draw list receives shapes");
  expect(list.textCount() > 0, "draw list receives text");

  b2d::LayoutNode* start = runtime.frontend().find("#start");
  expect(start != nullptr, "custom tag laid out");
  if (start != nullptr) {
    b2d::InputManager input;
    const b2d::Vec2 point = start->frame.center();
    input.injectPointerDown(b2d::MouseButton::Left, point.x, point.y);
    runtime.update(input, b2d::Scalar{0.016f});
    input.update();
    input.injectPointerUp(b2d::MouseButton::Left, point.x, point.y);
    runtime.update(input, b2d::Scalar{0.016f});
    expect(runtime.clickCount("#start") == 1, "custom tag click listener fires");
  }
}

void testElements() {
  b2d::GameDocument document;
  expect(document.load(customMarkup), "document loads for elements");
  document.setViewport(b2d::Vec2{960, 640});
  b2d::GameElements elements;
  expect(elements.attach(document), "elements attached");
  expect(elements.elements().size() >= 3, "elements collected");
  b2d::GameElement* ball = elements.find("ball");
  expect(ball != nullptr, "sprite found by id");
  if (ball == nullptr) return;
  const b2d::Scalar startX = ball->position.x;
  b2d::InputManager input;
  elements.update(input, b2d::Scalar{0.1f});
  expect(ball->position.x > startX, "sprite moves with velocity");
  expect(elements.find("paddle") != nullptr, "second sprite found");
  elements.despawn("ball");
  expect(!ball->active, "sprite despawned");
  elements.spawn("ball", b2d::Vec2{10, 20});
  expect(ball->active, "sprite respawned");
  b2d::DrawList list;
  elements.render(list);
  expect(list.size() > 0, "elements render draw commands");
}

}

int main() {
  testRegistry();
  testScript();
  testCustomUi();
  testElements();
  if (failures == 0) std::printf("custom markup tests passed\n");
  return failures == 0 ? 0 : 1;
}
