#include "b2d/frontend/game_ui_runtime.hpp"
#include "b2d/frontend/markup_registry.hpp"

#include <cstdio>
#include <string>

namespace {

const char* kMarkup = R"(
<game id="game">
  <ui-skin id="skin" background="#0b1220" text="#e2e8f0" accent="#38bdf8" radius="14" shape="pill"
           fonts="ui-sans, ui-mono" sounds="click, hit"/>
  <layer id="board" width="640" height="360" background="#0f172a">
    <row id="menu" gap="16px" padding="24px">
      <arcade-button id="start" width="160" height="48" fill="#38bdf8">START</arcade-button>
      <arcade-button id="quit" width="160" height="48" fill="#f472b6">QUIT</arcade-button>
    </row>
    <sprite id="hero" texture="hero" width="32" height="32" frames="4" fps="10"/>
    <timer id="round" every="1.5" repeat="3"/>
    <label id="score">0</label>
  </layer>
</game>
)";

void defineTags(b2d::MarkupRegistry& registry) {
  for (const char* name : {"ui-skin", "arcade-button", "sprite", "timer"}) {
    b2d::MarkupTagDefinition definition;
    definition.name = name;
    definition.category = b2d::MarkupCategory::Custom;
    (void)registry.define(definition);
  }
}

}

int main() {
  b2d::MarkupRegistry registry;
  defineTags(registry);

  b2d::GameUiRuntime runtime;
  runtime.setRegistry(registry);
  const bool loaded = runtime.load(kMarkup);
  runtime.setViewport(b2d::Vec2{960, 540});

  b2d::UiDrawList list;
  runtime.draw(list);

  const b2d::UiSnapshot snapshot = runtime.snapshot();
  std::printf("loaded=%d nodes=%d elements=%d fonts=%zu sounds=%zu commands=%zu text=%zu\n", static_cast<int>(loaded),
              static_cast<int>(snapshot.nodes), static_cast<int>(snapshot.elements), runtime.fonts().size(), runtime.sounds().size(), list.commandCount(), list.textCount());

  std::printf("palette=%zu textures=%zu\n", runtime.palette().size(), runtime.texturePalette().size());
  for (const b2d::GameElement* element : runtime.elements().live(b2d::GameElementKind::Sprite)) {
    std::printf("sprite id=%s frames=%.0f fps=%.0f\n", element->id.c_str(), static_cast<double>(element->frames), static_cast<double>(element->fps));
  }

  b2d::InputManager input;
  const b2d::LayoutNode* start = runtime.frontend().find("#start");
  if (start != nullptr) {
    const b2d::Vec2 point = start->frame.center();
    input.injectPointerDown(b2d::MouseButton::Left, point.x, point.y);
    runtime.update(input, b2d::Scalar{0.016f});
    input.update();
    input.injectPointerUp(b2d::MouseButton::Left, point.x, point.y);
    runtime.update(input, b2d::Scalar{0.016f});
  }
  std::printf("clicks start=%zu\n", runtime.clickCount("#start"));
  return 0;
}
