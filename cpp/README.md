# 2D Game Engine — B2D

Silnik gier 2D w C++20: ECS, fizyka 2D, renderer software, animacje, audio, cząstki, oświetlenie 2D,
nawigacja i AI, zasoby z hot reloadem, skrypty, zapis gry (JSON/XML/binarnie, checkpointy, autosave,
ustawienia) oraz frontend oparty na składni tagów i klas (markup + CSS-like). Wszystko spięte jedną pętlą
gry (`core::GamePipeline`).

## Zapis gry i serializacja (`core::game_save`, `core::serialization`)

- `serializeValue` / `deserializeValue` — jeden model danych (`SaveValue`) w trzech formatach:
  JSON, XML i binarnym (`DataFormat`).
- `SceneSerializer` — serializacja obiektów sceny (nazwa, transform, tagi, grupy, hierarchia,
  komponenty Sprite/Text/Shape) oraz ciał fizyki (`PhysicsSystem`).
- `SaveGameSystem` — sloty zapisu, własny stan użytkownika, wybór formatu pliku.
- `CheckpointSystem` — punkty kontrolne z ograniczoną pojemnością i przywracaniem.
- `AutoSaveSystem` — zapis cykliczny, przy pauzie i utracie fokusu, z wykrywaniem zmian.
- `GameSettings` — rejestr ustawień (audio, video, gra, sterowanie) z walidacją, serializacją
  i podłączeniem do `AudioSystem`.
- `ObjectRegistry` / `SerializedObject` — edytowalny model obiektów dla edytora i inspektora.

## Debugowanie i profilowanie (`debug::debug_tools`)

- `FrameTimeMonitor` — FPS, czas klatki, średnia, percentyle p95/p99, zaciecia, histogram.
- `MemoryMonitor` — zużycie pamięci per kategoria, szczyt, historia, wzrost.
- `CpuProfiler` (+ `ScopeTimer`) — sekcje czasowe, licznik wywołań, ranking, udział w klatce.
- `GpuProfiler` — wywołania rysowania, wierzchołki, trójkąty, batche, podział na potoki.
- `DebugDraw` — podgląd colliderów, bounding boxów, raycastów, kontaktów i siatki.
- `DebugConsole` — komendy, historia, autouzupełnianie, filtry, poziomy logów.
- `ObjectInspector` — podgląd i edycja pól wybranego obiektu.
- `DebugOverlay` — spina wszystko w jedną nakładkę i rysuje ją na `DrawList`.
- `ErrorLogger` — deduplikacja błędów, kategorie, podsumowanie, zapis do pliku.

## Optymalizacja (`perf::optimization`)

- `ObjectPool` / `TypedPool` / `PooledHandle` — pula obiektów z pojemnością, prewarmem, przycinaniem i licznikami
  ponownego użycia.
- `FrustumCuller` — widok kamery, padding, wyliczanie bounding boxów komend rysowania i culling `DrawList`.
- `QuadTree` — wstawianie, aktualizacja, usuwanie, zapytania obszarowe i punktowe, `visit`, statystyki.
- `SpatialGrid` — hashowana siatka komórek, zapytania obszarowe i punktowe, czyszczenie.
- `BatchRenderer` — klucze batchy, scalanie, sortowanie po warstwie i teksturze, statystyki stanu.
- `TextureAtlas` / `AtlasBuilder` — regiony, pivoty, UV, pakowanie półkowe, strony, zapis i odczyt.
- `ThreadPool` — pula wątków, zadania z callbackiem ukończenia, `future`, anulowanie po tagu.
- `AsyncAssetLoader` — asynchroniczne ładowanie z limitem współbieżności, anulowaniem i statystykami.
- `GarbageCollector` — mark/sweep z budżetem czasu i progiem pamięci.
- `FrameTimer` — delta time, fixed timestep, limit podkroków, interpolacja, time scale.
- `FrameLimiter` — VSync, limit FPS, tryb bez limitu, mierzone FPS.
- `PerformanceMonitor` — okno klatek, przekroczenia budżetu, próbki nazwane, zapis stanu.
- `OptimizationContext` — spina culling, batching, czas i monitoring.

## System sieciowy (`net::network_system`)

- `PacketBuffer` / `PacketSerializer` — kodowanie binarne, suma kontrolna, porównywanie sekwencji.
- `ReliableQueue` — potwierdzenia, ponawianie, limit prób.
- `LoopbackTransport` — symulacja opóźnienia, jitteru i utraty pakietów.
- `UdpTransport` / `TcpTransport` — gniazda UDP i TCP, nasłuch, akceptacja, ramkowanie.
- `NetworkSession` — architektura klient-serwer, peerzy, tick serwera, broadcast, statystyki.
- `SnapshotBuffer` / `NetworkInterpolator` — historia snapshotów, interpolacja i ekstrapolacja ruchu.
- `ClientPrediction` — historia wejść i odtwarzanie po korekcie serwera.
- `LagCompensator` — cofanie stanu w czasie, test trafienia z kompensacją opóźnienia.
- `RpcRegistry`, `NetworkEventBus` — zdalne wywołania i zdarzenia sieciowe.
- `LobbySystem` — gracze, gotowość, drużyny, host, start, zapis stanu.
- `NetworkObjectSync` — spawn, usuwanie, zbieranie zmienionych obiektów, snapshoty.
- `NetworkContext` — spina sesję, RPC, zdarzenia, lobby, synchronizację i predykcję.

## Edytor silnika (`editor::editor_core`)

- `SceneEditor` — zaznaczanie, hierarchia, przyciąganie do siatki, klonowanie, kopiowanie/wycinanie/wklejanie,
  przenoszenie, obrót, skalowanie, zmiana nazwy, aktywacja i widoczność z pełnym undo/redo.
- `CommandHistory` — stos komend z grupowaniem, limitem pojemności, oknem scalania i nazwami akcji.
- `Gizmos` — uchwyty przesuwania, obrotu i skalowania z trafianiem myszą, przeciąganiem i rysowaniem.
- `ColliderEditor` — edycja boxa, koła i wielokąta, uchwyty, przesuwanie, serializacja.
- `AnimationEditor` — klipy, klatki, odtwarzanie, prędkość, zapętlenie, serializacja.
- `TilemapEditTool` — pędzel, gumka, wypełnianie prostokąta, pociągnięcia, serializacja regionu.
- `UiEditor` — dodawanie paneli, etykiet i pasków, przesuwanie, przepinanie, trafianie myszą, serializacja.
- `ParticleEditor` — presety, emisja, restart, zapis i odczyt presetów.
- `AssetBrowser` — import z dysku, filtry po typie, folderze i tekście, przeciąganie.
- `DragDropController` — cele upuszczania z akceptacją lub odrzuceniem payloadu.
- `EditorContext` — spina wszystkie narzędzia i serializuje stan edytora.

## Systemy gameplayowe (`gameplay::gameplay_system`)

- `HealthComponent` — obrażenia, leczenie, tarcze, pancerz, odporności, blok, trafienia krytyczne, śmierć i wskrzeszenie.
- `StatBlock` — wartości bazowe i bonusy ze sprzętu, odporności zbiorcze.
- `StatusEffectSystem` — efekty z tikami obrażeń, mnożnikiem prędkości, stackowaniem i odświeżaniem.
- `CooldownSystem` — czas odnowienia, ładunki, mnożnik prędkości, reset.
- `ItemDatabase`/`Inventory` — stacki, waga, wartość, filtry, przenoszenie, sortowanie, transfer.
- `Equipment` — sloty, statystyki zbiorcze, efekty, zamiana, wymagania poziomu.
- `LootSystem` — tabele łupów, szanse, gwarantowane wpisy, seed, przekazanie do ekwipunku.
- `CheckpointSystem`, `AchievementSystem` — punkty kontrolne i osiągnięcia z progresem i callbackami.
- `DialogueSystem` — węzły, wybory, warunki, zmienne, zdarzenia.
- `InteractionSystem` — cele w zasięgu, najlepszy wybór, akcje jednorazowe, filtry.
- `BuffSystem` — wzmocnienia i osłabienia z obrażeniami na sekundę, mnożnikami i czasem trwania.
- `SkillSystem` — mana, cooldown, global cooldown, poziomy, efekty.
- `GameplayContext` — spina systemy i serializuje stan gry.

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
      core/       vector, event_bus, hash, log, time, random, scheduler, save_system,
                  serialization, game_save, engine, game_pipeline
      ecs/        entity, component, components, world
      physics/    physics_world, physics_system
      render/     render_types, renderer, draw_list, camera, software_renderer, particles,
                  lighting_system, sprite_renderer
      input/      input, input_system
      assets/     asset_manager, resource_manager
      audio/      audio_manager, audio_system
      animation/  easing, tween, animation, animation_controller, advanced_animation
      debug/      debug_overlay, debug_tools
      project/    project_format
      scene/      scene_manager, game_object, scene_flow
      script/     script_system
      tilemap/    tilemap, tilemap_system
      ai/         navigation, behavior_tree, dialogue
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
    .panel {
      background: #1f2937;
      padding: 16px;
      border-radius: 12px;
    }
    #title {
      color: #f8fafc;
      font-size: 28px;
    }
    row > button {
      background: #38bdf8;
      padding: 8px 16px;
    }
    .danger {
      background: #ef4444;
    }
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

| Składnia          | Znaczenie     |
| ----------------- | ------------- |
| `panel`           | tag           |
| `.panel`          | klasa         |
| `#play`           | identyfikator |
| `row > button`    | dziecko       |
| `scene button`    | potomek       |
| `button:hover`    | stan          |
| `li:nth-child(2)` | pozycja       |

### Tagi semantyczne

`game`, `scene`, `panel`, `label`, `button`, `row`, `column`, `grid`, `list`, `item`, `hud`,
`dialog`, `health`, `score`, `sprite`, `camera`, `prefab`, `style-sheet` oraz tagi niesemantyczne
(dowolny tag z `class`).

## Moduły silnika

| Moduł                         | Odpowiedzialność                                                                                      |
| ----------------------------- | ----------------------------------------------------------------------------------------------------- |
| `core::Engine`                | pętla gry, fixed step, fazy systemów                                                                  |
| `ecs::World`                  | encje, komponenty, hierarchia, schedule                                                               |
| `physics::PhysicsWorld`       | integracja, broadphase, kolizje, raycast                                                              |
| `render::DrawList`            | kolejka komend, warstwy, culling                                                                      |
| `render::Camera2D`            | zoom, shake, fade, flash, pan                                                                         |
| `render::ParticleEmitter`     | emisja, krzywe kolorów, presety                                                                       |
| `input::InputManager`         | klawiatura, mysz, dotyk, pady, akcje                                                                  |
| `animation::TweenManager`     | tweeny na getter/setterach, easingi                                                                   |
| `animation::AnimationLibrary` | klipy, atlasy, animator                                                                               |
| `assets::AssetManager`        | rejestr, kolejka ładowania, GC                                                                        |
| `audio::AudioManager`         | kanały, muzyka, fade in/out                                                                           |
| `core::SaveSystem`            | zapis/odczyt slotów, checksum                                                                         |
| `project::ProjectFormat`      | serializacja scen, import/export markup                                                               |
| `scene::SceneManager`         | sceny, przejścia (fade/slide/zoom/wipe), pauza                                                        |
| `tilemap::TileMap`            | warstwy kafli, tilesety, obiekty, kolizje, CSV/JSON                                                   |
| `plugin::PluginManager`       | pluginy, zależności, priorytety, cykl życia                                                           |
| `physics::PhysicsSystem`      | ciała, SAT, triggery, raycast, grawitacja                                                             |
| `render::Lighting2D`          | światła, okludery, cienie, ambient                                                                    |
| `render::ParticleSystem`      | emisja, konfiguracja, bursty, rysowanie                                                               |
| `render::SpriteRenderer`      | sprite'y, warstwy, sorting, culling                                                                   |
| `assets::ResourceManager`     | import, cache LRU, uchwyty, hot reload, GC                                                            |
| `script::ScriptSystem`        | lifecycle skryptów, API silnika, eventy, hot reload                                                   |
| `scene::Scene`                | obiekty gry, komponenty, tagi, grupy                                                                  |
| `tilemap::TileMapSystem`      | kafle, autotile, Tiled, animacje, kolizje                                                             |
| `ai::NavGrid`                 | ścieżki A*, flow field, unikanie przeszkód                                                            |
| `core::GamePipeline`          | jedna pętla: zasoby → input → skrypty → fizyka → nawigacja → animacja → światło → audio → UI → render |
| `frontend::FrontendRuntime`   | dokument, styl, layout, eventy UI                                                                     |
| `debug::DebugOverlay`         | statystyki, profiler, siatka, bounds                                                                  |
| `editor::SceneEditor`         | zaznaczanie, hierarchia, undo/redo, gizma, clipboard                                                  |
| `gameplay::GameplayContext`   | zdrowie, efekty, ekwipunek, łupy, dialogi, umiejętności                                               |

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

## GamePipeline — jedna pętla gry

```cpp
b2d::GamePipeline pipeline;
pipeline.setResolution(b2d::Vec2{1280, 720});

b2d::PipelineCallbacks callbacks;
callbacks.onUpdate = [](b2d::FrameContext& ctx) {
  if (ctx.paused) return;
  b2d::Vec2 axis = pipeline.input().moveVector("MoveRight", "MoveLeft");
  body->addVelocity(b2d::Vec2{axis.x * 240, 0});
};
callbacks.onDraw = [](b2d::FrameContext&) {
  pipeline.drawList().circle(b2d::Vec2{640, 360}, 24, b2d::Color::rgb(0x38bdf8));
};
pipeline.setCallbacks(callbacks);

while (running) pipeline.frame(deltaTime);
```

`frame()` prowadzi etapy w stałej kolejności: `Resources`, `Input`, `Scripts`, `Physics`, `Navigation`,
`Animation`, `Lighting`, `Audio`, `Ui`, `Render`. Każdy etap mierzy czas (`timings()`), można go
wyłączyć (`setStageEnabled`), a fizyka chodzi fixed stepem z limitem pod-kroków.

## Zasoby i skrypty

```cpp
pipeline.resources().importTexture("player", b2d::ImageCodec::checkerboard(64, 64, 8, a, b));
pipeline.resources().setHotReload(true);
pipeline.resources().setOnReload([](const std::string& id) { /* przebuduj sprite */ });
pipeline.resources().pollChanges();

auto id = pipeline.scripts().createScript("mover", "function update(dt) end", "lua");
pipeline.scripts().bindFunction(id, b2d::ScriptEvent::OnUpdate, [](b2d::ScriptContext&, const b2d::ScriptArgs&) {
  return b2d::ScriptValue::of(1.0);
});
```

## Testy

```bash
ctest --test-dir build -C Release --output-on-failure
```

14 zestawów: `engine`, `frontend`, `systems`, `lighting_assets`, `custom_markup`, `sprite_render`,
`game_object`, `physics_system`, `tilemap_system`, `animation_controller`, `final_stage`,
`lighting_ai`, `assets_script`, `game_pipeline`.

## Przykłady

```bash
build/examples/b2d_breakout              # pełna gra: paletka, piłka, cegły, cząstki, HUD, restart
build/examples/b2d_game_pipeline_demo    # wszystkie systemy w jednej pętli gry
build/examples/b2d_assets_script_demo    # zasoby, hot reload, skrypty
build/examples/b2d_lighting_ai_demo      # światła, cienie, nawigacja
build/examples/b2d_final_stage_demo      # cząstki, oświetlenie, animacje
build/examples/b2d_tilemap_animation_demo
build/examples/b2d_game_object_demo
build/examples/b2d_physics_demo
build/examples/b2d_sprite_demo
build/examples/b2d_custom_tags_demo
```
