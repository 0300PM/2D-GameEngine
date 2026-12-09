#include "b2d/input/input_system.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace b2d {

namespace {

[[nodiscard]] std::string lowered(const std::string& value) {
  std::string result = value;
  std::transform(result.begin(), result.end(), result.begin(), [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
  return result;
}

[[nodiscard]] std::string trimmed(const std::string& value) {
  std::size_t begin = 0;
  std::size_t end = value.size();
  while (begin < end && std::isspace(static_cast<unsigned char>(value[begin])) != 0) ++begin;
  while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) --end;
  return value.substr(begin, end - begin);
}

[[nodiscard]] std::string stripQuotes(std::string value) {
  value = trimmed(value);
  if (value.size() >= 2 && value.front() == '"' && value.back() == '"') return value.substr(1, value.size() - 2);
  return value;
}

[[nodiscard]] Scalar clampAxis(Scalar value, Scalar deadzone) {
  if (value < -Scalar{1}) value = -Scalar{1};
  if (value > Scalar{1}) value = Scalar{1};
  if (deadzone <= Scalar{0}) return value;
  const Scalar magnitude = value < Scalar{0} ? -value : value;
  if (magnitude < deadzone) return Scalar{0};
  const Scalar scaled = (magnitude - deadzone) / (Scalar{1} - deadzone);
  return value < Scalar{0} ? -scaled : scaled;
}

}

InputManager& InputSystem::manager() { return input_ != nullptr ? *input_ : fallback_; }

const InputManager& InputSystem::manager() const { return input_ != nullptr ? *input_ : fallback_; }

void InputSystem::defineAction(const InputActionDefinition& definition) {
  if (definition.name.empty()) return;
  actions_[definition.name] = definition;
}

void InputSystem::defineAction(const std::string& name, const std::vector<std::string>& keyNames) {
  InputActionDefinition definition;
  definition.name = name;
  definition.keys = InputManager::parseKeys(keyNames);
  defineAction(definition);
}

void InputSystem::removeAction(const std::string& name) {
  actions_.erase(name);
  consumed_.erase(name);
}

void InputSystem::clearActions() {
  actions_.clear();
  consumed_.clear();
}

bool InputSystem::hasAction(const std::string& name) const { return actions_.find(name) != actions_.end(); }

std::vector<std::string> InputSystem::actionNames() const {
  std::vector<std::string> names;
  names.reserve(actions_.size());
  for (const auto& entry : actions_) names.push_back(entry.first);
  std::sort(names.begin(), names.end());
  return names;
}

const InputActionDefinition* InputSystem::definition(const std::string& name) const {
  const auto found = actions_.find(name);
  return found == actions_.end() ? nullptr : &found->second;
}

std::vector<InputBindingSnapshot> InputSystem::bindings(const std::string& name) const {
  std::vector<InputBindingSnapshot> result;
  const InputActionDefinition* action = definition(name);
  if (action == nullptr) return result;
  for (KeyCode key : action->keys) result.push_back(InputBindingSnapshot{name, "keyboard", keyName(key)});
  for (MouseButton button : action->buttons) result.push_back(InputBindingSnapshot{name, "mouse", mouseName(button)});
  for (GamepadButton button : action->gamepadButtons) result.push_back(InputBindingSnapshot{name, "gamepad", gamepadName(button)});
  for (const InputAxisBinding& axis : action->axes) result.push_back(InputBindingSnapshot{name, "axis", axis.action});
  return result;
}

bool InputSystem::rebindKey(const std::string& action, const std::string& keyNameValue) {
  const auto found = actions_.find(action);
  if (found == actions_.end()) return false;
  const KeyCode code = keyFromName(keyNameValue);
  if (code == KeyCode::None) return false;
  found->second.keys.clear();
  found->second.keys.push_back(code);
  return true;
}

bool InputSystem::rebindGamepad(const std::string& action, const std::string& buttonName) {
  const auto found = actions_.find(action);
  if (found == actions_.end()) return false;
  const GamepadButton button = gamepadFromName(buttonName);
  if (button == GamepadButton::Count) return false;
  found->second.gamepadButtons.clear();
  found->second.gamepadButtons.push_back(button);
  return true;
}

bool InputSystem::rebindMouse(const std::string& action, const std::string& buttonName) {
  const auto found = actions_.find(action);
  if (found == actions_.end()) return false;
  const MouseButton button = mouseFromName(buttonName);
  if (button == MouseButton::Count) return false;
  found->second.buttons.clear();
  found->second.buttons.push_back(button);
  return true;
}

std::string InputSystem::serializeProfile() const {
  std::ostringstream stream;
  stream << "{\n  \"actions\": [\n";
  const std::vector<std::string> names = actionNames();
  for (std::size_t index = 0; index < names.size(); ++index) {
    const InputActionDefinition* action = definition(names[index]);
    if (action == nullptr) continue;
    stream << "    {\"name\": \"" << action->name << "\", \"keys\": [";
    for (std::size_t key = 0; key < action->keys.size(); ++key) {
      if (key > 0) stream << ", ";
      stream << '"' << keyName(action->keys[key]) << '"';
    }
    stream << "], \"mouse\": [";
    for (std::size_t button = 0; button < action->buttons.size(); ++button) {
      if (button > 0) stream << ", ";
      stream << '"' << mouseName(action->buttons[button]) << '"';
    }
    stream << "], \"gamepad\": [";
    for (std::size_t button = 0; button < action->gamepadButtons.size(); ++button) {
      if (button > 0) stream << ", ";
      stream << '"' << gamepadName(action->gamepadButtons[button]) << '"';
    }
    stream << "], \"deadzone\": " << action->deadzone << "}";
    if (index + 1 < names.size()) stream << ',';
    stream << '\n';
  }
  stream << "  ]\n}\n";
  return stream.str();
}

bool InputSystem::loadProfile(const std::string& json, std::string* error) {
  if (json.empty()) {
    if (error != nullptr) *error = "empty profile";
    return false;
  }
  std::size_t cursor = 0;
  std::size_t loaded = 0;
  while (true) {
    const std::size_t nameKey = json.find("\"name\"", cursor);
    if (nameKey == std::string::npos) break;
    const std::size_t nameColon = json.find(':', nameKey);
    if (nameColon == std::string::npos) break;
    const std::size_t nameOpen = json.find('"', nameColon + 1);
    if (nameOpen == std::string::npos) break;
    const std::size_t nameClose = json.find('"', nameOpen + 1);
    if (nameClose == std::string::npos) break;
    InputActionDefinition definition;
    definition.name = json.substr(nameOpen + 1, nameClose - nameOpen - 1);
    const std::size_t objectEnd = json.find('}', nameClose);
    const std::string body = json.substr(nameClose, objectEnd == std::string::npos ? std::string::npos : objectEnd - nameClose);
    auto collect = [&body](const std::string& key) {
      std::vector<std::string> values;
      const std::size_t keyPosition = body.find("\"" + key + "\"");
      if (keyPosition == std::string::npos) return values;
      const std::size_t open = body.find('[', keyPosition);
      const std::size_t close = body.find(']', open);
      if (open == std::string::npos || close == std::string::npos) return values;
      const std::string list = body.substr(open + 1, close - open - 1);
      std::stringstream stream(list);
      std::string token;
      while (std::getline(stream, token, ',')) {
        const std::string value = stripQuotes(token);
        if (!value.empty()) values.push_back(value);
      }
      return values;
    };
    for (const std::string& key : collect("keys")) definition.keys.push_back(keyFromName(key));
    for (const std::string& button : collect("mouse")) definition.buttons.push_back(mouseFromName(button));
    for (const std::string& button : collect("gamepad")) definition.gamepadButtons.push_back(gamepadFromName(button));
    defineAction(definition);
    ++loaded;
    cursor = objectEnd == std::string::npos ? json.size() : objectEnd + 1;
  }
  if (loaded == 0) {
    if (error != nullptr) *error = "no actions in profile";
    return false;
  }
  return true;
}

bool InputSystem::saveProfile(const std::string& path, std::string* error) const {
  std::ofstream file(path, std::ios::binary);
  if (!file) {
    if (error != nullptr) *error = "cannot write " + path;
    return false;
  }
  file << serializeProfile();
  return true;
}

bool InputSystem::loadProfileFile(const std::string& path, std::string* error) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    if (error != nullptr) *error = "cannot open " + path;
    return false;
  }
  std::stringstream buffer;
  buffer << file.rdbuf();
  return loadProfile(buffer.str(), error);
}

bool InputSystem::keyBound(const InputActionDefinition& definition, KeyCode code) const {
  return std::find(definition.keys.begin(), definition.keys.end(), code) != definition.keys.end();
}

bool InputSystem::mouseBound(const InputActionDefinition& definition, MouseButton button) const {
  return std::find(definition.buttons.begin(), definition.buttons.end(), button) != definition.buttons.end();
}

bool InputSystem::padBound(const InputActionDefinition& definition, GamepadButton button) const {
  return std::find(definition.gamepadButtons.begin(), definition.gamepadButtons.end(), button) != definition.gamepadButtons.end();
}

bool InputSystem::actionDown(const std::string& name) const {
  const InputActionDefinition* action = definition(name);
  if (action == nullptr) return false;
  const InputManager& input = manager();
  for (KeyCode key : action->keys) {
    if (input.isKeyDown(key)) return true;
  }
  for (MouseButton button : action->buttons) {
    if (input.isMouseDown(button)) return true;
  }
  for (GamepadButton button : action->gamepadButtons) {
    if (input.gamepad(0).connected && input.gamepad(0).buttons[static_cast<std::size_t>(button)]) return true;
  }
  for (const InputAxisBinding& axis : action->axes) {
    const Scalar value = actionValue(axis.action);
    if (value > axis.threshold || value < -axis.threshold) return true;
  }
  return false;
}

bool InputSystem::actionPressed(const std::string& name) const {
  const InputActionDefinition* action = definition(name);
  if (action == nullptr) return false;
  if (actionConsumed(name)) return false;
  const InputManager& input = manager();
  for (KeyCode key : action->keys) {
    if (input.isKeyPressed(key)) return true;
  }
  for (MouseButton button : action->buttons) {
    if (input.isMousePressed(button)) return true;
  }
  for (GamepadButton button : action->gamepadButtons) {
    if (input.gamepad(0).connected && input.gamepad(0).pressed[static_cast<std::size_t>(button)]) return true;
  }
  for (const InputAxisBinding& axis : action->axes) {
    const Scalar value = actionValue(axis.action);
    if (value > axis.threshold || value < -axis.threshold) return true;
  }
  return false;
}

bool InputSystem::actionReleased(const std::string& name) const {
  const InputActionDefinition* action = definition(name);
  if (action == nullptr) return false;
  const InputManager& input = manager();
  for (KeyCode key : action->keys) {
    if (input.isKeyReleased(key)) return true;
  }
  for (MouseButton button : action->buttons) {
    if (input.isMouseReleased(button)) return true;
  }
  for (GamepadButton button : action->gamepadButtons) {
    if (input.gamepad(0).connected && input.gamepad(0).released[static_cast<std::size_t>(button)]) return true;
  }
  return false;
}

Scalar InputSystem::actionValue(const std::string& name) const {
  const InputActionDefinition* action = definition(name);
  if (action == nullptr) return Scalar{0};
  const InputManager& input = manager();
  Scalar result = Scalar{0};
  for (KeyCode key : action->keys) {
    if (input.isKeyDown(key)) {
      result = Scalar{1};
      break;
    }
  }
  if (result == Scalar{0}) {
    for (MouseButton button : action->buttons) {
      if (input.isMouseDown(button)) {
        result = Scalar{1};
        break;
      }
    }
  }
  if (result == Scalar{0}) {
    for (GamepadButton button : action->gamepadButtons) {
      const GamepadState& pad = input.gamepad(0);
      if (pad.connected && pad.buttons[static_cast<std::size_t>(button)]) {
        result = Scalar{1};
        break;
      }
    }
  }
  for (const InputAxisBinding& axis : action->axes) {
    if (axis.device == InputDevice::Gamepad) {
      const Scalar value = clampAxis(gamepadAxis(axis.stick, axis.axis, axis.gamepadIndex), action->deadzone);
      if (value > result) result = value;
      if (value < -result) result = value;
    }
  }
  return result;
}

Vec2 InputSystem::moveVector(const std::string& horizontal, const std::string& vertical) const {
  Vec2 result{actionValue(horizontal), actionValue(vertical)};
  const GamepadState& pad = manager().gamepad(0);
  if (pad.connected) {
    const Vec2 stick = gamepadStick(0, 0);
    if (stick.x != Scalar{0}) result.x = stick.x;
    if (stick.y != Scalar{0}) result.y = stick.y;
    if (pad.buttons[static_cast<std::size_t>(GamepadButton::DpadLeft)]) result.x = Scalar{-1};
    if (pad.buttons[static_cast<std::size_t>(GamepadButton::DpadRight)]) result.x = Scalar{1};
    if (pad.buttons[static_cast<std::size_t>(GamepadButton::DpadUp)]) result.y = Scalar{-1};
    if (pad.buttons[static_cast<std::size_t>(GamepadButton::DpadDown)]) result.y = Scalar{1};
  }
  if (result.x > Scalar{1}) result.x = Scalar{1};
  if (result.x < Scalar{-1}) result.x = Scalar{-1};
  if (result.y > Scalar{1}) result.y = Scalar{1};
  if (result.y < Scalar{-1}) result.y = Scalar{-1};
  return result;
}

Vec2 InputSystem::lookVector(const std::string& horizontal, const std::string& vertical) const {
  Vec2 result{actionValue(horizontal), actionValue(vertical)};
  const GamepadState& pad = manager().gamepad(0);
  if (pad.connected) {
    const Vec2 stick = gamepadStick(0, 1);
    if (stick.x != Scalar{0}) result.x = stick.x;
    if (stick.y != Scalar{0}) result.y = stick.y;
  }
  return result;
}

void InputSystem::consumeAction(const std::string& name) { consumed_[name] = true; }

bool InputSystem::actionConsumed(const std::string& name) const {
  const auto found = consumed_.find(name);
  return found != consumed_.end() && found->second;
}

void InputSystem::update(double deltaTime) {
  elapsed_ += deltaTime;
  consumed_.clear();
  updateMouse(deltaTime);
  updateTouch();
}

void InputSystem::reset() {
  mouse_ = MouseGestureState{};
  touch_ = TouchGestureState{};
  drags_.clear();
  lastClick_.clear();
  clickCounts_.clear();
  consumed_.clear();
  hasPointer_ = false;
  longPressTimer_ = 0.0;
  longPressFired_ = false;
  touchTracking_ = false;
}

void InputSystem::updateMouse(double deltaTime) {
  const InputManager& input = manager();
  const PointerState& pointer = input.pointer();
  mouse_.clicked = false;
  mouse_.doubleClicked = false;
  mouse_.dragStarted = false;
  mouse_.dragEnded = false;
  mouse_.longPressed = false;
  mouse_.scroll = pointer.wheel.y;
  mouse_.scrollX = pointer.wheel.x;
  mouse_.scrollY = pointer.wheel.y;

  if (hasPointer_) mouse_.dragDelta = pointer.position - lastPointer_;
  lastPointer_ = pointer.position;
  hasPointer_ = true;

  for (std::size_t index = 0; index < static_cast<std::size_t>(MouseButton::Count); ++index) {
    const MouseButton button = static_cast<MouseButton>(index);
    DragState& drag = drags_[button];
    if (input.isMousePressed(button)) {
      drag.active = true;
      drag.started = false;
      drag.ended = false;
      drag.start = pointer.position;
      drag.current = pointer.position;
      const auto previous = lastClick_.find(button);
      const bool inWindow = previous != lastClick_.end() && (elapsed_ - previous->second) <= settings_.doubleClickWindow;
      clickCounts_[button] = inWindow ? clickCounts_[button] + 1 : 1;
      lastClick_[button] = elapsed_;
      mouse_.clicked = true;
      mouse_.doubleClicked = clickCounts_[button] >= 2;
      mouse_.clickCount = clickCounts_[button];
      longPressTimer_ = 0.0;
      longPressFired_ = false;
    }
    if (input.isMouseDown(button) && drag.active) {
      drag.current = pointer.position;
      const Vec2 offset = drag.current - drag.start;
      const Scalar distance = offset.length();
      if (!drag.started && distance >= settings_.dragThreshold) {
        drag.started = true;
        mouse_.dragStarted = true;
      }
      if (drag.started) {
        mouse_.dragging = true;
        mouse_.dragStart = drag.start;
        mouse_.dragEnd = drag.current;
      }
      if (!longPressFired_) {
        longPressTimer_ += deltaTime;
        if (longPressTimer_ >= settings_.longPressWindow) {
          longPressFired_ = true;
          mouse_.longPressed = true;
        }
      }
    }
    if (input.isMouseReleased(button) && drag.active) {
      drag.active = false;
      drag.ended = true;
      if (drag.started) {
        mouse_.dragEnded = true;
        mouse_.dragEnd = drag.current;
      }
      mouse_.dragging = false;
    }
  }
  if (mouse_.scroll != Scalar{0}) mouse_.scroll = mouse_.scroll * settings_.wheelStep;
}

void InputSystem::updateTouch() {
  const std::vector<TouchPoint>& points = manager().touches();
  touch_.touchCount = 0;
  Vec2 centroid{};
  bool any = false;
  for (const TouchPoint& point : points) {
    if (!point.active) continue;
    ++touch_.touchCount;
    centroid.x += point.position.x;
    centroid.y += point.position.y;
    any = true;
  }
  if (any && touch_.touchCount > 0) {
    centroid.x /= static_cast<Scalar>(touch_.touchCount);
    centroid.y /= static_cast<Scalar>(touch_.touchCount);
    touch_.centroid = centroid;
  }
  touch_.tap = false;
  touch_.doubleTap = false;
  touch_.swipe = false;
  if (touch_.touchCount == 1 && !touchTracking_) {
    touchTracking_ = true;
    touchStart_ = centroid;
  }
  if (touchTracking_) {
    const Vec2 delta = centroid - touchStart_;
    touch_.swipeDistance = delta.length();
    if (touch_.swipeDistance >= Scalar{48}) {
      touch_.swipe = true;
      touch_.swipeDirection = delta.length() > Scalar{0} ? delta * (Scalar{1} / touch_.swipeDistance) : Vec2{};
    }
  }
  if (touch_.touchCount == 0 && touchTracking_) {
    touchTracking_ = false;
    touch_.tap = touch_.swipeDistance < Scalar{16};
  }
}

bool InputSystem::clicked(MouseButton button) const {
  if (button != MouseButton::Left) {
    const auto found = clickCounts_.find(button);
    return found != clickCounts_.end() && found->second > 0 && mouse_.clicked;
  }
  return mouse_.clicked;
}

bool InputSystem::doubleClicked(MouseButton button) const { return button == MouseButton::Left ? mouse_.doubleClicked : false; }

bool InputSystem::dragging(MouseButton button) const {
  const auto found = drags_.find(button);
  return found != drags_.end() && found->second.started && found->second.active;
}

bool InputSystem::dragStarted(MouseButton button) const {
  const auto found = drags_.find(button);
  return found != drags_.end() && found->second.started && mouse_.dragStarted;
}

bool InputSystem::dragEnded(MouseButton button) const {
  const auto found = drags_.find(button);
  return found != drags_.end() && found->second.ended;
}

Vec2 InputSystem::pointerScreen() const { return manager().pointer().position; }

Vec2 InputSystem::pointerWorld() const { return manager().pointer().worldPosition; }

int InputSystem::gamepadCount() const { return manager().connectedGamepadCount(); }

bool InputSystem::gamepadConnected(int index) const { return manager().gamepad(index).connected; }

Scalar InputSystem::gamepadAxis(int stick, int axis, int index) const {
  const GamepadState& pad = manager().gamepad(index);
  if (!pad.connected) return Scalar{0};
  const Vec2 value = stick == 1 ? pad.rightStick : pad.leftStick;
  const Scalar raw = axis == 1 ? value.y : value.x;
  return clampAxis(raw, mapping_.deadzone);
}

bool InputSystem::gamepadDown(GamepadButton button, int index) const {
  const GamepadState& pad = manager().gamepad(index);
  return pad.connected && pad.buttons[static_cast<std::size_t>(button)];
}

bool InputSystem::gamepadPressed(GamepadButton button, int index) const {
  const GamepadState& pad = manager().gamepad(index);
  return pad.connected && pad.pressed[static_cast<std::size_t>(button)];
}

Vec2 InputSystem::gamepadStick(int stick, int index) const {
  const GamepadState& pad = manager().gamepad(index);
  if (!pad.connected) return Vec2{};
  const Vec2 raw = stick == 1 ? pad.rightStick : pad.leftStick;
  Vec2 value{clampAxis(raw.x, mapping_.deadzone), clampAxis(raw.y, mapping_.deadzone)};
  if (mapping_.invertY) value.y = -value.y;
  return value;
}

int InputSystem::touchCount() const { return static_cast<int>(manager().touches().size()); }

const TouchPoint* InputSystem::touchPoint(int id) const {
  for (const TouchPoint& point : manager().touches()) {
    if (point.id == id) return &point;
  }
  return nullptr;
}

const std::vector<TouchPoint>& InputSystem::touchPoints() const { return manager().touches(); }

KeyCode InputSystem::keyFromName(const std::string& name) noexcept {
  const std::string key = lowered(name);
  if (key.empty()) return KeyCode::None;
  if (key == "space") return KeyCode::Space;
  if (key == "enter" || key == "return") return KeyCode::Enter;
  if (key == "escape" || key == "esc") return KeyCode::Escape;
  if (key == "tab") return KeyCode::Tab;
  if (key == "backspace") return KeyCode::Backspace;
  if (key == "delete") return KeyCode::Delete;
  if (key == "insert") return KeyCode::Insert;
  if (key == "home") return KeyCode::Home;
  if (key == "end") return KeyCode::End;
  if (key == "pageup") return KeyCode::PageUp;
  if (key == "pagedown") return KeyCode::PageDown;
  if (key == "shift" || key == "leftshift" || key == "rightshift") return KeyCode::Shift;
  if (key == "control" || key == "ctrl") return KeyCode::Control;
  if (key == "alt") return KeyCode::Alt;
  if (key == "left") return KeyCode::ArrowLeft;
  if (key == "right") return KeyCode::ArrowRight;
  if (key == "up") return KeyCode::ArrowUp;
  if (key == "down") return KeyCode::ArrowDown;
  if (key.size() == 1) {
    const char character = key[0];
    if (character >= 'a' && character <= 'z') return static_cast<KeyCode>(static_cast<int>(KeyCode::KeyA) + (character - 'a'));
    if (character >= '0' && character <= '9') return static_cast<KeyCode>(static_cast<int>(KeyCode::Digit0) + (character - '0'));
  }
  if (key.size() >= 4 && key.rfind("key", 0) == 0) return keyFromName(key.substr(3));
  if (key.size() >= 5 && key.rfind("digit", 0) == 0) return keyFromName(key.substr(5));
  if (key.size() >= 1 && key[0] == 'f') {
    const std::string digits = key.substr(1);
    bool numeric = !digits.empty();
    for (char character : digits) {
      if (character < '0' || character > '9') numeric = false;
    }
    if (numeric) {
      const int number = std::stoi(digits);
      if (number >= 1 && number <= 12) return static_cast<KeyCode>(static_cast<int>(KeyCode::F1) + number - 1);
    }
  }
  return KeyCode::None;
}

std::string InputSystem::keyName(KeyCode code) {
  switch (code) {
    case KeyCode::Space: return "space";
    case KeyCode::Enter: return "enter";
    case KeyCode::Escape: return "escape";
    case KeyCode::Tab: return "tab";
    case KeyCode::Backspace: return "backspace";
    case KeyCode::Delete: return "delete";
    case KeyCode::Insert: return "insert";
    case KeyCode::Home: return "home";
    case KeyCode::End: return "end";
    case KeyCode::PageUp: return "pageup";
    case KeyCode::PageDown: return "pagedown";
    case KeyCode::Shift: return "shift";
    case KeyCode::Control: return "control";
    case KeyCode::Alt: return "alt";
    case KeyCode::ArrowLeft: return "left";
    case KeyCode::ArrowRight: return "right";
    case KeyCode::ArrowUp: return "up";
    case KeyCode::ArrowDown: return "down";
    case KeyCode::None: return "none";
    default: break;
  }
  const int value = static_cast<int>(code);
  if (value >= static_cast<int>(KeyCode::KeyA) && value <= static_cast<int>(KeyCode::KeyZ)) {
    return std::string(1, static_cast<char>('a' + (value - static_cast<int>(KeyCode::KeyA))));
  }
  if (value >= static_cast<int>(KeyCode::Digit0) && value <= static_cast<int>(KeyCode::Digit9)) {
    return std::string(1, static_cast<char>('0' + (value - static_cast<int>(KeyCode::Digit0))));
  }
  if (value >= static_cast<int>(KeyCode::F1) && value <= static_cast<int>(KeyCode::F12)) {
    return "f" + std::to_string(value - static_cast<int>(KeyCode::F1) + 1);
  }
  return "key" + std::to_string(value);
}

GamepadButton InputSystem::gamepadFromName(const std::string& name) noexcept {
  const std::string key = lowered(name);
  if (key == "a" || key == "cross" || key == "south") return GamepadButton::A;
  if (key == "b" || key == "circle" || key == "east") return GamepadButton::B;
  if (key == "x" || key == "square" || key == "west") return GamepadButton::X;
  if (key == "y" || key == "triangle" || key == "north") return GamepadButton::Y;
  if (key == "lb" || key == "leftbumper" || key == "l1") return GamepadButton::BumperLeft;
  if (key == "rb" || key == "rightbumper" || key == "r1") return GamepadButton::BumperRight;
  if (key == "lt" || key == "lefttrigger" || key == "l2") return GamepadButton::TriggerLeft;
  if (key == "rt" || key == "righttrigger" || key == "r2") return GamepadButton::TriggerRight;
  if (key == "back" || key == "select" || key == "share") return GamepadButton::Back;
  if (key == "start" || key == "options") return GamepadButton::Start;
  if (key == "leftstick" || key == "l3") return GamepadButton::StickLeft;
  if (key == "rightstick" || key == "r3") return GamepadButton::StickRight;
  if (key == "dpadup" || key == "up") return GamepadButton::DpadUp;
  if (key == "dpaddown" || key == "down") return GamepadButton::DpadDown;
  if (key == "dpadleft" || key == "left") return GamepadButton::DpadLeft;
  if (key == "dpadright" || key == "right") return GamepadButton::DpadRight;
  if (key == "home" || key == "guide") return GamepadButton::Home;
  return GamepadButton::Count;
}

std::string InputSystem::gamepadName(GamepadButton button) {
  switch (button) {
    case GamepadButton::A: return "a";
    case GamepadButton::B: return "b";
    case GamepadButton::X: return "x";
    case GamepadButton::Y: return "y";
    case GamepadButton::BumperLeft: return "lb";
    case GamepadButton::BumperRight: return "rb";
    case GamepadButton::TriggerLeft: return "lt";
    case GamepadButton::TriggerRight: return "rt";
    case GamepadButton::Back: return "back";
    case GamepadButton::Start: return "start";
    case GamepadButton::StickLeft: return "leftstick";
    case GamepadButton::StickRight: return "rightstick";
    case GamepadButton::DpadUp: return "dpadup";
    case GamepadButton::DpadDown: return "dpaddown";
    case GamepadButton::DpadLeft: return "dpadleft";
    case GamepadButton::DpadRight: return "dpadright";
    case GamepadButton::Home: return "home";
    default: return "none";
  }
}

MouseButton InputSystem::mouseFromName(const std::string& name) noexcept {
  const std::string key = lowered(name);
  if (key == "left" || key == "lmb") return MouseButton::Left;
  if (key == "right" || key == "rmb") return MouseButton::Right;
  if (key == "middle" || key == "mmb") return MouseButton::Middle;
  if (key == "back" || key == "x1") return MouseButton::Back;
  if (key == "forward" || key == "x2") return MouseButton::Forward;
  return MouseButton::Count;
}

std::string InputSystem::mouseName(MouseButton button) {
  switch (button) {
    case MouseButton::Left: return "left";
    case MouseButton::Right: return "right";
    case MouseButton::Middle: return "middle";
    case MouseButton::Back: return "back";
    case MouseButton::Forward: return "forward";
    default: return "none";
  }
}

void InputSystem::setEnabled(bool enabled) { manager().setEnabled(enabled); }

bool InputSystem::enabled() const { return manager().enabled(); }

}
