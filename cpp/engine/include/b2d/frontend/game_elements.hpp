#pragma once

#include "b2d/frontend/layout.hpp"
#include "b2d/math/color.hpp"

#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

class GameDocument;
class InputManager;
class DrawList;
class MarkupRegistry;

enum class GameElementKind : std::uint8_t {
  None = 0,
  Camera,
  Layer,
  Sprite,
  Spawn,
  Timer,
  Animation,
  Sound,
  Music,
  Prefab,
  Script,
  ParticleEmitter
};

enum class SpritePlayback : std::uint8_t { Once = 0, Loop = 1, PingPong = 2 };

struct GameElement {
  GameElementKind kind = GameElementKind::None;
  const Node* source = nullptr;
  LayoutNode* layout = nullptr;
  std::string id;
  std::string tag;
  Color color = Color::white();
  Vec2 position{};
  Vec2 size{};
  Vec2 velocity{};
  Scalar angle = Scalar{0};
  Scalar spin = Scalar{0};
  Scalar gravity = Scalar{0};
  Scalar lifetime = Scalar{0};
  Scalar remaining = Scalar{0};
  Scalar interval = Scalar{0};
  Scalar accumulator = Scalar{0};
  Scalar frames = Scalar{1};
  Scalar fps = Scalar{12};
  Scalar frame = Scalar{0};
  int bounces = 0;
  int repeats = 0;
  int depth = 0;
  bool solid = false;
  bool visible = true;
  bool active = true;
  bool repeat = true;
  bool consumed = false;
  bool countdown = true;
  bool wrap = false;
  SpritePlayback playback = SpritePlayback::Loop;
  std::string asset;
  std::string sound;
  std::string script;
  std::string name;
  std::string prefab;
  std::string text;
};

struct GameElementsStats {
  std::size_t elements = 0;
  std::size_t live = 0;
  std::size_t spawned = 0;
  std::size_t despawned = 0;
  std::size_t timers = 0;
  std::size_t collisions = 0;
  std::size_t layers = 0;
  std::size_t cameras = 0;
  std::size_t animations = 0;
  std::size_t particles = 0;
};

class GameElements {
 public:
  using ScriptHook = std::function<void(GameElement& element, Scalar deltaTime)>;
  using EventHook = std::function<void(const std::string& event, GameElement* element)>;

  GameElements() = default;
  GameElements(const GameElements&) = delete;
  GameElements& operator=(const GameElements&) = delete;

  [[nodiscard]] bool attach(const GameDocument& document);
  void detach();
  [[nodiscard]] bool attached() const noexcept { return document_ != nullptr; }
  void reset();
  void update(const InputManager& input, Scalar deltaTime);
  void render(DrawList& list) const;

  [[nodiscard]] const std::vector<GameElement>& elements() const noexcept { return elements_; }
  [[nodiscard]] std::vector<GameElement*> live(GameElementKind kind);
  [[nodiscard]] std::vector<const GameElement*> live(GameElementKind kind) const;
  [[nodiscard]] GameElement* find(const std::string& id);
  [[nodiscard]] std::size_t liveCount() const noexcept;
  [[nodiscard]] const GameElementsStats& stats() const noexcept { return stats_; }
  [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }

  void spawn(const std::string& id, const Vec2& position);
  void despawn(const std::string& id);
  void emit(const std::string& id, const std::string& eventName);

  void onScript(ScriptHook hook) { scriptHook_ = std::move(hook); }
  void onEvent(EventHook hook) { eventHook_ = std::move(hook); }

  [[nodiscard]] static GameElementKind kindFromTag(const std::string& tag) noexcept;
  [[nodiscard]] static const char* kindName(GameElementKind kind) noexcept;

 private:
  void buildFrom(const GameDocument& document);
  void appendElement(const Node* node, const LayoutNode* layout);
  void updateElement(GameElement& element, Scalar deltaTime);
  void updateMotion(GameElement& element, Scalar deltaTime);
  void updateSprite(GameElement& element, Scalar deltaTime);
  void updateTimer(GameElement& element, Scalar deltaTime);
  void resolveCollisions();
  void runScripts(Scalar deltaTime);
  void drawElement(DrawList& list, const GameElement& element) const;
  void notify(const std::string& event, GameElement* element);
  [[nodiscard]] Scalar inheritSpeed(const GameElement& element) const;

  const GameDocument* document_ = nullptr;
  std::vector<GameElement> elements_;
  std::unordered_map<std::string, std::size_t> index_;
  GameElementsStats stats_{};
  ScriptHook scriptHook_;
  EventHook eventHook_;
  Vec2 gravity_{0, 900};
  Scalar globalSpeed_ = Scalar{1};
  std::uint64_t revision_ = 0;};

}
