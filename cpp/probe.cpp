#include "b2d/frontend/document.hpp"
#include "b2d/frontend/layout.hpp"
#include <cstdio>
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
int main(){
  b2d::GameDocument game; game.load(markup); game.setViewport({1280,720});
  b2d::LayoutEngine layout; layout.build(game); layout.layout(layout.root(), {1280,720});
  const char* ids[] = {"#game","#menu",".panel","#title","row","#play","#quit"};
  for (auto id : ids) {
    auto n = layout.bySelector(game, id);
    if (!n) { std::printf("%-8s null\n", id); continue; }
    auto s = game.computeStyle(n->source);
    std::printf("%-8s frame=(%.1f,%.1f %.1fx%.1f) content=(%.1f,%.1f %.1fx%.1f) display=%d dir=%d gap=%.1f pad=(%.1f,%.1f,%.1f,%.1f)\n", id,
      (double)n->frame.x,(double)n->frame.y,(double)n->frame.width,(double)n->frame.height,
      (double)n->content.x,(double)n->content.y,(double)n->content.width,(double)n->content.height,
      (int)s.layout.display,(int)s.layout.direction,(double)s.layout.gap,
      (double)n->padding.top,(double)n->padding.right,(double)n->padding.bottom,(double)n->padding.left);
  }
}
