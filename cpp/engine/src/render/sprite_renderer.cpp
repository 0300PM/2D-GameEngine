#include "b2d/render/sprite_renderer.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

[[nodiscard]] Scalar positiveOr(Scalar value, Scalar fallback) noexcept { return value > epsilon ? value : fallback; }

}

int SpriteSheet::frameCount() const noexcept {
  const int safeColumns = columns < 1 ? 1 : columns;
  const int safeRows = rows < 1 ? 1 : rows;
  return safeColumns * safeRows;
}

SpriteSheetCell SpriteSheet::cell(int column, int row) const {
  SpriteSheetCell result;
  const int safeWidth = cellWidth < 1 ? 1 : cellWidth;
  const int safeHeight = cellHeight < 1 ? 1 : cellHeight;
  const int safeColumns = columns < 1 ? 1 : columns;
  const int safeRows = rows < 1 ? 1 : rows;
  result.column = std::clamp(column, 0, safeColumns - 1);
  result.row = std::clamp(row, 0, safeRows - 1);
  result.x = offsetX + margin + result.column * (safeWidth + spacing);
  result.y = offsetY + margin + result.row * (safeHeight + spacing);
  result.width = safeWidth;
  result.height = safeHeight;
  return result;
}

SpriteSheetCell SpriteSheet::cell(int index) const {
  const int count = frameCount();
  const int safe = count < 1 ? 0 : ((index % count) + count) % count;
  const int safeColumns = columns < 1 ? 1 : columns;
  return cell(safe % safeColumns, safe / safeColumns);
}

Rect SpriteSheet::frameRect(int index) const { return cell(index).rect(); }

bool SpriteSheetLibrary::addSheet(const std::string& id, const SpriteSheet& sheet) {
  if (id.empty()) return false;
  Entry entry;
  entry.sheet = sheet;
  entry.sheet.textureId = entry.sheet.textureId.empty() ? id : entry.sheet.textureId;
  sheets_[id] = std::move(entry);
  return true;
}

bool SpriteSheetLibrary::removeSheet(const std::string& id) { return sheets_.erase(id) > 0; }

const SpriteSheet* SpriteSheetLibrary::sheet(const std::string& id) const {
  const auto iterator = sheets_.find(id);
  return iterator == sheets_.end() ? nullptr : &iterator->second.sheet;
}

SpriteSheet* SpriteSheetLibrary::sheet(const std::string& id) {
  const auto iterator = sheets_.find(id);
  return iterator == sheets_.end() ? nullptr : &iterator->second.sheet;
}

bool SpriteSheetLibrary::hasSheet(const std::string& id) const { return sheets_.find(id) != sheets_.end(); }

std::vector<std::string> SpriteSheetLibrary::sheetIds() const {
  std::vector<std::string> ids;
  ids.reserve(sheets_.size());
  for (const auto& [id, entry] : sheets_) {
    (void)entry;
    ids.push_back(id);
  }
  std::sort(ids.begin(), ids.end());
  return ids;
}

bool SpriteSheetLibrary::addAnimation(const std::string& sheetId, const SpriteAnimation& animation) {
  const auto iterator = sheets_.find(sheetId);
  if (iterator == sheets_.end() || animation.empty()) return false;
  auto& animations = iterator->second.animations;
  const auto existing = std::find_if(animations.begin(), animations.end(), [&animation](const SpriteAnimation& item) {
    return item.name == animation.name;
  });
  if (existing != animations.end()) {
    *existing = animation;
  } else {
    animations.push_back(animation);
  }
  return true;
}

const SpriteAnimation* SpriteSheetLibrary::animation(const std::string& sheetId, const std::string& name) const {
  const auto iterator = sheets_.find(sheetId);
  if (iterator == sheets_.end()) return nullptr;
  for (const SpriteAnimation& item : iterator->second.animations) {
    if (item.name == name) return &item;
  }
  return nullptr;
}

std::vector<std::string> SpriteSheetLibrary::animationNames(const std::string& sheetId) const {
  std::vector<std::string> names;
  const auto iterator = sheets_.find(sheetId);
  if (iterator == sheets_.end()) return names;
  names.reserve(iterator->second.animations.size());
  for (const SpriteAnimation& item : iterator->second.animations) names.push_back(item.name);
  return names;
}

SpriteSheet SpriteSheetLibrary::fromGrid(const std::string& textureId, int cellWidth, int cellHeight, int columns, int rows) {
  SpriteSheet sheet;
  sheet.textureId = textureId;
  sheet.cellWidth = cellWidth < 1 ? 1 : cellWidth;
  sheet.cellHeight = cellHeight < 1 ? 1 : cellHeight;
  sheet.columns = columns < 1 ? 1 : columns;
  sheet.rows = rows < 1 ? 1 : rows;
  return sheet;
}

SpriteAnimation SpriteSheetLibrary::sequence(const std::string& name, int first, int last, Scalar frameDuration) {
  SpriteAnimation animation;
  animation.name = name;
  animation.frameDuration = positiveOr(frameDuration, Scalar{0.1f});
  const int step = first <= last ? 1 : -1;
  for (int index = first; step > 0 ? index <= last : index >= last; index += step) animation.frames.push_back(index);
  return animation;
}

SpriteAnimation SpriteSheetLibrary::fromRows(const std::string& name, int row, int count, Scalar frameDuration) {
  SpriteAnimation animation;
  animation.name = name;
  animation.frameDuration = positiveOr(frameDuration, Scalar{0.1f});
  const int safeCount = count < 1 ? 1 : count;
  for (int column = 0; column < safeCount; ++column) animation.frames.push_back(row * safeCount + column);
  return animation;
}

SpriteSheetLibrary SpriteSheetLibrary::createDefault() {
  SpriteSheetLibrary library;
  (void)library.addSheet("hero", fromGrid("hero", 32, 32, 4, 2));
  (void)library.addAnimation("hero", fromRows("idle", 0, 2, Scalar{0.4f}));
  (void)library.addAnimation("hero", fromRows("run", 1, 4, Scalar{0.1f}));
  (void)library.addAnimation("hero", sequence("blink", 0, 3, Scalar{0.08f}));
  (void)library.addSheet("coin", fromGrid("coin", 16, 16, 6, 1));
  (void)library.addAnimation("coin", fromRows("spin", 0, 6, Scalar{0.07f}));
  return library;
}

void SpriteSheetLibrary::clear() { sheets_.clear(); }

void SpriteAnimator::setSheet(const std::string& sheetId) {
  if (sheetId_ == sheetId) return;
  sheetId_ = sheetId;
  current_.clear();
  frame_ = 0;
  time_ = Scalar{0};
  playing_ = false;
  finished_ = false;
  reverse_ = false;
}

const SpriteAnimation* SpriteAnimator::clip() const {
  if (library_ == nullptr || sheetId_.empty() || current_.empty()) return nullptr;
  return library_->animation(sheetId_, current_);
}

void SpriteAnimator::play(const std::string& name, bool restart) {
  if (!restart && current_ == name && playing_) return;
  current_ = name;
  time_ = Scalar{0};
  frame_ = 0;
  playing_ = true;
  finished_ = false;
  reverse_ = false;
}

void SpriteAnimator::stop() {
  playing_ = false;
  finished_ = false;
  time_ = Scalar{0};
  frame_ = 0;
}

void SpriteAnimator::update(Scalar deltaTime) {
  if (!playing_ || paused_) return;
  const SpriteAnimation* animation = clip();
  if (animation == nullptr || animation->empty()) return;
  const Scalar frameDuration = positiveOr(animation->frameDuration, Scalar{0.1f}) / positiveOr(animation->speed, Scalar{1});
  time_ += maxOf(deltaTime, Scalar{0});
  while (time_ >= frameDuration) {
    time_ -= frameDuration;
    const int last = static_cast<int>(animation->frames.size()) - 1;
    if (animation->yoyo) {
      if (reverse_) {
        --frame_;
        if (frame_ < 0) frame_ = 0;
        if (frame_ == 0) reverse_ = false;
      } else {
        ++frame_;
        if (frame_ > last) frame_ = last;
        if (frame_ == last) reverse_ = true;
      }
      if (animation->loop || frame_ != 0) continue;
      playing_ = false;
      finished_ = true;
      time_ = Scalar{0};
      break;
    }
    ++frame_;
    if (frame_ > last) {
      if (animation->loop) {
        frame_ = 0;
      } else {
        frame_ = last;
        playing_ = false;
        finished_ = true;
        time_ = Scalar{0};
        break;
      }
    }
  }
}

int SpriteAnimator::frameIndex() const {
  const SpriteAnimation* animation = clip();
  if (animation == nullptr || animation->empty()) return 0;
  const int index = std::clamp(frame_, 0, static_cast<int>(animation->frames.size()) - 1);
  return animation->frames[static_cast<std::size_t>(index)];
}

Scalar SpriteAnimator::progress() const {
  const SpriteAnimation* animation = clip();
  if (animation == nullptr || animation->empty()) return Scalar{0};
  const Scalar total = animation->duration();
  if (total <= epsilon) return Scalar{1};
  const Scalar elapsed = static_cast<Scalar>(frame_) * positiveOr(animation->frameDuration, Scalar{0.1f}) + time_;
  return clamp01(elapsed / total);
}

Rect SpriteAnimator::sourceRect() const {
  if (library_ == nullptr || sheetId_.empty()) return Rect{};
  const SpriteSheet* sheetValue = library_->sheet(sheetId_);
  if (sheetValue == nullptr) return Rect{};
  return sheetValue->frameRect(frameIndex());
}

int LayerStack::add(const std::string& name, int order) {
  const auto existing = std::find_if(layers_.begin(), layers_.end(), [&name](const RenderLayer& layer) { return layer.name == name; });
  if (existing != layers_.end()) return existing->order;
  RenderLayer layer;
  layer.name = name;
  layer.order = order;
  layers_.push_back(layer);
  sort();
  return order;
}

bool LayerStack::remove(const std::string& name) {
  const auto iterator = std::find_if(layers_.begin(), layers_.end(), [&name](const RenderLayer& layer) { return layer.name == name; });
  if (iterator == layers_.end()) return false;
  layers_.erase(iterator);
  return true;
}

RenderLayer* LayerStack::find(const std::string& name) {
  for (RenderLayer& layer : layers_) {
    if (layer.name == name) return &layer;
  }
  return nullptr;
}

const RenderLayer* LayerStack::find(const std::string& name) const {
  for (const RenderLayer& layer : layers_) {
    if (layer.name == name) return &layer;
  }
  return nullptr;
}

int LayerStack::orderOf(const std::string& name) const {
  const RenderLayer* layer = find(name);
  return layer == nullptr ? 0 : layer->order;
}

bool LayerStack::setOrder(const std::string& name, int order) {
  RenderLayer* layer = find(name);
  if (layer == nullptr) return false;
  layer->order = order;
  sort();
  return true;
}

bool LayerStack::setOpacity(const std::string& name, Scalar opacity) {
  RenderLayer* layer = find(name);
  if (layer == nullptr) return false;
  layer->opacity = clamp01(opacity);
  return true;
}

bool LayerStack::setTint(const std::string& name, const Color& tint) {
  RenderLayer* layer = find(name);
  if (layer == nullptr) return false;
  layer->tint = tint;
  return true;
}

bool LayerStack::setBlend(const std::string& name, BlendMode blend) {
  RenderLayer* layer = find(name);
  if (layer == nullptr) return false;
  layer->blend = blend;
  return true;
}

bool LayerStack::setVisible(const std::string& name, bool visible) {
  RenderLayer* layer = find(name);
  if (layer == nullptr) return false;
  layer->visible = visible;
  return true;
}

std::vector<RenderLayer> LayerStack::layers() const { return layers_; }

int LayerStack::layerFor(const std::string& name) const { return orderOf(name); }

std::string LayerStack::nameFor(int layer) const {
  for (const RenderLayer& item : layers_) {
    if (item.order == layer) return item.name;
  }
  return {};
}

Color LayerStack::tintFor(int layer) const {
  for (const RenderLayer& item : layers_) {
    if (item.order == layer) return item.tint;
  }
  return Color::white();
}

Scalar LayerStack::opacityFor(int layer) const {
  for (const RenderLayer& item : layers_) {
    if (item.order == layer) return item.visible ? item.opacity : Scalar{0};
  }
  return Scalar{1};
}

BlendMode LayerStack::blendFor(int layer) const {
  for (const RenderLayer& item : layers_) {
    if (item.order == layer) return item.blend;
  }
  return BlendMode::Normal;
}

bool LayerStack::visible(int layer) const {
  for (const RenderLayer& item : layers_) {
    if (item.order == layer) return item.visible;
  }
  return true;
}

bool LayerStack::has(const std::string& name) const { return find(name) != nullptr; }

LayerStack LayerStack::createDefault() {
  LayerStack stack;
  (void)stack.add("background", -100);
  (void)stack.add("world", 0);
  (void)stack.add("entities", 10);
  (void)stack.add("foreground", 20);
  (void)stack.add("effects", 30);
  (void)stack.add("ui", 100);
  return stack;
}

void LayerStack::clear() { layers_.clear(); }

void LayerStack::sort() {
  std::stable_sort(layers_.begin(), layers_.end(), [](const RenderLayer& left, const RenderLayer& right) {
    return left.order < right.order;
  });
}

void CameraShake::start(Scalar intensity, Scalar duration, Scalar frequency) {
  intensity_ = maxOf(intensity, Scalar{0});
  duration_ = maxOf(duration, Scalar{0});
  remaining_ = duration_;
  frequency_ = maxOf(frequency, Scalar{0.1f});
  time_ = Scalar{0};
  offset_ = Vec2{};
}

void CameraShake::stop() {
  intensity_ = Scalar{0};
  duration_ = Scalar{0};
  remaining_ = Scalar{0};
  offset_ = Vec2{};
}

void CameraShake::update(Scalar deltaTime) {
  if (remaining_ <= Scalar{0}) {
    offset_ = Vec2{};
    return;
  }
  time_ += maxOf(deltaTime, Scalar{0});
  remaining_ = maxOf(remaining_ - maxOf(deltaTime, Scalar{0}), Scalar{0});
  const Scalar decay = duration_ <= epsilon ? Scalar{0} : remaining_ / duration_;
  const Scalar amplitude = intensity_ * decay;
  offset_ = Vec2{std::sin(time_ * frequency_) * amplitude, std::cos(time_ * frequency_ * Scalar{1.37f}) * amplitude};
}

Scalar CameraShake::progress() const {
  if (duration_ <= epsilon) return Scalar{1};
  return clamp01(Scalar{1} - remaining_ / duration_);
}

void CameraController::setBounds(const Aabb& bounds) {
  bounds_ = bounds;
  hasBounds_ = true;
  clamp();
}

void CameraController::clearBounds() noexcept { hasBounds_ = false; }

void CameraController::setSmoothing(Scalar smoothing) noexcept { smoothing_ = maxOf(smoothing, Scalar{0}); }

void CameraController::setZoomLimits(Scalar minimum, Scalar maximum) noexcept {
  minZoom_ = maxOf(minimum, Scalar{0.01f});
  maxZoom_ = maxOf(maximum, minZoom_);
}

void CameraController::follow(const Vec2& target, Scalar deltaTime) {
  target_ = target;
  update(deltaTime);
}

void CameraController::move(const Vec2& delta) {
  target_ += delta;
  if (camera_ != nullptr) camera_->move(delta);
  clamp();
}

void CameraController::zoomBy(Scalar factor) {
  if (camera_ == nullptr) return;
  setZoom(camera_->zoom() * factor);
}

void CameraController::setZoom(Scalar zoom) {
  if (camera_ == nullptr) return;
  camera_->setZoom(std::clamp(zoom, minZoom_, maxZoom_));
}

void CameraController::zoomToFit(const Aabb& area, Scalar padding) {
  if (camera_ == nullptr) return;
  const Vec2 viewport = camera_->viewportSize();
  const Scalar width = maxOf(area.width() + padding * Scalar{2}, Scalar{1});
  const Scalar height = maxOf(area.height() + padding * Scalar{2}, Scalar{1});
  const Scalar zoom = minOf(viewport.x / width, viewport.y / height);
  setZoom(zoom);
  centerOn(Vec2{area.min.x + area.width() * Scalar{0.5f}, area.min.y + area.height() * Scalar{0.5f}});
}

void CameraController::centerOn(const Vec2& point) {
  if (camera_ == nullptr) return;
  target_ = point;
  camera_->lookAt(point);
  clamp();
}

void CameraController::snapTo(const Vec2& point) {
  centerOn(point);
  if (camera_ != nullptr) camera_->setPosition(point);
}

Scalar CameraController::zoom() const noexcept { return camera_ == nullptr ? Scalar{1} : camera_->zoom(); }

Vec2 CameraController::position() const noexcept { return camera_ == nullptr ? Vec2{} : camera_->position(); }

void CameraController::update(Scalar deltaTime) {
  if (camera_ == nullptr) return;
  shake_.update(deltaTime);
  if (smoothing_ <= epsilon) {
    camera_->setPosition(target_ + shake_.offset());
    clamp();
    return;
  }
  const Scalar blend = clamp01(deltaTime * smoothing_);
  const Vec2 current = camera_->position();
  const Vec2 next = current + (target_ - current) * blend;
  camera_->setPosition(next + shake_.offset());
  clamp();
}

void CameraController::clamp() {
  if (camera_ == nullptr || !hasBounds_) return;
  const Vec2 viewport = camera_->viewportSize();
  const Scalar zoomValue = positiveOr(camera_->zoom(), Scalar{1});
  const Scalar halfWidth = viewport.x / (Scalar{2} * zoomValue);
  const Scalar halfHeight = viewport.y / (Scalar{2} * zoomValue);
  const Scalar minX = bounds_.min.x;
  const Scalar maxX = bounds_.max.x;
  const Scalar minY = bounds_.min.y;
  const Scalar maxY = bounds_.max.y;
  Vec2 position = camera_->position();
  const Scalar clampedX = halfWidth * Scalar{2} >= bounds_.width() ? (minX + maxX) * Scalar{0.5f} : std::clamp(position.x, minX + halfWidth, maxX - halfWidth);
  const Scalar clampedY = halfHeight * Scalar{2} >= bounds_.height() ? (minY + maxY) * Scalar{0.5f} : std::clamp(position.y, minY + halfHeight, maxY - halfHeight);
  position.x = clampedX;
  position.y = clampedY;
  camera_->setPosition(position);
}

bool VisualEffects::empty() const noexcept {
  return tintAmount <= epsilon && glowIntensity <= epsilon && blurRadius <= epsilon && opacity >= Scalar{1} - epsilon;
}

Color VisualEffects::applyTint(const Color& base) const {
  const Color result = tintAmount <= epsilon ? base : base.lerped(base.multiplied(tint), clamp01(tintAmount));
  return result.withAlpha(result.a * clamp01(opacity));
}

VisualEffects VisualEffects::glow(const Color& color, Scalar radius, Scalar intensity) {
  VisualEffects effects;
  effects.glowColor = color;
  effects.glowRadius = maxOf(radius, Scalar{0});
  effects.glowIntensity = maxOf(intensity, Scalar{0});
  return effects;
}

VisualEffects VisualEffects::blur(Scalar radius) {
  VisualEffects effects;
  effects.blurRadius = maxOf(radius, Scalar{0});
  return effects;
}

VisualEffects VisualEffects::tinted(const Color& color, Scalar amount) {
  VisualEffects effects;
  effects.tint = color;
  effects.tintAmount = clamp01(amount);
  return effects;
}

void ShaderProgram::setFloat(const std::string& uniformName, Scalar value) {
  for (ShaderUniform& uniform : uniforms) {
    if (uniform.name != uniformName) continue;
    uniform.type = ShaderUniform::Type::Float;
    uniform.floatValue = value;
    return;
  }
  ShaderUniform uniform;
  uniform.name = uniformName;
  uniform.type = ShaderUniform::Type::Float;
  uniform.floatValue = value;
  uniforms.push_back(uniform);
}

void ShaderProgram::setVec2(const std::string& uniformName, const Vec2& value) {
  for (ShaderUniform& uniform : uniforms) {
    if (uniform.name != uniformName) continue;
    uniform.type = ShaderUniform::Type::Vec2;
    uniform.vecValue = value;
    return;
  }
  ShaderUniform uniform;
  uniform.name = uniformName;
  uniform.type = ShaderUniform::Type::Vec2;
  uniform.vecValue = value;
  uniforms.push_back(uniform);
}

void ShaderProgram::setColor(const std::string& uniformName, const Color& value) {
  for (ShaderUniform& uniform : uniforms) {
    if (uniform.name != uniformName) continue;
    uniform.type = ShaderUniform::Type::Color;
    uniform.colorValue = value;
    return;
  }
  ShaderUniform uniform;
  uniform.name = uniformName;
  uniform.type = ShaderUniform::Type::Color;
  uniform.colorValue = value;
  uniforms.push_back(uniform);
}

void ShaderProgram::setTexture(const std::string& uniformName, const std::string& textureId) {
  for (ShaderUniform& uniform : uniforms) {
    if (uniform.name != uniformName) continue;
    uniform.type = ShaderUniform::Type::Texture;
    uniform.textureValue = textureId;
    return;
  }
  ShaderUniform uniform;
  uniform.name = uniformName;
  uniform.type = ShaderUniform::Type::Texture;
  uniform.textureValue = textureId;
  uniforms.push_back(uniform);
}

const ShaderUniform* ShaderProgram::uniform(const std::string& uniformName) const {
  for (const ShaderUniform& item : uniforms) {
    if (item.name == uniformName) return &item;
  }
  return nullptr;
}

bool ShaderLibrary::add(const ShaderProgram& program) {
  if (!program.valid()) return false;
  programs_[program.name] = program;
  return true;
}

bool ShaderLibrary::remove(const std::string& name) { return programs_.erase(name) > 0; }

ShaderProgram* ShaderLibrary::find(const std::string& name) {
  const auto iterator = programs_.find(name);
  return iterator == programs_.end() ? nullptr : &iterator->second;
}

const ShaderProgram* ShaderLibrary::find(const std::string& name) const {
  const auto iterator = programs_.find(name);
  return iterator == programs_.end() ? nullptr : &iterator->second;
}

bool ShaderLibrary::has(const std::string& name) const { return programs_.find(name) != programs_.end(); }

std::vector<std::string> ShaderLibrary::names() const {
  std::vector<std::string> result;
  result.reserve(programs_.size());
  for (const auto& [name, program] : programs_) {
    (void)program;
    result.push_back(name);
  }
  std::sort(result.begin(), result.end());
  return result;
}

ShaderProgram ShaderLibrary::glowProgram() {
  ShaderProgram program;
  program.name = "glow";
  program.vertexSource = "void main(){ gl_Position = a_position; }";
  program.fragmentSource = "vec4 glow(vec4 base, vec4 tint, float radius, float intensity){ return base + tint * intensity * (1.0 - radius); }";
  program.blend = BlendMode::Additive;
  program.setFloat("radius", Scalar{12});
  program.setFloat("intensity", Scalar{0.8f});
  return program;
}

ShaderProgram ShaderLibrary::blurProgram() {
  ShaderProgram program;
  program.name = "blur";
  program.vertexSource = "void main(){ gl_Position = a_position; }";
  program.fragmentSource = "vec4 blur(vec4 base, float radius){ return base * (1.0 - radius * 0.1); }";
  program.blend = BlendMode::Normal;
  program.setFloat("radius", Scalar{4});
  return program;
}

ShaderProgram ShaderLibrary::tintProgram() {
  ShaderProgram program;
  program.name = "tint";
  program.vertexSource = "void main(){ gl_Position = a_position; }";
  program.fragmentSource = "vec4 tint(vec4 base, vec4 color){ return vec4(mix(base.rgb, color.rgb, color.a), base.a); }";
  program.blend = BlendMode::Normal;
  program.setColor("color", Color::rgba(0x38bdf8, Scalar{0.5f}));
  return program;
}

void ShaderLibrary::clear() { programs_.clear(); }

int SceneGraph2D::createNode(const std::string& name) {
  const int id = nextId_++;
  Node node;
  node.id = id;
  node.name = name.empty() ? "node-" + std::to_string(id) : name;
  nodes_[id] = node;
  order_.push_back(id);
  if (root_ < 0) root_ = id;
  return id;
}

bool SceneGraph2D::removeNode(int id) {
  if (!has(id) || id == root_) return false;
  std::vector<int> pending{id};
  std::vector<int> removed;
  while (!pending.empty()) {
    const int current = pending.back();
    pending.pop_back();
    for (const int child : children(current)) pending.push_back(child);
    removed.push_back(current);
  }
  for (const int current : removed) {
    nodes_.erase(current);
    order_.erase(std::remove(order_.begin(), order_.end(), current), order_.end());
  }
  return true;
}

bool SceneGraph2D::attach(int child, int parent) {
  if (child == parent || !has(child) || !has(parent)) return false;
  int walk = parent;
  while (walk >= 0) {
    if (walk == child) return false;
    const auto iterator = nodes_.find(walk);
    walk = iterator == nodes_.end() ? -1 : iterator->second.parent;
  }
  nodes_[child].parent = parent;
  return true;
}

SceneGraph2D::Node* SceneGraph2D::node(int id) {
  const auto iterator = nodes_.find(id);
  return iterator == nodes_.end() ? nullptr : &iterator->second;
}

const SceneGraph2D::Node* SceneGraph2D::node(int id) const {
  const auto iterator = nodes_.find(id);
  return iterator == nodes_.end() ? nullptr : &iterator->second;
}

bool SceneGraph2D::has(int id) const { return nodes_.find(id) != nodes_.end(); }

std::vector<int> SceneGraph2D::children(int id) const {
  std::vector<int> result;
  for (const int candidate : order_) {
    const auto iterator = nodes_.find(candidate);
    if (iterator != nodes_.end() && iterator->second.parent == id) result.push_back(candidate);
  }
  return result;
}

Transform SceneGraph2D::worldTransform(int id) const {
  Transform result{};
  int walk = id;
  while (walk >= 0) {
    const auto iterator = nodes_.find(walk);
    if (iterator == nodes_.end()) break;
    const Transform& local = iterator->second.transform;
    const Vec2 position = result.apply(local.position);
    result = Transform{position, result.rotation + local.rotation, Vec2{result.scale.x * local.scale.x, result.scale.y * local.scale.y}};
    walk = iterator->second.parent;
  }
  return result;
}

Rect SceneGraph2D::bounds(int id) const {
  const Node* value = node(id);
  if (value == nullptr) return Rect{};
  const Transform world = worldTransform(id);
  const Rect& source = value->source;
  const Scalar width = value->useSource ? source.width * world.scale.x : Scalar{32} * world.scale.x;
  const Scalar height = value->useSource ? source.height * world.scale.y : Scalar{32} * world.scale.y;
  return Rect{world.position.x - width * value->pivot.x, world.position.y - height * value->pivot.y, width, height};
}

bool SceneGraph2D::visibleInHierarchy(int id) const {
  int walk = id;
  while (walk >= 0) {
    const auto iterator = nodes_.find(walk);
    if (iterator == nodes_.end()) return false;
    if (!iterator->second.visible) return false;
    walk = iterator->second.parent;
  }
  return true;
}

void SceneGraph2D::setZIndex(int id, Scalar zIndex) {
  Node* value = node(id);
  if (value != nullptr) value->zIndex = zIndex;
}

void SceneGraph2D::setLayer(int id, int layer) {
  Node* value = node(id);
  if (value != nullptr) value->layer = layer;
}

void SceneGraph2D::bringToFront(int id) {
  const auto iterator = std::find(order_.begin(), order_.end(), id);
  if (iterator == order_.end()) return;
  order_.erase(iterator);
  order_.push_back(id);
}

void SceneGraph2D::sendToBack(int id) {
  const auto iterator = std::find(order_.begin(), order_.end(), id);
  if (iterator == order_.end()) return;
  order_.erase(iterator);
  order_.insert(order_.begin(), id);
}

std::vector<int> SceneGraph2D::sortedDrawOrder() const {
  std::vector<int> result = order_;
  std::stable_sort(result.begin(), result.end(), [this](int left, int right) {
    const Node* a = node(left);
    const Node* b = node(right);
    if (a == nullptr || b == nullptr) return left < right;
    if (a->layer != b->layer) return a->layer < b->layer;
    if (std::fabs(a->zIndex - b->zIndex) > epsilon) return a->zIndex < b->zIndex;
    return false;
  });
  return result;
}

void SceneGraph2D::submit(DrawList& list) const {
  if (root_ < 0) return;
  for (const int id : sortedDrawOrder()) {
    const Node* value = node(id);
    if (value == nullptr || value->textureId.empty()) continue;
    if (!visibleInHierarchy(id)) continue;
    Transform world = worldTransform(id);
    const Scalar width = (value->useSource ? value->source.width : Scalar{32}) * std::fabs(world.scale.x);
    const Scalar height = (value->useSource ? value->source.height : Scalar{32}) * std::fabs(world.scale.y);
    world.scale = Vec2{std::fabs(world.scale.x), std::fabs(world.scale.y)};
    const Rect destination{world.position.x - width * value->pivot.x, world.position.y - height * value->pivot.y, width, height};
    DrawCommand& command = list.begin(DrawCommandType::Sprite);
    command.transform = Transform{Vec2{0, 0}, world.rotation, Vec2{1, 1}};
    command.tint = value->effects.applyTint(value->tint);
    command.alpha = clamp01(value->alpha * value->effects.opacity);
    command.layer = value->layer;
    command.depth = value->zIndex;
    command.blend = value->effects.blend;
    command.name = value->name;
    command.sprite.textureId = value->textureId;
    command.sprite.destination = destination;
    command.sprite.useSource = value->useSource;
    command.sprite.source = value->source;
    command.sprite.flipX = value->flipX;
    command.sprite.flipY = value->flipY;
  }
}

void SceneGraph2D::submit(DrawList& list, const Camera2D& camera) const {
  submit(list);
  for (DrawCommand& command : list.commands()) {
    if (command.type != DrawCommandType::Sprite) continue;
    if (!camera.isVisible(Aabb::fromRect(command.sprite.destination))) {
      command.visible = false;
    }
  }
}

void SceneGraph2D::clear() {
  nodes_.clear();
  order_.clear();
  root_ = -1;
  nextId_ = 1;
}

}
