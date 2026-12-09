#pragma once

#include "b2d/math/vec.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct DebugStats {
  double frameMs = 0.0;
  double averageFrameMs = 0.0;
  double fps = 0.0;
  std::size_t drawCalls = 0;
  std::size_t submitted = 0;
  std::size_t drawn = 0;
  std::size_t culled = 0;
  std::size_t entities = 0;
  std::size_t bodies = 0;
  std::size_t tweens = 0;
  std::size_t particles = 0;
  std::size_t uiNodes = 0;
  std::size_t textures = 0;
  std::size_t memoryBytes = 0;
  std::uint64_t frame = 0;
};

struct DebugOverlayOptions {
  bool visible = true;
  bool drawFps = true;
  bool drawStats = true;
  bool drawGraph = true;
  bool drawEntityBounds = false;
  bool drawColliders = false;
  bool drawGrid = false;
  bool drawUiFrames = false;
  Scalar gridSize = Scalar{64};
  Scalar fontSize = Scalar{13};
  Vec2 position{8, 8};
  Color background = Color::rgba(0x0b1016, Scalar{0.72f});
  Color text = Color::rgb(0xd8e2ec);
  Color accent = Color::rgb(0x4ade80);
  Color warn = Color::rgb(0xfbbf24);
  Color error = Color::rgb(0xf87171);
  int graphSamples = 120;
};

class LegacyDebugOverlay {
 public:
  LegacyDebugOverlay() = default;

  void setOptions(const DebugOverlayOptions& options) { options_ = options; }
  [[nodiscard]] const DebugOverlayOptions& options() const noexcept { return options_; }
  [[nodiscard]] DebugOverlayOptions& options() noexcept { return options_; }

  void toggle() noexcept { options_.visible = !options_.visible; }
  void setVisible(bool visible) noexcept { options_.visible = visible; }
  [[nodiscard]] bool visible() const noexcept { return options_.visible; }

  void pushSample(double frameMs);
  void update(const DebugStats& stats);

  void render(DrawList& list, const Vec2& viewport, const Camera2D& camera) const;
  void renderStats(DrawList& list, const Vec2& viewport) const;
  void renderGrid(DrawList& list, const Camera2D& camera, const Aabb& area) const;
  void renderBounds(DrawList& list, const std::vector<Aabb>& boxes, const Color& color) const;

  [[nodiscard]] double averageFrameMs() const noexcept { return average_; }
  [[nodiscard]] double fps() const noexcept { return fps_; }
  [[nodiscard]] const std::vector<double>& samples() const noexcept { return samples_; }

  [[nodiscard]] std::string report() const;
  [[nodiscard]] std::string describe() const;

 private:
  [[nodiscard]] Scalar graphHeight() const noexcept { return options_.graphSamples <= 0 ? Scalar{0} : Scalar{48}; }

  DebugOverlayOptions options_{};
  DebugStats stats_{};
  std::vector<double> samples_;
  double average_ = 0.0;
  double fps_ = 0.0;
};

struct ProfilerScope {
  explicit ProfilerScope(const char* label);
  ~ProfilerScope();
  ProfilerScope(const ProfilerScope&) = delete;
  ProfilerScope& operator=(const ProfilerScope&) = delete;

 private:
  const char* label_ = nullptr;
  double start_ = 0.0;
};

class Profiler {
 public:
  static Profiler& instance();
  void begin(const char* label);
  void end(const char* label);
  void reset();
  [[nodiscard]] double average(const char* label) const;
  [[nodiscard]] double last(const char* label) const;
  [[nodiscard]] std::string report() const;

 private:
  struct Sample {
    double last = 0.0;
    double total = 0.0;
    std::uint64_t count = 0;
  };

  std::unordered_map<std::string, Sample> samples_;
  std::unordered_map<std::string, double> starts_;
};

}
