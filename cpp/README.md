# 2D Game Engine — B2D

Silnik gier 2D w C++20: ECS, fizyka 2D, renderer software, animacje, audio, cząstki, zapis gry oraz
frontend oparty na składni tagów i klas (markup + CSS-like).

## Wymagania

- Kompilator z C++20 (MSVC 2022, Clang 15+, GCC 12+)
- CMake 3.20+

## Budowa

```bash
cmake -S cpp -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

## Struktura

```
cpp/
  CMakeLists.txt
  engine/
    include/b2d/
      math/       scalar, vec, vec2, mat3, color, transform, geometry, curves
      memory/     arena, pool, unique_ptr
      core/       vector, event_bus, hash, log, time, random, scheduler, save_system, engine
      ecs/        entity, component, components, world
      physics/    physics_world
      render/     render_types, renderer, draw_list, camera, software_renderer, particles
      input/      input
      assets/     asset_manager
      audio/      audio_manager
      animation/  easing, tween, animation
      debug/      debug_overlay
      project/    project_format
      scene/      scene_manager
      tilemap/    tilemap
      plugin/     plugin
      frontend/   node, selector, style, markup_parser, document, layout, ui_renderer, ui_tree
    src/          implementacje 1:1 z nagłówkami
  examples/breakout/
  tests/
```

## Szybki start

```cpp
#include "b2d/core/engine.hpp"

int main() {
  b2d::EngineConfig config;
  config.title = "Hello B2D";
  config.width = 1280;
  config.height = 720;

  b2d::Engine engine(config);
  engine.initialize();

  engine.setUpdateHandler([](b2d::Scalar dt) { (void)dt; });
  engine.setRenderHandler([](b2d::DrawList& list) {
    list.circle(b2d::Vec2{640, 360}, 48, b2d::Color::rgb(0x38bdf8));
  });

  engine.run();
  return 0;
}
```

## Frontend: składnia tagów i klas

```html
<game id="main">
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
```

```cpp
b2d::FrontendRuntime ui;
ui.load(markup);
ui.setViewport(b2d::Vec2{1280, 720});
ui.addClickListener("#play", [] { /* start gry */ });

engine.setRenderHandler([&ui](b2d::DrawList& list) { ui.render(list); });
```

### Obsługiwane selektory

| Składnia | Znaczenie |
| --- | --- |
| `panel` | tag |
| `.panel` | klasa |
| `#play` | identyfikator |
| `row > button` | dziecko |
| `scene button` | potomek |
| `button:hover` | stan |
| `li:nth-child(2)` | pozycja |

### Tagi semantyczne

`game`, `scene`, `panel`, `label`, `button`, `row`, `column`, `grid`, `list`, `item`, `hud`,
`dialog`, `health`, `score`, `sprite`, `camera`, `prefab`, `style-sheet` oraz tagi niesemantyczne
(dowolny tag z `class`).

## Moduły silnika

| Moduł | Odpowiedzialność |
| --- | --- |
| `core::Engine` | pętla gry, fixed step, fazy systemów |
| `ecs::World` | encje, komponenty, hierarchia, schedule |
| `physics::PhysicsWorld` | integracja, broadphase, kolizje, raycast |
| `render::DrawList` | kolejka komend, warstwy, culling |
| `render::Camera2D` | zoom, shake, fade, flash, pan |
| `render::ParticleEmitter` | emisja, krzywe kolorów, presety |
| `input::InputManager` | klawiatura, mysz, dotyk, pady, akcje |
| `animation::TweenManager` | tweeny na getter/setterach, easingi |
| `animation::AnimationLibrary` | klipy, atlasy, animator |
| `assets::AssetManager` | rejestr, kolejka ładowania, GC |
| `audio::AudioManager` | kanały, muzyka, fade in/out |
| `core::SaveSystem` | zapis/odczyt slotów, checksum |
| `project::ProjectFormat` | serializacja scen, import/export markup |
| `scene::SceneManager` | sceny, przejścia (fade/slide/zoom/wipe), pauza |
| `tilemap::TileMap` | warstwy kafli, tilesety, obiekty, kolizje, CSV/JSON |
| `plugin::PluginManager` | pluginy, zależności, priorytety, cykl życia |
| `frontend::FrontendRuntime` | dokument, styl, layout, eventy UI |
| `debug::DebugOverlay` | statystyki, profiler, siatka, bounds |

## Funkcje ponad Phaser

- Pełny ECS z fazami systemów (`Input`, `Behavior`, `Physics`, `Animation`, `Render`) i sortowaniem.
- Determinizm: własny `Random` z seedem, fixed step, `Time` z akumulatorem.
- Zapis gry z checksumą i wersjonowaniem (`SaveSystem`).
- Format projektu z importem i eksportem markup (`ProjectFormat`).
- Frontend deklaratywny: dokument → styl → layout → render → runtime z eventami.
- Własne allocatory (`Arena`, `Pool`) i `Vector<T>` dla hot-path.
- Profiler i overlay debug w standardzie silnika.
- Cząstki z krzywymi koloru i presetami (`fire`, `smoke`, `sparks`, `magic`).

## Sceny, tilemapa, pluginy

```cpp
b2d::SceneManager scenes;
scenes.attach(&engine.events(), &engine.scheduler());
scenes.registerScene("menu", std::make_unique<MenuScene>());
scenes.registerScene("play", std::make_unique<PlayScene>());

b2d::TransitionOptions fade;
fade.type = b2d::TransitionType::Fade;
fade.duration = b2d::Scalar{0.4f};
scenes.change("play", fade);
```

```cpp
b2d::TileMap map;
b2d::TileMapLoader::loadFile(map, "levels/level-1.json");
b2d::TileMapRenderer renderer;
renderer.render(map, drawList, camera.visibleBounds());

const b2d::TileMapCollision solids = b2d::buildCollision(map, "ground", 0);
```

```cpp
b2d::PluginManager plugins(engine.world(), engine.events());
plugins.registerPlugin(std::make_unique<MyPlugin>());
plugins.initializeAll();
plugins.startAll();
```

## Testy

```bash
build/tests/b2d_engine_tests
build/tests/b2d_frontend_tests
```

## Przykład

`cpp/examples/breakout` — pełna gra: paletka, piłka, cegły, cząstki, HUD, restart.

```bash
build/examples/b2d_breakout
```
