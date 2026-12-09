#include "b2d/net/network_system.hpp"
#include "b2d/perf/optimization.hpp"

#include <cstdio>
#include <string>
#include <vector>

using namespace b2d;

namespace {

struct Bullet {
  Vec2 position{};
  Vec2 velocity{};
  bool active = false;
};

void printSection(const char* title) { std::printf("\n== %s ==\n", title); }

void runObjectPooling() {
  printSection("Object Pooling");
  TypedPool<Bullet> bullets(256);
  bullets.prewarm(64);
  std::printf("prewarmed=%zu available=%zu\n", bullets.live(), bullets.available());
  std::vector<Bullet*> live;
  for (int index = 0; index < 100; ++index) {
    Bullet* bullet = bullets.acquire();
    if (bullet == nullptr) continue;
    bullet->position = Vec2{static_cast<Scalar>(index), 0};
    bullet->velocity = Vec2{10, 0};
    bullet->active = true;
    live.push_back(bullet);
  }
  std::printf("acquired=%zu live=%zu available=%zu\n", live.size(), bullets.live(), bullets.available());
  for (Bullet* bullet : live) bullets.release(bullet);
  std::printf("after release live=%zu available=%zu\n", bullets.live(), bullets.available());
}

void runCullingAndPartitioning() {
  printSection("Frustum Culling + QuadTree + Spatial Grid");
  OptimizationContext context;
  context.setView(Rect{0, 0, 1280, 720});
  for (std::uint32_t id = 1; id <= 200; ++id) {
    const Scalar x = static_cast<Scalar>(id % 40) * Scalar{64};
    const Scalar y = static_cast<Scalar>(id / 40) * Scalar{64};
    context.quadtree.insert(id, Aabb::fromCenterSize(Vec2{x, y}, Vec2{32, 32}));
    context.grid.insert(id, Aabb::fromCenterSize(Vec2{x, y}, Vec2{32, 32}));
  }
  DrawList list;
  for (int index = 0; index < 300; ++index) {
    DrawCommand command;
    command.type = DrawCommandType::Sprite;
    command.sprite.textureId = index % 3 == 0 ? "tiles" : "heroes";
    command.sprite.frame = "f" + std::to_string(index % 4);
    command.sprite.destination = Rect{static_cast<Scalar>(index % 30) * Scalar{48},
                                      static_cast<Scalar>(index / 30) * Scalar{48}, 32, 32};
    list.push(command);
  }
  context.cullAndBatch(list);
  std::printf("draw commands before=%d after=%zu culled=%zu batches=%zu\n", 300, list.commands().size(),
              context.monitor.culled(), context.monitor.batches());
  const std::vector<std::uint32_t> hits = context.quadtree.query(Aabb::fromCenterSize(Vec2{200, 100}, Vec2{80, 80}));
  std::printf("quadtree nodes=%zu items=%zu query hits=%zu\n", context.quadtree.stats().nodes,
              context.quadtree.size(), hits.size());
  const std::vector<std::uint32_t> gridHits = context.grid.query(Aabb::fromCenterSize(Vec2{200, 100}, Vec2{80, 80}));
  std::printf("grid cells=%zu query hits=%zu\n", context.grid.cells(), gridHits.size());
}

void runAtlasAndBatching() {
  printSection("Texture Atlas + Batch Rendering");
  AtlasBuilder builder;
  builder.setTextureSize(Vec2{512, 512});
  builder.setPadding(2);
  for (int index = 0; index < 24; ++index) {
    builder.add("frame" + std::to_string(index), Vec2{48, 48});
  }
  const bool packed = builder.pack();
  std::printf("packed=%d\n", packed ? 1 : 0);
  const TextureAtlas atlas = builder.build("sprites.png");
  std::printf("atlas regions=%zu pages=%zu used=%.0fx%.0f\n", atlas.count(), builder.pageCount(),
              static_cast<double>(builder.usedSize().x), static_cast<double>(builder.usedSize().y));
  const AtlasFrame frame = atlas.frame("frame7");
  std::printf("frame7 source=(%.0f,%.0f %.0fx%.0f) texture=%s\n", static_cast<double>(frame.source.x),
              static_cast<double>(frame.source.y), static_cast<double>(frame.source.width),
              static_cast<double>(frame.source.height), frame.textureId.c_str());

  std::vector<DrawCommand> commands;
  for (int index = 0; index < 40; ++index) {
    DrawCommand command;
    command.type = DrawCommandType::Sprite;
    command.layer = index < 20 ? 0 : 1;
    command.sprite.textureId = index % 2 == 0 ? "sprites.png" : "ui.png";
    command.sprite.destination = Rect{static_cast<Scalar>(index) * Scalar{8}, 0, 8, 8};
    commands.push_back(command);
  }
  BatchRenderer batcher;
  batcher.batch(commands);
  const std::vector<DrawCommand> ordered = batcher.reorder(commands);
  std::printf("batches=%zu merged=%zu textures=%zu stateChanges=%zu ordered=%zu\n", batcher.stats().batches,
              batcher.stats().merged, batcher.stats().textures, batcher.stats().stateChanges, ordered.size());
}

void runThreadsAndAsyncLoading() {
  printSection("Multithreading + Async Asset Loading");
  ThreadPool pool(4);
  pool.start(4);
  std::atomic<int> processed{0};
  for (int index = 0; index < 64; ++index) {
    pool.submit("work", [&processed]() { processed.fetch_add(1); });
  }
  pool.waitIdle();
  pool.completeReady();
  std::printf("workers=%zu submitted=%zu completed=%zu processed=%d\n", pool.workerCount(), pool.stats().submitted,
              pool.stats().completed, processed.load());
  pool.stop(true);

  AsyncAssetLoader loader;
  loader.setMaxConcurrent(3);
  int loaded = 0;
  for (int index = 0; index < 12; ++index) {
    AsyncLoadRequest request;
    request.path = "asset_" + std::to_string(index);
    request.loader = [](const std::string& path) -> void* { return new int(static_cast<int>(path.size())); };
    request.onLoaded = [&loaded](std::uint64_t, void* data) {
      ++loaded;
      delete static_cast<int*>(data);
    };
    loader.request(request);
  }
  loader.waitAll();
  std::printf("async loaded=%d completed=%zu failed=%zu\n", loaded, loader.stats().completed, loader.stats().failed);
}

void runGarbageCollection() {
  printSection("Garbage Collection Management");
  GarbageCollector collector;
  collector.setThreshold(4096);
  for (std::uint32_t id = 1; id <= 32; ++id) collector.track(id, 256, "scene-object");
  collector.track(100u, 8192, "texture-cache");
  std::printf("tracked=%zu bytes=%zu shouldCollect=%d\n", collector.tracked(), collector.trackedBytes(),
              collector.shouldCollect() ? 1 : 0);
  const std::size_t freed = collector.collect(
      [](std::function<void(std::uint32_t)> mark) {
        for (std::uint32_t id = 1; id <= 16; ++id) mark(id);
      },
      [](const std::vector<std::uint32_t>& alive) { return alive.size(); });
  std::printf("freed=%zu remaining=%zu runs=%zu\n", freed, collector.tracked(), collector.runs());
}

void runTimeStepping() {
  printSection("Delta Time + Fixed Timestep + VSync + FPS Limit");
  TimeStepSettings settings;
  settings.fixedDelta = 1.0 / 60.0;
  settings.maxSubSteps = 5;
  FrameTimer timer(settings);
  int fixedSteps = 0;
  for (int frame = 0; frame < 120; ++frame) {
    const double frameTime = frame % 20 == 0 ? 1.0 / 30.0 : 1.0 / 60.0;
    timer.advance(frameTime);
    while (timer.stepFixed()) ++fixedSteps;
  }
  std::printf("frames=%llu elapsed=%.3fs fixedElapsed=%.3fs steps=%d fps=%.1f\n",
              static_cast<unsigned long long>(timer.frame()), timer.elapsed(), timer.fixedElapsed(), fixedSteps,
              timer.stats().fps);

  double clock = 0.0;
  double slept = 0.0;
  FrameLimiter limiter;
  limiter.setClock([&clock]() { return clock; });
  limiter.setSleeper([&slept](double seconds) { slept += seconds; });
  limiter.setVsync(true);
  limiter.setDisplayRefreshRate(60);
  for (int frame = 0; frame < 60; ++frame) {
    limiter.beginFrame();
    clock += 0.010;
    limiter.endFrame();
  }
  std::printf("vsync target=%.4fs sleptFrames=%llu averageFps=%.1f\n", limiter.targetDelta(),
              static_cast<unsigned long long>(limiter.sleptFrames()), limiter.averageFps());
  limiter.setVsync(false);
  limiter.setTargetFps(30);
  std::printf("fps cap target=%.4fs\n", limiter.targetDelta());
  (void)slept;
}

void runNetworking() {
  printSection("Networking: TCP/UDP, Client-Server, Lobby, RPC, Events");
  NetworkContext context;
  double clock = 0.0;
  context.setClock([&clock]() { return clock; });
  NetworkSettings settings;
  settings.transport = TransportKind::Loopback;
  settings.address = NetAddress{"127.0.0.1", 27015};
  settings.server = true;
  context.session.start(settings);
  std::printf("transport=%s server=%d tickInterval=%.4f\n", transportKindName(context.session.settings().transport),
              context.session.isServer() ? 1 : 0, context.session.tickInterval());

  const PeerId host = context.lobby.join(1u, "Host", true) ? 1u : nullPeer;
  const PeerId guest = context.lobby.join(2u, "Guest") ? 2u : nullPeer;
  context.lobby.setReady(guest, true);
  context.lobby.setScene("arena");
  std::printf("lobby players=%zu host=%u allReady=%d started=%d\n", context.lobby.count(), context.lobby.host(),
              context.lobby.allReady() ? 1 : 0, context.lobby.start() ? 1 : 0);
  (void)host;

  context.rpc.registerRpc("chat", [](const PacketBuffer& arguments, PeerId sender) {
    PacketBuffer readable = arguments;
    std::printf("  rpc chat from peer %u: %s\n", sender, readable.readString().c_str());
  });
  PacketBuffer chatArgs;
  chatArgs.writeString("hello from the client");
  const bool invoked = context.rpc.invoke("chat", chatArgs, guest);
  std::printf("  rpc invoked=%d\n", invoked ? 1 : 0);

  int events = 0;
  context.events.subscribe("player-joined", [&events](const NetworkEvent& event) {
    ++events;
    std::printf("  event %s payload=%zu bytes\n", event.name.c_str(), event.payload.size());
  });
  NetworkEvent joined;
  joined.name = "player-joined";
  joined.payload = {1u, 2u, 3u};
  context.events.dispatch(joined);
  std::printf("events dispatched=%zu\n", context.events.dispatched());

  const std::uint32_t objectId = context.sync.spawn("player", NetworkObjectState{});
  clock += 0.1;
  NetworkObjectState moved;
  moved.position = Vec2{12, 4};
  context.sync.update(objectId, moved);
  std::printf("sync objects=%zu dirty=%zu\n", context.sync.count(), context.sync.collectDirty().size());
}

void runPredictionAndLag() {
  printSection("Interpolation, Prediction, Lag Compensation");
  SnapshotBuffer buffer(1.0);
  for (int step = 0; step < 6; ++step) {
    NetworkObjectState state;
    state.objectId = 1;
    state.position = Vec2{static_cast<Scalar>(step) * Scalar{10}, 0};
    state.velocity = Vec2{100, 0};
    buffer.push(state, static_cast<double>(step) * 0.05);
  }
  NetworkObjectState sampled;
  const bool sampledOk = buffer.sample(1u, 0.125, sampled);
  std::printf("sample ok=%d\n", sampledOk ? 1 : 0);
  std::printf("snapshot samples=%zu interpolated x=%.2f\n", buffer.samples(1u), static_cast<double>(sampled.position.x));

  ClientPrediction prediction;
  prediction.setSimulate([](const Vec2& position, const Vec2&, const PredictedInput& input, double dt) {
    return position + input.move * static_cast<Scalar>(dt);
  });
  prediction.reset(Vec2{0, 0});
  PredictedInput input;
  input.move = Vec2{120, 0};
  for (int step = 0; step < 8; ++step) prediction.pushInput(input, 1.0 / 60.0);
  std::printf("predicted x=%.2f tick=%u pending=%zu\n", static_cast<double>(prediction.position().x), prediction.tick(),
              prediction.pendingInputs());
  const std::size_t replayed = prediction.reconcile(Vec2{0.0f, 0.0f}, 4u);
  std::printf("reconciled replayed=%zu rollbacks=%zu x=%.2f\n", replayed, prediction.rollbacks(),
              static_cast<double>(prediction.position().x));

  LagCompensator lag;
  NetworkObjectState state;
  state.objectId = 42;
  state.position = Vec2{0, 0};
  lag.record(42u, state, 1.0);
  state.position = Vec2{40, 0};
  lag.record(42u, state, 1.1);
  NetworkObjectState rewound;
  const bool rewoundOk = lag.rewind(42u, lag.rewindTime(1.2, 0.2), rewound);
  std::printf("rewind ok=%d\n", rewoundOk ? 1 : 0);
  std::printf("lag rewound x=%.2f at t=%.3f\n", static_cast<double>(rewound.position.x), lag.rewindTime(1.2, 0.2));
  std::printf("lag hit=%d\n", lag.hitTest(42u, Vec2{40, 0}, 1.1, 2.0f) ? 1 : 0);
}

void runPerformanceSummary() {
  printSection("Performance Monitor");
  double clock = 0.0;
  PerformanceMonitor monitor;
  monitor.setClock([&clock]() { return clock; });
  monitor.setFrameBudget(1.0 / 60.0);
  for (int frame = 0; frame < 120; ++frame) {
    monitor.beginFrame();
    clock += frame % 30 == 0 ? 0.024 : 0.0155;
    monitor.endFrame();
  }
  monitor.addSample("render", 0.006);
  monitor.addSample("physics", 0.002);
  monitor.addSample("network", 0.001);
  std::printf("frames=%llu average=%.4fs worst=%.4fs overBudget=%llu\n",
              static_cast<unsigned long long>(monitor.frames()), monitor.averageFrame(), monitor.worstFrame(),
              static_cast<unsigned long long>(monitor.overBudget()));
  for (const auto& sample : monitor.samples()) {
    std::printf("  %s=%.4fs\n", sample.first.c_str(), sample.second);
  }
}

}

int main() {
  std::printf("2D Engine - Optimization & Networking demo\n");
  runObjectPooling();
  runCullingAndPartitioning();
  runAtlasAndBatching();
  runThreadsAndAsyncLoading();
  runGarbageCollection();
  runTimeStepping();
  runNetworking();
  runPredictionAndLag();
  runPerformanceSummary();
  std::printf("\noptimization & networking demo finished\n");
  return 0;
}
