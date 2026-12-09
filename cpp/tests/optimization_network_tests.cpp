#include "b2d/net/network_system.hpp"
#include "b2d/perf/optimization.hpp"

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace b2d;

namespace {

int failures = 0;
int checks = 0;

void check(bool condition, const char* label) {
  ++checks;
  if (!condition) {
    ++failures;
    std::printf("FAIL: %s\n", label);
  }
}

void checkNear(double actual, double expected, double tolerance, const char* label) {
  ++checks;
  if (std::fabs(actual - expected) > tolerance) {
    ++failures;
    std::printf("FAIL: %s (expected %.6f got %.6f)\n", label, expected, actual);
  }
}

struct Particle {
  int id = 0;
  Vec2 position{};
  Vec2 velocity{};
  bool alive = false;
};

void testObjectPool() {
  TypedPool<Particle> pool(4);
  pool.prewarm(4);
  check(pool.available() == 4u, "prewarm fills the pool");
  Particle* first = pool.acquire();
  check(first != nullptr, "acquire returns an object");
  first->id = 7;
  first->alive = true;
  check(pool.live() == 1u, "live counter rises");
  check(pool.available() == 3u, "available counter falls");
  Particle* second = pool.acquire();
  check(second != nullptr && second != first, "second acquire is distinct");
  check(pool.release(first), "release accepts an owned object");
  check(pool.available() == 3u, "released object returns to the pool");
  Particle* third = pool.acquire();
  check(third == first, "pool reuses the released object");
  pool.release(second);
  pool.release(third);
  check(pool.live() == 0u, "all objects returned");
  Particle* overflow[8] = {};
  int acquired = 0;
  for (int index = 0; index < 8; ++index) {
    overflow[index] = pool.acquire();
    if (overflow[index] != nullptr) ++acquired;
  }
  check(acquired == 4, "pool never exceeds its capacity");
  for (int index = 0; index < 8; ++index) {
    if (overflow[index] != nullptr) pool.release(overflow[index]);
  }

  ObjectPool generic(8);
  generic.configure(8, []() -> void* { return new Particle(); });
  auto* raw = static_cast<Particle*>(generic.acquire());
  check(raw != nullptr, "generic pool creates objects");
  raw->alive = true;
  check(generic.release(raw), "generic pool releases");
  Particle* again = static_cast<Particle*>(generic.acquire());
  check(again == raw, "generic pool recycles the pointer");
  generic.release(again);
  check(generic.available() == 1u, "released object is available again");
  generic.trim(0);
  check(generic.available() == 0u, "trim empties the free list");
}

void testFrustumCulling() {
  FrustumCuller culler;
  culler.setView(Rect{0, 0, 100, 100});
  check(culler.visible(Aabb::fromCenterSize(Vec2{50, 50}, Vec2{10, 10})), "inside view is visible");
  check(!culler.visible(Aabb::fromCenterSize(Vec2{500, 50}, Vec2{10, 10})), "outside view is culled");
  check(culler.visible(Rect{-5, -5, 20, 20}), "overlapping view is visible");
  culler.setPadding(10);
  check(culler.visible(Rect{-8, 40, 4, 4}), "padding widens the view");
  culler.setPadding(0);
  culler.setEnabled(false);
  check(culler.visible(Rect{900, 900, 10, 10}), "disabled culler keeps everything");
  culler.setEnabled(true);

  DrawList list;
  DrawCommand inside;
  inside.type = DrawCommandType::Rect;
  inside.shape.rect = Rect{10, 10, 20, 20};
  list.push(inside);
  DrawCommand outside;
  outside.type = DrawCommandType::Rect;
  outside.shape.rect = Rect{400, 400, 20, 20};
  list.push(outside);
  DrawCommand hidden;
  hidden.type = DrawCommandType::Rect;
  hidden.shape.rect = Rect{20, 20, 5, 5};
  hidden.visible = false;
  list.push(hidden);
  const CullResult result = culler.cullDrawList(list);
  check(result.tested == 3u, "culler tests every command");
  check(result.visible == 1u, "culler keeps the visible command");
  check(result.culled == 2u, "culler drops the rest");
  check(list.commands()[1].visible == false, "culled command is marked invisible");
  check(list.commands()[0].visible == true, "visible command stays visible");

  std::vector<DrawCommand> commands;
  DrawCommand sprite;
  sprite.type = DrawCommandType::Sprite;
  sprite.sprite.destination = Rect{0, 0, 32, 32};
  commands.push_back(sprite);
  DrawCommand far;
  far.type = DrawCommandType::Sprite;
  far.sprite.destination = Rect{2000, 0, 32, 32};
  commands.push_back(far);
  check(culler.cullCommands(commands) == 1u, "command vector culls off-screen sprites");
}

void testQuadTree() {
  QuadTree tree;
  tree.build(Aabb::fromCenterSize(Vec2{0, 0}, Vec2{200, 200}), 5, 2);
  for (std::uint32_t id = 1; id <= 20; ++id) {
    const Scalar offset = static_cast<Scalar>(id) * Scalar{4};
    check(tree.insert(id, Aabb::fromCenterSize(Vec2{offset, offset}, Vec2{4, 4})), "quadtree accepts items");
  }
  check(tree.size() == 20u, "quadtree holds every item");
  check(tree.stats().nodes > 1u, "quadtree splits into nodes");
  check(!tree.insert(99, Aabb::fromCenterSize(Vec2{9000, 9000}, Vec2{4, 4})), "quadtree rejects out of bounds");

  const std::vector<std::uint32_t> near = tree.query(Aabb::fromCenterSize(Vec2{0, 0}, Vec2{20, 20}));
  check(!near.empty(), "quadtree query finds neighbours");
  const std::vector<std::uint32_t> point = tree.query(Vec2{8, 8}, Scalar{2});
  check(!point.empty(), "point query finds the item");

  check(tree.contains(5u), "contains reports a tracked id");
  check(tree.remove(5u), "remove drops an item");
  check(!tree.contains(5u), "removed item is gone");
  check(tree.size() == 19u, "size drops after removal");
  check(tree.update(6u, Aabb::fromCenterSize(Vec2{80, 80}, Vec2{4, 4})), "update re-inserts an item");
  const std::vector<std::uint32_t> moved = tree.query(Aabb::fromCenterSize(Vec2{80, 80}, Vec2{6, 6}));
  check(!moved.empty(), "moved item is found at its new spot");
  check(tree.all().size() == 19u, "all() lists every id");
  tree.clear();
  check(tree.size() == 0u, "clear empties the tree");

  std::vector<QuadTreeItem> items;
  for (std::uint32_t id = 1; id <= 8; ++id) {
    QuadTreeItem item;
    item.id = id;
    item.bounds = Aabb::fromCenterSize(Vec2{static_cast<Scalar>(id) * Scalar{2}, 0}, Vec2{2, 2});
    items.push_back(item);
  }
  tree.rebuild(items);
  check(tree.size() == 8u, "rebuild inserts a batch");
  int visited = 0;
  tree.visit(Aabb::fromCenterSize(Vec2{0, 0}, Vec2{100, 100}), [&visited](std::uint32_t, const Aabb&) { ++visited; });
  check(visited == 8, "visit walks every overlapping item");
}

void testSpatialGrid() {
  SpatialGrid grid;
  grid.configure(32, Aabb::fromCenterSize(Vec2{0, 0}, Vec2{512, 512}));
  for (std::uint32_t id = 1; id <= 10; ++id) {
    grid.insert(id, Aabb::fromCenterSize(Vec2{static_cast<Scalar>(id) * Scalar{20}, 0}, Vec2{8, 8}));
  }
  check(grid.size() == 10u, "grid holds every item");
  check(grid.cells() > 0u, "grid creates cells");
  const std::vector<std::uint32_t> near = grid.query(Aabb::fromCenterSize(Vec2{20, 0}, Vec2{12, 12}));
  check(!near.empty(), "grid query returns candidates");
  check(grid.remove(1u), "grid removes an item");
  check(grid.size() == 9u, "grid size drops");
  check(grid.update(2u, Aabb::fromCenterSize(Vec2{200, 200}, Vec2{8, 8})), "grid updates an item");
  const std::vector<std::uint32_t> moved = grid.query(Vec2{200, 200});
  check(!moved.empty(), "grid point query finds the moved item");
  grid.clear();
  check(grid.size() == 0u, "grid clear empties everything");
}

void testBatchRenderer() {
  std::vector<DrawCommand> commands;
  for (int index = 0; index < 6; ++index) {
    DrawCommand command;
    command.type = DrawCommandType::Sprite;
    command.layer = index % 2;
    command.depth = static_cast<Scalar>(index);
    command.sprite.textureId = index % 2 == 0 ? "atlas" : "extra";
    command.sprite.frame = index % 2 == 0 ? "hero" : "tile";
    command.sprite.destination = Rect{static_cast<Scalar>(index) * Scalar{16}, 0, 16, 16};
    commands.push_back(command);
  }
  BatchRenderer batcher;
  const std::vector<BatchGroup> groups = batcher.batch(commands);
  check(!groups.empty(), "batcher produces groups");
  check(batcher.stats().input == 6u, "batcher counts input commands");
  check(batcher.stats().merged >= 1u, "batcher merges equal keys");
  check(batcher.stats().textures == 2u, "batcher counts textures");
  const std::vector<DrawCommand> reordered = batcher.reorder(commands);
  check(reordered.size() == 6u, "reorder keeps every visible command");
  bool layersOrdered = true;
  for (std::size_t index = 1; index < reordered.size(); ++index) {
    if (reordered[index - 1u].layer > reordered[index].layer) layersOrdered = false;
  }
  check(layersOrdered, "reorder groups by layer");
  batcher.setEnabled(false);
  const std::vector<DrawCommand> unchanged = batcher.reorder(commands);
  check(unchanged.size() == 6u, "disabled batcher leaves the order alone");

  DrawList list;
  DrawCommand visible;
  visible.type = DrawCommandType::Rect;
  visible.shape.rect = Rect{0, 0, 10, 10};
  list.push(visible);
  DrawCommand hidden;
  hidden.type = DrawCommandType::Rect;
  hidden.visible = false;
  list.push(hidden);
  batcher.setEnabled(true);
  batcher.apply(list);
  check(list.commands().size() == 1u, "apply drops invisible commands");
}

void testTextureAtlas() {
  TextureAtlas atlas;
  atlas.setTexture("atlas.png", Vec2{256, 256});
  check(atlas.add("hero", Rect{0, 0, 32, 32}), "atlas accepts a region");
  check(atlas.add("enemy", Rect{32, 0, 32, 32}, Vec2{0.5f, 1.0f}), "atlas accepts a second region");
  check(atlas.count() == 2u, "atlas counts regions");
  check(atlas.has("hero"), "atlas has the region");
  const AtlasFrame frame = atlas.frame("enemy");
  check(frame.textureId == "atlas.png", "frame keeps the texture id");
  checkNear(frame.source.x, 32.0, 0.001, "frame keeps the source rect");
  checkNear(frame.pivot.y, 1.0, 0.001, "frame keeps the pivot");
  const Rect uv = atlas.uvRect("hero");
  checkNear(uv.width, 32.0 / 256.0, 0.001, "uv rect is normalised");
  check(atlas.remove("hero"), "atlas removes a region");
  check(!atlas.has("hero"), "removed region is gone");
  const SaveValue saved = atlas.serialize();
  TextureAtlas restored;
  check(restored.deserialize(saved), "atlas round-trips through save data");
  check(restored.count() == 1u, "restored atlas keeps its regions");
  check(restored.has("enemy"), "restored atlas keeps names");

  AtlasBuilder builder;
  builder.setTextureSize(Vec2{256, 256});
  builder.setPadding(1);
  for (int index = 0; index < 8; ++index) {
    builder.add("tile" + std::to_string(index), Vec2{32, 32});
  }
  check(builder.pack(), "atlas builder packs entries");
  check(builder.count() == 8u, "builder places every region");
  check(builder.pageCount() >= 1u, "builder produces at least one page");
  check(builder.usedSize().x > Scalar{0}, "builder reports a used size");
  const TextureAtlas built = builder.build("sheet.png");
  check(built.count() == 8u, "builder builds a usable atlas");
  check(!builder.page(0).empty(), "builder exposes its first page");
}

void testThreadPool() {
  ThreadPool pool(2);
  pool.start(2);
  check(pool.running(), "thread pool starts");
  check(pool.workerCount() == 2u, "thread pool spawns workers");
  std::atomic<int> counter{0};
  for (int index = 0; index < 16; ++index) {
    pool.submit("job", [&counter]() { counter.fetch_add(1); });
  }
  pool.waitIdle();
  pool.completeReady();
  check(counter.load() == 16, "every submitted task ran");
  check(pool.stats().completed == 16u, "pool counts completed tasks");
  check(pool.stats().submitted == 16u, "pool counts submitted tasks");

  std::atomic<int> completed{0};
  pool.submit("with-complete", []() {}, [&completed]() { completed.fetch_add(1); });
  pool.waitIdle();
  pool.completeReady();
  check(completed.load() == 1, "completion callback fires on the main thread");

  std::future<int> future = pool.submitFuture<int>([]() { return 42; });
  check(future.get() == 42, "submitFuture returns a value");
  pool.stop(true);
  check(!pool.running(), "thread pool stops");
}

void testAsyncLoader() {
  AsyncAssetLoader loader;
  loader.setMaxConcurrent(2);
  int loaded = 0;
  int failed = 0;
  for (int index = 0; index < 4; ++index) {
    AsyncLoadRequest request;
    request.path = "asset" + std::to_string(index);
    request.loader = [](const std::string& path) -> void* {
      return path.empty() ? nullptr : new int(static_cast<int>(path.size()));
    };
    request.onLoaded = [&loaded](std::uint64_t, void* data) {
      ++loaded;
      delete static_cast<int*>(data);
    };
    request.onFailed = [&failed](std::uint64_t, const std::string&) { ++failed; };
    loader.request(request);
  }
  loader.waitAll();
  check(loaded == 4, "async loader reports every load");
  check(failed == 0, "async loader reports no failures");
  check(!loader.loading(), "async loader drains its queue");
  check(loader.stats().completed == 4u, "async loader counts completions");

  AsyncLoadRequest broken;
  broken.path = "missing";
  broken.loader = [](const std::string&) -> void* { return nullptr; };
  broken.onFailed = [&failed](std::uint64_t, const std::string&) { ++failed; };
  loader.request(broken);
  loader.waitAll();
  check(failed == 1, "async loader reports a failed load");
  check(loader.stats().failed == 1u, "async loader counts failures");

  AsyncAssetLoader idle;
  idle.setMaxConcurrent(1);
  AsyncLoadRequest pendingRequest;
  pendingRequest.path = "later";
  pendingRequest.loader = [](const std::string&) -> void* { return new int(1); };
  pendingRequest.onLoaded = [](std::uint64_t, void* data) { delete static_cast<int*>(data); };
  const std::uint64_t id = idle.request(pendingRequest);
  check(id != 0u, "pending request gets an id");
  idle.cancel(id);
  idle.waitAll();
  check(!idle.loading(), "cancelled loader drains");
}

void testGarbageCollector() {
  GarbageCollector collector;
  collector.setThreshold(1000);
  for (std::uint32_t id = 1; id <= 5; ++id) collector.track(id, 100, "texture");
  check(collector.tracked() == 5u, "collector tracks objects");
  check(collector.trackedBytes() == 500u, "collector sums bytes");
  check(collector.bytesOf("texture") == 500u, "collector sums bytes by category");
  check(!collector.shouldCollect(), "collector respects the threshold");
  collector.track(6u, 900, "mesh");
  check(collector.shouldCollect(), "collector asks for a run above the threshold");
  collector.mark(1u);
  collector.mark(2u);
  check(collector.unmarked().size() == 4u, "unmarked reports unreachable ids");
  std::vector<std::uint32_t> swept;
  const std::size_t freed = collector.collect(
      [](std::function<void(std::uint32_t)> mark) {
        mark(1u);
        mark(2u);
      },
      [&swept](const std::vector<std::uint32_t>& alive) {
        swept = alive;
        return alive.size();
      });
  check(freed == 4u, "collector reports freed objects");
  check(swept.size() == 4u, "sweeper receives the unreachable ids");
  check(collector.tracked() == 2u, "collector drops swept objects");
  check(collector.runs() == 1u, "collector counts runs");
  check(collector.collected() == 4u, "collector accumulates freed objects");
  check(collector.untrack(1u), "collector untracks on demand");
  check(collector.tracked() == 1u, "untracked object is gone");
}

void testTimeStep() {
  TimeStepSettings settings;
  settings.fixedDelta = 1.0 / 60.0;
  settings.maxFrameDelta = 0.25;
  settings.maxSubSteps = 4;
  FrameTimer timer(settings);
  timer.advance(1.0 / 60.0);
  checkNear(timer.delta(), 1.0 / 60.0, 0.0001, "delta equals the frame time");
  checkNear(timer.stats().fps, 60.0, 0.5, "fps follows the delta");
  check(timer.frame() == 1u, "frame counter advances");
  check(timer.stepFixed(), "fixed step fires when the accumulator is full");
  check(!timer.stepFixed(), "fixed step stops when the accumulator empties");
  timer.advance(1.0);
  checkNear(timer.delta(), 0.25, 0.0001, "delta is clamped to the maximum");
  int steps = 0;
  while (timer.stepFixed()) ++steps;
  check(steps <= 4, "fixed steps are capped by maxSubSteps");
  check(timer.stats().droppedSubSteps >= 0, "dropped substeps are tracked");
  check(timer.interpolation() >= 0.0 && timer.interpolation() <= 1.0, "interpolation stays in range");

  TimeStepSettings scaled = settings;
  scaled.timeScale = 0.5;
  FrameTimer slow(scaled);
  slow.advance(0.1);
  checkNear(slow.delta(), 0.05, 0.0001, "time scale scales the delta");
  slow.reset();
  check(slow.frame() == 0u, "reset clears the timer");
}

void testFrameLimiter() {
  double clock = 0.0;
  double slept = 0.0;
  FrameLimiter limiter;
  limiter.setClock([&clock]() { return clock; });
  limiter.setSleeper([&slept](double seconds) { slept += seconds; });
  limiter.setVsync(false);
  limiter.setTargetFps(60);
  checkNear(limiter.targetDelta(), 1.0 / 60.0, 0.0001, "target delta follows the fps cap");
  clock = 1.0;
  limiter.beginFrame();
  clock += 0.010;
  limiter.endFrame();
  limiter.beginFrame();
  clock += 0.010;
  limiter.endFrame();
  checkNear(slept, (1.0 / 60.0 - 0.010) * 2.0, 0.001, "limiter sleeps the remaining frame time");
  check(limiter.sleptFrames() == 2u, "limiter counts slept frames");
  checkNear(limiter.measuredFps(), 100.0, 1.0, "limiter measures the frame rate");
  check(limiter.averageFps() > 0.0, "limiter averages the frame rate");
  limiter.setUncapped(true);
  checkNear(limiter.targetDelta(), 0.0, 0.0001, "uncapped mode has no target");
  limiter.setUncapped(false);
  limiter.setVsync(true);
  limiter.setDisplayRefreshRate(144);
  limiter.setTargetFps(0);
  checkNear(limiter.targetDelta(), 1.0 / 144.0, 0.0001, "vsync follows the refresh rate");
  limiter.setTargetFps(30);
  checkNear(limiter.targetDelta(), 1.0 / 30.0, 0.0001, "explicit fps cap wins over vsync");
}

void testPerformanceMonitor() {
  double clock = 0.0;
  PerformanceMonitor monitor;
  monitor.setClock([&clock]() { return clock; });
  monitor.setWindow(8);
  monitor.setFrameBudget(1.0 / 60.0);
  for (int index = 0; index < 4; ++index) {
    monitor.beginFrame();
    clock += index == 3 ? 0.05 : 0.01;
    monitor.endFrame();
  }
  check(monitor.frames() == 4u, "monitor counts frames");
  checkNear(monitor.lastFrame(), 0.05, 0.0001, "monitor records the last frame");
  checkNear(monitor.worstFrame(), 0.05, 0.0001, "monitor records the worst frame");
  check(monitor.averageFrame() > 0.0, "monitor averages frames");
  check(monitor.overBudget() == 1u, "monitor counts budget breaches");
  monitor.addSample("render", 0.004);
  monitor.addSample("physics", 0.002);
  monitor.addSample("render", 0.005);
  check(monitor.samples().size() == 2u, "monitor keeps one sample per label");
  monitor.recordCulled(12);
  monitor.recordBatches(3);
  monitor.recordPools(5, 7);
  check(monitor.culled() == 12u, "monitor counts culled objects");
  check(monitor.batches() == 3u, "monitor stores the batch count");
  check(monitor.pooledLive() == 5u, "monitor stores live pooled objects");
  check(monitor.serialize().isObject(), "monitor serialises");
  monitor.reset();
  check(monitor.frames() == 0u, "monitor resets");
}

void testOptimizationContext() {
  OptimizationContext context;
  context.setView(Rect{0, 0, 640, 360});
  check(context.quadtree.size() == 0u, "context builds an empty quadtree");
  context.culler.setPadding(0);
  DrawList list;
  DrawCommand visible;
  visible.type = DrawCommandType::Sprite;
  visible.sprite.textureId = "hero";
  visible.sprite.destination = Rect{10, 10, 32, 32};
  list.push(visible);
  DrawCommand offscreen;
  offscreen.type = DrawCommandType::Sprite;
  offscreen.sprite.textureId = "hero";
  offscreen.sprite.destination = Rect{2000, 10, 32, 32};
  list.push(offscreen);
  context.cullAndBatch(list);
  check(context.monitor.culled() == 1u, "context records culled commands");
  check(list.commands().size() == 1u, "context leaves only visible commands");
  const SaveValue saved = context.serialize();
  check(saved.isObject(), "context serialises");
  OptimizationContext restored;
  check(restored.deserialize(saved), "context restores from save data");
  checkNear(restored.culler.view().size().x, 640.0, 0.001, "restored culler keeps its view");
}

void testPacketBuffer() {
  PacketBuffer buffer;
  buffer.writeByte(0x12);
  buffer.writeU16(0xBEEF);
  buffer.writeU32(0xDEADBEEFu);
  buffer.writeU64(0x1122334455667788ull);
  buffer.writeFloat(1.5f);
  buffer.writeDouble(2.25);
  buffer.writeBool(true);
  buffer.writeString("hello");
  buffer.writeVec2(Vec2{3.5f, -4.5f});
  check(buffer.size() > 0u, "buffer grows while writing");
  check(buffer.readByte() == 0x12, "byte round-trips");
  check(buffer.readU16() == 0xBEEF, "u16 round-trips");
  check(buffer.readU32() == 0xDEADBEEFu, "u32 round-trips");
  check(buffer.readU64() == 0x1122334455667788ull, "u64 round-trips");
  checkNear(buffer.readFloat(), 1.5, 0.0001, "float round-trips");
  checkNear(buffer.readDouble(), 2.25, 0.0001, "double round-trips");
  check(buffer.readBool(), "bool round-trips");
  check(buffer.readString() == "hello", "string round-trips");
  const Vec2 point = buffer.readVec2();
  checkNear(point.x, 3.5, 0.0001, "vec2 x round-trips");
  checkNear(point.y, -4.5, 0.0001, "vec2 y round-trips");
  check(buffer.valid(), "buffer stays valid while reading");
  check(buffer.exhausted(), "buffer reports exhaustion");
  const std::uint8_t overflow = buffer.readByte();
  check(overflow == 0u, "reading past the end yields zero");
  check(!buffer.valid(), "reading past the end invalidates the buffer");
}

void testPacketSerializer() {
  Packet packet;
  packet.header.kind = PacketKind::Data;
  packet.header.channel = ChannelKind::Reliable;
  packet.header.sequence = 17;
  packet.header.ack = 3;
  packet.payload = {1u, 2u, 3u, 4u};
  const std::vector<std::uint8_t> bytes = PacketSerializer::encode(packet);
  check(bytes.size() == 20u + 4u, "encoder writes header, payload and checksum");
  Packet decoded;
  check(PacketSerializer::decode(bytes, decoded), "packet decodes");
  check(decoded.header.sequence == 17u, "decoded sequence matches");
  check(decoded.header.ack == 3u, "decoded ack matches");
  check(decoded.payload.size() == 4u, "decoded payload matches");
  check(decoded.header.kind == PacketKind::Data, "decoded kind matches");
  check(decoded.header.channel == ChannelKind::Reliable, "decoded channel matches");
  std::vector<std::uint8_t> corrupted = bytes;
  corrupted[4] ^= 0xFFu;
  Packet ignored;
  check(!PacketSerializer::decode(corrupted, ignored), "checksum rejects corrupted packets");
  check(!PacketSerializer::decode({1u, 2u}, ignored), "short packets are rejected");
  check(PacketSerializer::isNewer(10u, 5u), "newer sequence detected");
  check(!PacketSerializer::isNewer(5u, 10u), "older sequence rejected");
  check(PacketSerializer::isNewer(0u, 0xFFFFFFFFu), "sequence wraps correctly");
}

void testReliableQueue() {
  ReliableQueue queue(0.1);
  queue.setMaxRetries(3);
  const std::uint32_t first = queue.push({1u}, 0.0);
  const std::uint32_t second = queue.push({2u}, 0.0);
  check(first == 1u && second == 2u, "queue assigns increasing sequences");
  check(queue.pending() == 2u, "queue holds pending packets");
  check(queue.collectResend(0.05).empty(), "queue waits for the timeout");
  const std::vector<std::uint32_t> resend = queue.collectResend(0.2);
  check(resend.size() == 2u, "queue resends after the timeout");
  check(queue.resends() == 2u, "queue counts resends");
  check(queue.acknowledge(first), "queue acknowledges a packet");
  check(queue.pending() == 1u, "acknowledged packet leaves the queue");
  check(!queue.acknowledge(first), "duplicate ack is rejected");
  for (int index = 0; index < 5; ++index) {
    const std::vector<std::uint32_t> retried = queue.collectResend(1.0 + static_cast<double>(index));
    (void)retried;
  }
  check(queue.dropped() > 0u, "queue drops packets past the retry limit");
  queue.clear();
  check(queue.pending() == 0u, "queue clear empties everything");
}

void testLoopbackTransport() {
  LoopbackTransport transport;
  check(transport.open(NetAddress{"127.0.0.1", 9000}), "loopback transport opens");
  check(transport.open(), "transport reports open");
  check(transport.kind() == TransportKind::Loopback, "transport reports its kind");
  transport.setSimulatedLatency(0.1);
  check(transport.send(NetAddress{"127.0.0.1", 9001}, {1u, 2u, 3u}), "transport accepts a send");
  check(transport.queued() == 1u, "sent packet is queued");
  NetAddress from;
  std::vector<std::uint8_t> bytes;
  check(!transport.receive(from, bytes), "latency delays delivery");
  transport.poll(0.05);
  check(!transport.receive(from, bytes), "packet still in flight");
  transport.poll(0.1);
  check(transport.receive(from, bytes), "packet arrives after the latency");
  check(bytes.size() == 3u, "received bytes match");
  check(from.port == 9000, "sender address is recorded");
  check(transport.delivered() == 1u, "transport counts deliveries");

  LoopbackTransport lossy;
  check(lossy.open(NetAddress{"127.0.0.1", 9100}), "lossy transport opens");
  lossy.setSimulatedLoss(1.0);
  lossy.setSeed(12345u);
  check(lossy.send(NetAddress{"127.0.0.1", 9101}, {1u}), "lossy transport accepts a send");
  lossy.poll(1.0);
  check(!lossy.receive(from, bytes), "simulated loss drops the packet");
  check(lossy.lost() == 1u, "transport counts losses");

  LoopbackTransport injected;
  check(injected.open(NetAddress{"127.0.0.1", 9200}), "injecting transport opens");
  injected.inject(NetAddress{"127.0.0.1", 9201}, {9u});
  check(injected.receive(from, bytes), "injected packet is delivered");
  injected.close();
  check(!injected.open(), "transport closes");
}

void testNetworkSession() {
  double clock = 0.0;
  NetworkSettings settings;
  settings.transport = TransportKind::Loopback;
  settings.address = NetAddress{"127.0.0.1", 27015};
  settings.tickRate = 30.0;
  settings.server = true;
  NetworkSession session;
  session.setClock([&clock]() { return clock; });
  check(session.start(settings), "session starts");
  check(session.running(), "session reports running");
  check(session.isServer(), "session knows it is a server");
  checkNear(session.tickInterval(), 1.0 / 30.0, 0.0001, "tick interval follows the tick rate");
  const PeerId peer = session.connect(NetAddress{"127.0.0.1", 27016});
  check(peer != nullPeer, "session allocates a peer");
  check(session.connected(peer), "peer becomes connected");
  check(session.peerCount() == 1u, "session counts peers");
  const PeerInfo* info = session.peer(peer);
  check(info != nullptr && info->address.port == 27016, "peer keeps its address");
  check(session.send(peer, {1u, 2u}), "session sends a payload");
  check(session.stats().packetsSent > 0u, "session counts sent packets");
  std::vector<Packet> packets;
  const std::vector<PeerId> polled = session.pollPackets(packets);
  check(!polled.empty(), "session reports the sender");
  check(!packets.empty(), "session delivers the packet back");
  clock += 1.0;
  session.update(0.5);
  check(session.serverTick() > 0u, "server tick advances");
  check(session.broadcast({3u}), "session broadcasts");
  check(session.serialize().isObject(), "session serialises");
  check(session.disconnect(peer), "session disconnects a peer");
  check(!session.connected(peer), "disconnected peer is no longer connected");
  check(session.peerCount() <= 1u, "disconnect shrinks the peer list");
  session.stop();
  check(!session.running(), "session stops");
}

void testSnapshotInterpolation() {
  SnapshotBuffer buffer(1.0);
  NetworkObjectState first;
  first.objectId = 1;
  first.position = Vec2{0, 0};
  buffer.push(first, 0.0);
  NetworkObjectState second = first;
  second.position = Vec2{10, 0};
  buffer.push(second, 0.1);
  check(buffer.objects() == 1u, "buffer tracks one object");
  check(buffer.samples(1u) == 2u, "buffer keeps both samples");
  NetworkObjectState sampled;
  check(buffer.sample(1u, 0.05, sampled), "buffer samples between snapshots");
  checkNear(sampled.position.x, 5.0, 0.001, "interpolation is linear");
  check(buffer.sample(1u, 0.2, sampled), "buffer clamps beyond the last sample");
  checkNear(sampled.position.x, 10.0, 0.001, "clamped sample is the latest");
  check(buffer.latest(1u, sampled), "buffer returns the latest state");
  buffer.prune(0.5);
  check(buffer.samples(1u) <= 2u, "prune keeps a minimal history");
  buffer.clear();
  check(buffer.objects() == 0u, "buffer clears");

  NetworkInterpolator interpolator;
  SnapshotBuffer live(1.0);
  double clock = 1.0;
  interpolator.setClock([&clock]() { return clock; });
  interpolator.setBuffer(&live);
  InterpolationSettings settings;
  settings.interpolationDelay = 0.1;
  settings.extrapolate = false;
  interpolator.setSettings(settings);
  NetworkObjectState state;
  state.objectId = 5;
  state.position = Vec2{0, 0};
  state.velocity = Vec2{4, 0};
  live.push(state, 0.5);
  state.position = Vec2{4, 0};
  live.push(state, 0.6);
  NetworkObjectState out;
  check(interpolator.interpolate(5u, out), "interpolator produces a state");
  check(out.position.x >= Scalar{0}, "interpolated position is sane");
  checkNear(interpolator.interpolatePosition(state, state, 0.5f).x, 4.0, 0.001, "position helper blends");
  checkNear(interpolator.interpolateAngle(0.0f, 3.14159f, 0.5f), 1.5708, 0.01, "angle helper blends");
}

void testPredictionAndLag() {
  ClientPrediction prediction;
  prediction.setSimulate([](const Vec2& position, const Vec2&, const PredictedInput& input, double dt) {
    return position + input.move * static_cast<Scalar>(dt);
  });
  prediction.reset(Vec2{0, 0});
  PredictedInput input;
  input.move = Vec2{10, 0};
  for (int index = 0; index < 5; ++index) prediction.pushInput(input, 0.1);
  check(prediction.tick() == 5u, "prediction advances the tick");
  checkNear(prediction.position().x, 5.0, 0.001, "prediction integrates the input");
  check(prediction.pendingInputs() == 5u, "prediction keeps its history");
  check(prediction.reconcile(Vec2{5.0f, 0.0f}, 5u) == 0u, "small corrections need no replay");
  prediction.reset(Vec2{0, 0});
  for (int index = 0; index < 5; ++index) prediction.pushInput(input, 0.1);
  const std::size_t replayed = prediction.reconcile(Vec2{1.0f, 0.0f}, 3u);
  check(replayed == 2u, "large corrections replay pending inputs");
  check(prediction.rollbacks() == 1u, "prediction counts rollbacks");
  checkNear(prediction.position().x, 3.0, 0.001, "replayed position matches the server plus inputs");
  check(prediction.pendingInputs() == 2u, "acknowledged inputs leave the history");

  LagCompensator lag;
  lag.setHistory(1.0);
  NetworkObjectState state;
  state.objectId = 9;
  state.position = Vec2{0, 0};
  lag.record(9u, state, 1.0);
  state.position = Vec2{10, 0};
  lag.record(9u, state, 1.1);
  check(lag.samples(9u) == 2u, "lag compensator stores samples");
  NetworkObjectState rewound;
  check(lag.rewind(9u, 1.0, rewound), "lag compensator rewinds");
  checkNear(rewound.position.x, 0.0, 0.001, "rewind returns the historical state");
  checkNear(lag.rewindTime(2.0, 0.1), 1.95, 0.0001, "rewind time halves the rtt");
  check(lag.hitTest(9u, Vec2{0, 0}, 1.0, 1.0f), "lag compensated hit test succeeds");
  check(!lag.hitTest(9u, Vec2{50, 0}, 1.0, 1.0f), "lag compensated hit test rejects a miss");
  lag.prune(2.0);
  lag.clear();
  check(lag.samples(9u) == 0u, "lag compensator clears");
}

void testRpcAndEvents() {
  RpcRegistry registry;
  int calls = 0;
  Vec2 received{};
  registry.registerRpc("move", [&calls, &received](const PacketBuffer& arguments, PeerId sender) {
    ++calls;
    PacketBuffer readable = arguments;
    received = readable.readVec2();
    (void)sender;
  });
  check(registry.has("move"), "registry registers an rpc");
  check(registry.count() == 1u, "registry counts rpcs");
  PacketBuffer arguments;
  arguments.writeVec2(Vec2{1.0f, 2.0f});
  check(registry.invoke("move", arguments, 3u), "registry invokes an rpc");
  check(calls == 1, "rpc handler ran");
  checkNear(received.x, 1.0, 0.001, "rpc argument decoded");
  check(!registry.invoke("unknown", arguments, 3u), "unknown rpc fails");
  check(registry.failures() == 1u, "registry counts failures");
  check(registry.names().size() == 1u, "registry lists its names");
  check(registry.unregisterRpc("move"), "registry unregisters");
  check(!registry.has("move"), "unregistered rpc is gone");

  NetworkEventBus bus;
  int handled = 0;
  std::string last;
  bus.subscribe("player-joined", [&handled, &last](const NetworkEvent& event) {
    ++handled;
    last = event.name;
  });
  check(bus.subscribers("player-joined") == 1u, "event bus counts subscribers");
  NetworkEvent event;
  event.name = "player-joined";
  event.payload = {1u, 2u};
  bus.dispatch(event);
  check(handled == 1, "event handler ran");
  check(last == "player-joined", "event carries its name");
  NetworkEvent unknown;
  unknown.name = "nothing";
  bus.dispatch(unknown);
  check(bus.unhandled() == 1u, "event bus counts unhandled events");
  bus.dispatchAll({event, event});
  check(handled == 3, "dispatchAll delivers every event");
  check(bus.dispatched() == 3u, "event bus counts dispatches");
  check(bus.unsubscribe("player-joined"), "event bus unsubscribes");
  bus.clear();
  check(bus.subscribers("player-joined") == 0u, "event bus clears");
}

void testLobby() {
  LobbySystem lobby;
  lobby.setMaxPlayers(2);
  lobby.setName("Arena");
  check(lobby.join(1u, "Host", true), "lobby accepts the host");
  check(lobby.count() == 1u, "lobby counts players");
  check(lobby.host() == 1u, "lobby knows the host");
  check(!lobby.join(1u, "Host", true), "lobby rejects duplicates");
  check(lobby.join(2u, "Guest"), "lobby accepts a guest");
  check(!lobby.join(3u, "Extra"), "lobby rejects players when full");
  check(lobby.full(), "lobby reports full");
  check(!lobby.allReady(), "lobby waits for every player");
  check(lobby.setReady(2u, true), "lobby marks a player ready");
  check(lobby.allReady(), "lobby is ready when everyone is");
  check(lobby.setTeam(2u, 1u), "lobby assigns a team");
  const LobbyPlayer* guest = lobby.player(2u);
  check(guest != nullptr && guest->team == 1u, "lobby keeps the team");
  check(guest != nullptr && !guest->host, "guest is not the host");
  check(lobby.setScene("arena"), "lobby sets a scene");
  check(lobby.start(), "lobby starts when ready");
  check(lobby.started(), "lobby reports started");
  check(!lobby.join(4u, "Late"), "started lobby rejects new players");
  const SaveValue saved = lobby.serialize();
  LobbySystem restored;
  check(restored.deserialize(saved), "lobby round-trips through save data");
  check(restored.count() == 2u, "restored lobby keeps its players");
  check(restored.host() == 1u, "restored lobby keeps the host");
  check(lobby.leave(1u), "lobby removes a player");
  check(lobby.host() == 2u, "lobby promotes a new host");
  check(lobby.players().size() == 1u, "lobby lists its players");
  lobby.reset();
  check(lobby.count() == 0u, "lobby resets");
}

void testObjectSync() {
  NetworkObjectSync sync;
  double syncClock = 10.0;
  sync.setClock([&syncClock]() { return syncClock; });
  NetworkObjectState state;
  state.position = Vec2{0, 0};
  const std::uint32_t objectId = sync.spawn("player", state);
  check(objectId != 0u, "sync spawns an object");
  check(sync.count() == 1u, "sync counts objects");
  check(sync.object(objectId) != nullptr, "sync returns the object");
  syncClock += 1.0;
  state.position = Vec2{100, 0};
  check(sync.update(objectId, state), "sync updates an object");
  check(sync.object(objectId)->dirty, "moved object is dirty");
  const std::vector<NetworkObjectState> dirty = sync.collectDirty();
  check(dirty.size() == 1u, "sync collects dirty objects");
  check(!sync.object(objectId)->dirty, "collected object is clean");
  check(sync.collectDirty().empty(), "sync does not repeat unchanged objects");
  NetworkObjectState incoming;
  incoming.objectId = 7u;
  incoming.position = Vec2{3, 4};
  sync.applySnapshot({incoming}, 0.0);
  check(sync.count() == 2u, "snapshot spawns unknown objects");
  const SaveValue saved = sync.serialize();
  NetworkObjectSync restored;
  check(restored.deserialize(saved), "sync round-trips through save data");
  check(restored.count() == 2u, "restored sync keeps its objects");
  check(sync.despawn(objectId), "sync despawns an object");
  check(sync.count() == 1u, "despawned object is gone");
  sync.clear();
  check(sync.count() == 0u, "sync clears");
}

void testNetworkContext() {
  NetworkContext context;
  double clock = 0.0;
  context.setClock([&clock]() { return clock; });
  NetworkSettings settings;
  settings.transport = TransportKind::Loopback;
  settings.address = NetAddress{"127.0.0.1", 30000};
  check(context.session.start(settings), "context starts its session");
  const PeerId peer = context.session.connect(NetAddress{"127.0.0.1", 30001});
  check(peer != nullPeer, "context connects a peer");
  int eventCount = 0;
  context.events.subscribe("boom", [&eventCount](const NetworkEvent&) { ++eventCount; });
  NetworkEvent manual;
  manual.name = "boom";
  context.events.dispatch(manual);
  check(eventCount == 1, "context routes events");
  context.update(0.1);
  clock += 0.1;
  check(context.serialize().isObject(), "context serialises");
  check(transportKindName(TransportKind::Udp) == std::string("udp"), "transport names are stable");
  check(connectionStateName(ConnectionState::Connected) == std::string("connected"), "state names are stable");
  check(channelKindName(ChannelKind::Reliable) == std::string("reliable"), "channel names are stable");
  context.session.stop();
}

}

int main() {
  testObjectPool();
  testFrustumCulling();
  testQuadTree();
  testSpatialGrid();
  testBatchRenderer();
  testTextureAtlas();
  testThreadPool();
  testAsyncLoader();
  testGarbageCollector();
  testTimeStep();
  testFrameLimiter();
  testPerformanceMonitor();
  testOptimizationContext();
  testPacketBuffer();
  testPacketSerializer();
  testReliableQueue();
  testLoopbackTransport();
  testNetworkSession();
  testSnapshotInterpolation();
  testPredictionAndLag();
  testRpcAndEvents();
  testLobby();
  testObjectSync();
  testNetworkContext();

  if (failures == 0) {
    std::printf("ALL PASSED checks=%d\n", checks);
    return 0;
  }
  std::printf("FAILURES=%d checks=%d\n", failures, checks);
  return 1;
}
