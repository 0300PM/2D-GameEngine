#pragma once

#include "b2d/animation/animation.hpp"
#include "b2d/animation/tween.hpp"
#include "b2d/core/event_bus.hpp"
#include "b2d/ecs/component.hpp"
#include "b2d/input/input.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/transform.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/physics/physics_world.hpp"
#include "b2d/render/renderer.hpp"
#include "b2d/render/render_types.hpp"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace b2d {

class Component;

class TransformComponent final : public Component {
 public:
  [[nodiscard]] const char* typeName() const noexcept override { return "Transform"; }
  [[nodiscard]] Transform& transform() noexcept { return transform_; }
  [[nodiscard]] const Transform& transform() const noexcept { return transform_; }
  void setPosition(Scalar x, Scalar y) noexcept;
  void translate(Scalar dx, Scalar dy) noexcept;
  void setRotation(Scalar radians) noexcept;
  void setScale(Scalar scaleX, Scalar scaleY) noexcept;
  [[nodiscard]] Vec2 position() const noexcept { return transform_.position; }
  [[nodiscard]] Vec2 worldPosition() const noexcept;

 private:
  Transform transform_{};
};

class SpriteComponent final : public Component {
 public:
  [[nodiscard]] const char* typeName() const noexcept override { return "Sprite"; }

  void setTexture(std::string id);
  void setFrame(std::string frame);
  void setTint(const Color& tint) noexcept { tint_ = tint; }
  void setSize(Scalar width, Scalar height) noexcept;
  void setSize(const Vec2& size) noexcept;
  void setOrigin(Scalar x, Scalar y) noexcept;
  void setFlip(bool flipX, bool flipY) noexcept;
  void setOpacity(Scalar opacity) noexcept;
  void setBlend(BlendMode blend) noexcept { blend_ = blend; }

  [[nodiscard]] const std::string& textureId() const noexcept { return textureId_; }
  [[nodiscard]] const std::string& frame() const noexcept { return frame_; }
  [[nodiscard]] const Color& tint() const noexcept { return tint_; }
  [[nodiscard]] Vec2 size() const noexcept { return size_; }
  [[nodiscard]] Scalar opacity() const noexcept { return opacity_; }

  void onUpdate(Scalar deltaTime) override;
  void onRender(DrawList& list) const;

 private:
  std::string textureId_;
  std::string frame_;
  Color tint_ = Color::white();
  Vec2 size_{32, 32};
  Vec2 origin_{0.5f, 0.5f};
  Scalar opacity_ = Scalar{1};
  BlendMode blend_ = BlendMode::Normal;
  bool flipX_ = false;
  bool flipY_ = false;
};

class TextComponent final : public Component {
 public:
  [[nodiscard]] const char* typeName() const noexcept override { return "Text"; }

  void setText(std::string value) { text_ = std::move(value); }
  [[nodiscard]] const std::string& text() const noexcept { return text_; }
  void setStyle(const TextStyle& style) { style_ = style; }
  [[nodiscard]] TextStyle& style() noexcept { return style_; }
  [[nodiscard]] const TextStyle& style() const noexcept { return style_; }
  void setFontSize(Scalar size) noexcept { style_.fontSize = size; }
  void setColor(const Color& color) noexcept { style_.color = color; }
  void setAlign(int align) noexcept { style_.align = align; }
  void setVisible(bool visible) noexcept { visible_ = visible; }

  void onRender(DrawList& list) const;

 private:
  std::string text_;
  TextStyle style_{};
  bool visible_ = true;
};

class ShapeComponent final : public Component {
 public:
  enum class Kind : std::uint8_t { Rect = 0, Circle = 1, Polygon = 2, Line = 3 };

  [[nodiscard]] const char* typeName() const noexcept override { return "Shape"; }

  void setKind(Kind kind) noexcept { kind_ = kind; }
  [[nodiscard]] Kind kind() const noexcept { return kind_; }
  void setSize(const Vec2& size) noexcept { size_ = size; }
  void setRadius(Scalar radius) noexcept { radius_ = radius; }
  void setFill(const Color& color) noexcept { fill_ = color; }
  void setStroke(const Color& color, Scalar width) noexcept;
  void setPoints(std::vector<Vec2> points) { points_ = std::move(points); }
  void setLayer(int layer) noexcept { layer_ = layer; }

  void onRender(DrawList& list) const;

 private:
  Kind kind_ = Kind::Rect;
  Vec2 size_{32, 32};
  Scalar radius_ = Scalar{16};
  Color fill_ = Color::white();
  Color stroke_ = Color::transparent();
  Scalar strokeWidth_ = Scalar{0};
  std::vector<Vec2> points_;
  int layer_ = 0;
};

class RigidBodyComponent final : public Component {
 public:
  [[nodiscard]] const char* typeName() const noexcept override { return "RigidBody"; }

  void onAttach() override;
  void onDetach() override;
  void onFixedUpdate(Scalar fixedDelta) override;

  void setType(BodyType type);
  void setShape(Shape shape);
  void setSize(Scalar width, Scalar height);
  void setRadius(Scalar radius);
  void setLayer(std::uint16_t layer, std::uint16_t mask);
  void setMass(Scalar mass);
  void setRestitution(Scalar value);
  void setFriction(Scalar value);
  void setGravityScale(Scalar value);
  void setFixedRotation(bool value);
  void setSensor(bool value);

  void setPhysics(PhysicsWorld* physics) noexcept { physics_ = physics; rebuild(); }
  [[nodiscard]] Body* body() noexcept { return body_; }
  [[nodiscard]] const Body* body() const noexcept { return body_; }
  [[nodiscard]] Vec2 velocity() const noexcept;
  void setVelocity(Scalar x, Scalar y);
  void applyImpulse(Scalar x, Scalar y);
  void applyForce(Scalar x, Scalar y);
  void teleport(Scalar x, Scalar y);
  [[nodiscard]] bool grounded() const noexcept;

 private:
  void rebuild();

  Body* body_ = nullptr;
  PhysicsWorld* physics_ = nullptr;
  BodyType type_ = BodyType::Dynamic;
  Shape shape_ = Shape::box(32, 32);
  std::uint16_t layer_ = 1;
  std::uint16_t mask_ = 0xffff;
  Scalar mass_ = Scalar{1};
  Scalar restitution_ = Scalar{0};
  Scalar friction_ = Scalar{0.3f};
  Scalar gravityScale_ = Scalar{1};
  bool fixedRotation_ = false;
  bool sensor_ = false;
};

class AnimatorComponent final : public Component {
 public:
  [[nodiscard]] const char* typeName() const noexcept override { return "Animator"; }

  void setLibrary(AnimationLibrary* library) noexcept { library_ = library; }
  void play(const std::string& name, bool restart = false);
  void stop();
  void pause() noexcept { paused_ = true; }
  void resume() noexcept { paused_ = false; }
  [[nodiscard]] const std::string& current() const noexcept { return current_; }
  [[nodiscard]] bool playing() const noexcept { return playing_; }
  [[nodiscard]] const AnimationFrame* frame() const noexcept;
  void onUpdate(Scalar deltaTime) override;

 private:
  AnimationLibrary* library_ = nullptr;
  Animator animator_{};
  std::string current_;
  bool playing_ = false;
  bool paused_ = false;
};

class TweenComponent final : public Component {
 public:
  [[nodiscard]] const char* typeName() const noexcept override { return "Tween"; }

  void setManager(TweenManager* manager) noexcept { manager_ = manager; }
  [[nodiscard]] std::uint32_t to(Scalar from, Scalar to, Scalar duration, EasingFunction easing = easing::linear);
  [[nodiscard]] std::uint32_t toPosition(Scalar x, Scalar y, Scalar duration, EasingFunction easing = easing::linear);
  [[nodiscard]] std::uint32_t toRotation(Scalar radians, Scalar duration, EasingFunction easing = easing::linear);
  [[nodiscard]] std::uint32_t toScale(Scalar scale, Scalar duration, EasingFunction easing = easing::linear);
  [[nodiscard]] std::uint32_t toAlpha(Scalar alpha, Scalar duration, EasingFunction easing = easing::linear);
  void stopAll();
  [[nodiscard]] std::size_t activeTweens() const noexcept { return active_; }

 private:
  TweenManager* manager_ = nullptr;
  std::size_t active_ = 0;
};

class ScriptComponent final : public Component {
 public:
  [[nodiscard]] const char* typeName() const noexcept override { return "Script"; }

  void setStart(std::function<void()> handler) { start_ = std::move(handler); }
  void setUpdate(std::function<void(Scalar)> handler) { update_ = std::move(handler); }
  void setFixedUpdate(std::function<void(Scalar)> handler) { fixedUpdate_ = std::move(handler); }
  void setDestroy(std::function<void()> handler) { destroy_ = std::move(handler); }
  void setRender(std::function<void(DrawList&)> handler) { render_ = std::move(handler); }

  void onAttach() override;
  void onUpdate(Scalar deltaTime) override;
  void onFixedUpdate(Scalar fixedDelta) override;
  void onDestroy() override;

 private:
  std::function<void()> start_;
  std::function<void(Scalar)> update_;
  std::function<void(Scalar)> fixedUpdate_;
  std::function<void()> destroy_;
  std::function<void(DrawList&)> render_;
  bool started_ = false;
};

}
