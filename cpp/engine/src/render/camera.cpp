#include "b2d/render/render_types.hpp"

#include "b2d/math/mat3.hpp"

#include <cmath>

namespace b2d {

Rect BitmapFont::glyphRect(char character) const {
  const auto iterator = glyphs.find(character);
  if (iterator != glyphs.end()) return iterator->second;
  const int index = static_cast<int>(static_cast<unsigned char>(character)) - firstCodepoint;
  if (index < 0 || columns <= 0) return Rect{0, 0, static_cast<Scalar>(glyphWidth), static_cast<Scalar>(glyphHeight)};
  const int column = index % columns;
  const int row = index / columns;
  return Rect{static_cast<Scalar>(column * glyphWidth), static_cast<Scalar>(row * glyphHeight), static_cast<Scalar>(glyphWidth),
              static_cast<Scalar>(glyphHeight)};
}

Scalar BitmapFont::measure(const std::string& value, Scalar scale) const {
  if (!monospaced) {
    Scalar total = Scalar{0};
    for (const char character : value) total += glyphRect(character).width * scale;
    return total;
  }
  return static_cast<Scalar>(value.size()) * static_cast<Scalar>(glyphWidth) * scale;
}

Scalar CameraEffect::progress() const noexcept {
  if (duration <= Scalar{0}) return Scalar{1};
  return clamp01(elapsed / duration);
}

void Camera2D::setZoom(Scalar zoom) noexcept {
  zoom_ = maxOf(zoom, Scalar{0.01f});
  dirty_ = true;
}

void Camera2D::setViewportSize(const Vec2& size) noexcept {
  viewportSize_ = Vec2{maxOf(size.x, Scalar{1}), maxOf(size.y, Scalar{1})};
  dirty_ = true;
}

void Camera2D::setBounds(const Aabb& bounds) noexcept {
  bounds_ = bounds;
  hasBounds_ = bounds.width() > Scalar{0} && bounds.height() > Scalar{0};
  dirty_ = true;
}

void Camera2D::setAnchor(const Vec2& anchor) noexcept {
  anchor_ = Vec2{clamp01(anchor.x), clamp01(anchor.y)};
  dirty_ = true;
}

void Camera2D::lookAt(const Vec2& target) noexcept {
  position_ = target;
  dirty_ = true;
}

const Mat3& Camera2D::viewMatrix() const {
  if (!dirty_) return view_;
  const Vec2 half = viewportSize_ * Scalar{0.5f};
  const Vec2 center = position_ + Vec2{(Scalar{0.5f} - anchor_.x) * viewportSize_.x, (Scalar{0.5f} - anchor_.y) * viewportSize_.y};
  const Vec2 scaled = Vec2{zoom_ * viewportSize_.x, zoom_ * viewportSize_.y};
  view_ = Mat3::identity();
  view_ = view_ * Mat3::translation(half.x, half.y);
  view_ = view_ * Mat3::scaling(zoom_, zoom_);
  if (std::fabs(rotation_) > epsilon) view_ = view_ * Mat3::rotation(rotation_);
  view_ = view_ * Mat3::translation(-(center.x + shakeOffset_.x), -(center.y + shakeOffset_.y));
  (void)scaled;
  dirty_ = false;
  return view_;
}

Mat3 Camera2D::inverseMatrix() const {
  (void)viewMatrix();
  return view_.inverted();
}

Aabb Camera2D::visibleBounds() const {
  const Mat3 inverse = inverseMatrix();
  const Vec2 topLeft = inverse.transformPoint(Vec2{0, 0});
  const Vec2 topRight = inverse.transformPoint(Vec2{viewportSize_.x, 0});
  const Vec2 bottomLeft = inverse.transformPoint(Vec2{0, viewportSize_.y});
  const Vec2 bottomRight = inverse.transformPoint(Vec2{viewportSize_.x, viewportSize_.y});
  const Scalar minX = minOf(minOf(topLeft.x, topRight.x), minOf(bottomLeft.x, bottomRight.x));
  const Scalar maxX = maxOf(maxOf(topLeft.x, topRight.x), maxOf(bottomLeft.x, bottomRight.x));
  const Scalar minY = minOf(minOf(topLeft.y, topRight.y), minOf(bottomLeft.y, bottomRight.y));
  const Scalar maxY = maxOf(maxOf(topLeft.y, topRight.y), maxOf(bottomLeft.y, bottomRight.y));
  return Aabb{Vec2{minX, minY}, Vec2{maxX, maxY}};
}

Vec2 Camera2D::worldToScreen(const Vec2& world) const { return viewMatrix().transformPoint(world); }

Vec2 Camera2D::screenToWorld(const Vec2& screen) const { return inverseMatrix().transformPoint(screen); }

bool Camera2D::isVisible(const Aabb& box) const { return box.overlaps(visibleBounds()); }

Camera2D Camera2D::createFollow(Scalar smoothing, const Aabb& bounds) {
  Camera2D camera;
  camera.setSmoothing(smoothing);
  if (bounds.width() > Scalar{0} && bounds.height() > Scalar{0}) camera.setBounds(bounds);
  return camera;
}

void Camera2D::follow(const Vec2& target, Scalar deltaTime) {
  if (smoothing_ <= epsilon) {
    lookAt(target);
    return;
  }
  const Scalar factor = Scalar{1} - std::exp(-smoothing_ * deltaTime);
  position_ += (target - position_) * clamp01(factor);
  clampToBounds();
  dirty_ = true;
}

void Camera2D::clampToBounds() {
  if (!hasBounds_) return;
  const Vec2 half = viewportSize_ / (zoom_ * Scalar{2});
  if (bounds_.width() <= half.x * Scalar{2}) {
    position_.x = bounds_.center().x;
  } else {
    position_.x = clamp(position_.x, bounds_.min.x + half.x, bounds_.max.x - half.x);
  }
  if (bounds_.height() <= half.y * Scalar{2}) {
    position_.y = bounds_.center().y;
  } else {
    position_.y = clamp(position_.y, bounds_.min.y + half.y, bounds_.max.y - half.y);
  }
}

void Camera2D::shake(Scalar intensity, Scalar duration, Scalar frequency) {
  CameraEffect effect;
  effect.type = CameraEffect::Type::Shake;
  effect.intensity = intensity;
  effect.duration = duration;
  effect.frequency = frequency;
  effects_.push_back(effect);
}

void Camera2D::flash(const Color& color, Scalar duration) {
  CameraEffect effect;
  effect.type = CameraEffect::Type::Flash;
  effect.color = color;
  effect.duration = duration;
  effect.additive = true;
  effects_.push_back(effect);
}

void Camera2D::fade(const Color& color, Scalar duration) {
  CameraEffect effect;
  effect.type = CameraEffect::Type::Fade;
  effect.color = color;
  effect.duration = duration;
  effects_.push_back(effect);
}

void Camera2D::zoomTo(Scalar zoom, Scalar duration) {
  if (duration <= epsilon) {
    setZoom(zoom);
    return;
  }
  CameraEffect effect;
  effect.type = CameraEffect::Type::Zoom;
  effect.duration = duration;
  effect.intensity = zoom;
  zoomStart_ = zoom_;
  zoomTarget_ = zoom;
  effects_.push_back(effect);
}

void Camera2D::panTo(const Vec2& target, Scalar duration) {
  if (duration <= epsilon) {
    lookAt(target);
    return;
  }
  CameraEffect effect;
  effect.type = CameraEffect::Type::Pan;
  effect.duration = duration;
  effect.target = target;
  panStart_ = position_;
  panTarget_ = target;
  effects_.push_back(effect);
}

void Camera2D::stopEffects() {
  effects_.clear();
  shakeOffset_ = Vec2{};
  overlay_ = Color::transparent();
}

void Camera2D::updateEffects(Scalar deltaTime) {
  if (effects_.empty()) return;
  Vec2 shake{};
  Color overlay = Color::transparent();
  for (auto& effect : effects_) {
    effect.elapsed += deltaTime;
    const Scalar progress = effect.progress();
    switch (effect.type) {
      case CameraEffect::Type::Shake: {
        const Scalar falloff = Scalar{1} - progress;
        const Scalar phase = static_cast<Scalar>(effect.elapsed) * effect.frequency;
        shake += Vec2{std::sin(phase * Scalar{1.7f}), std::cos(phase * Scalar{2.3f})} * (effect.intensity * falloff);
        break;
      }
      case CameraEffect::Type::Flash: {
        const Scalar alpha = (Scalar{1} - progress) * effect.intensity;
        overlay = effect.color.withAlpha(maxOf(overlay.a, alpha));
        break;
      }
      case CameraEffect::Type::Fade: {
        const Scalar alpha = progress * effect.intensity;
        overlay = effect.color.withAlpha(maxOf(overlay.a, alpha));
        break;
      }
      case CameraEffect::Type::Zoom: {
        zoom_ = lerp(zoomStart_, zoomTarget_, progress);
        dirty_ = true;
        break;
      }
      case CameraEffect::Type::Pan: {
        position_ = lerp(panStart_, panTarget_, progress);
        clampToBounds();
        dirty_ = true;
        break;
      }
      default: break;
    }
  }
  shakeOffset_ = shake;
  overlay_ = overlay;
  effects_.erase(std::remove_if(effects_.begin(), effects_.end(), [](const CameraEffect& effect) { return effect.finished(); }), effects_.end());
}

}
