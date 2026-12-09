#pragma once

#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class KeyCode : std::uint16_t {
  None = 0,
  Backspace = 8,
  Tab = 9,
  Enter = 13,
  Shift = 16,
  Control = 17,
  Alt = 18,
  Pause = 19,
  CapsLock = 20,
  Escape = 27,
  Space = 32,
  PageUp = 33,
  PageDown = 34,
  End = 35,
  Home = 36,
  ArrowLeft = 37,
  ArrowUp = 38,
  ArrowRight = 39,
  ArrowDown = 40,
  Insert = 45,
  Delete = 46,
  Digit0 = 48,
  Digit1 = 49,
  Digit2 = 50,
  Digit3 = 51,
  Digit4 = 52,
  Digit5 = 53,
  Digit6 = 54,
  Digit7 = 55,
  Digit8 = 56,
  Digit9 = 57,
  KeyA = 65,
  KeyB = 66,
  KeyC = 67,
  KeyD = 68,
  KeyE = 69,
  KeyF = 70,
  KeyG = 71,
  KeyH = 72,
  KeyI = 73,
  KeyJ = 74,
  KeyK = 75,
  KeyL = 76,
  KeyM = 77,
  KeyN = 78,
  KeyO = 79,
  KeyP = 80,
  KeyQ = 81,
  KeyR = 82,
  KeyS = 83,
  KeyT = 84,
  KeyU = 85,
  KeyV = 86,
  KeyW = 87,
  KeyX = 88,
  KeyY = 89,
  KeyZ = 90,
  Meta = 91,
  Numpad0 = 96,
  Numpad1 = 97,
  Numpad2 = 98,
  Numpad3 = 99,
  Numpad4 = 100,
  Numpad5 = 101,
  Numpad6 = 102,
  Numpad7 = 103,
  Numpad8 = 104,
  Numpad9 = 105,
  NumpadMultiply = 106,
  NumpadAdd = 107,
  NumpadSubtract = 109,
  NumpadDecimal = 110,
  NumpadDivide = 111,
  F1 = 112,
  F2 = 113,
  F3 = 114,
  F4 = 115,
  F5 = 116,
  F6 = 117,
  F7 = 118,
  F8 = 119,
  F9 = 120,
  F10 = 121,
  F11 = 122,
  F12 = 123,
  Semicolon = 186,
  Equal = 187,
  Comma = 188,
  Minus = 189,
  Period = 190,
  Slash = 191,
  Backquote = 192,
  BracketLeft = 219,
  Backslash = 220,
  BracketRight = 221,
  Quote = 222,
  Count = 223
};

[[nodiscard]] KeyCode keyFromName(const std::string& name) noexcept;
[[nodiscard]] const char* keyName(KeyCode code) noexcept;

enum class MouseButton : std::uint8_t { Left = 0, Middle = 1, Right = 2, Back = 3, Forward = 4, Count = 5 };

enum class GamepadButton : std::uint8_t {
  A = 0,
  B = 1,
  X = 2,
  Y = 3,
  BumperLeft = 4,
  BumperRight = 5,
  TriggerLeft = 6,
  TriggerRight = 7,
  Back = 8,
  Start = 9,
  StickLeft = 10,
  StickRight = 11,
  DpadUp = 12,
  DpadDown = 13,
  DpadLeft = 14,
  DpadRight = 15,
  Home = 16,
  Count = 17
};

inline constexpr std::size_t mouseButtonCount = static_cast<std::size_t>(MouseButton::Count);
inline constexpr std::size_t gamepadButtonCount = static_cast<std::size_t>(GamepadButton::Count);

struct PointerState {
  Vec2 position{};
  Vec2 worldPosition{};
  Vec2 delta{};
  Vec2 wheel{};
  bool down[mouseButtonCount] = {};
  bool pressed[mouseButtonCount] = {};
  bool released[mouseButtonCount] = {};
  bool inside = false;
  bool doubleClick = false;
  int touchCount = 0;
};

struct TouchPoint {
  int id = 0;
  Vec2 position{};
  Vec2 previous{};
  bool active = false;
};

struct GamepadState {
  bool connected = false;
  std::string id;
  Vec2 leftStick{};
  Vec2 rightStick{};
  Scalar triggerLeft = Scalar{0};
  Scalar triggerRight = Scalar{0};
  bool buttons[gamepadButtonCount]{};
  bool pressed[gamepadButtonCount]{};
  bool released[gamepadButtonCount]{};
  Scalar deadzone = Scalar{0.15f};
};

struct ActionBinding {
  std::string name;
  std::vector<KeyCode> keys;
  std::vector<MouseButton> buttons;
  std::vector<GamepadButton> gamepadButtons;
  std::vector<std::pair<int, int>> axes;
  Scalar axisThreshold = Scalar{0.5f};
  bool consumed = false;
};

class InputManager {
 public:
  InputManager();
  InputManager(const InputManager&) = delete;
  InputManager& operator=(const InputManager&) = delete;

  void bindAction(const std::string& name, const std::vector<std::string>& keyNames);
  void bindActionKeys(const std::string& name, const std::vector<KeyCode>& keys);
  void bindActionMouse(const std::string& name, const std::vector<MouseButton>& buttons);
  void bindActionGamepad(const std::string& name, const std::vector<GamepadButton>& buttons);
  void unbindAction(const std::string& name);
  [[nodiscard]] bool hasAction(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> actionNames() const;

  void setActionThreshold(const std::string& name, Scalar threshold);

  [[nodiscard]] bool isKeyDown(KeyCode code) const noexcept;
  [[nodiscard]] bool isKeyPressed(KeyCode code) const noexcept;
  [[nodiscard]] bool isKeyReleased(KeyCode code) const noexcept;
  [[nodiscard]] bool isActionDown(const std::string& name) const;
  [[nodiscard]] bool isActionPressed(const std::string& name) const;
  [[nodiscard]] bool isActionReleased(const std::string& name) const;
  [[nodiscard]] Scalar actionAxis(const std::string& name) const;
  [[nodiscard]] Vec2 actionVector(const std::string& left, const std::string& right, const std::string& up, const std::string& down) const;

  [[nodiscard]] const PointerState& pointer() const noexcept { return pointer_; }
  [[nodiscard]] bool isMouseDown(MouseButton button) const noexcept;
  [[nodiscard]] bool isMousePressed(MouseButton button) const noexcept;
  [[nodiscard]] bool isMouseReleased(MouseButton button) const noexcept;
  [[nodiscard]] const std::vector<TouchPoint>& touches() const noexcept { return touches_; }

  [[nodiscard]] const GamepadState& gamepad(int index = 0) const noexcept;
  [[nodiscard]] int connectedGamepadCount() const noexcept;

  [[nodiscard]] const std::string& lastTextInput() const noexcept { return textInput_; }
  [[nodiscard]] bool isAnyKeyDown() const noexcept;

  void injectKeyDown(KeyCode code);
  void injectKeyUp(KeyCode code);
  void injectPointerMove(Scalar x, Scalar y);
  void injectPointerDown(MouseButton button, Scalar x, Scalar y);
  void injectPointerUp(MouseButton button, Scalar x, Scalar y);
  void injectWheel(Scalar deltaX, Scalar deltaY);
  void injectTouch(int id, Scalar x, Scalar y, bool active);
  void injectText(const std::string& text);
  void injectGamepad(int index, const GamepadState& state);
  void setPointerWorldPosition(const Vec2& world) noexcept { pointer_.worldPosition = world; }

  void update();

  void onAction(const std::string& name, std::function<void(bool)> handler);
  void onKey(KeyCode code, std::function<void(bool)> handler);

  void setEnabled(bool enabled) noexcept { enabled_ = enabled; }
  [[nodiscard]] bool enabled() const noexcept { return enabled_; }

  void reset();
  void blur();
  [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }

  [[nodiscard]] static std::vector<KeyCode> parseKeys(const std::vector<std::string>& names);

 private:
  [[nodiscard]] bool actionDown(const ActionBinding& binding) const;
  [[nodiscard]] bool actionPressed(const ActionBinding& binding) const;
  [[nodiscard]] bool actionReleased(const ActionBinding& binding) const;

  bool keyDown_[static_cast<std::size_t>(KeyCode::Count)]{};
  bool keyPressed_[static_cast<std::size_t>(KeyCode::Count)]{};
  bool keyReleased_[static_cast<std::size_t>(KeyCode::Count)]{};
  std::unordered_map<std::string, ActionBinding> actions_;
  std::vector<TouchPoint> touches_;
  GamepadState gamepads_[4]{};
  PointerState pointer_{};
  std::string textInput_;
  std::vector<std::pair<std::string, std::function<void(bool)>>> actionHandlers_;
  std::vector<std::pair<KeyCode, std::function<void(bool)>>> keyHandlers_;
  bool enabled_ = true;
  bool pointerMoved_ = false;
  std::uint64_t revision_ = 0;
};

}
