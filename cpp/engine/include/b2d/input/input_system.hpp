#pragma once

#include "b2d/input/input.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class InputDevice : std::uint8_t { Keyboard = 0, Mouse = 1, Gamepad = 2, Touch = 3 };

struct InputAxisBinding {
  std::string action;
  Scalar value = Scalar{1};
  InputDevice device = InputDevice::Keyboard;
  KeyCode key = KeyCode::None;
  MouseButton button = MouseButton::Left;
  GamepadButton gamepadButton = GamepadButton::A;
  int gamepadIndex = 0;
  int stick = 0;
  int axis = 0;
  Scalar threshold = Scalar{0.25f};
};

struct InputActionDefinition {
  std::string name;
  std::vector<KeyCode> keys;
  std::vector<MouseButton> buttons;
  std::vector<GamepadButton> gamepadButtons;
  std::vector<InputAxisBinding> axes;
  Scalar deadzone = Scalar{0.15f};
  bool consume = false;
};

struct InputBindingSnapshot {
  std::string action;
  std::string device;
  std::string source;
};

struct InputProfile {
  std::string name;
  std::vector<InputActionDefinition> actions;

  [[nodiscard]] bool empty() const noexcept { return actions.empty(); }
  [[nodiscard]] std::size_t size() const noexcept { return actions.size(); }
};

struct MouseGestureSettings {
  double doubleClickWindow = 0.35;
  Scalar dragThreshold = Scalar{4};
  double longPressWindow = 0.5;
  Scalar wheelStep = Scalar{1};
};

struct MouseGestureState {
  bool clicked = false;
  bool doubleClicked = false;
  bool dragging = false;
  bool dragStarted = false;
  bool dragEnded = false;
  bool longPressed = false;
  Vec2 dragDelta{};
  Vec2 dragStart{};
  Vec2 dragEnd{};
  Scalar scroll = Scalar{0};
  Scalar scrollX = Scalar{0};
  Scalar scrollY = Scalar{0};
  int clickCount = 0;
};

struct TouchGestureState {
  bool tap = false;
  bool doubleTap = false;
  bool swipe = false;
  Vec2 swipeDirection{};
  Scalar swipeDistance = Scalar{0};
  int touchCount = 0;
  Vec2 centroid{};
};

struct GamepadMapping {
  Scalar deadzone = Scalar{0.15f};
  Scalar triggerThreshold = Scalar{0.2f};
  bool invertY = true;
};

class InputSystem {
 public:
  InputSystem() = default;

  void setInput(InputManager* input) noexcept { input_ = input; }
  [[nodiscard]] InputManager* input() const noexcept { return input_; }
  [[nodiscard]] InputManager& manager();
  [[nodiscard]] const InputManager& manager() const;

  void setGestureSettings(const MouseGestureSettings& settings) noexcept { settings_ = settings; }
  [[nodiscard]] const MouseGestureSettings& gestureSettings() const noexcept { return settings_; }
  void setGamepadMapping(const GamepadMapping& mapping) noexcept { mapping_ = mapping; }
  [[nodiscard]] const GamepadMapping& gamepadMapping() const noexcept { return mapping_; }

  void defineAction(const InputActionDefinition& definition);
  void defineAction(const std::string& name, const std::vector<std::string>& keyNames);
  void removeAction(const std::string& name);
  void clearActions();
  [[nodiscard]] bool hasAction(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> actionNames() const;
  [[nodiscard]] const InputActionDefinition* definition(const std::string& name) const;
  [[nodiscard]] std::vector<InputBindingSnapshot> bindings(const std::string& name) const;

  bool rebindKey(const std::string& action, const std::string& keyName);
  bool rebindGamepad(const std::string& action, const std::string& buttonName);
  bool rebindMouse(const std::string& action, const std::string& buttonName);
  [[nodiscard]] std::string serializeProfile() const;
  [[nodiscard]] bool loadProfile(const std::string& json, std::string* error = nullptr);
  [[nodiscard]] bool saveProfile(const std::string& path, std::string* error = nullptr) const;
  [[nodiscard]] bool loadProfileFile(const std::string& path, std::string* error = nullptr);

  [[nodiscard]] bool actionDown(const std::string& name) const;
  [[nodiscard]] bool actionPressed(const std::string& name) const;
  [[nodiscard]] bool actionReleased(const std::string& name) const;
  [[nodiscard]] Scalar actionValue(const std::string& name) const;
  [[nodiscard]] Vec2 moveVector(const std::string& horizontal = "MoveX", const std::string& vertical = "MoveY") const;
  [[nodiscard]] Vec2 lookVector(const std::string& horizontal = "LookX", const std::string& vertical = "LookY") const;
  void consumeAction(const std::string& name);
  [[nodiscard]] bool actionConsumed(const std::string& name) const;

  void update(double deltaTime);
  void reset();

  [[nodiscard]] const MouseGestureState& mouse() const noexcept { return mouse_; }
  [[nodiscard]] const TouchGestureState& touch() const noexcept { return touch_; }
  [[nodiscard]] bool clicked(MouseButton button = MouseButton::Left) const;
  [[nodiscard]] bool doubleClicked(MouseButton button = MouseButton::Left) const;
  [[nodiscard]] bool dragging(MouseButton button = MouseButton::Left) const;
  [[nodiscard]] bool dragStarted(MouseButton button = MouseButton::Left) const;
  [[nodiscard]] bool dragEnded(MouseButton button = MouseButton::Left) const;
  [[nodiscard]] Scalar scroll() const noexcept { return mouse_.scroll; }
  [[nodiscard]] Vec2 scrollDelta() const noexcept { return Vec2{mouse_.scrollX, mouse_.scrollY}; }
  [[nodiscard]] Vec2 pointerScreen() const;
  [[nodiscard]] Vec2 pointerWorld() const;

  [[nodiscard]] int gamepadCount() const;
  [[nodiscard]] bool gamepadConnected(int index = 0) const;
  [[nodiscard]] Scalar gamepadAxis(int stick, int axis, int index = 0) const;
  [[nodiscard]] bool gamepadDown(GamepadButton button, int index = 0) const;
  [[nodiscard]] bool gamepadPressed(GamepadButton button, int index = 0) const;
  [[nodiscard]] Vec2 gamepadStick(int stick, int index = 0) const;

  [[nodiscard]] int touchCount() const;
  [[nodiscard]] const TouchPoint* touchPoint(int id) const;
  [[nodiscard]] const std::vector<TouchPoint>& touchPoints() const;

  [[nodiscard]] static KeyCode keyFromName(const std::string& name) noexcept;
  [[nodiscard]] static std::string keyName(KeyCode code);
  [[nodiscard]] static GamepadButton gamepadFromName(const std::string& name) noexcept;
  [[nodiscard]] static std::string gamepadName(GamepadButton button);
  [[nodiscard]] static MouseButton mouseFromName(const std::string& name) noexcept;
  [[nodiscard]] static std::string mouseName(MouseButton button);

  void setEnabled(bool enabled);
  [[nodiscard]] bool enabled() const;

 private:
  struct DragState {
    bool active = false;
    bool started = false;
    bool ended = false;
    Vec2 start{};
    Vec2 current{};
  };

  [[nodiscard]] bool keyBound(const InputActionDefinition& definition, KeyCode code) const;
  [[nodiscard]] bool mouseBound(const InputActionDefinition& definition, MouseButton button) const;
  [[nodiscard]] bool padBound(const InputActionDefinition& definition, GamepadButton button) const;
  void updateMouse(double deltaTime);
  void updateTouch();

  InputManager* input_ = nullptr;
  InputManager fallback_{};
  MouseGestureSettings settings_{};
  GamepadMapping mapping_{};
  std::unordered_map<std::string, InputActionDefinition> actions_;
  std::unordered_map<MouseButton, DragState> drags_;
  std::unordered_map<MouseButton, double> lastClick_;
  std::unordered_map<MouseButton, int> clickCounts_;
  std::unordered_map<std::string, bool> consumed_;
  MouseGestureState mouse_{};
  TouchGestureState touch_{};
  Vec2 lastPointer_{};
  bool hasPointer_ = false;
  double elapsed_ = 0.0;
  double longPressTimer_ = 0.0;
  bool longPressFired_ = false;
  Vec2 touchStart_{};
  bool touchTracking_ = false;
};

}
