# Changelog

All notable changes to this project are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project adheres to
[Semantic Versioning](https://semver.org/spec/v2.0.0.html). Versions are bumped in lockstep across every package
in `packages/*` — see <https://docs.krecik.tech/game-engine#releases>.

Sections are always present, even when empty, so tooling and humans look in the same place: `Added`, `Changed`,
`Deprecated`, `Removed`, `Fixed`, `Security`. Entries are grouped by area and reference the documentation page that
describes the behaviour, not the file that implements it.

## [Unreleased]

### Added

- Optimization block (`b2d/perf/optimization.hpp`): `ObjectPool`/`TypedPool`/`PooledHandle` (capacity, prewarm,
  trim, reuse counters), `FrustumCuller` (view, padding, per-command bounds, draw list culling), `QuadTree`
  (insert/update/remove, range and point queries, `visit`, stats) and `SpatialGrid` (hash cells, range and point
  queries), `BatchRenderer` (batch keys, merge stats, layer-ordered reorder, draw list apply), `TextureAtlas` plus
  `AtlasBuilder` (shelf packing, pages, UV rects, save round-trip), `ThreadPool` (worker pool, submit/complete
  callbacks, futures, tag cancellation), `AsyncAssetLoader` (concurrent loads, cancel, stats), `GarbageCollector`
  (mark/sweep with budget and thresholds), `FrameTimer` (delta time, fixed timestep, substep clamp, interpolation),
  `FrameLimiter` (VSync, FPS cap, uncapped, measured FPS) and `PerformanceMonitor` (frame window, budget breaches,
  labelled samples, save data). `OptimizationContext` wires culling, batching, timing and monitoring together.
- Networking block (`b2d/net/network_system.hpp`): `PacketBuffer`/`PacketSerializer` (binary encoding, checksum,
  sequence comparison), `ReliableQueue` (ack, resend, retry limit), transports `LoopbackTransport` (latency, jitter,
  loss), `UdpTransport` and `TcpTransport` (listen/accept, framing), `NetworkSession` (client-server peers, tick,
  broadcast, poll, stats, save data), `SnapshotBuffer`/`NetworkInterpolator` (snapshot history, interpolation,
  extrapolation), `ClientPrediction` (input history, rollback replay), `LagCompensator` (rewind, hit test),
  `RpcRegistry`, `NetworkEventBus`, `LobbySystem` and `NetworkObjectSync` (spawn, dirty collection, snapshots).
  `NetworkContext` drives session, RPC, events, lobby, sync, interpolation and prediction in one update.
- `cpp/tests/optimization_network_tests.cpp` (326 checks) and `cpp/examples/optimization_network_demo.cpp`
  (pooling, culling, atlas, batching, threads, async loading, GC, time stepping, networking, prediction, monitor).

### Added

- Editor block (`b2d/editor/editor_core.hpp`): `SceneEditor` with grid snapping, selection, hierarchy,
  clipboard (copy/cut/paste/duplicate), undo/redo via `CommandHistory` (grouping, capacity, merge window),
  `Gizmos` for move/rotate/scale, `ColliderEditor`, `AnimationEditor`, `TilemapEditTool` with brush strokes,
  region serialization and flood fill, `UiEditor`, `ParticleEditor`, `AssetBrowser` with filesystem import and
  filters, `DragDropController` and a serializable `EditorContext`.
- Gameplay block (`b2d/gameplay/gameplay_system.hpp`): `HealthComponent` with armor, resistances, shields,
  blocking and critical hits, `StatBlock`, `StatusEffectSystem`, `CooldownSystem`, `ItemDatabase`/`Inventory`,
  `Equipment`, `LootSystem`, `CheckpointSystem`, `AchievementSystem`, `DialogueSystem` with conditions,
  `InteractionSystem`, `BuffSystem`, `SkillSystem` and a serializable `GameplayContext`.
- `editor_gameplay_demo` example exercising the editor and gameplay APIs headlessly.
- `editor_gameplay_tests` suite (524 checks) covering both blocks.

### Changed

- `UiDocument::setResolution` creates its root widget on first use so editor and pipeline layouts resolve,
  and `UiDocument::clear` resets that state.
- `CommandHistory::undo`/`redo` copy the entry before running it, so grouped actions restore correctly.

- Save system block: `b2d::serializeValue`/`deserializeValue` with JSON, XML and binary formats,
  `SceneSerializer` (objects, hierarchy, tags, groups, components, physics bodies), `SaveGameSystem`
  slots, `CheckpointSystem`, `AutoSaveSystem`, `GameSettings` and the editable `ObjectRegistry` model.
- Debug/profiling block (`b2d/debug/debug_tools.hpp`): `FrameTimeMonitor`, `MemoryMonitor`,
  `CpuProfiler` + `ScopeTimer`, `GpuProfiler`, `DebugDraw` (colliders, bounds, raycasts, contacts,
  grid), `DebugConsole`, `ObjectInspector`, `DebugOverlay` and `ErrorLogger`.
- `save_debug_tests` suite (220 checks) registered in `cpp/tests/CMakeLists.txt`.

### Fixed

- `World::addComponent` now assigns the component type id, so `getComponent<T>()` returns the right
  instance for every `Component` subclass instead of colliding on the base type id.
- `GameObject::getComponent<T>()` matches components by type name, so unrelated component types no
  longer share a slot.
- XML serialization emits the `<?xml ...?>` prolog and no longer duplicates the root element.
- Binary serialization/deserialization round-trips nested arrays and objects.

### Added

- `engine.getStabilityReport()` and the `FEATURE_STATUS` registry: every feature carries a channel
  (`stable`, `experimental`, `internal`), a `since` version and a note; `isStable()` and `isExperimental()` answer
  the question in code instead of in prose. Documented on `#releases`.
- `registerDeprecation()`, `deprecate()`, `formatDeprecation()`, `deprecationReport()` plus
  `engine.warnDeprecated(id)`, which emits one log entry per deprecated id per session instead of one per frame.
- `scripts/versions.mjs` (`--check`, `--set=`, `--bump=`): lockstep version enforcement for the whole monorepo,
  including the `ENGINE_VERSION` constant and internal `@browser2d/*` dependency ranges.
- `scripts/release.mjs` (`--check`, `--dry-run`, `--artifacts`): release gate and artifact builder — test results,
  benchmark results, bundle report, API snapshot, checksums and generated release notes in one directory.
- `scripts/migrate.mjs`: command-line migration for project files and player saves (`--kind=project|save`,
  `--from=`, `--out=`, `--check`).
- A release-notes template, a technical-debt register and nine decision records, published on the docs site.
- Documentation pages `#releases` (channels, release procedure, artifacts) and `#debt` (technical debt and ADRs),
  both in Polish and English.
- `examples/determinism`: fixed-step determinism example for the TypeScript core — `runDeterministicDigest()` and
  `runFixedFrames()` return an FNV-1a digest of positions, phase order and component updates, guarded by golden
  values in `examples/determinism/expected.json`.
- `examples/native-core/native/b2d_native_example_async.cpp`: a second native host (`native-core-async`) with its own
  scene, seed and frame budget, so the C++ example contract is covered by more than one binary.
- `scripts/native-examples.mjs`, `scripts/examples-baseline.mjs`, `scripts/build-wasm.mjs` and `scripts/docs-check.mjs`:
  native example gate, fixture refresh, Emscripten build with an ABI smoke test, and a guard that fails when local
  documentation or a stale docs link reappears.
- `config/native.ts`: one place for CMake arguments, build targets and binary paths, shared by the npm scripts, CI
  and the tests.

- The C++ engine gains the blocks that complete the feature list: `render::Lighting2D` (lights, occluders,
  shadows, ambient), `render::ParticleSystem`, `render::SpriteRenderer`, `physics::PhysicsSystem` (SAT, triggers,
  raycasts), `tilemap::TileMapSystem`, `scene::Scene` with game objects, tags and groups, `input::InputSystem`
  with actions, `audio::AudioSystem`, `ui::UiSystem`, `animation::AnimationController`,
  `animation::AdvancedAnimator`, `ai::NavGrid` with A* and flow fields, `ai::BehaviorTree` and `ai::Dialogue`.
- `assets::ResourceManager`: import of textures, sounds, fonts and animations, generation-checked handles, LRU
  cache, texture compression (RLE and Deflate), file-change detection, hot reload with a stamp baseline, an asset
  browser with folders, and unused-asset collection.
- `script::ScriptSystem`: script lifecycle, the engine API exposed to scripts, an event bus, function bindings for
  Lua and C# style scripts, cross-script calls, script hot reload and per-script statistics.
- `core::GamePipeline`: the single entry point that runs every subsystem in one frame — `Resources`, `Input`,
  `Scripts`, `Physics`, `Navigation`, `Animation`, `Lighting`, `Audio`, `Ui`, `Render` — with a fixed timestep,
  per-stage timings, runtime statistics, stage toggles, scene-to-physics body bindings and a default script API.
- Ten native examples, including `b2d_game_pipeline_demo` (all systems in one loop) and
  `b2d_assets_script_demo` (resources, hot reload, scripts).

### Changed

- CI is split into `changes`, `native`, `wasm`, `verify`, `e2e` and `docs` jobs. The native job runs on Ubuntu, macOS
  and Windows (build, `ctest`, `bench_core`, `npm run examples:native`) and no job depends on a `docs/` directory any
  more; a fingerprint job skips the native and WASM work when their sources did not change.
- The native example targets are named after their binaries (`b2d_native_example`, `b2d_native_example_async`) and
  read their sources from `examples/native-core/native` through `B2D_EXAMPLE_DIR`.
- `package.json` of every workspace package now carries an explicit `version`, `private` flag, `exports` map and a
  pinned internal dependency, so `npm ci` can install the monorepo from the lockfile alone. `npm ci` failed before
  this change: the lockfile had no entries for `@browser2d/phaser-adapter`, `@browser2d/project-format` and
  `@browser2d/wasm-bridge`.
- The licence audit counts 308 packages after adding the workspace manifests (was 305); the CI gate and all
  documentation numbers were updated rather than loosened.

### Deprecated

- `scene.createSprite(asset, options)` → `scene.spawn("sprite", options)`, removed in 0.3.0.
- `engine.getDiagnostics().toJSON()` → `engine.getDiagnosticsReport()`, removed in 0.3.0.

Both are registered at start-up, so `engine.getDeprecations()` lists them without any application code.

### Removed

- The `docs/` directory and every relative link into it (`README.md`, `CHANGELOG.md`, `templates/plugin/README.md`,
  `scripts/release.mjs`, examples). Documentation lives only at <https://docs.krecik.tech/game-engine>.
- `docs/*` entries from `benchmarks/bundle-baseline.json`; the bundle budget no longer counts documentation pages.

### Fixed

- The C++ core did not compile with MSVC: `WorldEntry` was a distinct struct that `compose()` could not consume
  (`WorldEntry` is now `Transform`), `component.hpp` used `std::stable_sort` without `<algorithm>` and `hash.hpp`
  used `std::string` without `<string>`.
- `SceneSchedule::setOrder()` and `setPhase()` could leave the cached order stale; the schedule now sorts indices
  over a single buffer, bumps a `revision()` counter on every change and reports `has(id)` so re-adding a component
  updates its entry instead of duplicating it.
- `npm ci` on a clean checkout: the three package manifests that existed only as source folders are now real
  workspace packages with versions.
- Documentation search treated `kompatybilnosc` and `kompatybilność` as different terms; queries are now
  diacritic-insensitive (`ł` included).

- `Scene` and `ScriptComponent` were each defined twice (in `scene_manager.hpp` and `game_object.hpp`, and in
  `ecs/components.hpp` and `script_system.hpp`), so including both headers corrupted memory. The scene-manager class
  is now `FlowScene` and the script-system struct is `ScriptDescriptor`.
- `ResourceManager::importTexture("")` stored an import record under an empty id and handed back a handle to an
  unrelated slot; empty ids and failed allocations now return an invalid handle. `reload()` no longer keeps a
  reference into a vector it may reallocate, `pollChanges()` no longer mutates the map it iterates, and hot reload
  records a stamp baseline so files that existed before it was enabled are not reported as changed.
- `scripts/audit-licenses.mjs --check` reported a stale licence report whenever Prettier had reformatted it; the
  comparison now ignores table padding, and `npm run audit:licenses` formats the report it writes.
- `npm run verify` failed on `cpp/README.md` and `cpp/examples/breakout/ui/breakout.ui.html`, which Prettier had never
  formatted.

### Security

- No security fixes in this cycle. The policy for reporting vulnerabilities is documented on `#policy`.

## [0.1.0] - 2026-10-22

First public milestone: the whole MVP plus the extensions that were validated along the way. The engine is at
`API_LEVEL 1` and `API_STABILITY experimental` — 0.x carries no stability promise yet, and breaking changes land in a
minor until 1.0.0.

### Added

- **Engine core** — `createEngine()` with validated options, `start`/`stop`/`destroy`, scene registration and
  switching, and one Phaser `game` instance per engine (`#config`, `#lifecycle`).
- **Time** — `deltaTime` in seconds with `maxDeltaTime` clamping, `timeScale`, pause/resume, optional fixed step
  (`fixedStep: { hz, maxSteps }`, `Scene.fixedUpdate`, `fixedAlpha`), timers and intervals with cancellation, a seeded
  `Random`, and documented determinism limits (`#time`, `#determinism`).
- **Scenes** — `preload`/`create`/`update`/`shutdown`, scene data passing, restart, transitions, loading screen,
  and teardown that stops owned tweens, sounds and timers (`#scenes`).
- **Objects** — `GameObject` with hierarchy, world transforms, tags, groups, queries, deferred destroy and
  component/system ordering (`#objects`, `#hierarchy`, `#components`).
- **Rendering** — sprites, text, rectangles and ellipses through a `RenderPort`; the engine never talks to Phaser
  directly (`#render`, `#ports`).
- **Input** — action mapping over `KeyboardEvent.code`, pointer state, screen-to-world conversion, per-action
  key remapping with conflict detection (`#input`).
- **Physics** — Arcade colliders, overlaps, sensors, layers and masks, contact events, raycasts and area queries
  behind `PhysicsPort` (`#physics`).
- **Camera** — follow with smoothing, world bounds, zoom, shake/fade/flash (`#camera`).
- **Assets** — manifest with stable ids, licences and checksums, pipeline with statuses, cancellation, retry,
  refcounted holds, GC, size report and diagnostics (`#assets`).
- **Audio** — four channels, effective volume, mute, autoplay queue flushed by `unlock()`, per-scene ownership
  (`#audio`).
- **Animation** — 28 easings, property tweens, sequences, repeat/yoyo, frame animations, camera effects (`#animation`).
- **Project format** — versioned JSON (`formatVersion: 2`) with a v1 migration chain, reference validation,
  unknown-field preservation, checksummed envelope and atomic repository writes (`#json`).
- **Saves** — player progress separated from the project, checksums, corruption detection, adapters for memory,
  localStorage, IndexedDB, file system, HTTP and SQL (PostgreSQL and MySQL) (`#saves`, `#sql`).
- **Events** — typed event bus with error isolation and namespace support (`#events`).
- **Debugging** — fps overlay, log panel with filters, debug views (colliders, grid, axes, camera bounds) with
  per-adapter support detection, profiler markers, diagnostics report and export (`#debug`).
- **Plugins** — manifest with semver ranges, four extension points, dependency ordering, cycle detection, error
  budgets, namespaced events and storage (`#plugins`).
- **C++23 / WebAssembly** — optional bridge that never sits on the critical path, with a TypeScript fallback
  (`#wasm`, experimental).
- **Reference game** — a playable top-down game with HUD, menu, sound, save/restore and restart (`#example`).
- **Build and deployment** — separate dev/prod Vite configs, relative base path, `release.json` manifest, size
  budget with CI thresholds, self-contained export with seven hosting configs and a CSP hash, startup error screen
  with environment diagnostics (`#deploy`).
- **Quality** — 508 unit and integration tests, 17 benchmarks with a recorded baseline, three end-to-end suites
  (scenarios, device matrix, browser matrix), a licence audit gate and an API snapshot of 296 symbols
  (`#tests`, `#compat`).

### Changed

- Adapter isolation is enforced by ports; the public API does not re-export Phaser types except in
  `@browser2d/phaser-adapter`.
- The playground stores view state in the query string (`?example=…&lang=…`) instead of path routing.

### Deprecated

- Nothing at release time. The first deprecations arrive in `Unreleased`.

### Removed

- Nothing.

### Fixed

- Crystal pickup regression scenario counted objects by tag `crystal` while the scene tags them `collectible`; the
  scenario now asserts what the game actually does.
- Mute toggle and save-after-reload checks were timing-dependent and now poll for the state change.
- Startup error overlay was clipped at 220 px and hid the stack; it is scrollable and centred now.

### Security

- Strict CSP for exported builds: `script-src 'self' 'sha256-…'` with a hash computed from the inline boot script,
  `object-src 'none'`, `base-uri 'self'`, `form-action 'none'`.
- Imported project data is untrusted input: 14 limits, prototype-key rejection, reference validation, no `eval`
  anywhere on the startup path (`#policy`).

[Unreleased]: https://example.invalid/browser2d/compare/0.1.0...HEAD
[0.1.0]: https://example.invalid/browser2d/releases/tag/0.1.0
