#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/render/render_types.hpp"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace b2d {

class ObjectPool {
 public:
  explicit ObjectPool(std::size_t capacity = 64);
  ~ObjectPool();

  ObjectPool(const ObjectPool&) = delete;
  ObjectPool& operator=(const ObjectPool&) = delete;

  void configure(std::size_t capacity, std::function<void*()> factory, std::function<void(void*)> reset = {});
  [[nodiscard]] void* acquire();
  bool release(void* object);
  void prewarm(std::size_t count);
  void trim(std::size_t keep);

  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  [[nodiscard]] std::size_t available() const noexcept;
  [[nodiscard]] std::size_t live() const noexcept { return live_; }
  [[nodiscard]] std::size_t created() const noexcept { return created_; }
  [[nodiscard]] std::size_t reused() const noexcept { return reused_; }
  [[nodiscard]] std::size_t discarded() const noexcept { return discarded_; }

  template <typename T, typename... Args>
  [[nodiscard]] T* acquireAs(Args&&... args) {
    if (!factory_) {
      configure(capacity_, []() -> void* { return new T(); },
                [](void* pointer) {
                  static_cast<T*>(pointer)->~T();
                  delete static_cast<T*>(pointer);
                });
    }
    T* object = static_cast<T*>(acquire());
    if (object != nullptr) {
      object->~T();
      new (object) T(std::forward<Args>(args)...);
    }
    return object;
  }

  template <typename T>
  bool releaseAs(T* object) {
    return release(object);
  }

 private:
  std::size_t capacity_ = 64;
  std::vector<void*> free_;
  std::function<void*()> factory_;
  std::function<void(void*)> reset_;
  std::size_t live_ = 0;
  std::size_t created_ = 0;
  std::size_t reused_ = 0;
  std::size_t discarded_ = 0;
  std::unordered_set<void*> owned_;
};

template <typename T>
class TypedPool {
 public:
  explicit TypedPool(std::size_t capacity = 64) : pool_(capacity) {
    pool_.configure(
        capacity, []() -> void* { return new T(); },
        [](void* pointer) {
          static_cast<T*>(pointer)->~T();
          delete static_cast<T*>(pointer);
        });
  }

  [[nodiscard]] T* acquire() { return static_cast<T*>(pool_.acquire()); }
  bool release(T* object) { return pool_.release(object); }
  void prewarm(std::size_t count) { pool_.prewarm(count); }
  [[nodiscard]] std::size_t available() const noexcept { return pool_.available(); }
  [[nodiscard]] std::size_t live() const noexcept { return pool_.live(); }

 private:
  ObjectPool pool_;
};

class PooledHandle {
 public:
  PooledHandle() = default;
  PooledHandle(ObjectPool* pool, void* object) : pool_(pool), object_(object) {}
  ~PooledHandle() { release(); }

  PooledHandle(const PooledHandle&) = delete;
  PooledHandle& operator=(const PooledHandle&) = delete;

  PooledHandle(PooledHandle&& other) noexcept : pool_(other.pool_), object_(other.object_) {
    other.pool_ = nullptr;
    other.object_ = nullptr;
  }

  PooledHandle& operator=(PooledHandle&& other) noexcept {
    if (this != &other) {
      release();
      pool_ = other.pool_;
      object_ = other.object_;
      other.pool_ = nullptr;
      other.object_ = nullptr;
    }
    return *this;
  }

  void release() {
    if (pool_ != nullptr && object_ != nullptr) pool_->release(object_);
    pool_ = nullptr;
    object_ = nullptr;
  }

  [[nodiscard]] void* get() const noexcept { return object_; }
  [[nodiscard]] bool valid() const noexcept { return object_ != nullptr; }
  explicit operator bool() const noexcept { return valid(); }

 private:
  ObjectPool* pool_ = nullptr;
  void* object_ = nullptr;
};

struct CullResult {
  std::size_t tested = 0;
  std::size_t visible = 0;
  std::size_t culled = 0;
};

class FrustumCuller {
 public:
  void setView(const Aabb& view);
  void setView(const Rect& view);
  [[nodiscard]] const Aabb& view() const noexcept { return view_; }
  void setPadding(Scalar padding) noexcept { padding_ = padding; }
  [[nodiscard]] Scalar padding() const noexcept { return padding_; }
  void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_; }

  [[nodiscard]] bool visible(const Aabb& bounds) const noexcept;
  [[nodiscard]] bool visible(const Rect& bounds) const noexcept;
  [[nodiscard]] bool visible(const Vec2& center, const Vec2& size) const noexcept;

  CullResult cullDrawList(DrawList& list) const;
  std::size_t cullCommands(std::vector<DrawCommand>& commands) const;
  [[nodiscard]] const CullResult& lastResult() const noexcept { return result_; }
  [[nodiscard]] Aabb commandBounds(const DrawCommand& command) const;

 private:
  Aabb view_{Vec2{-1.0e9f, -1.0e9f}, Vec2{1.0e9f, 1.0e9f}};
  Scalar padding_ = Scalar{0};
  bool enabled_ = true;
  mutable CullResult result_{};
};

struct QuadTreeItem {
  std::uint32_t id = 0;
  Aabb bounds{};
};

struct QuadTreeStats {
  std::size_t nodes = 0;
  std::size_t items = 0;
  std::size_t maxDepth = 0;
  std::size_t queries = 0;
  std::size_t tested = 0;
};

class QuadTree {
 public:
  QuadTree() = default;
  QuadTree(const Aabb& bounds, int depth, std::size_t capacity);

  void build(const Aabb& bounds, int depth = 6, std::size_t capacity = 8);
  void clear();

  bool insert(std::uint32_t id, const Aabb& bounds);
  bool remove(std::uint32_t id);
  bool update(std::uint32_t id, const Aabb& bounds);
  void rebuild(const std::vector<QuadTreeItem>& items);

  [[nodiscard]] std::vector<std::uint32_t> query(const Aabb& area) const;
  [[nodiscard]] std::vector<std::uint32_t> query(const Vec2& point, Scalar radius) const;
  [[nodiscard]] std::vector<std::uint32_t> all() const;
  [[nodiscard]] bool contains(std::uint32_t id) const;
  [[nodiscard]] const Aabb& bounds() const noexcept { return bounds_; }
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
  [[nodiscard]] bool empty() const noexcept { return entries_.empty(); }
  [[nodiscard]] const QuadTreeStats& stats() const noexcept { return stats_; }
  [[nodiscard]] std::size_t depth() const noexcept;

  template <typename Callback>
  void visit(const Aabb& area, Callback&& callback) const {
    for (const std::uint32_t id : query(area)) {
      const auto found = entries_.find(id);
      if (found != entries_.end()) callback(id, found->second);
    }
  }

 private:
  struct Node {
    Aabb bounds{};
    int depth = 0;
    std::vector<std::uint32_t> items;
    std::array<int, 4> children{-1, -1, -1, -1};
    bool leaf = true;
  };

  [[nodiscard]] int childFor(const Aabb& area) const;
  void split(int index);
  void insertInto(int index, std::uint32_t id, const Aabb& bounds);
  void place(int index, std::uint32_t id, const Aabb& bounds);
  void queryNode(int index, const Aabb& area, std::vector<std::uint32_t>& out, QuadTreeStats& stats) const;
  void recomputeStats();

  Aabb bounds_{};
  int maxDepth_ = 6;
  std::size_t capacity_ = 8;
  std::vector<Node> nodes_;
  std::unordered_map<std::uint32_t, Aabb> entries_;
  mutable QuadTreeStats stats_{};
};

class SpatialGrid {
 public:
  void configure(Scalar cellSize, const Aabb& bounds);
  void clear();

  bool insert(std::uint32_t id, const Aabb& bounds);
  bool remove(std::uint32_t id);
  bool update(std::uint32_t id, const Aabb& bounds);

  [[nodiscard]] std::vector<std::uint32_t> query(const Aabb& area) const;
  [[nodiscard]] std::vector<std::uint32_t> query(const Vec2& point) const;
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
  [[nodiscard]] Scalar cellSize() const noexcept { return cellSize_; }
  [[nodiscard]] std::size_t cells() const noexcept { return cells_.size(); }
  [[nodiscard]] std::size_t tested() const noexcept { return tested_; }

 private:
  [[nodiscard]] std::int64_t keyOf(int x, int y) const noexcept;
  void cellsFor(const Aabb& bounds, std::vector<std::int64_t>& out) const;

  Scalar cellSize_ = Scalar{64};
  Aabb bounds_{};
  std::unordered_map<std::int64_t, std::vector<std::uint32_t>> cells_;
  std::unordered_map<std::uint32_t, std::vector<std::int64_t>> entries_;
  mutable std::size_t tested_ = 0;
};

struct BatchKey {
  std::string texture;
  std::string frame;
  int layer = 0;
  std::uint32_t blend = 0;
  bool useSource = false;
  Rect source{};

  [[nodiscard]] bool operator==(const BatchKey& other) const noexcept {
    return layer == other.layer && blend == other.blend && useSource == other.useSource && texture == other.texture &&
           frame == other.frame && source.x == other.source.x && source.y == other.source.y &&
           source.width == other.source.width && source.height == other.source.height;
  }
};

struct BatchKeyHash {
  [[nodiscard]] std::size_t operator()(const BatchKey& key) const noexcept;
};

struct BatchGroup {
  BatchKey key{};
  std::size_t first = 0;
  std::size_t count = 0;
};

struct BatchStats {
  std::size_t input = 0;
  std::size_t batches = 0;
  std::size_t merged = 0;
  std::size_t textures = 0;
  std::size_t stateChanges = 0;
};

class BatchRenderer {
 public:
  void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_; }
  void setMergeSprites(bool merge) noexcept { mergeSprites_ = merge; }
  [[nodiscard]] bool mergeSprites() const noexcept { return mergeSprites_; }

  std::vector<BatchGroup> batch(const std::vector<DrawCommand>& commands);
  [[nodiscard]] std::vector<DrawCommand> reorder(const std::vector<DrawCommand>& commands);
  void apply(DrawList& list);
  [[nodiscard]] const BatchStats& stats() const noexcept { return stats_; }
  [[nodiscard]] const std::vector<BatchGroup>& groups() const noexcept { return groups_; }

 private:
  bool enabled_ = true;
  bool mergeSprites_ = true;
  BatchStats stats_{};
  std::vector<BatchGroup> groups_;
};

struct AtlasRegion {
  std::string name;
  Rect rect{};
  Vec2 pivot{0.5f, 0.5f};
  bool trimmed = false;
  Rect source{};
};

struct AtlasFrame {
  std::string textureId;
  Rect source{};
  Vec2 pivot{0.5f, 0.5f};
  Vec2 size{};
  bool rotated = false;
};

class TextureAtlas {
 public:
  using TextureAtlasTag = void;

  void setTexture(const std::string& textureId, const Vec2& size);
  [[nodiscard]] const std::string& texture() const noexcept { return textureId_; }
  [[nodiscard]] Vec2 size() const noexcept { return size_; }

  bool add(const std::string& name, const Rect& rect, const Vec2& pivot = Vec2{0.5f, 0.5f});
  bool addRegion(const AtlasRegion& region);
  bool remove(const std::string& name);
  void clear();

  [[nodiscard]] bool has(const std::string& name) const;
  [[nodiscard]] const AtlasRegion* region(const std::string& name) const;
  [[nodiscard]] AtlasFrame frame(const std::string& name) const;
  [[nodiscard]] const std::vector<AtlasRegion>& regions() const noexcept { return regions_; }
  [[nodiscard]] std::size_t count() const noexcept { return regions_.size(); }
  [[nodiscard]] Rect uvRect(const std::string& name) const;

  [[nodiscard]] SaveValue serialize() const;
  bool deserialize(const SaveValue& value);

 private:
  std::string textureId_;
  Vec2 size_{};
  std::vector<AtlasRegion> regions_;
  std::unordered_map<std::string, std::size_t> index_;
};

class AtlasBuilder {
 public:
  void setTextureSize(const Vec2& size) noexcept { textureSize_ = size; }
  void setPadding(int padding) noexcept { padding_ = padding; }
  void setMaxWidth(Scalar width) noexcept { maxWidth_ = width; }
  void setSortByHeight(bool sort) noexcept { sortByHeight_ = sort; }

  void add(const std::string& name, const Vec2& size);
  [[nodiscard]] bool pack();
  void clear();

  [[nodiscard]] const std::vector<AtlasRegion>& regions() const noexcept { return regions_; }
  [[nodiscard]] std::size_t count() const noexcept { return regions_.size(); }
  [[nodiscard]] Vec2 usedSize() const noexcept { return used_; }
  [[nodiscard]] std::size_t pageCount() const noexcept { return pages_; }
  [[nodiscard]] std::vector<AtlasRegion> page(std::size_t index) const;
  [[nodiscard]] TextureAtlas build(const std::string& textureId) const;

 private:
  struct Entry {
    std::string name;
    Vec2 size{};
  };

  Vec2 textureSize_{1024, 1024};
  int padding_ = 1;
  Scalar maxWidth_ = Scalar{1024};
  bool sortByHeight_ = true;
  std::vector<Entry> entries_;
  std::vector<AtlasRegion> regions_;
  std::vector<std::vector<AtlasRegion>> pageData_;
  Vec2 used_{};
  std::size_t pages_ = 0;
};

struct ThreadTask {
  std::uint64_t id = 0;
  std::string name;
  std::function<void()> run;
  std::function<void()> complete;
  std::uint32_t tag = 0;
};

struct ThreadPoolStats {
  std::size_t workers = 0;
  std::size_t queued = 0;
  std::size_t running = 0;
  std::size_t completed = 0;
  std::size_t submitted = 0;
  std::size_t peakQueued = 0;
};

class ThreadPool {
 public:
  explicit ThreadPool(std::size_t workers = 0);
  ~ThreadPool();

  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;

  void start(std::size_t workers = 0);
  void stop(bool drain = true);
  void waitIdle();

  std::uint64_t submit(std::string name, std::function<void()> run, std::function<void()> complete = {},
                       std::uint32_t tag = 0);
  template <typename T>
  [[nodiscard]] std::future<T> submitFuture(std::function<T()> work) {
    auto promise = std::make_shared<std::promise<T>>();
    std::future<T> future = promise->get_future();
    submit("future", [promise, work]() { promise->set_value(work()); });
    return future;
  }

  void completeReady();
  bool cancel(std::uint64_t id);
  void cancelTag(std::uint32_t tag);

  [[nodiscard]] const ThreadPoolStats& stats() const noexcept { return stats_; }
  [[nodiscard]] bool running() const noexcept { return running_; }
  [[nodiscard]] std::size_t workerCount() const noexcept { return threads_.size(); }

 private:
  void workerLoop();
  void push(ThreadTask task);

  mutable std::mutex mutex_;
  std::condition_variable wake_;
  std::condition_variable idle_;
  std::deque<ThreadTask> pending_;
  std::deque<ThreadTask> finished_;
  std::vector<std::thread> threads_;
  std::atomic<bool> running_{false};
  std::atomic<std::uint64_t> nextId_{1};
  ThreadPoolStats stats_{};
  std::size_t active_ = 0;
};

struct AsyncLoadRequest {
  std::uint64_t id = 0;
  std::string path;
  std::string kind;
  std::function<void*(const std::string& path)> loader = {};
  std::function<void(std::uint64_t id, void* data)> onLoaded = {};
  std::function<void(std::uint64_t id, const std::string& reason)> onFailed = {};
  int priority = 0;
  std::uint32_t tag = 0;
};

struct AsyncLoadStats {
  std::size_t requested = 0;
  std::size_t completed = 0;
  std::size_t failed = 0;
  std::size_t cancelled = 0;
  std::size_t pending = 0;
  std::size_t inFlight = 0;
  double totalSeconds = 0.0;
  double averageSeconds = 0.0;
};

class AsyncAssetLoader {
 public:
  AsyncAssetLoader() = default;
  ~AsyncAssetLoader();

  void setMaxConcurrent(int count) noexcept { maxConcurrent_ = count < 1 ? 1 : count; }
  [[nodiscard]] int maxConcurrent() const noexcept { return maxConcurrent_; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }

  std::uint64_t request(AsyncLoadRequest request);
  bool cancel(std::uint64_t id);
  void cancelTag(std::uint32_t tag);
  void pump();
  void waitAll();

  [[nodiscard]] std::size_t pending() const noexcept { return pending_.size(); }
  [[nodiscard]] std::size_t inFlight() const noexcept { return inFlight_.size(); }
  [[nodiscard]] const AsyncLoadStats& stats() const noexcept { return stats_; }
  [[nodiscard]] bool loading() const noexcept { return !pending_.empty() || !inFlight_.empty(); }

 private:
  void startNext();

  int maxConcurrent_ = 4;
  std::uint64_t nextId_ = 1;
  std::vector<AsyncLoadRequest> pending_;
  std::vector<std::thread> inFlight_;
  std::vector<std::thread> finished_;
  mutable std::mutex mutex_;
  AsyncLoadStats stats_{};
  std::function<double()> clock_;
};

class GarbageCollector {
 public:
  using Marker = std::function<void(std::function<void(std::uint32_t)>)>;
  using Sweeper = std::function<std::size_t(const std::vector<std::uint32_t>& alive)>;

  void setBudget(double seconds) noexcept { budget_ = seconds; }
  [[nodiscard]] double budget() const noexcept { return budget_; }
  void setThreshold(std::size_t bytes) noexcept { threshold_ = bytes; }
  [[nodiscard]] std::size_t threshold() const noexcept { return threshold_; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }

  void track(std::uint32_t id, std::size_t bytes, const std::string& category = {});
  bool untrack(std::uint32_t id);
  void mark(std::uint32_t id);
  void markAll();
  void clearMarks();

  [[nodiscard]] std::size_t collect(const Marker& marker, const Sweeper& sweeper);
  [[nodiscard]] std::size_t collect();
  [[nodiscard]] bool shouldCollect() const noexcept { return trackedBytes_ >= threshold_; }
  [[nodiscard]] std::size_t tracked() const noexcept { return tracked_.size(); }
  [[nodiscard]] std::size_t trackedBytes() const noexcept { return trackedBytes_; }
  [[nodiscard]] std::size_t collected() const noexcept { return collected_; }
  [[nodiscard]] std::size_t runs() const noexcept { return runs_; }
  [[nodiscard]] double lastDuration() const noexcept { return lastDuration_; }
  [[nodiscard]] std::size_t marked() const noexcept { return marked_.size(); }
  [[nodiscard]] std::size_t bytesOf(const std::string& category) const;
  [[nodiscard]] std::vector<std::uint32_t> unmarked() const;

 private:
  struct Entry {
    std::size_t bytes = 0;
    std::string category;
  };

  double budget_ = 0.0;
  std::size_t threshold_ = 67108864u;
  std::function<double()> clock_;
  std::unordered_map<std::uint32_t, Entry> tracked_;
  std::vector<std::uint32_t> marked_;
  std::size_t trackedBytes_ = 0;
  std::size_t collected_ = 0;
  std::size_t runs_ = 0;
  double lastDuration_ = 0.0;
};

struct TimeStepSettings {
  double fixedDelta = 1.0 / 60.0;
  double maxFrameDelta = 0.25;
  int maxSubSteps = 8;
  double timeScale = 1.0;
  bool clampDelta = true;
};

struct TimeStepStats {
  double delta = 0.0;
  double rawDelta = 0.0;
  double elapsed = 0.0;
  double fixedElapsed = 0.0;
  std::uint64_t frame = 0;
  int subSteps = 0;
  int droppedSubSteps = 0;
  double accumulator = 0.0;
  double fps = 0.0;
  double averageDelta = 0.0;
};

class FrameTimer {
 public:
  FrameTimer() = default;
  explicit FrameTimer(TimeStepSettings settings) : settings_(settings) {}

  void reset();
  void setSettings(const TimeStepSettings& settings) { settings_ = settings; }
  [[nodiscard]] const TimeStepSettings& settings() const noexcept { return settings_; }

  void advance(double frameSeconds);
  [[nodiscard]] bool stepFixed();
  void resetAccumulator() noexcept { accumulator_ = 0.0; }

  [[nodiscard]] double delta() const noexcept { return stats_.delta; }
  [[nodiscard]] double elapsed() const noexcept { return stats_.elapsed; }
  [[nodiscard]] double fixedElapsed() const noexcept { return stats_.fixedElapsed; }
  [[nodiscard]] double interpolation() const noexcept {
    return settings_.fixedDelta > 0.0 ? accumulator_ / settings_.fixedDelta : 0.0;
  }
  [[nodiscard]] std::uint64_t frame() const noexcept { return stats_.frame; }
  [[nodiscard]] const TimeStepStats& stats() const noexcept { return stats_; }
  [[nodiscard]] TimeStepStats& stats() noexcept { return stats_; }

 private:
  TimeStepSettings settings_{};
  TimeStepStats stats_{};
  double accumulator_ = 0.0;
  double deltaSum_ = 0.0;
  int deltaCount_ = 0;
};

struct FrameLimitSettings {
  bool vsync = true;
  int targetFps = 0;
  bool uncapped = false;
};

class FrameLimiter {
 public:
  void setVsync(bool enabled) noexcept { settings_.vsync = enabled; }
  [[nodiscard]] bool vsync() const noexcept { return settings_.vsync; }
  void setTargetFps(int fps) noexcept;
  [[nodiscard]] int targetFps() const noexcept { return settings_.targetFps; }
  void setUncapped(bool uncapped) noexcept { settings_.uncapped = uncapped; }
  [[nodiscard]] bool uncapped() const noexcept { return settings_.uncapped; }
  void setDisplayRefreshRate(int hz) noexcept { refreshRate_ = hz > 0 ? hz : 60; }
  [[nodiscard]] int displayRefreshRate() const noexcept { return refreshRate_; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }
  void setSleeper(std::function<void(double)> sleeper) { sleeper_ = std::move(sleeper); }

  [[nodiscard]] const FrameLimitSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] double targetDelta() const noexcept;
  void beginFrame();
  void endFrame();
  [[nodiscard]] double lastSlept() const noexcept { return lastSlept_; }
  [[nodiscard]] double measuredFps() const noexcept { return measuredFps_; }
  [[nodiscard]] double averageFps() const noexcept { return averageFps_; }
  [[nodiscard]] std::uint64_t sleptFrames() const noexcept { return sleptFrames_; }

 private:
  FrameLimitSettings settings_{};
  int refreshRate_ = 60;
  std::function<double()> clock_;
  std::function<void(double)> sleeper_;
  double frameStart_ = 0.0;
  double lastSlept_ = 0.0;
  double measuredFps_ = 0.0;
  double averageFps_ = 0.0;
  double fpsSum_ = 0.0;
  std::uint64_t fpsSamples_ = 0;
  std::uint64_t sleptFrames_ = 0;
};

class PerformanceMonitor {
 public:
  void setWindow(std::size_t samples) noexcept { window_ = samples < 4u ? 4u : samples; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }
  void setFrameBudget(double seconds) noexcept { budget_ = seconds; }
  [[nodiscard]] double frameBudget() const noexcept { return budget_; }

  void beginFrame();
  void endFrame();
  void addSample(const std::string& label, double seconds);
  void recordCulled(std::size_t count);
  void recordBatches(std::size_t count);
  void recordPools(std::size_t live, std::size_t pooled);

  [[nodiscard]] double averageFrame() const noexcept { return average_; }
  [[nodiscard]] double worstFrame() const noexcept { return worst_; }
  [[nodiscard]] double lastFrame() const noexcept { return last_; }
  [[nodiscard]] std::uint64_t frames() const noexcept { return frames_; }
  [[nodiscard]] std::uint64_t overBudget() const noexcept { return overBudget_; }
  [[nodiscard]] const std::vector<double>& history() const noexcept { return history_; }
  [[nodiscard]] const std::vector<std::pair<std::string, double>>& samples() const noexcept { return samples_; }
  [[nodiscard]] std::size_t culled() const noexcept { return culled_; }
  [[nodiscard]] std::size_t batches() const noexcept { return batches_; }
  [[nodiscard]] std::size_t pooledLive() const noexcept { return pooledLive_; }
  [[nodiscard]] std::size_t pooledFree() const noexcept { return pooledFree_; }
  [[nodiscard]] std::size_t budgetBreaches() const noexcept { return overBudget_; }
  [[nodiscard]] SaveValue serialize() const;
  void reset();

 private:
  std::size_t window_ = 120;
  std::function<double()> clock_;
  double budget_ = 1.0 / 60.0;
  double frameStart_ = 0.0;
  double last_ = 0.0;
  double average_ = 0.0;
  double worst_ = 0.0;
  std::uint64_t frames_ = 0;
  std::uint64_t overBudget_ = 0;
  std::vector<double> history_;
  std::vector<std::pair<std::string, double>> samples_;
  std::size_t culled_ = 0;
  std::size_t batches_ = 0;
  std::size_t pooledLive_ = 0;
  std::size_t pooledFree_ = 0;
};

class OptimizationContext {
 public:
  FrustumCuller culler;
  QuadTree quadtree;
  SpatialGrid grid;
  BatchRenderer batcher;
  TextureAtlas atlas;
  AtlasBuilder atlasBuilder;
  ThreadPool pool;
  AsyncAssetLoader asyncLoader;
  GarbageCollector garbage;
  FrameTimer timer;
  FrameLimiter limiter;
  PerformanceMonitor monitor;

  void setView(const Rect& view);
  void cullAndBatch(DrawList& list);

  [[nodiscard]] SaveValue serialize() const;
  bool deserialize(const SaveValue& value);
};

}
