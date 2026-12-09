#include "b2d/world/world_systems.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

constexpr Scalar kTwoPi = pi * Scalar{2};

[[nodiscard]] Scalar mixScalar(Scalar from, Scalar to, Scalar t) noexcept { return from + (to - from) * clamp01(t); }

[[nodiscard]] Color mixColor(const Color& from, const Color& to, Scalar t) noexcept {
  const Scalar factor = clamp01(t);
  return Color{from.r + (to.r - from.r) * factor, from.g + (to.g - from.g) * factor, from.b + (to.b - from.b) * factor,
               from.a + (to.a - from.a) * factor};
}

[[nodiscard]] Scalar b2dDistanceSquared(const Vec2& a, const Vec2& b) noexcept {
  const Scalar dx = a.x - b.x;
  const Scalar dy = a.y - b.y;
  return dx * dx + dy * dy;
}

[[nodiscard]] Vec2 normalizedOr(const Vec2& value, const Vec2& fallback) noexcept {
  const Scalar length = value.length();
  if (length <= epsilon) return fallback;
  return Vec2{value.x / length, value.y / length};
}

[[nodiscard]] Scalar cross(const Vec2& a, const Vec2& b) noexcept { return a.x * b.y - a.y * b.x; }

}

void PostProcessingStack::add(const PostEffect& effect) {
  for (auto& existing : effects_) {
    if (existing.id == effect.id) {
      existing = effect;
      sortEffects();
      return;
    }
  }
  effects_.push_back(effect);
  sortEffects();
}

bool PostProcessingStack::remove(const std::string& id) {
  const auto found = std::find_if(effects_.begin(), effects_.end(), [&id](const PostEffect& effect) { return effect.id == id; });
  if (found == effects_.end()) return false;
  effects_.erase(found);
  return true;
}

void PostProcessingStack::clear() { effects_.clear(); }

void PostProcessingStack::setEnabled(const std::string& id, bool enabled) {
  if (PostEffect* entry = effect(id)) entry->enabled = enabled;
}

bool PostProcessingStack::enabled(const std::string& id) const {
  const PostEffect* entry = effect(id);
  return entry != nullptr && entry->enabled;
}

void PostProcessingStack::setIntensity(const std::string& id, Scalar intensity) {
  if (PostEffect* entry = effect(id)) entry->intensity = maxOf(intensity, Scalar{0});
}

PostEffect* PostProcessingStack::effect(const std::string& id) {
  const auto found = std::find_if(effects_.begin(), effects_.end(), [&id](const PostEffect& entry) { return entry.id == id; });
  return found == effects_.end() ? nullptr : &*found;
}

const PostEffect* PostProcessingStack::effect(const std::string& id) const {
  const auto found = std::find_if(effects_.begin(), effects_.end(), [&id](const PostEffect& entry) { return entry.id == id; });
  return found == effects_.end() ? nullptr : &*found;
}

std::size_t PostProcessingStack::enabledCount() const {
  return static_cast<std::size_t>(std::count_if(effects_.begin(), effects_.end(), [](const PostEffect& effect) { return effect.enabled; }));
}

void PostProcessingStack::sortEffects() {
  std::stable_sort(effects_.begin(), effects_.end(), [](const PostEffect& a, const PostEffect& b) { return a.order < b.order; });
}

void PostProcessingStack::apply(Color& color, const Vec2& uv, Scalar time) const {
  for (const auto& effect : effects_) {
    if (!effect.enabled) continue;
    const Scalar strength = clamp01(effect.intensity);
    switch (effect.kind) {
      case PostEffectKind::Vignette: {
        const Scalar dx = (uv.x - Scalar{0.5f}) * Scalar{2};
        const Scalar dy = (uv.y - Scalar{0.5f}) * Scalar{2};
        const Scalar radius = maxOf(effect.radius, Scalar{0.001f});
        const Scalar distance = std::sqrtf(dx * dx + dy * dy);
        const Scalar mask = clamp01((distance - radius) / maxOf(Scalar{1} - radius, Scalar{0.001f}));
        color = mixColor(color, effect.color, mask * strength);
        break;
      }
      case PostEffectKind::ChromaticAberration: {
        const Scalar shift = (uv.x - Scalar{0.5f}) * effect.amount * strength * Scalar{0.02f};
        color.r = clamp01(color.r + shift);
        color.b = clamp01(color.b - shift);
        break;
      }
      case PostEffectKind::Bloom: {
        const Scalar threshold = clamp01(effect.threshold);
        const Scalar lum = color.r * Scalar{0.299f} + color.g * Scalar{0.587f} + color.b * Scalar{0.114f};
        if (lum > threshold) {
          const Scalar boost = (lum - threshold) / maxOf(Scalar{1} - threshold, Scalar{0.001f});
          color = mixColor(color, effect.color, boost * strength * Scalar{0.5f});
        }
        break;
      }
      case PostEffectKind::ColorGrading: {
        color.r = clamp01((color.r - Scalar{0.5f}) * effect.contrast + Scalar{0.5f} + effect.brightness);
        color.g = clamp01((color.g - Scalar{0.5f}) * effect.contrast + Scalar{0.5f} + effect.brightness);
        color.b = clamp01((color.b - Scalar{0.5f}) * effect.contrast + Scalar{0.5f} + effect.brightness);
        const Scalar lum = color.r * Scalar{0.299f} + color.g * Scalar{0.587f} + color.b * Scalar{0.114f};
        const Scalar saturation = effect.saturation;
        color.r = clamp01(lum + (color.r - lum) * saturation);
        color.g = clamp01(lum + (color.g - lum) * saturation);
        color.b = clamp01(lum + (color.b - lum) * saturation);
        break;
      }
      case PostEffectKind::Grain: {
        const Scalar noise = std::sin((uv.x * 127.1f + uv.y * 311.7f + time * 61.0f) * Scalar{12.9898f}) * Scalar{43758.5453f};
        const Scalar grain = (noise - std::floorf(noise) - Scalar{0.5f}) * effect.amount * strength * Scalar{0.15f};
        color.r = clamp01(color.r + grain);
        color.g = clamp01(color.g + grain);
        color.b = clamp01(color.b + grain);
        break;
      }
      case PostEffectKind::Scanlines: {
        const Scalar period = maxOf(effect.amount, Scalar{1});
        const Scalar line = std::sin(uv.y * period * kTwoPi) * Scalar{0.5f} + Scalar{0.5f};
        const Scalar darkening = Scalar{1} - (Scalar{1} - line) * strength * Scalar{0.35f};
        color.r *= darkening;
        color.g *= darkening;
        color.b *= darkening;
        break;
      }
      case PostEffectKind::Blur: {
        const Scalar amount = strength * Scalar{0.01f};
        color.r = clamp01(color.r * (Scalar{1} - amount) + Scalar{0.5f} * amount);
        color.g = clamp01(color.g * (Scalar{1} - amount) + Scalar{0.5f} * amount);
        color.b = clamp01(color.b * (Scalar{1} - amount) + Scalar{0.5f} * amount);
        break;
      }
      case PostEffectKind::Pixelate: {
        const Scalar cells = maxOf(effect.amount, Scalar{1});
        const Scalar qx = std::floorf(uv.x * cells) / cells + Scalar{0.5f} / cells;
        const Scalar qy = std::floorf(uv.y * cells) / cells + Scalar{0.5f} / cells;
        color = mixColor(color, Color{qx, qy, color.b, color.a}, strength * Scalar{0.5f});
        break;
      }
      case PostEffectKind::Wave: {
        const Scalar offset = std::sin((uv.x * effect.amount + time) * kTwoPi) * strength * Scalar{0.01f};
        color.r = clamp01(color.r + offset);
        color.b = clamp01(color.b - offset);
        break;
      }
      default:
        break;
    }
  }
  color.r = clamp01(color.r);
  color.g = clamp01(color.g);
  color.b = clamp01(color.b);
  color.a = clamp01(color.a);
}

void PostProcessingStack::applyImage(std::vector<Color>& pixels, int width, int height, Scalar time) const {
  if (width <= 0 || height <= 0 || pixels.size() != static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) return;
  const Scalar inverseWidth = Scalar{1} / static_cast<Scalar>(width);
  const Scalar inverseHeight = Scalar{1} / static_cast<Scalar>(height);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      Color& pixel = pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
      apply(pixel, Vec2{static_cast<Scalar>(x) * inverseWidth, static_cast<Scalar>(y) * inverseHeight}, time);
    }
  }
}

void PostProcessingStack::drawOverlay(DrawList& list, const Rect& viewport, Scalar time) const {
  for (const auto& effect : effects_) {
    if (!effect.enabled) continue;
    if (effect.kind == PostEffectKind::Vignette) {
      Color tint = effect.color;
      tint.a = clamp01(effect.intensity * Scalar{0.45f});
      list.rect(viewport, tint);
    } else if (effect.kind == PostEffectKind::ColorGrading) {
      Color tint = effect.color;
      tint.a = clamp01(effect.intensity * Scalar{0.2f});
      list.rect(viewport, tint);
    } else if (effect.kind == PostEffectKind::Scanlines) {
      const int lines = static_cast<int>(maxOf(effect.amount, Scalar{2}));
      Color tint = Color{0, 0, 0, clamp01(effect.intensity * Scalar{0.2f})};
      const Scalar step = viewport.height / static_cast<Scalar>(lines);
      for (int index = 0; index < lines; ++index) {
        list.rect(Rect{viewport.x, viewport.y + static_cast<Scalar>(index) * step, viewport.width, step * Scalar{0.5f}}, tint);
      }
    } else if (effect.kind == PostEffectKind::Grain) {
      const int dots = static_cast<int>(Scalar{64} * effect.intensity);
      Color tint = Color{1, 1, 1, clamp01(effect.intensity * Scalar{0.08f})};
      for (int index = 0; index < dots; ++index) {
        const Scalar t = static_cast<Scalar>(index) / static_cast<Scalar>(maxOf(dots, 1));
        const Scalar x = viewport.x + std::fmodf(t * Scalar{7919} + time * Scalar{13}, viewport.width);
        const Scalar y = viewport.y + std::fmodf(t * Scalar{104729} + time * Scalar{7}, viewport.height);
        list.rect(Rect{x, y, Scalar{2}, Scalar{2}}, tint);
      }
    }
  }
}

Color PostProcessingStack::applyTo(const Color& color, const Vec2& uv, Scalar time) const {
  Color result = color;
  apply(result, uv, time);
  return result;
}

SaveValue PostProcessingStack::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& effect : effects_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(effect.id);
    item["kind"] = SaveValue::makeString(postEffectKindName(effect.kind));
    item["enabled"] = SaveValue::makeBool(effect.enabled);
    item["intensity"] = SaveValue::makeNumber(effect.intensity);
    item["threshold"] = SaveValue::makeNumber(effect.threshold);
    item["radius"] = SaveValue::makeNumber(effect.radius);
    item["amount"] = SaveValue::makeNumber(effect.amount);
    item["saturation"] = SaveValue::makeNumber(effect.saturation);
    item["contrast"] = SaveValue::makeNumber(effect.contrast);
    item["brightness"] = SaveValue::makeNumber(effect.brightness);
    item["order"] = SaveValue::makeNumber(effect.order);
    list.push(item);
  }
  value["effects"] = list;
  return value;
}

bool PostProcessingStack::deserialize(const SaveValue& value) {
  if (!value.isObject() || !value.has("effects")) return false;
  clear();
  for (const auto& item : value["effects"].array) {
    PostEffect effect{};
    effect.id = item["id"].asString();
    if (effect.id.empty()) continue;
    const std::string kind = item["kind"].asString("vignette");
    for (PostEffectKind candidate :
         {PostEffectKind::Vignette, PostEffectKind::ChromaticAberration, PostEffectKind::Bloom, PostEffectKind::ColorGrading, PostEffectKind::Grain,
          PostEffectKind::Scanlines, PostEffectKind::Blur, PostEffectKind::Pixelate, PostEffectKind::Wave}) {
      if (kind == postEffectKindName(candidate)) effect.kind = candidate;
    }
    effect.enabled = item["enabled"].asBool(true);
    effect.intensity = static_cast<Scalar>(item["intensity"].asNumber(1.0));
    effect.threshold = static_cast<Scalar>(item["threshold"].asNumber(0.6));
    effect.radius = static_cast<Scalar>(item["radius"].asNumber(0.75));
    effect.amount = static_cast<Scalar>(item["amount"].asNumber(1.0));
    effect.saturation = static_cast<Scalar>(item["saturation"].asNumber(1.0));
    effect.contrast = static_cast<Scalar>(item["contrast"].asNumber(1.0));
    effect.brightness = static_cast<Scalar>(item["brightness"].asNumber(0.0));
    effect.order = static_cast<int>(item["order"].asNumber(0));
    add(effect);
  }
  return true;
}

PostProcessingStack PostProcessingStack::preset(const std::string& name) {
  PostProcessingStack stack;
  if (name == "cinematic") {
    PostEffect vignette{"vignette", PostEffectKind::Vignette, true, Scalar{0.8f}, Scalar{0.6f}, Scalar{0.65f}, Scalar{1}, Scalar{1}, Scalar{1.1f}, Scalar{0},
                        Color::black(), Vec2{1, 0}, 0, {}};
    PostEffect grading{"grading", PostEffectKind::ColorGrading, true, Scalar{1}, Scalar{0.6f}, Scalar{0.75f}, Scalar{1}, Scalar{1.05f}, Scalar{1.08f}, Scalar{0},
                       Color::white(), Vec2{1, 0}, 1, {}};
    PostEffect grain{"grain", PostEffectKind::Grain, true, Scalar{0.35f}, Scalar{0.6f}, Scalar{0.75f}, Scalar{1}, Scalar{1}, Scalar{1}, Scalar{0}, Color::white(),
                     Vec2{1, 0}, 2, {}};
    stack.add(vignette);
    stack.add(grading);
    stack.add(grain);
  } else if (name == "retro") {
    PostEffect scanlines{"scanlines", PostEffectKind::Scanlines, true, Scalar{0.6f}, Scalar{0.6f}, Scalar{0.75f}, Scalar{240}, Scalar{1}, Scalar{1}, Scalar{0},
                         Color::black(), Vec2{1, 0}, 0, {}};
    PostEffect pixelate{"pixelate", PostEffectKind::Pixelate, true, Scalar{0.5f}, Scalar{0.6f}, Scalar{0.75f}, Scalar{160}, Scalar{1}, Scalar{1}, Scalar{0},
                        Color::white(), Vec2{1, 0}, 1, {}};
    stack.add(scanlines);
    stack.add(pixelate);
  } else if (name == "dream") {
    PostEffect bloom{"bloom", PostEffectKind::Bloom, true, Scalar{0.9f}, Scalar{0.55f}, Scalar{0.75f}, Scalar{1}, Scalar{1}, Scalar{1}, Scalar{0},
                     Color{1.0f, 0.95f, 0.85f, 1}, Vec2{1, 0}, 0, {}};
    PostEffect aberration{"aberration", PostEffectKind::ChromaticAberration, true, Scalar{0.4f}, Scalar{0.6f}, Scalar{0.75f}, Scalar{1}, Scalar{1}, Scalar{1},
                          Scalar{0}, Color::white(), Vec2{1, 0}, 1, {}};
    stack.add(bloom);
    stack.add(aberration);
  } else if (name == "horror") {
    PostEffect vignette{"vignette", PostEffectKind::Vignette, true, Scalar{1}, Scalar{0.6f}, Scalar{0.4f}, Scalar{1}, Scalar{1}, Scalar{1}, Scalar{0},
                        Color::black(), Vec2{1, 0}, 0, {}};
    PostEffect grading{"grading", PostEffectKind::ColorGrading, true, Scalar{1}, Scalar{0.6f}, Scalar{0.75f}, Scalar{1}, Scalar{0.3f}, Scalar{1.2f}, Scalar{-0.05f},
                       Color::white(), Vec2{1, 0}, 1, {}};
    stack.add(vignette);
    stack.add(grading);
  }
  return stack;
}

void TransitionSystem::play(const TransitionEffect& effect, std::function<void()> midpoint, std::function<void()> finished) {
  effect_ = effect;
  progress_ = Scalar{0};
  active_ = effect.kind != TransitionKind::None;
  firedMidpoint_ = false;
  midpoint_ = std::move(midpoint);
  finished_ = std::move(finished);
  if (!active_) {
    if (midpoint_) midpoint_();
    if (finished_) finished_();
  }
}

void TransitionSystem::stop() {
  active_ = false;
  progress_ = Scalar{0};
  firedMidpoint_ = false;
  midpoint_ = nullptr;
  finished_ = nullptr;
}

void TransitionSystem::update(Scalar deltaTime) {
  if (!active_ || deltaTime <= Scalar{0}) return;
  const Scalar duration = maxOf(effect_.duration, Scalar{0.001f});
  progress_ = minOf(Scalar{1}, progress_ + deltaTime / duration);
  if (!firedMidpoint_ && progress_ >= Scalar{0.5f}) {
    firedMidpoint_ = true;
    if (midpoint_) midpoint_();
  }
  if (progress_ >= Scalar{1}) {
    active_ = false;
    if (finished_) finished_();
  }
}

Scalar TransitionSystem::coverage() const {
  if (!active_ && progress_ <= Scalar{0}) return Scalar{0};
  const Scalar half = effect_.coverAndReveal ? Scalar{0.5f} : Scalar{1};
  const Scalar value = progress_ < half ? progress_ / maxOf(half, Scalar{0.001f}) : (Scalar{1} - progress_) / maxOf(Scalar{1} - half, Scalar{0.001f});
  return clamp01(value);
}

Color TransitionSystem::sample(const Vec2& uv) const {
  const Scalar amount = coverage();
  Color color = effect_.color;
  switch (effect_.kind) {
    case TransitionKind::Wipe: {
      const bool horizontal = std::fabsf(effect_.direction.x) >= std::fabsf(effect_.direction.y);
      const Scalar axis = horizontal ? uv.x : uv.y;
      const Scalar edge = effect_.direction.x + effect_.direction.y < Scalar{0} ? Scalar{1} - amount : amount;
      const Scalar soft = maxOf(effect_.smoothness, Scalar{0.001f});
      color.a = clamp01(color.a * clamp01((edge - axis) / soft + Scalar{1}));
      break;
    }
    case TransitionKind::Circle: {
      const Scalar dx = uv.x - Scalar{0.5f};
      const Scalar dy = uv.y - Scalar{0.5f};
      const Scalar distance = std::sqrtf(dx * dx + dy * dy) * Scalar{1.41421f};
      color.a = clamp01(color.a * clamp01((amount * Scalar{1.2f} - distance) / maxOf(effect_.smoothness, Scalar{0.001f})));
      break;
    }
    case TransitionKind::Dissolve: {
      const Scalar noise = std::sin(uv.x * Scalar{57.3f} + uv.y * Scalar{131.7f}) * Scalar{0.5f} + Scalar{0.5f};
      color.a = clamp01(color.a * (noise < amount ? Scalar{1} : Scalar{0}));
      break;
    }
    case TransitionKind::Pixelate: {
      const Scalar cells = maxOf(Scalar{1}, Scalar{32} * (Scalar{1} - amount) + Scalar{1});
      const Scalar qx = std::floorf(uv.x * cells) / cells;
      const Scalar qy = std::floorf(uv.y * cells) / cells;
      color.a = clamp01(color.a * (qx + qy > Scalar{0} ? amount : amount));
      break;
    }
    case TransitionKind::Curtain: {
      const Scalar center = std::fabsf(uv.x * Scalar{2} - Scalar{1});
      color.a = clamp01(color.a * (center < amount ? Scalar{1} : Scalar{0}));
      break;
    }
    case TransitionKind::Slide: {
      const Scalar axis = std::fabsf(effect_.direction.x) >= std::fabsf(effect_.direction.y) ? uv.x : uv.y;
      color.a = clamp01(color.a * (axis < amount ? Scalar{1} : Scalar{0}));
      break;
    }
    case TransitionKind::Fade:
    case TransitionKind::None:
    default: color.a = clamp01(color.a * amount); break;
  }
  return color;
}

void TransitionSystem::draw(DrawList& list, const Rect& viewport) const {
  if (effect_.kind == TransitionKind::None) return;
  const Scalar amount = coverage();
  if (amount <= Scalar{0}) return;
  Color color = effect_.color;
  switch (effect_.kind) {
    case TransitionKind::Circle: {
      color.a = clamp01(color.a * amount);
      list.circle(Vec2{viewport.centerX(), viewport.centerY()}, maxOf(viewport.width, viewport.height) * amount * Scalar{0.75f}, color);
      break;
    }
    case TransitionKind::Wipe:
    case TransitionKind::Slide: {
      const bool horizontal = std::fabsf(effect_.direction.x) >= std::fabsf(effect_.direction.y);
      color.a = clamp01(color.a);
      if (horizontal) {
        list.rect(Rect{viewport.x, viewport.y, viewport.width * amount, viewport.height}, color);
      } else {
        list.rect(Rect{viewport.x, viewport.y, viewport.width, viewport.height * amount}, color);
      }
      break;
    }
    default: {
      color.a = clamp01(color.a * amount);
      list.rect(viewport, color);
      break;
    }
  }
}

SaveValue TransitionSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["kind"] = SaveValue::makeString(transitionKindName(effect_.kind));
  value["duration"] = SaveValue::makeNumber(effect_.duration);
  value["progress"] = SaveValue::makeNumber(progress_);
  value["active"] = SaveValue::makeBool(active_);
  return value;
}

bool TransitionSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  const std::string kind = value["kind"].asString(transitionKindName(effect_.kind));
  for (TransitionKind candidate :
       {TransitionKind::None, TransitionKind::Fade, TransitionKind::Wipe, TransitionKind::Slide, TransitionKind::Circle, TransitionKind::Dissolve,
        TransitionKind::Pixelate, TransitionKind::Curtain}) {
    if (kind == transitionKindName(candidate)) effect_.kind = candidate;
  }
  effect_.duration = static_cast<Scalar>(value["duration"].asNumber(effect_.duration));
  progress_ = clamp01(static_cast<Scalar>(value["progress"].asNumber(progress_)));
  active_ = value["active"].asBool(active_);
  return true;
}

std::string DecalSystem::add(const Decal& decal) {
  Decal entry = decal;
  if (entry.id.empty()) {
    entry.id = "decal-" + std::to_string(nextId_++);
  }
  if (decals_.size() >= capacity_) {
    const auto oldest = std::min_element(decals_.begin(), decals_.end(), [](const Decal& a, const Decal& b) { return a.fadeAge < b.fadeAge; });
    if (oldest != decals_.end()) decals_.erase(oldest);
  }
  decals_.push_back(entry);
  return entry.id;
}

bool DecalSystem::remove(const std::string& id) {
  const auto found = std::find_if(decals_.begin(), decals_.end(), [&id](const Decal& decal) { return decal.id == id; });
  if (found == decals_.end()) return false;
  decals_.erase(found);
  return true;
}

void DecalSystem::clear() { decals_.clear(); }

Decal* DecalSystem::decal(const std::string& id) {
  const auto found = std::find_if(decals_.begin(), decals_.end(), [&id](const Decal& entry) { return entry.id == id; });
  return found == decals_.end() ? nullptr : &*found;
}

void DecalSystem::update(Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  for (auto& entry : decals_) {
    entry.fadeAge += deltaTime;
    if (entry.fadeTime > Scalar{0}) entry.opacity = maxOf(Scalar{0}, entry.opacity - deltaTime / entry.fadeTime);
    if (entry.lifetime > Scalar{0}) entry.lifetime -= deltaTime;
  }
  decals_.erase(std::remove_if(decals_.begin(), decals_.end(),
                               [](const Decal& entry) { return entry.opacity <= Scalar{0} || (entry.lifetime > Scalar{-1} && entry.lifetime <= Scalar{0}); }),
                decals_.end());
}

std::string DecalSystem::stampAt(const Vec2& position, const std::string& textureId, const Vec2& size, Scalar lifetime) {
  Decal entry{};
  entry.position = position;
  entry.textureId = textureId;
  entry.size = size;
  entry.lifetime = lifetime;
  return add(entry);
}

void DecalSystem::draw(DrawList& list) const {
  std::vector<const Decal*> ordered;
  ordered.reserve(decals_.size());
  for (const auto& entry : decals_) ordered.push_back(&entry);
  std::stable_sort(ordered.begin(), ordered.end(), [](const Decal* a, const Decal* b) { return a->layer < b->layer; });
  for (const Decal* entry : ordered) {
    if (entry->opacity <= Scalar{0}) continue;
    Transform transform{};
    transform.position = entry->position;
    transform.rotation = entry->rotation;
    const Rect destination{entry->position.x - entry->size.x * Scalar{0.5f}, entry->position.y - entry->size.y * Scalar{0.5f}, entry->size.x, entry->size.y};
    Color tint = entry->tint;
    tint.a = clamp01(tint.a * entry->opacity);
    list.sprite(entry->textureId, transform, destination, tint);
  }
}

std::vector<std::string> DecalSystem::overlapping(const Rect& area) const {
  std::vector<std::string> list;
  for (const auto& entry : decals_) {
    const Rect bounds = Rect::fromCenter(entry.position.x, entry.position.y, entry.size.x, entry.size.y);
    if (bounds.x < area.right() && bounds.right() > area.x && bounds.y < area.bottom() && bounds.bottom() > area.y) list.push_back(entry.id);
  }
  return list;
}

SaveValue DecalSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["capacity"] = SaveValue::makeNumber(static_cast<double>(capacity_));
  SaveValue list = SaveValue::makeArray();
  for (const auto& entry : decals_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(entry.id);
    item["texture"] = SaveValue::makeString(entry.textureId);
    item["x"] = SaveValue::makeNumber(entry.position.x);
    item["y"] = SaveValue::makeNumber(entry.position.y);
    item["w"] = SaveValue::makeNumber(entry.size.x);
    item["h"] = SaveValue::makeNumber(entry.size.y);
    item["rotation"] = SaveValue::makeNumber(entry.rotation);
    item["opacity"] = SaveValue::makeNumber(entry.opacity);
    item["lifetime"] = SaveValue::makeNumber(entry.lifetime);
    item["layer"] = SaveValue::makeNumber(entry.layer);
    list.push(item);
  }
  value["decals"] = list;
  return value;
}

bool DecalSystem::deserialize(const SaveValue& value) {
  if (!value.isObject() || !value.has("decals")) return false;
  clear();
  capacity_ = static_cast<std::size_t>(maxOf(static_cast<int>(value["capacity"].asNumber(static_cast<double>(capacity_))), 1));
  for (const auto& item : value["decals"].array) {
    Decal entry{};
    entry.id = item["id"].asString();
    entry.textureId = item["texture"].asString();
    entry.position = Vec2{static_cast<Scalar>(item["x"].asNumber(0)), static_cast<Scalar>(item["y"].asNumber(0))};
    entry.size = Vec2{static_cast<Scalar>(item["w"].asNumber(64)), static_cast<Scalar>(item["h"].asNumber(64))};
    entry.rotation = static_cast<Scalar>(item["rotation"].asNumber(0));
    entry.opacity = static_cast<Scalar>(item["opacity"].asNumber(1.0));
    entry.lifetime = static_cast<Scalar>(item["lifetime"].asNumber(-1));
    entry.layer = static_cast<int>(item["layer"].asNumber(0));
    if (!entry.id.empty()) decals_.push_back(entry);
  }
  return true;
}

}
