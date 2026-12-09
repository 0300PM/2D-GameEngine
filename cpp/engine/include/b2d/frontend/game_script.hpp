#pragma once

#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class GameScriptOp : std::uint8_t {
  Set = 0,
  Add,
  Sub,
  Mul,
  Toggle,
  Swap,
  Remove,
  Spawn,
  Despawn,
  Emit,
  Jump,
  IfEquals,
  IfBelow,
  IfAbove,
  IfClass,
  IfHeld
};

struct GameScriptAction {
  GameScriptOp op = GameScriptOp::Set;
  std::string target;
  std::string value;
  std::string name;
  Scalar amount = Scalar{0};
  std::size_t jump = 0;
};

struct GameScriptProgram {
  std::vector<GameScriptAction> actions;
  [[nodiscard]] bool empty() const noexcept { return actions.empty(); }
  [[nodiscard]] std::size_t size() const noexcept { return actions.size(); }
};

[[nodiscard]] GameScriptProgram parseGameScript(const std::string& source);
[[nodiscard]] GameScriptProgram parseGameScript(const std::vector<std::string>& lines);
[[nodiscard]] bool gameScriptRunnable(const GameScriptProgram& program);

class GameScriptRuntime {
 public:
  using TextLookup = std::function<std::string(const std::string& selector)>;

  GameScriptRuntime() = default;

  void setTextLookup(TextLookup lookup) { lookup_ = std::move(lookup); }
  void setClassHook(std::function<void(const std::string&, const std::string&, bool)> hook) { classHook_ = std::move(hook); }
  void setVisibleHook(std::function<void(const std::string&, bool)> hook) { visibleHook_ = std::move(hook); }
  void setSpawnHook(std::function<void(const std::string&, const std::string&)> hook) { spawnHook_ = std::move(hook); }

  [[nodiscard]] bool run(const GameScriptProgram& program);
  [[nodiscard]] const std::string& error() const noexcept { return error_; }
  [[nodiscard]] std::size_t steps() const noexcept { return steps_; }

 private:
  [[nodiscard]] std::string read(const std::string& selector);
  [[nodiscard]] Scalar number(const std::string& value) const;
  [[nodiscard]] bool compare(GameScriptOp op, const std::string& left, const std::string& right) const;

  std::unordered_map<std::string, std::string> values_;
  TextLookup lookup_;
  std::function<void(const std::string&, const std::string&, bool)> classHook_;
  std::function<void(const std::string&, bool)> visibleHook_;
  std::function<void(const std::string&, const std::string&)> spawnHook_;
  std::string error_;
  std::size_t steps_ = 0;
};

}
