#include "b2d/input/input.hpp"

#include <algorithm>
#include <cstdlib>
#include <unordered_map>

namespace b2d {

namespace {

const std::unordered_map<std::string, KeyCode>& keyTable() {
  static const std::unordered_map<std::string, KeyCode> values = {
      {"Backspace", KeyCode::Backspace}, {"Tab", KeyCode::Tab},           {"Enter", KeyCode::Enter},
      {"Shift", KeyCode::Shift},         {"Control", KeyCode::Control},   {"Alt", KeyCode::Alt},
      {"Pause", KeyCode::Pause},         {"CapsLock", KeyCode::CapsLock}, {"Escape", KeyCode::Escape},
      {"Space", KeyCode::Space},         {"PageUp", KeyCode::PageUp},     {"PageDown", KeyCode::PageDown},
      {"End", KeyCode::End},             {"Home", KeyCode::Home},         {"ArrowLeft", KeyCode::ArrowLeft},
      {"ArrowUp", KeyCode::ArrowUp},     {"ArrowRight", KeyCode::ArrowRight}, {"ArrowDown", KeyCode::ArrowDown},
      {"Insert", KeyCode::Insert},       {"Delete", KeyCode::Delete},     {"Meta", KeyCode::Meta},
      {"NumpadAdd", KeyCode::NumpadAdd}, {"NumpadSubtract", KeyCode::NumpadSubtract},
      {"NumpadMultiply", KeyCode::NumpadMultiply}, {"NumpadDivide", KeyCode::NumpadDivide},
      {"Semicolon", KeyCode::Semicolon}, {"Equal", KeyCode::Equal},       {"Comma", KeyCode::Comma},
      {"Minus", KeyCode::Minus},         {"Period", KeyCode::Period},     {"Slash", KeyCode::Slash},
      {"Backquote", KeyCode::Backquote}, {"BracketLeft", KeyCode::BracketLeft},
      {"Backslash", KeyCode::Backslash}, {"BracketRight", KeyCode::BracketRight}, {"Quote", KeyCode::Quote}};
  return values;
}

}

KeyCode keyFromName(const std::string& name) noexcept {
  if (name.size() == 1) {
    const char character = name[0];
    if (character >= 'a' && character <= 'z') return static_cast<KeyCode>(static_cast<int>(KeyCode::KeyA) + (character - 'a'));
    if (character >= 'A' && character <= 'Z') return static_cast<KeyCode>(static_cast<int>(KeyCode::KeyA) + (character - 'A'));
    if (character >= '0' && character <= '9') return static_cast<KeyCode>(static_cast<int>(KeyCode::Digit0) + (character - '0'));
    if (character == ' ') return KeyCode::Space;
  }
  if (name.rfind("Key", 0) == 0 && name.size() == 4) {
    const char character = name[3];
    if (character >= 'A' && character <= 'Z') return static_cast<KeyCode>(static_cast<int>(KeyCode::KeyA) + (character - 'A'));
    if (character >= 'a' && character <= 'z') return static_cast<KeyCode>(static_cast<int>(KeyCode::KeyA) + (character - 'a'));
  }
  if (name.rfind("Digit", 0) == 0 && name.size() == 6) {
    const char character = name[5];
    if (character >= '0' && character <= '9') return static_cast<KeyCode>(static_cast<int>(KeyCode::Digit0) + (character - '0'));
  }
  if (name.rfind("Numpad", 0) == 0 && name.size() == 7) {
    const char character = name[6];
    if (character >= '0' && character <= '9') return static_cast<KeyCode>(static_cast<int>(KeyCode::Numpad0) + (character - '0'));
  }
  if (name.size() >= 2 && name[0] == 'F') {
    const int number = std::atoi(name.c_str() + 1);
    if (number >= 1 && number <= 12) return static_cast<KeyCode>(static_cast<int>(KeyCode::F1) + (number - 1));
  }
  const auto& table = keyTable();
  const auto iterator = table.find(name);
  return iterator == table.end() ? KeyCode::None : iterator->second;
}

const char* keyName(KeyCode code) noexcept {
  static const char* names[] = {"None",     "Backspace", "Tab",        "Enter",      "Shift",     "Control",    "Alt",
                                "Pause",    "CapsLock",  "Escape",     "Space",      "PageUp",    "PageDown",   "End",
                                "Home",     "ArrowLeft", "ArrowUp",    "ArrowRight", "ArrowDown", "Insert",     "Delete"};
  switch (code) {
    case KeyCode::None: return names[0];
    case KeyCode::Backspace: return names[1];
    case KeyCode::Tab: return names[2];
    case KeyCode::Enter: return names[3];
    case KeyCode::Shift: return names[4];
    case KeyCode::Control: return names[5];
    case KeyCode::Alt: return names[6];
    case KeyCode::Pause: return names[7];
    case KeyCode::CapsLock: return names[8];
    case KeyCode::Escape: return names[9];
    case KeyCode::Space: return names[10];
    case KeyCode::PageUp: return names[11];
    case KeyCode::PageDown: return names[12];
    case KeyCode::End: return names[13];
    case KeyCode::Home: return names[14];
    case KeyCode::ArrowLeft: return names[15];
    case KeyCode::ArrowUp: return names[16];
    case KeyCode::ArrowRight: return names[17];
    case KeyCode::ArrowDown: return names[18];
    case KeyCode::Insert: return names[19];
    case KeyCode::Delete: return names[20];
    default: return "Key";
  }
}

InputManager::InputManager() {
  bindAction("move-up", {"ArrowUp", "KeyW"});
  bindAction("move-down", {"ArrowDown", "KeyS"});
  bindAction("move-left", {"ArrowLeft", "KeyA"});
  bindAction("move-right", {"ArrowRight", "KeyD"});
  bindAction("interact", {"Space", "KeyE"});
  bindAction("jump", {"Space"});
  bindAction("restart", {"KeyR"});
  bindAction("menu", {"KeyM", "Escape"});
  bindAction("pause", {"KeyP"});
  bindAction("time-slow", {"BracketLeft"});
  bindAction("time-fast", {"BracketRight"});
  bindAction("time-normal", {"Backslash"});
  bindAction("mute", {"KeyN"});
}

void InputManager::bindAction(const std::string& name, const std::vector<std::string>& keyNames) {
  bindActionKeys(name, parseKeys(keyNames));
}

void InputManager::bindActionKeys(const std::string& name, const std::vector<KeyCode>& keys) {
  ActionBinding& binding = actions_[name];
  binding.name = name;
  binding.keys = keys;
  ++revision_;
}

void InputManager::bindActionMouse(const std::string& name, const std::vector<MouseButton>& buttons) {
  ActionBinding& binding = actions_[name];
  binding.name = name;
  binding.buttons = buttons;
  ++revision_;
}

void InputManager::bindActionGamepad(const std::string& name, const std::vector<GamepadButton>& buttons) {
  ActionBinding& binding = actions_[name];
  binding.name = name;
  binding.gamepadButtons = buttons;
  ++revision_;
}

void InputManager::unbindAction(const std::string& name) {
  actions_.erase(name);
  ++revision_;
}

bool InputManager::hasAction(const std::string& name) const { return actions_.find(name) != actions_.end(); }

std::vector<std::string> InputManager::actionNames() const {
  std::vector<std::string> names;
  names.reserve(actions_.size());
  for (const auto& [name, binding] : actions_) names.push_back(name);
  return names;
}

void InputManager::setActionThreshold(const std::string& name, Scalar threshold) {
  const auto iterator = actions_.find(name);
  if (iterator == actions_.end()) return;
  iterator->second.axisThreshold = threshold;
}

bool InputManager::isKeyDown(KeyCode code) const noexcept {
  if (!enabled_) return false;
  const auto index = static_cast<std::size_t>(code);
  return index < static_cast<std::size_t>(KeyCode::Count) && keyDown_[index];
}

bool InputManager::isKeyPressed(KeyCode code) const noexcept {
  if (!enabled_) return false;
  const auto index = static_cast<std::size_t>(code);
  return index < static_cast<std::size_t>(KeyCode::Count) && keyPressed_[index];
}

bool InputManager::isKeyReleased(KeyCode code) const noexcept {
  if (!enabled_) return false;
  const auto index = static_cast<std::size_t>(code);
  return index < static_cast<std::size_t>(KeyCode::Count) && keyReleased_[index];
}

bool InputManager::actionDown(const ActionBinding& binding) const {
  for (const KeyCode code : binding.keys) {
    if (isKeyDown(code)) return true;
  }
  for (const MouseButton button : binding.buttons) {
    if (isMouseDown(button)) return true;
  }
  for (const GamepadButton button : binding.gamepadButtons) {
    if (gamepads_[0].buttons[static_cast<std::size_t>(button)]) return true;
  }
  for (const auto& [axis, direction] : binding.axes) {
    if (axis < 0 || axis >= 4) continue;
    const Scalar value = axis < 2 ? gamepads_[0].leftStick[static_cast<std::size_t>(axis)] : gamepads_[0].rightStick[static_cast<std::size_t>(axis - 2)];
    if (direction > 0 && value >= binding.axisThreshold) return true;
    if (direction < 0 && value <= -binding.axisThreshold) return true;
  }
  return false;
}

bool InputManager::actionPressed(const ActionBinding& binding) const {
  for (const KeyCode code : binding.keys) {
    if (isKeyPressed(code)) return true;
  }
  for (const MouseButton button : binding.buttons) {
    if (isMousePressed(button)) return true;
  }
  for (const GamepadButton button : binding.gamepadButtons) {
    if (gamepads_[0].pressed[static_cast<std::size_t>(button)]) return true;
  }
  return false;
}

bool InputManager::actionReleased(const ActionBinding& binding) const {
  for (const KeyCode code : binding.keys) {
    if (isKeyReleased(code)) return true;
  }
  for (const MouseButton button : binding.buttons) {
    if (isMouseReleased(button)) return true;
  }
  for (const GamepadButton button : binding.gamepadButtons) {
    if (gamepads_[0].released[static_cast<std::size_t>(button)]) return true;
  }
  return false;
}

bool InputManager::isActionDown(const std::string& name) const {
  const auto iterator = actions_.find(name);
  return iterator != actions_.end() && actionDown(iterator->second);
}

bool InputManager::isActionPressed(const std::string& name) const {
  const auto iterator = actions_.find(name);
  return iterator != actions_.end() && actionPressed(iterator->second);
}

bool InputManager::isActionReleased(const std::string& name) const {
  const auto iterator = actions_.find(name);
  return iterator != actions_.end() && actionReleased(iterator->second);
}

Scalar InputManager::actionAxis(const std::string& name) const {
  const auto iterator = actions_.find(name);
  if (iterator == actions_.end()) return Scalar{0};
  Scalar value = Scalar{0};
  for (const KeyCode code : iterator->second.keys) {
    if (!isKeyDown(code)) continue;
    value += Scalar{1};
    break;
  }
  for (const GamepadButton button : iterator->second.gamepadButtons) {
    if (gamepads_[0].buttons[static_cast<std::size_t>(button)]) value += Scalar{1};
  }
  return clamp01(value);
}

Vec2 InputManager::actionVector(const std::string& left, const std::string& right, const std::string& up, const std::string& down) const {
  const Vec2 result{actionAxis(right) - actionAxis(left), actionAxis(down) - actionAxis(up)};
  return result.clampedLength(Scalar{1});
}

bool InputManager::isMouseDown(MouseButton button) const noexcept {
  if (!enabled_) return false;
  const auto index = static_cast<std::size_t>(button);
  return index < static_cast<std::size_t>(MouseButton::Count) && pointer_.down[index];
}

bool InputManager::isMousePressed(MouseButton button) const noexcept {
  if (!enabled_) return false;
  const auto index = static_cast<std::size_t>(button);
  return index < static_cast<std::size_t>(MouseButton::Count) && pointer_.pressed[index];
}

bool InputManager::isMouseReleased(MouseButton button) const noexcept {
  if (!enabled_) return false;
  const auto index = static_cast<std::size_t>(button);
  return index < static_cast<std::size_t>(MouseButton::Count) && pointer_.released[index];
}

const GamepadState& InputManager::gamepad(int index) const noexcept {
  static const GamepadState empty;
  if (index < 0 || index >= 4) return empty;
  return gamepads_[index];
}

int InputManager::connectedGamepadCount() const noexcept {
  int total = 0;
  for (const auto& pad : gamepads_) {
    if (pad.connected) ++total;
  }
  return total;
}

bool InputManager::isAnyKeyDown() const noexcept {
  for (const bool value : keyDown_) {
    if (value) return true;
  }
  return false;
}

void InputManager::injectKeyDown(KeyCode code) {
  const auto index = static_cast<std::size_t>(code);
  if (index >= static_cast<std::size_t>(KeyCode::Count)) return;
  if (keyDown_[index]) return;
  keyDown_[index] = true;
  keyPressed_[index] = true;
  ++revision_;
  for (const auto& [boundCode, handler] : keyHandlers_) {
    if (boundCode == code && handler) handler(true);
  }
  for (const auto& [name, handler] : actionHandlers_) {
    const auto iterator = actions_.find(name);
    if (iterator == actions_.end() || !handler) continue;
    if (actionPressed(iterator->second)) handler(true);
  }
}

void InputManager::injectKeyUp(KeyCode code) {
  const auto index = static_cast<std::size_t>(code);
  if (index >= static_cast<std::size_t>(KeyCode::Count)) return;
  if (!keyDown_[index]) return;
  keyDown_[index] = false;
  keyReleased_[index] = true;
  ++revision_;
  for (const auto& [boundCode, handler] : keyHandlers_) {
    if (boundCode == code && handler) handler(false);
  }
}

void InputManager::injectPointerMove(Scalar x, Scalar y) {
  const Vec2 next{x, y};
  pointer_.delta = next - pointer_.position;
  pointer_.position = next;
  pointer_.inside = true;
  pointerMoved_ = true;
  ++revision_;
}

void InputManager::injectPointerDown(MouseButton button, Scalar x, Scalar y) {
  const auto index = static_cast<std::size_t>(button);
  if (index >= static_cast<std::size_t>(MouseButton::Count)) return;
  injectPointerMove(x, y);
  if (pointer_.down[index]) return;
  pointer_.down[index] = true;
  pointer_.pressed[index] = true;
  ++revision_;
  for (const auto& [name, handler] : actionHandlers_) {
    const auto iterator = actions_.find(name);
    if (iterator == actions_.end() || !handler) continue;
    if (actionPressed(iterator->second)) handler(true);
  }
}

void InputManager::injectPointerUp(MouseButton button, Scalar x, Scalar y) {
  const auto index = static_cast<std::size_t>(button);
  if (index >= static_cast<std::size_t>(MouseButton::Count)) return;
  injectPointerMove(x, y);
  if (!pointer_.down[index]) return;
  pointer_.down[index] = false;
  pointer_.released[index] = true;
  ++revision_;
}

void InputManager::injectWheel(Scalar deltaX, Scalar deltaY) {
  pointer_.wheel = Vec2{deltaX, deltaY};
  ++revision_;
}

void InputManager::injectTouch(int id, Scalar x, Scalar y, bool active) {
  for (auto& touch : touches_) {
    if (touch.id != id) continue;
    touch.previous = touch.position;
    touch.position = Vec2{x, y};
    touch.active = active;
    ++revision_;
    return;
  }
  TouchPoint point;
  point.id = id;
  point.position = Vec2{x, y};
  point.previous = point.position;
  point.active = active;
  touches_.push_back(point);
  ++revision_;
}

void InputManager::injectText(const std::string& text) {
  textInput_ = text;
  ++revision_;
}

void InputManager::injectGamepad(int index, const GamepadState& state) {
  if (index < 0 || index >= 4) return;
  gamepads_[index] = state;
  ++revision_;
}

void InputManager::update() {
  for (auto& value : keyPressed_) value = false;
  for (auto& value : keyReleased_) value = false;
  for (auto& value : pointer_.pressed) value = false;
  for (auto& value : pointer_.released) value = false;
  pointer_.delta = pointerMoved_ ? pointer_.delta : Vec2{};
  pointerMoved_ = false;
  pointer_.wheel = Vec2{};
  pointer_.doubleClick = false;
  textInput_.clear();
  touches_.erase(std::remove_if(touches_.begin(), touches_.end(), [](const TouchPoint& point) { return !point.active; }), touches_.end());
  for (auto& pad : gamepads_) {
    for (auto& value : pad.pressed) value = false;
    for (auto& value : pad.released) value = false;
  }
}

void InputManager::onAction(const std::string& name, std::function<void(bool)> handler) {
  actionHandlers_.emplace_back(name, std::move(handler));
}

void InputManager::onKey(KeyCode code, std::function<void(bool)> handler) { keyHandlers_.emplace_back(code, std::move(handler)); }

void InputManager::reset() {
  for (auto& value : keyDown_) value = false;
  for (auto& value : keyPressed_) value = false;
  for (auto& value : keyReleased_) value = false;
  pointer_ = PointerState{};
  touches_.clear();
  for (auto& pad : gamepads_) pad = GamepadState{};
  textInput_.clear();
  ++revision_;
}

void InputManager::blur() { reset(); }

std::vector<KeyCode> InputManager::parseKeys(const std::vector<std::string>& names) {
  std::vector<KeyCode> keys;
  keys.reserve(names.size());
  for (const auto& name : names) {
    const KeyCode code = keyFromName(name);
    if (code == KeyCode::None) continue;
    keys.push_back(code);
  }
  return keys;
}

}
