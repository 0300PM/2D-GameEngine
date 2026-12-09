#pragma once

#include "b2d/core/log.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/physics/physics_system.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/scene/game_object.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct FrameTimeSample {
  double seconds = 0.0;
  std::uint64_t frame = 0;
};

struct FrameTimeStats {
  double current = 0.0;
  double average = 0.0;
  double minimum = 0.0;
  double maximum = 0.0;
  double percentile95 = 0.0;
  double percentile99 = 0.0;
  double fps = 0.0;
  std::uint64_t frames = 0;
  std::uint64_t stutters = 0;
};

class FrameTimeMonitor {
 public:
  explicit FrameTimeMonitor(std::size_t capacity = 240);

  void setCapacity(std::size_t capacity);
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  void addSample(double deltaTime, std::uint64_t frame = 0);
  void reset();
  [[nodiscard]] FrameTimeStats stats() const;
  [[nodiscard]] double fps() const;
  [[nodiscard]] const std::deque<FrameTimeSample>& samples() const noexcept { return samples_; }
  [[nodiscard]] std::vector<double> histogram(std::size_t buckets) const;
  void setStutterThreshold(double seconds) noexcept { stutterThreshold_ = seconds; }
  [[nodiscard]] double stutterThreshold() const noexcept { return stutterThreshold_; }

 private:
  std::deque<FrameTimeSample> samples_;
  std::size_t capacity_ = 240;
  double stutterThreshold_ = 1.0 / 30.0;
  std::uint64_t stutters_ = 0;
};

struct MemorySnapshot {
  std::size_t textures = 0;
  std::size_t sounds = 0;
  std::size_t fonts = 0;
  std::size_t animations = 0;
  std::size_t entities = 0;
  std::size_t components = 0;
  std::size_t bodies = 0;
  std::size_t particles = 0;
  std::size_t drawCommands = 0;
  std::size_t bytes = 0;
  std::size_t peakBytes = 0;
};

class MemoryMonitor {
 public:
  void sample(const MemorySnapshot& snapshot);
  [[nodiscard]] const MemorySnapshot& current() const noexcept { return current_; }
  [[nodiscard]] const MemorySnapshot& peak() const noexcept { return peak_; }
  [[nodiscard]] const std::deque<std::size_t>& history() const noexcept { return history_; }
  void setCapacity(std::size_t capacity) noexcept { capacity_ = capacity < 8u ? 8u : capacity; }
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  [[nodiscard]] double growth() const;
  void reset();

  static std::size_t processBytes();
  static std::size_t estimateBytes(const MemorySnapshot& snapshot);

 private:
  MemorySnapshot current_{};
  MemorySnapshot peak_{};
  std::deque<std::size_t> history_;
  std::size_t capacity_ = 128;
};

struct ProfileSample {
  std::string name;
  double totalSeconds = 0.0;
  double lastSeconds = 0.0;
  double peakSeconds = 0.0;
  std::uint64_t calls = 0;
};

class CpuProfiler {
 public:
  void beginFrame();
  void endFrame();
  void begin(const std::string& scope);
  void end(const std::string& scope);
  void record(const std::string& scope, double seconds);
  void reset();
  void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_; }

  [[nodiscard]] std::vector<ProfileSample> samples() const;
  [[nodiscard]] ProfileSample sample(const std::string& scope) const;
  [[nodiscard]] double frameSeconds() const noexcept { return frameSeconds_; }
  [[nodiscard]] double scopeShare(const std::string& scope) const;
  [[nodiscard]] std::vector<ProfileSample> top(std::size_t count) const;
  [[nodiscard]] std::uint64_t frameIndex() const noexcept { return frameIndex_; }

  [[nodiscard]] static double nowSeconds();

 private:
  struct Entry {
    ProfileSample sample;
    double startedAt = 0.0;
    bool running = false;
  };

  std::unordered_map<std::string, Entry> entries_;
  std::vector<std::string> order_;
  double frameSeconds_ = 0.0;
  std::uint64_t frameIndex_ = 0;
  bool enabled_ = true;
};

struct ScopeTimer {
  explicit ScopeTimer(CpuProfiler& profiler, std::string scope) : profiler_(&profiler), scope_(std::move(scope)) {
    if (profiler_ != nullptr) profiler_->begin(scope_);
  }
  ~ScopeTimer() {
    if (profiler_ != nullptr) profiler_->end(scope_);
  }
  ScopeTimer(const ScopeTimer&) = delete;
  ScopeTimer& operator=(const ScopeTimer&) = delete;
  ScopeTimer(ScopeTimer&&) = delete;
  ScopeTimer& operator=(ScopeTimer&&) = delete;

 private:
  CpuProfiler* profiler_ = nullptr;
  std::string scope_;
};

struct GpuFrameStats {
  std::uint64_t drawCalls = 0;
  std::uint64_t triangles = 0;
  std::uint64_t sprites = 0;
  std::uint64_t vertices = 0;
  std::uint64_t batches = 0;
  std::uint64_t textureSwitches = 0;
  double submitSeconds = 0.0;
};

class GpuProfiler {
 public:
  void beginFrame();
  void endFrame();
  void recordDraw(const std::string& pipeline, std::uint64_t vertices, std::uint64_t textureSwitches);
  void recordSubmit(double seconds);
  void reset();
  void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_; }

  [[nodiscard]] const GpuFrameStats& current() const noexcept { return current_; }
  [[nodiscard]] const GpuFrameStats& previous() const noexcept { return previous_; }
  [[nodiscard]] const std::vector<std::string>& pipelines() const noexcept { return order_; }
  [[nodiscard]] GpuFrameStats pipeline(const std::string& name) const;
  [[nodiscard]] double averageDrawCalls() const;
  [[nodiscard]] std::uint64_t totalDrawCalls() const noexcept { return totalDrawCalls_; }

 private:
  GpuFrameStats current_{};
  GpuFrameStats previous_{};
  std::unordered_map<std::string, GpuFrameStats> perPipeline_;
  std::vector<std::string> order_;
  std::uint64_t totalDrawCalls_ = 0;
  std::uint64_t frames_ = 0;
  bool enabled_ = true;
};

enum class DebugDrawLayer : std::uint8_t { Grid = 0, Colliders = 1, Bounds = 2, Raycasts = 3, Contacts = 4, Paths = 5, Custom = 6 };

struct DebugDrawOptions {
  bool enabled = true;
  bool drawColliders = true;
  bool drawBounds = true;
  bool drawRaycasts = true;
  bool drawContacts = true;
  bool drawTriggers = true;
  bool drawLabels = true;
  Scalar lineWidth = Scalar{1};
  Color staticColor = Color::rgb(0x4fc3f7);
  Color dynamicColor = Color::rgb(0x81c784);
  Color kinematicColor = Color::rgb(0xffb74d);
  Color triggerColor = Color::rgb(0xba68c8);
  Color boundsColor = Color::rgb(0xfff176);
  Color raycastColor = Color::rgb(0xef5350);
  Color contactColor = Color::rgb(0xff7043);
  Color gridColor = Color::rgb(0x263238);
  Scalar gridSpacing = Scalar{32};
};

struct RaycastRecord {
  Vec2 from{};
  Vec2 to{};
  Vec2 hitPoint{};
  bool hit = false;
  double age = 0.0;
  double lifetime = 0.35;
};

class DebugDraw {
 public:
  void configure(const DebugDrawOptions& options) { options_ = options; }
  [[nodiscard]] const DebugDrawOptions& options() const noexcept { return options_; }
  [[nodiscard]] DebugDrawOptions& options() noexcept { return options_; }
  void setEnabled(bool enabled) noexcept { options_.enabled = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return options_.enabled; }

  void recordRaycast(const Vec2& from, const Vec2& to, bool hit, const Vec2& hitPoint, double lifetime = 0.35);
  void update(double deltaTime);
  void clear();

  void drawGrid(DrawList& list, const Aabb& viewport);
  void drawColliders(DrawList& list, const PhysicsSystem& physics);
  void drawBounds(DrawList& list, const Scene& scene);
  void drawRaycasts(DrawList& list);
  void drawContacts(DrawList& list, const PhysicsSystem& physics);
  void drawRect(DrawList& list, const Rect& rect, const Color& color);
  void drawCircle(DrawList& list, const Vec2& center, Scalar radius, const Color& color);
  void drawArrow(DrawList& list, const Vec2& from, const Vec2& to, const Color& color);
  void drawText(DrawList& list, const Vec2& position, const std::string& text, const Color& color);
  void submit(DrawList& list, const Aabb& viewport, const PhysicsSystem* physics, const Scene* scene);
  [[nodiscard]] std::size_t raycastCount() const noexcept { return raycasts_.size(); }

 private:
  DebugDrawOptions options_{};
  std::vector<RaycastRecord> raycasts_;
};

struct DebugConsoleLine {
  std::string text;
  std::string level;
  double timestamp = 0.0;
};

class DebugConsole {
 public:
  using Command = std::function<std::string(const std::vector<std::string>&)>;

  void setCapacity(std::size_t capacity) noexcept { capacity_ = capacity < 16u ? 16u : capacity; }
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  void print(const std::string& text, const std::string& level = "info");
  void info(const std::string& text) { print(text, "info"); }
  void warning(const std::string& text) { print(text, "warn"); }
  void error(const std::string& text) { print(text, "error"); }
  void clear();

  void registerCommand(const std::string& name, Command command, const std::string& help = {});
  [[nodiscard]] bool hasCommand(const std::string& name) const;
  [[nodiscard]] bool unregisterCommand(const std::string& name);
  [[nodiscard]] std::vector<std::string> commands() const;
  [[nodiscard]] std::string help() const;

  [[nodiscard]] std::string execute(const std::string& input);
  [[nodiscard]] std::vector<std::string> complete(const std::string& prefix) const;

  [[nodiscard]] const std::deque<DebugConsoleLine>& lines() const noexcept { return lines_; }
  [[nodiscard]] std::vector<DebugConsoleLine> filter(const std::string& text) const;
  [[nodiscard]] std::vector<DebugConsoleLine> recent(std::size_t count) const;
  [[nodiscard]] std::size_t count(const std::string& level) const;
  void setHistoryCapacity(std::size_t capacity) noexcept { historyCapacity_ = capacity < 8u ? 8u : capacity; }
  [[nodiscard]] const std::vector<std::string>& history() const noexcept { return history_; }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }

  static std::vector<std::string> tokenize(const std::string& input);

 private:
  struct Entry {
    Command command;
    std::string help;
  };

  std::deque<DebugConsoleLine> lines_;
  std::unordered_map<std::string, Entry> commands_;
  std::vector<std::string> history_;
  std::function<double()> clock_;
  std::size_t capacity_ = 256;
  std::size_t historyCapacity_ = 64;
};

class DebugOverlay;

struct InspectorField {
  std::string label;
  std::string value;
  bool editable = false;
};

class ObjectInspector {
 public:
  void inspect(const GameObject& object);
  void inspect(const Scene& scene, EntityId id);
  void inspect(const Scene& scene, const std::string& name);
  void clear();
  [[nodiscard]] bool active() const noexcept { return selected_ != nullEntity; }
  [[nodiscard]] EntityId selected() const noexcept { return selected_; }
  [[nodiscard]] const std::vector<InspectorField>& fields() const noexcept { return fields_; }
  [[nodiscard]] const std::vector<std::string>& components() const noexcept { return components_; }
  void refresh();

  void setScene(Scene* scene) noexcept { scene_ = scene; }
  [[nodiscard]] Scene* scene() const noexcept { return scene_; }

  [[nodiscard]] bool setPosition(const Vec2& value);
  [[nodiscard]] bool setRotation(Scalar radians);
  [[nodiscard]] bool setScale(const Vec2& value);
  [[nodiscard]] bool setName(const std::string& name);
  [[nodiscard]] bool setActive(bool value);
  [[nodiscard]] bool setVisible(bool value);
  [[nodiscard]] std::string describe() const;
  void draw(DrawList& list, const Vec2& origin, const Vec2& size) const;

 private:
  void rebuild();

  Scene* scene_ = nullptr;
  EntityId selected_ = nullEntity;
  std::vector<InspectorField> fields_;
  std::vector<std::string> components_;
};

class DebugOverlay {
 public:
  DebugOverlay();

  [[nodiscard]] FrameTimeMonitor& frameTime() noexcept { return frameTime_; }
  [[nodiscard]] const FrameTimeMonitor& frameTime() const noexcept { return frameTime_; }
  [[nodiscard]] MemoryMonitor& memory() noexcept { return memory_; }
  [[nodiscard]] const MemoryMonitor& memory() const noexcept { return memory_; }
  [[nodiscard]] CpuProfiler& cpu() noexcept { return cpu_; }
  [[nodiscard]] const CpuProfiler& cpu() const noexcept { return cpu_; }
  [[nodiscard]] GpuProfiler& gpu() noexcept { return gpu_; }
  [[nodiscard]] const GpuProfiler& gpu() const noexcept { return gpu_; }
  [[nodiscard]] DebugDraw& draw() noexcept { return draw_; }
  [[nodiscard]] const DebugDraw& draw() const noexcept { return draw_; }
  [[nodiscard]] DebugConsole& console() noexcept { return console_; }
  [[nodiscard]] const DebugConsole& console() const noexcept { return console_; }
  [[nodiscard]] ObjectInspector& inspector() noexcept { return inspector_; }
  [[nodiscard]] const ObjectInspector& inspector() const noexcept { return inspector_; }

  void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_; }
  void setVisible(bool visible) noexcept { visible_ = visible; }
  [[nodiscard]] bool visible() const noexcept { return visible_; }
  void setShowFps(bool show) noexcept { showFps_ = show; }
  [[nodiscard]] bool showFps() const noexcept { return showFps_; }
  void setShowMemory(bool show) noexcept { showMemory_ = show; }
  [[nodiscard]] bool showMemory() const noexcept { return showMemory_; }
  void setShowProfiler(bool show) noexcept { showProfiler_ = show; }
  [[nodiscard]] bool showProfiler() const noexcept { return showProfiler_; }
  void setShowConsole(bool show) noexcept { showConsole_ = show; }
  [[nodiscard]] bool showConsole() const noexcept { return showConsole_; }
  void setShowInspector(bool show) noexcept { showInspector_ = show; }
  [[nodiscard]] bool showInspector() const noexcept { return showInspector_; }
  void setResolution(const Vec2& resolution) noexcept { resolution_ = resolution; }
  [[nodiscard]] Vec2 resolution() const noexcept { return resolution_; }

  void beginFrame(std::uint64_t frame = 0);
  void endFrame(double deltaTime);
  void setScene(Scene* scene) noexcept { scene_ = scene; }
  [[nodiscard]] Scene* scene() const noexcept { return scene_; }
  void sampleScene(const Scene& scene);
  void samplePhysics(const PhysicsSystem& physics);
  void samplePipeline(const MemorySnapshot& snapshot);
  void flushSample();
  void reset();

  void drawOverlay(DrawList& list) const;
  void drawDebugWorld(DrawList& list, const Aabb& viewport, const PhysicsSystem* physics, const Scene* scene);

  [[nodiscard]] std::string report() const;

 private:
  [[nodiscard]] std::string fpsText() const;
  [[nodiscard]] std::string memoryText() const;
  [[nodiscard]] std::string profilerText() const;

  FrameTimeMonitor frameTime_{};
  MemoryMonitor memory_{};
  CpuProfiler cpu_{};
  GpuProfiler gpu_{};
  DebugDraw draw_{};
  DebugConsole console_{};
  ObjectInspector inspector_{};

  Scene* scene_ = nullptr;
  Vec2 resolution_{1280, 720};
  std::uint64_t frame_ = 0;
  bool enabled_ = true;
  bool visible_ = true;
  bool showFps_ = true;
  bool showMemory_ = true;
  bool showProfiler_ = false;
  bool showConsole_ = false;
  bool showInspector_ = false;
  MemorySnapshot pending_{};
};

struct ErrorLogEntry {
  std::string message;
  std::string category;
  std::string file;
  int line = 0;
  double timestamp = 0.0;
  std::uint64_t count = 1;
  bool fatal = false;
};

class ErrorLogger {
 public:
  static ErrorLogger& instance();

  void setCapacity(std::size_t capacity) noexcept { capacity_ = capacity < 16u ? 16u : capacity; }
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  void record(const std::string& message, const std::string& category = "error", const char* file = nullptr, int line = 0,
              bool fatal = false);
  void clear();
  [[nodiscard]] const std::deque<ErrorLogEntry>& entries() const noexcept { return entries_; }
  [[nodiscard]] std::size_t count() const noexcept { return entries_.size(); }
  [[nodiscard]] std::size_t occurrences() const noexcept { return occurrences_; }
  [[nodiscard]] bool hasFatal() const;
  [[nodiscard]] std::vector<ErrorLogEntry> byCategory(const std::string& category) const;
  [[nodiscard]] std::string summary() const;
  [[nodiscard]] std::string dump() const;
  [[nodiscard]] bool write(const std::string& path) const;
  void setHandler(std::function<void(const ErrorLogEntry&)> handler) { handler_ = std::move(handler); }
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }

 private:
  std::deque<ErrorLogEntry> entries_;
  std::function<void(const ErrorLogEntry&)> handler_;
  std::function<double()> clock_;
  std::size_t capacity_ = 128;
  std::size_t occurrences_ = 0;
};

}
