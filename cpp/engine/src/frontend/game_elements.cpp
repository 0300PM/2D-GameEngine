#include "b2d/frontend/game_elements.hpp"

#include "b2d/frontend/document.hpp"
#include "b2d/frontend/layout.hpp"
#include "b2d/input/input.hpp"
#include "b2d/render/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace b2d {

namespace {

constexpr Scalar epsilonTime = Scalar{0.000001f};

std::string lowerTag(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](char character) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
  });
  return value;
}

Scalar attributeNumber(const Node* node, const char* name, Scalar fallback) {
  return node == nullptr ? fallback : node->numberAttribute(name, fallback);
}

std::string attributeText(const Node* node, const char* name) {
  return node == nullptr ? std::string{} : node->attribute(name);
}

bool attributeFlag(const Node* node, const char* name, bool fallback) {
  return node == nullptr ? fallback : node->boolAttribute(name, fallback);
}

Color attributeColor(const Node* node, const char* name, const Color& fallback) {
  if (node == nullptr) return fallback;
  if (!node->hasAttribute(name)) return fallback;
  return parseColor(node->attribute(name), fallback);
}

SpritePlayback playbackFromName(const std::string& name) {
  if (name == "once") return SpritePlayback::Once;
  if (name == "pingpong" || name == "ping-pong") return SpritePlayback::PingPong;
  return SpritePlayback::Loop;
}

bool overlaps(const GameElement& left, const GameElement& right) {
  return left.position.x < right.position.x + right.size.x && left.position.x + left.size.x > right.position.x &&
         left.position.y < right.position.y + right.size.y && left.position.y + left.size.y > right.position.y;
}

Scalar normalizedAngle(Scalar value) {
  constexpr Scalar full = Scalar{6.2831853f};
  Scalar angle = std::fmod(value, full);
  return angle < Scalar{0} ? angle + full : angle;
}

}

GameElementKind GameElements::kindFromTag(const std::string& tag) noexcept {
  const std::string name = lowerTag(tag);
  if (name == "camera" || name == "view") return GameElementKind::Camera;
  if (name == "layer") return GameElementKind::Layer;
  if (name == "sprite" || name == "spritesheet" || name == "sprite-sheet" || name == "sprites") return GameElementKind::Sprite;
  if (name == "spawn") return GameElementKind::Spawn;
  if (name == "timer") return GameElementKind::Timer;
  if (name == "animation") return GameElementKind::Animation;
  if (name == "sound") return GameElementKind::Sound;
  if (name == "music") return GameElementKind::Music;
  if (name == "prefab") return GameElementKind::Prefab;
  if (name == "script") return GameElementKind::Script;
  if (name == "particles" || name == "particle-emitter" || name == "emitter") return GameElementKind::ParticleEmitter;
  return GameElementKind::None;
}

const char* GameElements::kindName(GameElementKind kind) noexcept {
  switch (kind) {
    case GameElementKind::Camera: return "camera";
    case GameElementKind::Layer: return "layer";
    case GameElementKind::Sprite: return "sprite";
    case GameElementKind::Spawn: return "spawn";
    case GameElementKind::Timer: return "timer";
    case GameElementKind::Animation: return "animation";
    case GameElementKind::Sound: return "sound";
    case GameElementKind::Music: return "music";
    case GameElementKind::Prefab: return "prefab";
    case GameElementKind::Script: return "script";
    case GameElementKind::ParticleEmitter: return "particles";
    default: return "none";
  }
}

bool GameElements::attach(const GameDocument& document) {
  document_ = &document;
  buildFrom(document);
  return !elements_.empty();
}

void GameElements::detach() {
  document_ = nullptr;
  elements_.clear();
  index_.clear();
  stats_ = GameElementsStats{};
  ++revision_;
}

void GameElements::reset() {
  if (document_ == nullptr) return;
  buildFrom(*document_);
}

void GameElements::buildFrom(const GameDocument& document) {
  elements_.clear();
  index_.clear();
  stats_ = GameElementsStats{};
  const Node* root = document.root();
  if (root == nullptr) return;
  std::vector<const Node*> stack{root};
  while (!stack.empty()) {
    const Node* node = stack.back();
    stack.pop_back();
    if (node->isElement()) appendElement(node, nullptr);
    for (const Node* child : node->children()) stack.push_back(child);
  }
  std::sort(elements_.begin(), elements_.end(), [](const GameElement& left, const GameElement& right) {
    return left.depth < right.depth;
  });
  for (std::size_t position = 0; position < elements_.size(); ++position) {
    GameElement& element = elements_[position];
    if (!element.id.empty()) index_[element.id] = position;
    if (element.kind == GameElementKind::Timer) ++stats_.timers;
    if (element.kind == GameElementKind::Layer) ++stats_.layers;
    if (element.kind == GameElementKind::Camera) ++stats_.cameras;
    if (element.kind == GameElementKind::Animation) ++stats_.animations;
    if (element.kind == GameElementKind::ParticleEmitter) ++stats_.particles;
    if (element.kind == GameElementKind::Spawn) {
      element.active = false;
      element.visible = false;
      continue;
    }
    element.active = element.kind != GameElementKind::Layer && element.kind != GameElementKind::Camera &&
                     element.kind != GameElementKind::Prefab && element.kind != GameElementKind::Script;
    element.visible = element.active && attributeFlag(element.source, "visible", true);
  }
  stats_.elements = elements_.size();
  ++revision_;
}

void GameElements::appendElement(const Node* node, const LayoutNode* layout) {
  const GameElementKind kind = kindFromTag(node->tag());
  if (kind == GameElementKind::None) return;
  GameElement element;
  element.kind = kind;
  element.source = node;
  element.layout = const_cast<LayoutNode*>(layout);
  element.id = node->id();
  element.tag = lowerTag(node->tag());
  element.name = node->attribute("name");
  element.text = node->innerText();
  element.prefab = node->attribute("prefab");
  element.script = node->attribute("script");
  element.asset = node->attribute("src");
  element.sound = node->attribute("sound");
  if (kind == GameElementKind::Sound || kind == GameElementKind::Music) element.sound = node->attribute("src");
  element.position = Vec2{attributeNumber(node, "x", Scalar{0}), attributeNumber(node, "y", Scalar{0})};
  element.size = Vec2{attributeNumber(node, "width", Scalar{0}), attributeNumber(node, "height", Scalar{0})};
  element.velocity = Vec2{attributeNumber(node, "vx", Scalar{0}), attributeNumber(node, "vy", Scalar{0})};
  element.angle = attributeNumber(node, "angle", Scalar{0});
  element.spin = attributeNumber(node, "spin", Scalar{0});
  element.gravity = attributeNumber(node, "gravity", Scalar{0});
  element.lifetime = attributeNumber(node, "life", attributeNumber(node, "lifetime", Scalar{0}));
  element.remaining = element.lifetime;
  element.interval = attributeNumber(node, "every", attributeNumber(node, "interval", Scalar{0}));
  element.frames = maxOf(attributeNumber(node, "frames", Scalar{1}), Scalar{1});
  element.fps = maxOf(attributeNumber(node, "fps", Scalar{12}), Scalar{1});
  element.bounces = static_cast<int>(attributeNumber(node, "bounces", Scalar{0}));
  element.repeats = static_cast<int>(attributeNumber(node, "repeat", Scalar{1}));
  element.depth = static_cast<int>(attributeNumber(node, "depth", Scalar{0}));
  element.solid = attributeFlag(node, "solid", false);
  element.repeat = attributeFlag(node, "loop", true);
  element.countdown = attributeFlag(node, "countdown", true);
  element.wrap = attributeFlag(node, "wrap", false);
  element.playback = playbackFromName(node->attribute("playback"));
  element.color = attributeColor(node, "fill", attributeColor(node, "color", Color::white()));
  elements_.push_back(std::move(element));
}

std::vector<GameElement*> GameElements::live(GameElementKind kind) {
  std::vector<GameElement*> out;
  for (GameElement& element : elements_) {
    if (element.kind != kind || !element.active || !element.visible) continue;
    out.push_back(&element);
  }
  return out;
}

std::vector<const GameElement*> GameElements::live(GameElementKind kind) const {
  std::vector<const GameElement*> out;
  for (const GameElement& element : elements_) {
    if (element.kind != kind || !element.active || !element.visible) continue;
    out.push_back(&element);
  }
  return out;
}

GameElement* GameElements::find(const std::string& id) {
  const auto found = index_.find(id);
  return found == index_.end() ? nullptr : &elements_[found->second];
}

std::size_t GameElements::liveCount() const noexcept {
  std::size_t count = 0;
  for (const GameElement& element : elements_) {
    if (element.active && element.visible) ++count;
  }
  return count;
}

void GameElements::spawn(const std::string& id, const Vec2& position) {
  GameElement* element = find(id);
  if (element == nullptr) return;
  element->position = position;
  element->active = true;
  element->visible = true;
  element->consumed = false;
  element->remaining = element->lifetime;
  element->accumulator = Scalar{0};
  element->frame = Scalar{0};
  ++stats_.spawned;
  ++revision_;
  notify("spawn", element);
}

void GameElements::despawn(const std::string& id) {
  GameElement* element = find(id);
  if (element == nullptr || !element->active) return;
  element->active = false;
  element->visible = false;
  element->consumed = true;
  ++stats_.despawned;
  ++revision_;
  notify("despawn", element);
}

void GameElements::emit(const std::string& id, const std::string& eventName) {
  notify(eventName, find(id));
}

void GameElements::notify(const std::string& event, GameElement* element) {
  if (eventHook_) eventHook_(event, element);
}

Scalar GameElements::inheritSpeed(const GameElement& element) const {
  if (element.source == nullptr) return globalSpeed_;
  return maxOf(element.source->numberAttribute("speed", globalSpeed_), Scalar{0});
}

void GameElements::update(const InputManager& input, Scalar deltaTime) {
  if (deltaTime <= Scalar{0}) return;
  (void)input;
  for (GameElement& element : elements_) {
    if (!element.active || !element.visible) continue;
    updateElement(element, deltaTime);
  }
  resolveCollisions();
  runScripts(deltaTime);
  ++revision_;
}

void GameElements::updateElement(GameElement& element, Scalar deltaTime) {
  switch (element.kind) {
    case GameElementKind::Sprite:
    case GameElementKind::Prefab:
    case GameElementKind::Animation: updateMotion(element, deltaTime); updateSprite(element, deltaTime); break;
    case GameElementKind::Timer: updateTimer(element, deltaTime); break;
    case GameElementKind::Sound:
    case GameElementKind::Music: break;
    default: break;
  }
  if (scriptHook_ && !element.script.empty()) scriptHook_(element, deltaTime);
}

void GameElements::updateMotion(GameElement& element, Scalar deltaTime) {
  if (element.source != nullptr) {
    const Scalar acceleration = element.source->numberAttribute("ax", Scalar{0});
    element.velocity.x += acceleration * deltaTime;
    const Scalar verticalAcceleration = element.source->numberAttribute("ay", element.gravity);
    element.velocity.y += verticalAcceleration * deltaTime;
  }
  const Scalar speed = inheritSpeed(element);
  element.position.x += element.velocity.x * deltaTime * speed;
  element.position.y += element.velocity.y * deltaTime * speed;
  element.angle = normalizedAngle(element.angle + element.spin * deltaTime);
  if (element.lifetime <= Scalar{0}) return;
  element.remaining -= deltaTime;
  if (element.remaining > Scalar{0}) return;
  element.active = false;
  element.visible = false;
  element.consumed = true;
  ++stats_.despawned;
  notify("expire", &element);
}

void GameElements::updateSprite(GameElement& element, Scalar deltaTime) {
  if (element.frames <= Scalar{1}) return;
  element.accumulator += deltaTime * element.fps;
  while (element.accumulator >= Scalar{1}) {
    element.accumulator -= Scalar{1};
    if (element.playback == SpritePlayback::Loop) {
      element.frame = std::fmod(element.frame + Scalar{1}, element.frames);
      continue;
    }
    if (element.playback == SpritePlayback::Once) {
      if (element.frame + Scalar{1} < element.frames) {
        element.frame += Scalar{1};
      } else {
        notify("animation-end", &element);
      }
      continue;
    }
    const Scalar step = element.velocity.x < Scalar{0} ? Scalar{-1} : Scalar{1};
    Scalar next = element.frame + step;
    if (next < Scalar{0} || next >= element.frames) {
      element.velocity.x = -element.velocity.x;
      next = element.frame - step;
    }
    element.frame = clamp(next, Scalar{0}, element.frames - Scalar{1});
  }
}

void GameElements::updateTimer(GameElement& element, Scalar deltaTime) {
  if (element.interval <= epsilonTime) return;
  element.accumulator += deltaTime;
  while (element.accumulator >= element.interval) {
    element.accumulator -= element.interval;
    notify("tick", &element);
    if (element.countdown && element.lifetime > Scalar{0}) {
      element.remaining = maxOf(element.remaining - element.interval, Scalar{0});
      if (element.remaining <= Scalar{0}) {
        element.active = false;
        element.visible = false;
        notify("expire", &element);
        return;
      }
    }
    if (element.repeat) continue;
    --element.repeats;
    if (element.repeats <= 0) {
      element.active = false;
      element.visible = false;
      notify("stop", &element);
      return;
    }
  }
}

void GameElements::resolveCollisions() {
  std::vector<GameElement*> solids;
  solids.reserve(elements_.size());
  for (GameElement& element : elements_) {
    if (!element.solid || !element.active || !element.visible) continue;
    solids.push_back(&element);
  }
  if (solids.size() < 2) return;
  for (std::size_t left = 0; left < solids.size(); ++left) {
    for (std::size_t right = left + 1; right < solids.size(); ++right) {
      GameElement& first = *solids[left];
      GameElement& second = *solids[right];
      if (!overlaps(first, second)) continue;
      ++stats_.collisions;
      const Vec2 normal{first.position.x < second.position.x ? Scalar{-1} : Scalar{1},
                        first.position.y < second.position.y ? Scalar{-1} : Scalar{1}};
      first.velocity.x *= normal.x;
      first.velocity.y *= normal.y;
      second.velocity.x *= normal.x;
      second.velocity.y *= normal.y;
      notify("collision", &first);
      notify("collision", &second);
    }
  }
}

void GameElements::runScripts(Scalar deltaTime) {
  if (!scriptHook_) return;
  for (GameElement& element : elements_) {
    if (element.kind != GameElementKind::Script || element.script.empty()) continue;
    scriptHook_(element, deltaTime);
  }
}

void GameElements::render(DrawList& list) const {
  for (const GameElement& element : elements_) {
    if (!element.active || !element.visible) continue;
    drawElement(list, element);
  }
}

void GameElements::drawElement(DrawList& list, const GameElement& element) const {
  if (element.kind == GameElementKind::ParticleEmitter) {
    const Scalar count = maxOf(attributeNumber(element.source, "count", Scalar{12}), Scalar{1});
    const Scalar radius = maxOf(attributeNumber(element.source, "radius", Scalar{32}), Scalar{1});
    for (int index = 0; index < static_cast<int>(count); ++index) {
      const Scalar angle = normalizedAngle(element.angle + static_cast<Scalar>(index) * Scalar{6.2831853f} / count);
      const Vec2 position = element.position + Vec2{std::cos(angle), std::sin(angle)} * radius;
      list.circle(position, maxOf(attributeNumber(element.source, "size", Scalar{3}), Scalar{1}), element.color);
    }
    return;
  }
  if (element.kind == GameElementKind::Layer || element.kind == GameElementKind::Camera) return;
  if (element.size.x <= Scalar{0} || element.size.y <= Scalar{0}) {
    list.circle(element.position, maxOf(attributeNumber(element.source, "radius", Scalar{6}), Scalar{1}), element.color);
    return;
  }
  Transform transform;
  transform.position = element.position;
  transform.rotation = element.angle;
  const Rect area{0, 0, element.size.x, element.size.y};
  const std::string shape = element.source == nullptr ? std::string{} : element.source->attribute("shape");
  if (shape == "circle") {
    list.circle(Vec2{element.position.x + element.size.x * Scalar{0.5f}, element.position.y + element.size.y * Scalar{0.5f}},
                minOf(element.size.x, element.size.y) * Scalar{0.5f}, element.color);
    return;
  }
  if (shape == "polygon") {
    const Scalar sides = maxOf(attributeNumber(element.source, "sides", Scalar{6}), Scalar{3});
    std::vector<Vec2> points;
    points.reserve(static_cast<std::size_t>(sides));
    const Vec2 center{element.position.x + element.size.x * Scalar{0.5f}, element.position.y + element.size.y * Scalar{0.5f}};
    const Scalar radius = minOf(element.size.x, element.size.y) * Scalar{0.5f};
    for (int index = 0; index < static_cast<int>(sides); ++index) {
      const Scalar angle = element.angle - Scalar{1.5707963f} + static_cast<Scalar>(index) * Scalar{6.2831853f} / sides;
      points.push_back(center + Vec2{std::cos(angle), std::sin(angle)} * radius);
    }
    list.polygon(points, element.color);
    return;
  }
  const Scalar radius = maxOf(attributeNumber(element.source, "radius", Scalar{0}), Scalar{0});
  if (radius > Scalar{0}) {
    list.roundRect(Rect{element.position.x, element.position.y, element.size.x, element.size.y}, radius, element.color);
    return;
  }
  list.rect(area, element.color, transform);
}

}
