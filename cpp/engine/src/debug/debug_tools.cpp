#include "b2d/debug/debug_tools.hpp"

#include "b2d/render/renderer.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#if defined(__APPLE__)
#include <mach/mach.h>
#endif
#endif

namespace b2d {

namespace {

[[nodiscard]] std::string formatDouble(double value, int precision) {
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.*f", precision, value);
  return buffer;
}

[[nodiscard]] std::string trimCopy(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return {};
  const auto last = text.find_last_not_of(" \t\r\n");
  return text.substr(first, last - first + 1);
}

[[nodiscard]] std::string lowerCopy(std::string text) {
  for (auto& character : text) character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
  return text;
}

[[nodiscard]] TextStyle overlayStyle(Scalar size, const Color& color) {
  TextStyle style;
  style.fontSize = size;
  style.color = color;
  style.shadowColor = Color{0, 0, 0, 0.65f};
  style.shadowOffset = Vec2{1, 1};
  return style;
}

[[nodiscard]] std::string kindName(const PhysicsBody& body) {
  if (body.sensor()) return "trigger";
  if (body.kinematic()) return "kinematic";
  if (body.settings().isStatic()) return "static";
  return "dynamic";
}

}

FrameTimeMonitor::FrameTimeMonitor(std::size_t capacity) : capacity_(capacity < 8u ? 8u : capacity) {}

void FrameTimeMonitor::setCapacity(std::size_t capacity) { capacity_ = capacity < 8u ? 8u : capacity; }

void FrameTimeMonitor::addSample(double deltaTime, std::uint64_t frame) {
  if (deltaTime < 0.0) return;
  if (deltaTime > stutterThreshold_) ++stutters_;
  samples_.push_back(FrameTimeSample{deltaTime, frame});
  while (samples_.size() > capacity_) samples_.pop_front();
}

void FrameTimeMonitor::reset() {
  samples_.clear();
  stutters_ = 0;
}

double FrameTimeMonitor::fps() const {
  if (samples_.empty()) return 0.0;
  double total = 0.0;
  for (const auto& sample : samples_) total += sample.seconds;
  return total <= 0.0 ? 0.0 : static_cast<double>(samples_.size()) / total;
}

FrameTimeStats FrameTimeMonitor::stats() const {
  FrameTimeStats out;
  if (samples_.empty()) return out;
  std::vector<double> values;
  values.reserve(samples_.size());
  double total = 0.0;
  out.minimum = samples_.front().seconds;
  out.maximum = samples_.front().seconds;
  for (const auto& sample : samples_) {
    values.push_back(sample.seconds);
    total += sample.seconds;
    out.minimum = b2d::minOf(out.minimum, sample.seconds);
    out.maximum = b2d::maxOf(out.maximum, sample.seconds);
  }
  out.current = samples_.back().seconds;
  out.average = total / static_cast<double>(samples_.size());
  out.fps = out.average <= 0.0 ? 0.0 : 1.0 / out.average;
  out.frames = static_cast<std::uint64_t>(samples_.size());
  out.stutters = stutters_;
  std::sort(values.begin(), values.end());
  const auto percentile = [&values](double fraction) {
    if (values.empty()) return 0.0;
    const std::size_t index = static_cast<std::size_t>(fraction * static_cast<double>(values.size() - 1u));
    return values[index];
  };
  out.percentile95 = percentile(0.95);
  out.percentile99 = percentile(0.99);
  return out;
}

std::vector<double> FrameTimeMonitor::histogram(std::size_t buckets) const {
  std::vector<double> out(buckets < 1u ? 1u : buckets, 0.0);
  if (samples_.empty()) return out;
  double maximum = 0.0;
  for (const auto& sample : samples_) maximum = b2d::maxOf(maximum, sample.seconds);
  if (maximum <= 0.0) return out;
  for (const auto& sample : samples_) {
    std::size_t index = static_cast<std::size_t>((sample.seconds / maximum) * static_cast<double>(out.size()));
    if (index >= out.size()) index = out.size() - 1u;
    out[index] += 1.0;
  }
  for (auto& value : out) value /= static_cast<double>(samples_.size());
  return out;
}

void MemoryMonitor::sample(const MemorySnapshot& snapshot) {
  current_ = snapshot;
  if (snapshot.bytes == 0u) current_.bytes = estimateBytes(snapshot);
  peak_.textures = b2d::maxOf(peak_.textures, current_.textures);
  peak_.sounds = b2d::maxOf(peak_.sounds, current_.sounds);
  peak_.fonts = b2d::maxOf(peak_.fonts, current_.fonts);
  peak_.animations = b2d::maxOf(peak_.animations, current_.animations);
  peak_.entities = b2d::maxOf(peak_.entities, current_.entities);
  peak_.components = b2d::maxOf(peak_.components, current_.components);
  peak_.bodies = b2d::maxOf(peak_.bodies, current_.bodies);
  peak_.particles = b2d::maxOf(peak_.particles, current_.particles);
  peak_.drawCommands = b2d::maxOf(peak_.drawCommands, current_.drawCommands);
  peak_.bytes = b2d::maxOf(peak_.bytes, current_.bytes);
  history_.push_back(current_.bytes);
  while (history_.size() > capacity_) history_.pop_front();
}

double MemoryMonitor::growth() const {
  if (history_.size() < 2u) return 0.0;
  const double first = static_cast<double>(history_.front());
  const double last = static_cast<double>(history_.back());
  if (first <= 0.0) return last > 0.0 ? 1.0 : 0.0;
  return (last - first) / first;
}

void MemoryMonitor::reset() {
  current_ = MemorySnapshot{};
  peak_ = MemorySnapshot{};
  history_.clear();
}

std::size_t MemoryMonitor::estimateBytes(const MemorySnapshot& snapshot) {
  constexpr std::size_t textureBytes = 4u * 128u * 128u;
  constexpr std::size_t soundBytes = 44100u * 2u * 2u;
  constexpr std::size_t entityBytes = 128u;
  constexpr std::size_t commandBytes = 96u;
  return snapshot.textures * textureBytes + snapshot.sounds * soundBytes + snapshot.fonts * 65536u +
         snapshot.animations * 1024u + snapshot.entities * entityBytes + snapshot.components * 64u + snapshot.bodies * 256u +
         snapshot.particles * 64u + snapshot.drawCommands * commandBytes;
}

std::size_t MemoryMonitor::processBytes() {
#if defined(_WIN32)
  PROCESS_MEMORY_COUNTERS_EX counters{};
  if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&counters), sizeof(counters)) != 0) {
    return static_cast<std::size_t>(counters.WorkingSetSize);
  }
  return 0u;
#elif defined(__APPLE__)
  mach_task_basic_info info{};
  mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
  if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
    return static_cast<std::size_t>(info.resident_size);
  }
  return 0u;
#elif defined(__unix__)
  const long pages = sysconf(_SC_PHYS_PAGES);
  return pages > 0 ? static_cast<std::size_t>(pages) * 4096u : 0u;
#else
  return 0u;
#endif
}

double CpuProfiler::nowSeconds() {
  using Clock = std::chrono::steady_clock;
  static const Clock::time_point origin = Clock::now();
  return std::chrono::duration<double>(Clock::now() - origin).count();
}

void CpuProfiler::beginFrame() {
  ++frameIndex_;
  for (auto& entry : entries_) {
    entry.second.sample.lastSeconds = 0.0;
    entry.second.running = false;
  }
}

void CpuProfiler::endFrame() {
  double total = 0.0;
  for (const auto& entry : entries_) total += entry.second.sample.lastSeconds;
  frameSeconds_ = total;
}

void CpuProfiler::begin(const std::string& scope) {
  if (!enabled_ || scope.empty()) return;
  auto position = entries_.find(scope);
  if (position == entries_.end()) {
    order_.push_back(scope);
    Entry entry;
    entry.sample.name = scope;
    position = entries_.emplace(scope, std::move(entry)).first;
  }
  position->second.startedAt = nowSeconds();
  position->second.running = true;
}

void CpuProfiler::end(const std::string& scope) {
  if (!enabled_ || scope.empty()) return;
  const auto position = entries_.find(scope);
  if (position == entries_.end() || !position->second.running) return;
  record(scope, nowSeconds() - position->second.startedAt);
  position->second.running = false;
}

void CpuProfiler::record(const std::string& scope, double seconds) {
  if (!enabled_ || scope.empty() || seconds < 0.0) return;
  auto position = entries_.find(scope);
  if (position == entries_.end()) {
    order_.push_back(scope);
    Entry entry;
    entry.sample.name = scope;
    position = entries_.emplace(scope, std::move(entry)).first;
  }
  ProfileSample& sample = position->second.sample;
  sample.lastSeconds += seconds;
  sample.totalSeconds += seconds;
  sample.peakSeconds = b2d::maxOf(sample.peakSeconds, seconds);
  ++sample.calls;
}

void CpuProfiler::reset() {
  entries_.clear();
  order_.clear();
  frameSeconds_ = 0.0;
  frameIndex_ = 0;
}

std::vector<ProfileSample> CpuProfiler::samples() const {
  std::vector<ProfileSample> out;
  out.reserve(order_.size());
  for (const auto& name : order_) {
    const auto position = entries_.find(name);
    if (position != entries_.end()) out.push_back(position->second.sample);
  }
  return out;
}

ProfileSample CpuProfiler::sample(const std::string& scope) const {
  const auto position = entries_.find(scope);
  return position == entries_.end() ? ProfileSample{scope} : position->second.sample;
}

double CpuProfiler::scopeShare(const std::string& scope) const {
  if (frameSeconds_ <= 0.0) return 0.0;
  return sample(scope).lastSeconds / frameSeconds_;
}

std::vector<ProfileSample> CpuProfiler::top(std::size_t count) const {
  std::vector<ProfileSample> out = samples();
  std::sort(out.begin(), out.end(),
            [](const ProfileSample& left, const ProfileSample& right) { return left.totalSeconds > right.totalSeconds; });
  if (out.size() > count) out.resize(count);
  return out;
}

void GpuProfiler::beginFrame() {
  previous_ = current_;
  current_ = GpuFrameStats{};
  perPipeline_.clear();
  order_.clear();
}

void GpuProfiler::endFrame() {
  ++frames_;
  totalDrawCalls_ += current_.drawCalls;
}

void GpuProfiler::recordDraw(const std::string& pipeline, std::uint64_t vertices, std::uint64_t textureSwitches) {
  if (!enabled_) return;
  ++current_.drawCalls;
  current_.vertices += vertices;
  current_.triangles += vertices / 3u;
  current_.textureSwitches += textureSwitches;
  if (current_.textureSwitches > current_.batches) current_.batches = current_.textureSwitches;
  if (pipeline == "sprite") current_.sprites += 1u;
  auto position = perPipeline_.find(pipeline);
  if (position == perPipeline_.end()) {
    order_.push_back(pipeline);
    position = perPipeline_.emplace(pipeline, GpuFrameStats{}).first;
  }
  ++position->second.drawCalls;
  position->second.vertices += vertices;
  position->second.triangles += vertices / 3u;
}

void GpuProfiler::recordSubmit(double seconds) { current_.submitSeconds += seconds; }

void GpuProfiler::reset() {
  current_ = GpuFrameStats{};
  previous_ = GpuFrameStats{};
  perPipeline_.clear();
  order_.clear();
  totalDrawCalls_ = 0;
  frames_ = 0;
}

GpuFrameStats GpuProfiler::pipeline(const std::string& name) const {
  const auto position = perPipeline_.find(name);
  return position == perPipeline_.end() ? GpuFrameStats{} : position->second;
}

double GpuProfiler::averageDrawCalls() const {
  return frames_ == 0u ? 0.0 : static_cast<double>(totalDrawCalls_) / static_cast<double>(frames_);
}

void DebugDraw::recordRaycast(const Vec2& from, const Vec2& to, bool hit, const Vec2& hitPoint, double lifetime) {
  RaycastRecord record;
  record.from = from;
  record.to = to;
  record.hit = hit;
  record.hitPoint = hitPoint;
  record.lifetime = lifetime;
  record.age = 0.0;
  raycasts_.push_back(record);
}

void DebugDraw::update(double deltaTime) {
  for (auto& record : raycasts_) record.age += deltaTime;
  raycasts_.erase(std::remove_if(raycasts_.begin(), raycasts_.end(),
                                 [](const RaycastRecord& record) { return record.age >= record.lifetime; }),
                  raycasts_.end());
}

void DebugDraw::clear() { raycasts_.clear(); }

void DebugDraw::drawRect(DrawList& list, const Rect& rect, const Color& color) {
  const std::vector<Vec2> points{{rect.x, rect.y},
                                 {rect.x + rect.width, rect.y},
                                 {rect.x + rect.width, rect.y + rect.height},
                                 {rect.x, rect.y + rect.height}};
  list.polyline(points, color, options_.lineWidth, true);
}

void DebugDraw::drawCircle(DrawList& list, const Vec2& center, Scalar radius, const Color& color) {
  constexpr int segments = 24;
  std::vector<Vec2> points;
  points.reserve(segments);
  for (int index = 0; index < segments; ++index) {
    const Scalar angle = (twoPi * static_cast<Scalar>(index)) / static_cast<Scalar>(segments);
    points.push_back(center + Vec2{std::cos(angle), std::sin(angle)} * radius);
  }
  list.polyline(points, color, options_.lineWidth, true);
}

void DebugDraw::drawArrow(DrawList& list, const Vec2& from, const Vec2& to, const Color& color) {
  list.line(from, to, color, options_.lineWidth);
  const Vec2 direction = (to - from);
  const Scalar length = direction.length();
  if (length <= epsilon) return;
  const Vec2 unit = direction / length;
  const Vec2 normal{-unit.y, unit.x};
  const Scalar head = b2d::minOf(Scalar{8}, length * Scalar{0.35f});
  list.line(to, to - unit * head + normal * head * Scalar{0.5f}, color, options_.lineWidth);
  list.line(to, to - unit * head - normal * head * Scalar{0.5f}, color, options_.lineWidth);
}

void DebugDraw::drawText(DrawList& list, const Vec2& position, const std::string& text, const Color& color) {
  list.text(text, position, overlayStyle(Scalar{11}, color));
}

void DebugDraw::drawGrid(DrawList& list, const Aabb& viewport) {
  if (!options_.enabled || options_.gridSpacing <= epsilon) return;
  const Scalar spacing = options_.gridSpacing;
  const Scalar startX = std::floor(viewport.min.x / spacing) * spacing;
  const Scalar startY = std::floor(viewport.min.y / spacing) * spacing;
  for (Scalar x = startX; x <= viewport.max.x; x += spacing) {
    list.line(Vec2{x, viewport.min.y}, Vec2{x, viewport.max.y}, options_.gridColor, Scalar{1});
  }
  for (Scalar y = startY; y <= viewport.max.y; y += spacing) {
    list.line(Vec2{viewport.min.x, y}, Vec2{viewport.max.x, y}, options_.gridColor, Scalar{1});
  }
}

void DebugDraw::drawColliders(DrawList& list, const PhysicsSystem& physics) {
  if (!options_.enabled || !options_.drawColliders) return;
  for (const std::uint32_t id : physics.bodyIds()) {
    const PhysicsBody* body = physics.body(id);
    if (body == nullptr) continue;
    Color color = body->settings().isStatic() ? options_.staticColor : options_.dynamicColor;
    if (body->kinematic()) color = options_.kinematicColor;
    if (body->sensor() && !options_.drawTriggers) continue;
    if (body->sensor()) color = options_.triggerColor;
    const ColliderSettings& collider = body->collider();
    const Vec2 center = body->position() + collider.shape.offset;
    switch (collider.shape.type) {
      case ColliderType::Circle:
        drawCircle(list, center, collider.shape.radius, color);
        break;
      case ColliderType::Polygon: {
        if (collider.shape.points.empty()) break;
        std::vector<Vec2> points;
        points.reserve(collider.shape.points.size());
        for (const auto& point : collider.shape.points) points.push_back(center + point);
        list.polyline(points, color, options_.lineWidth, true);
        break;
      }
      case ColliderType::Box:
      default:
        drawRect(list, Aabb::fromCenterSize(center, collider.shape.size).rect(), color);
        break;
    }
    if (options_.drawLabels) {
      drawText(list, center + Vec2{0, -collider.shape.size.y * Scalar{0.5f} - Scalar{12}}, kindName(*body), color);
    }
  }
}

void DebugDraw::drawBounds(DrawList& list, const Scene& scene) {
  if (!options_.enabled || !options_.drawBounds) return;
  World& world = const_cast<World&>(scene.world());
  for (std::size_t index = 0; index < world.capacity(); ++index) {
    const GameObject view(&world, static_cast<EntityId>(index + 1u));
    if (!view.valid() || !view.active() || !view.visible()) continue;
    const Aabb bounds = Aabb::fromCenterSize(view.worldPosition(), Vec2{32, 32});
    drawRect(list, bounds.rect(), options_.boundsColor);
    if (options_.drawLabels) drawText(list, bounds.min, view.name(), options_.boundsColor);
  }
}

void DebugDraw::drawRaycasts(DrawList& list) {
  if (!options_.enabled || !options_.drawRaycasts) return;
  for (const auto& record : raycasts_) {
    const double fade = record.lifetime <= 0.0 ? 1.0 : clamp01(static_cast<Scalar>(1.0 - record.age / record.lifetime));
    Color color = record.hit ? options_.raycastColor : options_.raycastColor;
    color.a = static_cast<Scalar>(fade);
    drawArrow(list, record.from, record.to, color);
    if (record.hit) {
      drawCircle(list, record.hitPoint, Scalar{4}, color);
      if (options_.drawLabels) drawText(list, record.hitPoint + Vec2{6, -6}, "hit", color);
    }
  }
}

void DebugDraw::drawContacts(DrawList& list, const PhysicsSystem& physics) {
  if (!options_.enabled || !options_.drawContacts) return;
  for (const auto& contact : physics.manifolds()) {
    if (!contact.colliding) continue;
    drawCircle(list, contact.point, Scalar{3}, options_.contactColor);
    list.line(contact.point, contact.point + contact.normal * Scalar{12}, options_.contactColor, options_.lineWidth);
  }
}

void DebugDraw::submit(DrawList& list, const Aabb& viewport, const PhysicsSystem* physics, const Scene* scene) {
  if (!options_.enabled) return;
  drawGrid(list, viewport);
  if (scene != nullptr) drawBounds(list, *scene);
  if (physics != nullptr) {
    drawColliders(list, *physics);
    drawContacts(list, *physics);
  }
  drawRaycasts(list);
}

void ObjectInspector::inspect(const GameObject& object) {
  if (!object.valid()) {
    clear();
    return;
  }
  scene_ = nullptr;
  selected_ = object.id();
  rebuild();
}

void ObjectInspector::inspect(const Scene& scene, EntityId id) {
  scene_ = const_cast<Scene*>(&scene);
  selected_ = id;
  rebuild();
}

void ObjectInspector::inspect(const Scene& scene, const std::string& name) {
  const GameObject object = scene.find(name);
  if (!object.valid()) {
    clear();
    return;
  }
  inspect(scene, object.id());
}

void ObjectInspector::clear() {
  selected_ = nullEntity;
  fields_.clear();
  components_.clear();
}

void ObjectInspector::refresh() { rebuild(); }

void ObjectInspector::rebuild() {
  fields_.clear();
  components_.clear();
  if (scene_ == nullptr || selected_ == nullEntity) return;
  if (!scene_->world().alive(selected_)) {
    selected_ = nullEntity;
    return;
  }
  const GameObject object = scene_->world().alive(selected_) ? GameObject(&scene_->world(), selected_) : GameObject{};
  if (!object.valid()) {
    selected_ = nullEntity;
    return;
  }
  fields_.push_back(InspectorField{"name", object.name(), true});
  const Transform transform = object.localTransform();
  fields_.push_back(InspectorField{"position", formatDouble(transform.position.x, 2) + ", " + formatDouble(transform.position.y, 2), true});
  fields_.push_back(InspectorField{"rotation", formatDouble(degrees(transform.rotation), 2), true});
  fields_.push_back(InspectorField{"scale", formatDouble(transform.scale.x, 2) + ", " + formatDouble(transform.scale.y, 2), true});
  fields_.push_back(InspectorField{"active", object.active() ? "true" : "false", true});
  fields_.push_back(InspectorField{"visible", object.visible() ? "true" : "false", true});
  fields_.push_back(InspectorField{"id", std::to_string(static_cast<unsigned>(object.id())), false});
  std::string tags;
  for (const auto& tag : object.tags()) tags += (tags.empty() ? "" : ", ") + tag;
  fields_.push_back(InspectorField{"tags", tags, false});
  if (object.valid() && object.world() != nullptr) {
    for (const Component* component : object.world()->components(object.id())) {
      if (component != nullptr) components_.push_back(component->typeName());
    }
  }
}

bool ObjectInspector::setPosition(const Vec2& value) {
  if (scene_ == nullptr || selected_ == nullEntity) return false;
  GameObject object = scene_->world().alive(selected_) ? GameObject(&scene_->world(), selected_) : GameObject{};
  if (!object.valid()) return false;
  object.setPosition(value);
  rebuild();
  return true;
}

bool ObjectInspector::setRotation(Scalar radians) {
  if (scene_ == nullptr || selected_ == nullEntity) return false;
  GameObject object = scene_->world().alive(selected_) ? GameObject(&scene_->world(), selected_) : GameObject{};
  if (!object.valid()) return false;
  object.setRotation(radians);
  rebuild();
  return true;
}

bool ObjectInspector::setScale(const Vec2& value) {
  if (scene_ == nullptr || selected_ == nullEntity) return false;
  GameObject object = scene_->world().alive(selected_) ? GameObject(&scene_->world(), selected_) : GameObject{};
  if (!object.valid()) return false;
  object.setScale(value);
  rebuild();
  return true;
}

bool ObjectInspector::setName(const std::string& name) {
  if (scene_ == nullptr || selected_ == nullEntity) return false;
  GameObject object = scene_->world().alive(selected_) ? GameObject(&scene_->world(), selected_) : GameObject{};
  if (!object.valid()) return false;
  object.setName(name);
  rebuild();
  return true;
}

bool ObjectInspector::setActive(bool value) {
  if (scene_ == nullptr || selected_ == nullEntity) return false;
  GameObject object = scene_->world().alive(selected_) ? GameObject(&scene_->world(), selected_) : GameObject{};
  if (!object.valid()) return false;
  object.setActive(value);
  rebuild();
  return true;
}

bool ObjectInspector::setVisible(bool value) {
  if (scene_ == nullptr || selected_ == nullEntity) return false;
  GameObject object = scene_->world().alive(selected_) ? GameObject(&scene_->world(), selected_) : GameObject{};
  if (!object.valid()) return false;
  object.setVisible(value);
  rebuild();
  return true;
}

std::string ObjectInspector::describe() const {
  if (selected_ == nullEntity) return "no selection";
  std::string out;
  for (const auto& field : fields_) out += field.label + ": " + field.value + "\n";
  if (!components_.empty()) {
    out += "components: ";
    for (std::size_t index = 0; index < components_.size(); ++index) {
      out += (index == 0u ? "" : ", ") + components_[index];
    }
    out += "\n";
  }
  return out;
}

void ObjectInspector::draw(DrawList& list, const Vec2& origin, const Vec2& size) const {
  const Rect panel{origin.x, origin.y, size.x, size.y};
  list.rect(panel, Color{0, 0, 0, 0.72f});
  list.polyline({{panel.x, panel.y},
                 {panel.x + panel.width, panel.y},
                 {panel.x + panel.width, panel.y + panel.height},
                 {panel.x, panel.y + panel.height}},
                Color::rgb(0x4fc3f7), Scalar{1}, true);
  Scalar y = panel.y + Scalar{8};
  const TextStyle title = overlayStyle(Scalar{13}, Color::rgb(0x4fc3f7));
  list.text("Inspector", Vec2{panel.x + Scalar{8}, y}, title);
  y += Scalar{18};
  if (selected_ == nullEntity) {
    list.text("nothing selected", Vec2{panel.x + Scalar{8}, y}, overlayStyle(Scalar{11}, Color::gray()));
    return;
  }
  const TextStyle row = overlayStyle(Scalar{11}, Color::white());
  for (const auto& field : fields_) {
    list.text(field.label, Vec2{panel.x + Scalar{8}, y}, row);
    list.text(field.value, Vec2{panel.x + Scalar{96}, y}, row);
    y += Scalar{14};
  }
  if (!components_.empty()) {
    list.text("components", Vec2{panel.x + Scalar{8}, y}, overlayStyle(Scalar{11}, Color::rgb(0xfff176)));
    y += Scalar{14};
    for (const auto& component : components_) {
      list.text(component, Vec2{panel.x + Scalar{16}, y}, row);
      y += Scalar{14};
    }
  }
}

std::vector<std::string> DebugConsole::tokenize(const std::string& input) {
  std::vector<std::string> out;
  std::string current;
  bool quoted = false;
  for (const char character : input) {
    if (character == '"') {
      quoted = !quoted;
      continue;
    }
    if (!quoted && (character == ' ' || character == '\t')) {
      if (!current.empty()) {
        out.push_back(current);
        current.clear();
      }
      continue;
    }
    current += character;
  }
  if (!current.empty()) out.push_back(current);
  return out;
}

void DebugConsole::print(const std::string& text, const std::string& level) {
  DebugConsoleLine line;
  line.text = text;
  line.level = level;
  line.timestamp = clock_ ? clock_() : 0.0;
  lines_.push_back(std::move(line));
  while (lines_.size() > capacity_) lines_.pop_front();
}

void DebugConsole::clear() { lines_.clear(); }

void DebugConsole::registerCommand(const std::string& name, Command command, const std::string& help) {
  if (name.empty() || !command) return;
  commands_[lowerCopy(name)] = Entry{std::move(command), help};
}

bool DebugConsole::hasCommand(const std::string& name) const {
  return commands_.find(lowerCopy(name)) != commands_.end();
}

bool DebugConsole::unregisterCommand(const std::string& name) { return commands_.erase(lowerCopy(name)) > 0u; }

std::vector<std::string> DebugConsole::commands() const {
  std::vector<std::string> out;
  out.reserve(commands_.size());
  for (const auto& entry : commands_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

std::string DebugConsole::help() const {
  std::string out;
  std::vector<std::string> names = commands();
  for (const auto& name : names) {
    const auto position = commands_.find(name);
    out += name;
    if (position != commands_.end() && !position->second.help.empty()) out += " - " + position->second.help;
    out += "\n";
  }
  return out;
}

std::string DebugConsole::execute(const std::string& input) {
  const std::string trimmed = trimCopy(input);
  if (trimmed.empty()) return {};
  history_.push_back(trimmed);
  while (history_.size() > historyCapacity_) history_.erase(history_.begin());
  const std::vector<std::string> tokens = tokenize(trimmed);
  if (tokens.empty()) return {};
  const std::string name = lowerCopy(tokens[0]);
  const auto position = commands_.find(name);
  if (position == commands_.end()) {
    const std::string message = "unknown command: " + tokens[0];
    print(message, "error");
    return message;
  }
  std::vector<std::string> arguments(tokens.begin() + 1, tokens.end());
  std::string result;
  try {
    result = position->second.command(arguments);
  } catch (const std::exception& error) {
    result = std::string("command failed: ") + error.what();
  } catch (...) {
    result = "command failed";
  }
  if (!result.empty()) print(result, "info");
  return result;
}

std::vector<std::string> DebugConsole::complete(const std::string& prefix) const {
  std::vector<std::string> out;
  const std::string needle = lowerCopy(prefix);
  for (const auto& entry : commands_) {
    if (entry.first.compare(0, needle.size(), needle) == 0) out.push_back(entry.first);
  }
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<DebugConsoleLine> DebugConsole::filter(const std::string& text) const {
  std::vector<DebugConsoleLine> out;
  const std::string needle = lowerCopy(text);
  for (const auto& line : lines_) {
    if (needle.empty() || lowerCopy(line.text).find(needle) != std::string::npos) out.push_back(line);
  }
  return out;
}

std::vector<DebugConsoleLine> DebugConsole::recent(std::size_t count) const {
  std::vector<DebugConsoleLine> out;
  const std::size_t available = b2d::minOf(count, lines_.size());
  out.assign(lines_.end() - static_cast<std::ptrdiff_t>(available), lines_.end());
  return out;
}

std::size_t DebugConsole::count(const std::string& level) const {
  std::size_t total = 0;
  for (const auto& line : lines_) {
    if (line.level == level) ++total;
  }
  return total;
}

DebugOverlay::DebugOverlay() {
  console_.registerCommand("help", [this](const std::vector<std::string>&) { return console_.help(); }, "list commands");
  console_.registerCommand("clear", [this](const std::vector<std::string>&) {
    console_.clear();
    return std::string{"console cleared"};
  }, "clear the console");
  console_.registerCommand("fps", [this](const std::vector<std::string>&) { return fpsText(); }, "show frame statistics");
  console_.registerCommand("memory", [this](const std::vector<std::string>&) { return memoryText(); }, "show memory usage");
  console_.registerCommand("profile", [this](const std::vector<std::string>&) {
    showProfiler_ = !showProfiler_;
    return std::string{"profiler "} + (showProfiler_ ? "on" : "off");
  }, "toggle profiler");
  console_.registerCommand("debugdraw", [this](const std::vector<std::string>& arguments) {
    if (arguments.empty()) return std::string{"usage: debugdraw <on|off>"};
    const std::string value = lowerCopy(arguments[0]);
    draw_.setEnabled(value == "on" || value == "1" || value == "true");
    return std::string{"debug draw "} + (draw_.enabled() ? "on" : "off");
  }, "toggle debug drawing");
  console_.registerCommand("inspect", [this](const std::vector<std::string>& arguments) {
    if (arguments.empty() || scene_ == nullptr) return std::string{"usage: inspect <name>"};
    const GameObject object = scene_->find(arguments[0]);
    if (!object.valid()) return "no such object: " + arguments[0];
    inspector_.setScene(scene_);
    inspector_.inspect(*scene_, object.id());
    showInspector_ = true;
    return std::string{"inspecting "} + arguments[0];
  }, "inspect an object");
}

void DebugOverlay::beginFrame(std::uint64_t frame) {
  frame_ = frame;
  cpu_.beginFrame();
  gpu_.beginFrame();
}

void DebugOverlay::endFrame(double deltaTime) {
  cpu_.endFrame();
  gpu_.endFrame();
  frameTime_.addSample(deltaTime, frame_);
  memory_.sample(pending_);
}

void DebugOverlay::flushSample() { memory_.sample(pending_); }

void DebugOverlay::sampleScene(const Scene& scene) {
  World& world = const_cast<World&>(scene.world());
  pending_.entities = world.count();
  std::size_t components = 0;
  for (std::size_t index = 0; index < world.capacity(); ++index) {
    const EntityId id = static_cast<EntityId>(index + 1u);
    if (!world.alive(id)) continue;
    components += world.components(id).size();
  }
  pending_.components = components;
}

void DebugOverlay::samplePhysics(const PhysicsSystem& physics) { pending_.bodies = physics.bodyIds().size(); }

void DebugOverlay::samplePipeline(const MemorySnapshot& snapshot) { pending_ = snapshot; }

void DebugOverlay::reset() {
  frameTime_.reset();
  memory_.reset();
  cpu_.reset();
  gpu_.reset();
  draw_.clear();
  console_.clear();
  inspector_.clear();
  frame_ = 0;
  pending_ = MemorySnapshot{};
}

std::string DebugOverlay::fpsText() const {
  const FrameTimeStats stats = frameTime_.stats();
  return "fps " + formatDouble(stats.fps, 1) + " | frame " + formatDouble(stats.current * 1000.0, 2) + " ms | avg " +
         formatDouble(stats.average * 1000.0, 2) + " ms | max " + formatDouble(stats.maximum * 1000.0, 2) + " ms";
}

std::string DebugOverlay::memoryText() const {
  const MemorySnapshot& current = memory_.current();
  std::ostringstream out;
  out << "mem " << (current.bytes / 1024u) << " KB (peak " << (memory_.peak().bytes / 1024u) << " KB)"
      << " | textures " << current.textures << " | entities " << current.entities << " | bodies " << current.bodies
      << " | draws " << current.drawCommands;
  return out.str();
}

std::string DebugOverlay::profilerText() const {
  std::string out = "cpu " + formatDouble(cpu_.frameSeconds() * 1000.0, 2) + " ms | gpu " +
                    formatDouble(gpu_.current().submitSeconds * 1000.0, 2) + " ms | draws " +
                    std::to_string(gpu_.current().drawCalls);
  return out;
}

void DebugOverlay::drawOverlay(DrawList& list) const {
  if (!enabled_ || !visible_) return;
  Scalar y = Scalar{8};
  const Scalar x = Scalar{8};
  const TextStyle body = overlayStyle(Scalar{12}, Color::rgb(0xffffff));
  const Rect background{Scalar{0}, Scalar{0}, Scalar{340}, Scalar{110}};
  list.rect(background, Color{0, 0, 0, 0.55f});
  if (showFps_) {
    list.text(fpsText(), Vec2{x, y}, body);
    y += Scalar{16};
  }
  if (showMemory_) {
    list.text(memoryText(), Vec2{x, y}, body);
    y += Scalar{16};
  }
  if (showProfiler_) {
    list.text(profilerText(), Vec2{x, y}, body);
    y += Scalar{16};
    for (const auto& sample : cpu_.top(6)) {
      list.text(sample.name + " " + formatDouble(sample.lastSeconds * 1000.0, 2) + " ms",
                Vec2{x + Scalar{8}, y}, overlayStyle(Scalar{11}, Color::rgb(0x81c784)));
      y += Scalar{13};
    }
  }
  if (showConsole_) {
    Scalar lineY = resolution_.y - Scalar{160};
    list.rect(Rect{Scalar{0}, lineY - Scalar{8}, resolution_.x, Scalar{168}}, Color{0, 0, 0, 0.62f});
    for (const auto& line : console_.recent(9)) {
      Color color = Color::white();
      if (line.level == "warn") color = Color::rgb(0xffb74d);
      if (line.level == "error") color = Color::rgb(0xef5350);
      list.text(line.text, Vec2{Scalar{8}, lineY}, overlayStyle(Scalar{11}, color));
      lineY += Scalar{14};
    }
  }
  if (showInspector_ && inspector_.active()) {
    inspector_.draw(list, Vec2{resolution_.x - Scalar{250}, Scalar{8}}, Vec2{Scalar{242}, Scalar{220}});
  }
}

void DebugOverlay::drawDebugWorld(DrawList& list, const Aabb& viewport, const PhysicsSystem* physics, const Scene* scene) {
  if (!enabled_) return;
  draw_.submit(list, viewport, physics, scene);
}

std::string DebugOverlay::report() const {
  std::ostringstream out;
  const FrameTimeStats stats = frameTime_.stats();
  out << "frames: " << stats.frames << "\n";
  out << "fps: " << formatDouble(stats.fps, 2) << "\n";
  out << "frame ms: " << formatDouble(stats.current * 1000.0, 3) << "\n";
  out << "average ms: " << formatDouble(stats.average * 1000.0, 3) << "\n";
  out << "p95 ms: " << formatDouble(stats.percentile95 * 1000.0, 3) << "\n";
  out << "p99 ms: " << formatDouble(stats.percentile99 * 1000.0, 3) << "\n";
  out << "stutters: " << stats.stutters << "\n";
  out << memoryText() << "\n";
  out << profilerText() << "\n";
  return out.str();
}

ErrorLogger& ErrorLogger::instance() {
  static ErrorLogger logger;
  return logger;
}

void ErrorLogger::record(const std::string& message, const std::string& category, const char* file, int line, bool fatal) {
  ++occurrences_;
  for (auto& entry : entries_) {
    if (entry.message == message && entry.category == category) {
      ++entry.count;
      entry.fatal = entry.fatal || fatal;
      if (handler_) handler_(entry);
      return;
    }
  }
  ErrorLogEntry entry;
  entry.message = message;
  entry.category = category;
  entry.file = file == nullptr ? std::string{} : std::string{file};
  entry.line = line;
  entry.fatal = fatal;
  entry.timestamp = clock_ ? clock_() : 0.0;
  entries_.push_back(entry);
  while (entries_.size() > capacity_) entries_.pop_front();
  if (handler_) handler_(entries_.back());
}

void ErrorLogger::clear() {
  entries_.clear();
  occurrences_ = 0;
}

bool ErrorLogger::hasFatal() const {
  return std::any_of(entries_.begin(), entries_.end(), [](const ErrorLogEntry& entry) { return entry.fatal; });
}

std::vector<ErrorLogEntry> ErrorLogger::byCategory(const std::string& category) const {
  std::vector<ErrorLogEntry> out;
  for (const auto& entry : entries_) {
    if (entry.category == category) out.push_back(entry);
  }
  return out;
}

std::string ErrorLogger::summary() const {
  std::ostringstream out;
  out << entries_.size() << " unique errors, " << occurrences_ << " total";
  if (hasFatal()) out << " (fatal present)";
  return out.str();
}

std::string ErrorLogger::dump() const {
  std::ostringstream out;
  for (const auto& entry : entries_) {
    out << "[" << entry.category << "] " << entry.message;
    if (!entry.file.empty()) out << " (" << entry.file << ":" << entry.line << ")";
    out << " x" << entry.count;
    if (entry.fatal) out << " FATAL";
    out << "\n";
  }
  return out.str();
}

bool ErrorLogger::write(const std::string& path) const {
  std::error_code error;
  const std::filesystem::path target(path);
  if (target.has_parent_path()) std::filesystem::create_directories(target.parent_path(), error);
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  if (!stream.is_open()) return false;
  stream << dump();
  return stream.good();
}

}
