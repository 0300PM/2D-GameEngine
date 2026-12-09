#include "b2d/frontend/document.hpp"
#include "b2d/frontend/layout.hpp"
#include "b2d/frontend/markup_parser.hpp"
#include "b2d/frontend/selector.hpp"
#include "b2d/frontend/style.hpp"
#include "b2d/frontend/ui_renderer.hpp"
#include "b2d/frontend/ui_tree.hpp"

#include <cstdio>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

const char* markup = R"MARKUP(
<game id="game">
  <style>
    .panel { background: #1f2937; padding: 16px; border-radius: 12px; }
    #title { color: #f8fafc; font-size: 28px; }
    row > button { background: #38bdf8; padding: 8px 16px; }
    .danger { background: #ef4444; }
  </style>
  <scene id="menu">
    <panel class="panel" width="320" height="240">
      <label id="title">B2D Engine</label>
      <row gap="12px">
        <button id="play">Play</button>
        <button id="quit" class="danger">Quit</button>
      </row>
    </panel>
  </scene>
</game>
)MARKUP";

void testMarkup() {
  b2d::Document document;
  b2d::MarkupParser parser;
  b2d::ParseResult result = parser.parse(document, markup);
  expect(result.ok(), "markup parses");
  expect(result.roots.size() == 1, "single root node");
  expect(document.root() != nullptr, "root exists");
  expect(document.query("#title") != nullptr, "id selector finds title");
  expect(document.queryAll("button").size() == 2, "tag selector finds two buttons");
  expect(document.query(".danger") != nullptr, "class selector finds danger");
  expect(document.query("row > button") != nullptr, "child combinator works");
  expect(document.query("panel button") != nullptr, "descendant combinator works");
  const b2d::Node* title = document.query("#title");
  expect(title != nullptr && title->innerText() == "B2D Engine", "inner text matches");
}

void testStyle() {
  b2d::GameDocument game;
  expect(game.load(markup), "game document loads");
  const b2d::Node* panel = game.query(".panel");
  expect(panel != nullptr, "panel found");
  if (panel != nullptr) {
    const b2d::ComputedStyle style = game.computeStyle(panel);
    expect(style.paint.borderRadius > b2d::Scalar{11}, "border radius parsed");
    expect(style.paint.background.a > b2d::Scalar{0.9f}, "background parsed");
  }
  const b2d::Node* quit = game.query("#quit");
  expect(quit != nullptr, "quit button found");
  if (quit != nullptr) {
    const b2d::ComputedStyle style = game.computeStyle(quit);
    expect(style.paint.background.r > b2d::Scalar{0.8f}, "class rule overrides tag rule");
  }
}

void testLayout() {
  b2d::GameDocument game;
  (void)game.load(markup);
  game.setViewport(b2d::Vec2{1280, 720});
  b2d::LayoutEngine layout;
  (void)layout.build(game);
  layout.layout(layout.root(), b2d::Vec2{1280, 720});
  expect(layout.root() != nullptr, "layout root exists");
  expect(!layout.flat().empty(), "layout produced nodes");
  b2d::LayoutNode* panel = layout.bySelector(game, ".panel");
  expect(panel != nullptr, "panel laid out");
  if (panel != nullptr) {
    expect(panel->frame.width > b2d::Scalar{300}, "panel width applied");
    expect(panel->frame.height > b2d::Scalar{230}, "panel height applied");
  }
  b2d::LayoutNode* play = layout.bySelector(game, "#play");
  b2d::LayoutNode* quit = layout.bySelector(game, "#quit");
  expect(play != nullptr && quit != nullptr, "buttons laid out");
  if (play != nullptr && quit != nullptr) {
    expect(quit->frame.x > play->frame.x, "flex row places buttons horizontally");
    expect(play->frame.y > panel->content.y - b2d::Scalar{1}, "flex row places buttons inside panel");
  }
}

void testRender() {
  b2d::GameDocument game;
  (void)game.load(markup);
  game.setViewport(b2d::Vec2{1280, 720});
  b2d::LayoutEngine layout;
  (void)layout.build(game);
  layout.layout(layout.root(), b2d::Vec2{1280, 720});
  b2d::UiRenderer renderer;
  b2d::DrawList list;
  renderer.render(layout, list);
  expect(list.size() > 0, "ui renderer emits draw commands");
  expect(renderer.renderedNodes() > 0, "ui renderer reports rendered nodes");
}

void testRuntime() {
  b2d::FrontendRuntime runtime;
  expect(runtime.load(markup), "runtime loads markup");
  runtime.setViewport(b2d::Vec2{1280, 720});
  int clicks = 0;
  runtime.addClickListener("#play", [&clicks] { ++clicks; });
  b2d::LayoutNode* play = runtime.find("#play");
  expect(play != nullptr, "runtime finds play button");
  if (play != nullptr) {
    const b2d::Vec2 center = play->frame.center();
    b2d::InputManager input;
    input.injectPointerDown(b2d::MouseButton::Left, center.x, center.y);
    runtime.update(input, b2d::Scalar{0.016f});
    input.update();
    input.injectPointerUp(b2d::MouseButton::Left, center.x, center.y);
    runtime.update(input, b2d::Scalar{0.016f});
    expect(clicks == 1, "click listener fires");
  }
  runtime.setText("#title", "Updated");
  expect(runtime.textOf(runtime.find("#title")) == "Updated", "setText updates content");
}

void testSelectorParsing() {
  b2d::Selector selector;
  expect(b2d::parseSelector("panel > row button.danger", selector), "complex selector parses");
  expect(selector.steps.size() == 3, "three selector steps");
  expect(selector.steps[1].combinator == b2d::Combinator::Child, "child combinator parsed");
  expect(selector.specificity() > 0, "specificity computed");
}

}

int main() {
  testMarkup();
  testStyle();
  testLayout();
  testRender();
  testRuntime();
  testSelectorParsing();
  if (failures == 0) std::printf("frontend tests passed\n");
  return failures == 0 ? 0 : 1;
}
