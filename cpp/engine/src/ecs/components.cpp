#include "b2d/ecs/components.hpp"

#include "b2d/ecs/world.hpp"

#include <cmath>

namespace b2d {

namespace {

Transform parentTransform(const Component& component) {
  World* world = component.world();
  if (world == nullptr) return Transform{};
  const EntityId parent = world->parent(component.owner());
  if (parent == nullEntity) return Transform{};
  return world->worldTransform(parent);
}

}

void TransformComponent::setPosition(Scalar x, Scalar y) noexcept { transform_.position = Vec2{x, y}; }

void TransformComponent::translate(Scalar dx, Scalar dy) noexcept { transform_.position += Vec2{dx, dy}; }

void TransformComponent::setRotation(Scalar radians) noexcept { transform_.rotation = radians; }

void TransformComponent::setScale(Scalar scaleX, Scalar scaleY) noexcept { transform_.scale = Vec2{scaleX, scaleY}; }

Vec2 TransformComponent::worldPosition() const noexcept {
  const Transform parent = parentTransform(*this);
  return parent.apply(transform_.position);
}

void SpriteComponent::setTexture(std::string id) { textureId_ = std::move(id); }

void SpriteComponent::setFrame(std::string frame) { frame_ = std::move(frame); }

void SpriteComponent::setSize(Scalar width, Scalar height) noexcept { size_ = Vec2{width, height}; }

void SpriteComponent::setSize(const Vec2& size) noexcept { size_ = size; }

void SpriteComponent::setOrigin(Scalar x, Scalar y) noexcept { origin_ = Vec2{x, y}; }

void SpriteComponent::setFlip(bool flipX, bool flipY) noexcept {
  flipX_ = flipX;
  flipY_ = flipY;
}

void SpriteComponent::setOpacity(Scalar opacity) noexcept { opacity_ = clamp01(opacity); }

void SpriteComponent::onUpdate(Scalar deltaTime) { (void)deltaTime; }

void SpriteComponent::onRender(DrawList& list) const {
  if (textureId_.empty() || opacity_ <= epsilon) return;
  const Transform transform = parentTransform(*this);
  const Vec2 position = transform.position;
  DrawCommand& command = list.begin(frame_.empty() ? DrawCommandType::Sprite : DrawCommandType::SpriteFrame);
  command.sprite.textureId = textureId_;
  command.sprite.frame = frame_;
  command.sprite.destination = Rect{position.x - size_.x * origin_.x, position.y - size_.y * origin_.y, size_.x, size_.y};
  command.sprite.flipX = flipX_;
  command.sprite.flipY = flipY_;
  command.sprite.pivotX = origin_.x;
  command.sprite.pivotY = origin_.y;
  command.tint = tint_.withAlpha(tint_.a * opacity_);
  command.alpha = opacity_;
  command.blend = blend_;
}

void TextComponent::onRender(DrawList& list) const {
  if (!visible_ || text_.empty()) return;
  TextStyle style = style_;
  if (style.fontSize <= epsilon) style.fontSize = Scalar{16};
  const Vec2 position = parentTransform(*this).position;
  list.text(text_, position, style);
}

void ShapeComponent::setStroke(const Color& color, Scalar width) noexcept {
  stroke_ = color;
  strokeWidth_ = width;
}

void ShapeComponent::onRender(DrawList& list) const {
  const Vec2 position = parentTransform(*this).position;
  switch (kind_) {
    case Kind::Rect: {
      DrawCommand& command = list.begin(DrawCommandType::Rect);
      command.shape.rect = Rect{position.x - size_.x * Scalar{0.5f}, position.y - size_.y * Scalar{0.5f}, size_.x, size_.y};
      command.shape.fill = fill_;
      command.shape.stroke = stroke_;
      command.shape.strokeWidth = strokeWidth_;
      command.layer = layer_;
      break;
    }
    case Kind::Circle: {
      DrawCommand& command = list.begin(DrawCommandType::Circle);
      command.shape.rect = Rect::fromCenter(position.x, position.y, radius_ * Scalar{2}, radius_ * Scalar{2});
      command.shape.radius = radius_;
      command.shape.fill = fill_;
      command.shape.stroke = stroke_;
      command.shape.strokeWidth = strokeWidth_;
      command.layer = layer_;
      break;
    }
    case Kind::Polygon: {
      std::vector<Vec2> points;
      points.reserve(points_.size());
      for (const auto& point : points_) points.push_back(point + position);
      list.polygon(points, fill_, stroke_);
      break;
    }
    case Kind::Line: {
      if (points_.size() < 2) break;
      std::vector<Vec2> points;
      points.reserve(points_.size());
      for (const auto& point : points_) points.push_back(point + position);
      list.polyline(points, stroke_.a > epsilon ? stroke_ : fill_, maxOf(strokeWidth_, Scalar{1}));
      break;
    }
    default: break;
  }
}

void RigidBodyComponent::onAttach() { rebuild(); }

void RigidBodyComponent::onDetach() {
  if (body_ == nullptr) return;
  if (physics_ != nullptr) (void)physics_->removeBody(body_->id());
  body_ = nullptr;
}

void RigidBodyComponent::onFixedUpdate(Scalar fixedDelta) {
  (void)fixedDelta;
  if (body_ == nullptr) return;
  const Transform transform = parentTransform(*this);
  if (transform.position != body_->position()) body_->setPosition(transform.position);
}

void RigidBodyComponent::rebuild() {
  if (body_ != nullptr) return;
  BodyDef definition;
  definition.type = type_;
  definition.shape = shape_;
  definition.mass = mass_;
  definition.restitution = restitution_;
  definition.friction = friction_;
  definition.gravityScale = gravityScale_;
  definition.fixedRotation = fixedRotation_;
  definition.sensor = sensor_;
  definition.layer = layer_;
  definition.mask = mask_;
  if (physics_ == nullptr) return;
  const std::uint32_t bodyId = physics_->addBody(definition, parentTransform(*this).position, owner());
  body_ = physics_->body(bodyId);
}

void RigidBodyComponent::setType(BodyType type) {
  type_ = type;
  if (body_ != nullptr) body_->definition().type = type;
}

void RigidBodyComponent::setShape(Shape shape) {
  shape_ = std::move(shape);
  if (body_ != nullptr) body_->setShape(shape_);
}

void RigidBodyComponent::setSize(Scalar width, Scalar height) {
  shape_ = Shape::box(width, height);
  if (body_ != nullptr) body_->setShape(shape_);
}

void RigidBodyComponent::setRadius(Scalar radius) {
  shape_ = Shape::circle(radius);
  if (body_ != nullptr) body_->setShape(shape_);
}

void RigidBodyComponent::setLayer(std::uint16_t layer, std::uint16_t mask) {
  layer_ = layer;
  mask_ = mask;
  if (body_ != nullptr) body_->setLayer(layer_, mask_);
}

void RigidBodyComponent::setMass(Scalar mass) {
  mass_ = maxOf(mass, Scalar{0.0001f});
  if (body_ != nullptr) body_->definition().mass = mass_;
}

void RigidBodyComponent::setRestitution(Scalar value) {
  restitution_ = clamp01(value);
  if (body_ != nullptr) body_->definition().restitution = restitution_;
}

void RigidBodyComponent::setFriction(Scalar value) {
  friction_ = maxOf(value, Scalar{0});
  if (body_ != nullptr) body_->definition().friction = friction_;
}

void RigidBodyComponent::setGravityScale(Scalar value) {
  gravityScale_ = value;
  if (body_ != nullptr) body_->setGravityScale(value);
}

void RigidBodyComponent::setFixedRotation(bool value) {
  fixedRotation_ = value;
  if (body_ != nullptr) body_->definition().fixedRotation = value;
}

void RigidBodyComponent::setSensor(bool value) {
  sensor_ = value;
  if (body_ != nullptr) body_->definition().sensor = value;
}

Vec2 RigidBodyComponent::velocity() const noexcept { return body_ == nullptr ? Vec2{} : body_->velocity(); }

void RigidBodyComponent::setVelocity(Scalar x, Scalar y) {
  if (body_ != nullptr) body_->setVelocity(x, y);
}

void RigidBodyComponent::applyImpulse(Scalar x, Scalar y) {
  if (body_ != nullptr) body_->applyImpulse(Vec2{x, y});
}

void RigidBodyComponent::applyForce(Scalar x, Scalar y) {
  if (body_ != nullptr) body_->applyForce(Vec2{x, y}, Scalar{1});
}

void RigidBodyComponent::teleport(Scalar x, Scalar y) {
  if (body_ != nullptr) body_->setPosition(Vec2{x, y});
}

bool RigidBodyComponent::grounded() const noexcept { return body_ != nullptr && body_->grounded(); }

void AnimatorComponent::play(const std::string& name, bool restart) {
  if (library_ == nullptr) return;
  animator_.setLibrary(library_);
  current_ = name;
  playing_ = animator_.play(name, restart);
}

void AnimatorComponent::stop() {
  animator_.stop();
  playing_ = false;
}

const AnimationFrame* AnimatorComponent::frame() const noexcept {
  if (library_ == nullptr || current_.empty()) return nullptr;
  const AnimationClip* clip = library_->clip(current_);
  if (clip == nullptr || clip->frames.empty()) return nullptr;
  const std::size_t index = animator_.state().frameIndex;
  if (index >= clip->frames.size()) return nullptr;
  return &clip->frames[index];
}

void AnimatorComponent::onUpdate(Scalar deltaTime) {
  if (library_ == nullptr || !playing_ || paused_) return;
  animator_.setLibrary(library_);
  animator_.update(static_cast<double>(deltaTime));
}

std::uint32_t TweenComponent::to(Scalar from, Scalar to, Scalar duration, EasingFunction easing) {
  if (manager_ == nullptr) return 0u;
  TweenOptions options;
  options.duration = static_cast<double>(duration);
  options.easing = easing;
  const std::uint32_t id = manager_->to([from] { return from; }, [](Scalar) {}, to, options);
  ++active_;
  return id;
}

std::uint32_t TweenComponent::toPosition(Scalar x, Scalar y, Scalar duration, EasingFunction easing) {
  if (manager_ == nullptr) return 0u;
  auto* component = world() == nullptr ? nullptr : world()->get<TransformComponent>(owner());
  if (component == nullptr) return 0u;
  Transform* target = &component->transform();
  TweenOptions options;
  options.duration = static_cast<double>(duration);
  options.easing = easing;
  const std::uint32_t id =
      manager_->to([target] { return target->position.x; }, [target](Scalar value) { target->position.x = value; }, x, options);
  (void)manager_->to([target] { return target->position.y; }, [target](Scalar value) { target->position.y = value; }, y, options);
  ++active_;
  return id;
}

std::uint32_t TweenComponent::toRotation(Scalar radians, Scalar duration, EasingFunction easing) {
  if (manager_ == nullptr) return 0u;
  auto* component = world() == nullptr ? nullptr : world()->get<TransformComponent>(owner());
  if (component == nullptr) return 0u;
  Transform* target = &component->transform();
  TweenOptions options;
  options.duration = static_cast<double>(duration);
  options.easing = easing;
  const std::uint32_t id =
      manager_->to([target] { return target->rotation; }, [target](Scalar value) { target->rotation = value; }, radians, options);
  ++active_;
  return id;
}

std::uint32_t TweenComponent::toScale(Scalar scale, Scalar duration, EasingFunction easing) {
  if (manager_ == nullptr) return 0u;
  auto* component = world() == nullptr ? nullptr : world()->get<TransformComponent>(owner());
  if (component == nullptr) return 0u;
  Transform* target = &component->transform();
  TweenOptions options;
  options.duration = static_cast<double>(duration);
  options.easing = easing;
  const std::uint32_t id = manager_->to([target] { return target->scale.x; },
                                        [target](Scalar value) { target->scale = Vec2{value, value}; }, scale, options);
  ++active_;
  return id;
}

std::uint32_t TweenComponent::toAlpha(Scalar alpha, Scalar duration, EasingFunction easing) {
  if (manager_ == nullptr) return 0u;
  auto* component = world() == nullptr ? nullptr : world()->get<SpriteComponent>(owner());
  if (component == nullptr) return 0u;
  TweenOptions options;
  options.duration = static_cast<double>(duration);
  options.easing = easing;
  const std::uint32_t id = manager_->to([component] { return component->opacity(); },
                                        [component](Scalar value) { component->setOpacity(value); }, alpha, options);
  ++active_;
  return id;
}

void TweenComponent::stopAll() {
  if (manager_ == nullptr) return;
  manager_->stopAll();
  active_ = 0;
}

void ScriptComponent::onAttach() {
  if (started_) return;
  started_ = true;
  if (start_) start_();
}

void ScriptComponent::onUpdate(Scalar deltaTime) {
  if (!started_) onAttach();
  if (update_) update_(deltaTime);
}

void ScriptComponent::onFixedUpdate(Scalar fixedDelta) {
  if (fixedUpdate_) fixedUpdate_(fixedDelta);
}

void ScriptComponent::onDestroy() {
  if (destroy_) destroy_();
}

}
