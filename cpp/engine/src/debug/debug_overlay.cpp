#include "b2d/debug/debug_overlay.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>

namespace b2d {

namespace {

double nowMilliseconds() {
  using Clock = std::chrono::steady_clock;
  static const Clock::time_point origin = Clock::now();
  return std::chrono::duration<double, std::milli>(Clock::now() - origin).count();
}

void drawLabel(DrawList& list, const std::string& text, const Vec2& position, const Color& color, Scalar size) {
  TextStyle style;
  style.fontSize = size;
  style.color = color;
  list.text(text, position, style);
}

}

void LegacyDebugOverlay::pushSample(double frameMs) {
  if (frameMs <= 0.0) return;
  samples_.push_back(frameMs);
  const auto limit = static_cast<std::size_t>(maxOf(options_.graphSamples, 2));
  if (samples_.size() > limit) samples_.erase(samples_.begin(), samples_.begin() + static_cast<std::ptrdiff_t>(samples_.size() - limit));
  double total = 0.0;
  for (const double value : samples_) total += value;
  average_ = samples_.empty() ? 0.0 : total / static_cast<double>(samples_.size());
  fps_ = average_ <= 0.0 ? 0.0 : 1000.0 / average_;
}

void LegacyDebugOverlay::update(const DebugStats& stats) {
  stats_ = stats;
  if (stats_.frameMs > 0.0) pushSample(stats_.frameMs);
}

void LegacyDebugOverlay::render(DrawList& list, const Vec2& viewport, const Camera2D& camera) const {
  if (!options_.visible) return;
  if (options_.drawGrid) renderGrid(list, camera, camera.visibleBounds());
  renderStats(list, viewport);
}

void LegacyDebugOverlay::renderGrid(DrawList& list, const Camera2D& camera, const Aabb& area) const {
  const Scalar step = maxOf(options_.gridSize, Scalar{8});
  const Scalar startX = std::floor(area.min.x / step) * step;
  const Scalar startY = std::floor(area.min.y / step) * step;
  const Color color = Color::rgba(0xffffff, Scalar{0.06f});
  for (Scalar x = startX; x <= area.max.x; x += step) {
    list.line(Vec2{x, area.min.y}, Vec2{x, area.max.y}, color, Scalar{1});
  }
  for (Scalar y = startY; y <= area.max.y; y += step) {
    list.line(Vec2{area.min.x, y}, Vec2{area.max.x, y}, color, Scalar{1});
  }
  (void)camera;
}

void LegacyDebugOverlay::renderBounds(DrawList& list, const std::vector<Aabb>& boxes, const Color& color) const {
  for (const auto& box : boxes) {
    const Rect rect{box.min.x, box.min.y, box.width(), box.height()};
    list.line(Vec2{rect.x, rect.y}, Vec2{rect.right(), rect.y}, color, Scalar{1});
    list.line(Vec2{rect.right(), rect.y}, Vec2{rect.right(), rect.bottom()}, color, Scalar{1});
    list.line(Vec2{rect.right(), rect.bottom()}, Vec2{rect.x, rect.bottom()}, color, Scalar{1});
    list.line(Vec2{rect.x, rect.bottom()}, Vec2{rect.x, rect.y}, color, Scalar{1});
  }
}

void LegacyDebugOverlay::renderStats(DrawList& list, const Vec2& viewport) const {
  std::vector<std::string> lines;
  lines.reserve(14);
  if (options_.drawFps) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "FPS %.1f  frame %.2f ms", fps_, average_);
    lines.emplace_back(buffer);
  }
  if (options_.drawStats) {
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "draws %zu  submitted %zu  culled %zu", stats_.drawCalls, stats_.submitted, stats_.culled);
    lines.emplace_back(buffer);
    std::snprintf(buffer, sizeof(buffer), "entities %zu  bodies %zu  tweens %zu", stats_.entities, stats_.bodies, stats_.tweens);
    lines.emplace_back(buffer);
    std::snprintf(buffer, sizeof(buffer), "particles %zu  ui %zu  textures %zu", stats_.particles, stats_.uiNodes, stats_.textures);
    lines.emplace_back(buffer);
    std::snprintf(buffer, sizeof(buffer), "memory %.1f KB  frame %llu", static_cast<double>(stats_.memoryBytes) / 1024.0,
                  static_cast<unsigned long long>(stats_.frame));
    lines.emplace_back(buffer);
  }
  const Scalar lineHeight = options_.fontSize * Scalar{1.45f};
  const Scalar width = Scalar{280};
  const Scalar height = static_cast<Scalar>(lines.size()) * lineHeight + Scalar{16} + (options_.drawGraph ? graphHeight() + Scalar{8} : Scalar{0});
  const Rect panel{options_.position.x, options_.position.y, width, height};
  list.rect(panel, options_.background);
  Scalar cursorY = panel.y + Scalar{8};
  for (std::size_t index = 0; index < lines.size(); ++index) {
    const Color color = index == 0 ? options_.accent : options_.text;
    drawLabel(list, lines[index], Vec2{panel.x + Scalar{10}, cursorY}, color, options_.fontSize);
    cursorY += lineHeight;
  }
  if (!options_.drawGraph || samples_.empty()) return;
  const Rect graph{panel.x + Scalar{10}, cursorY + Scalar{4}, width - Scalar{20}, graphHeight()};
  list.rect(graph, Color::rgba(0x000000, Scalar{0.35f}));
  const Scalar budget = Scalar{16.6667f};
  const Scalar barWidth = graph.width / static_cast<Scalar>(maxOf(static_cast<int>(samples_.size()), 1));
  for (std::size_t index = 0; index < samples_.size(); ++index) {
    const Scalar value = static_cast<Scalar>(samples_[index]);
    const Scalar normalized = clamp01(value / (budget * Scalar{2}));
    const Scalar barHeight = normalized * graph.height;
    const Color color = value > 16.6667 ? options_.warn : options_.accent;
    list.rect(Rect{graph.x + static_cast<Scalar>(index) * barWidth, graph.bottom() - barHeight, maxOf(barWidth - Scalar{1}, Scalar{1}), barHeight},
              color.withAlpha(Scalar{0.75f}));
  }
  const Scalar budgetY = graph.bottom() - (budget / (budget * Scalar{2})) * graph.height;
  list.line(Vec2{graph.x, budgetY}, Vec2{graph.right(), budgetY}, options_.error.withAlpha(Scalar{0.8f}), Scalar{1});
  (void)viewport;
}

std::string LegacyDebugOverlay::describe() const {
  char buffer[512];
  std::snprintf(buffer, sizeof(buffer),
                "fps=%.1f avg=%.2fms draws=%zu submitted=%zu culled=%zu entities=%zu bodies=%zu tweens=%zu particles=%zu ui=%zu textures=%zu",
                fps_, average_, stats_.drawCalls, stats_.submitted, stats_.culled, stats_.entities, stats_.bodies, stats_.tweens,
                stats_.particles, stats_.uiNodes, stats_.textures);
  return buffer;
}

ProfilerScope::ProfilerScope(const char* label) : label_(label), start_(nowMilliseconds()) { Profiler::instance().begin(label_); }

ProfilerScope::~ProfilerScope() { Profiler::instance().end(label_); }

Profiler& Profiler::instance() {
  static Profiler profiler;
  return profiler;
}

void Profiler::begin(const char* label) { starts_[label] = nowMilliseconds(); }

void Profiler::end(const char* label) {
  const auto iterator = starts_.find(label);
  if (iterator == starts_.end()) return;
  const double duration = nowMilliseconds() - iterator->second;
  starts_.erase(iterator);
  Sample& sample = samples_[label];
  sample.last = duration;
  sample.total += duration;
  ++sample.count;
}

void Profiler::reset() {
  samples_.clear();
  starts_.clear();
}

double Profiler::average(const char* label) const {
  const auto iterator = samples_.find(label);
  if (iterator == samples_.end() || iterator->second.count == 0u) return 0.0;
  return iterator->second.total / static_cast<double>(iterator->second.count);
}

double Profiler::last(const char* label) const {
  const auto iterator = samples_.find(label);
  return iterator == samples_.end() ? 0.0 : iterator->second.last;
}

std::string Profiler::report() const {
  std::string out;
  for (const auto& [label, sample] : samples_) {
    char buffer[128];
    std::snprintf(buffer, sizeof(buffer), "%s: last %.3f ms avg %.3f ms\n", label.c_str(), sample.last,
                  sample.count == 0u ? 0.0 : sample.total / static_cast<double>(sample.count));
    out += buffer;
  }
  return out;
}

}
