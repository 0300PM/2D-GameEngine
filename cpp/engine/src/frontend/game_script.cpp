#include "b2d/frontend/game_script.hpp"

#include <algorithm>
#include <cstdlib>

namespace b2d {

namespace {

std::string lowerText(const std::string& value) {
  std::string out = value;
  std::transform(out.begin(), out.end(), out.begin(), [](char character) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
  });
  return out;
}

std::string trimmedText(const std::string& value) {
  std::size_t start = 0;
  std::size_t end = value.size();
  while (start < end && static_cast<unsigned char>(value[start]) <= 32u) ++start;
  while (end > start && static_cast<unsigned char>(value[end - 1]) <= 32u) --end;
  return value.substr(start, end - start);
}

std::vector<std::string> splitWords(const std::string& value) {
  std::vector<std::string> words;
  std::string current;
  for (char character : value) {
    if (static_cast<unsigned char>(character) <= 32u) {
      if (!current.empty()) words.push_back(current);
      current.clear();
      continue;
    }
    current.push_back(character);
  }
  if (!current.empty()) words.push_back(current);
  return words;
}

std::vector<std::string> splitLines(const std::string& source) {
  std::vector<std::string> lines;
  std::string current;
  for (char character : source) {
    if (character != '\n') {
      current.push_back(character);
      continue;
    }
    lines.push_back(current);
    current.clear();
  }
  lines.push_back(current);
  return lines;
}

GameScriptOp opFromName(const std::string& name) {
  if (name == "set") return GameScriptOp::Set;
  if (name == "add") return GameScriptOp::Add;
  if (name == "sub") return GameScriptOp::Sub;
  if (name == "mul") return GameScriptOp::Mul;
  if (name == "toggle") return GameScriptOp::Toggle;
  if (name == "swap") return GameScriptOp::Swap;
  if (name == "remove") return GameScriptOp::Remove;
  if (name == "spawn") return GameScriptOp::Spawn;
  if (name == "despawn") return GameScriptOp::Despawn;
  if (name == "emit") return GameScriptOp::Emit;
  if (name == "jump") return GameScriptOp::Jump;
  if (name == "if-equals") return GameScriptOp::IfEquals;
  if (name == "if-below") return GameScriptOp::IfBelow;
  if (name == "if-above") return GameScriptOp::IfAbove;
  if (name == "if-class") return GameScriptOp::IfClass;
  if (name == "if-held") return GameScriptOp::IfHeld;
  return GameScriptOp::Set;
}

bool isCondition(GameScriptOp op) {
  return op == GameScriptOp::IfEquals || op == GameScriptOp::IfBelow || op == GameScriptOp::IfAbove ||
         op == GameScriptOp::IfClass || op == GameScriptOp::IfHeld;
}

bool parseAction(const std::string& line, GameScriptAction& out) {
  const std::vector<std::string> words = splitWords(line);
  if (words.empty()) return false;
  out.op = opFromName(lowerText(words[0]));
  if (words.size() > 1) out.target = words[1];
  if (words.size() > 2) out.value = words[2];
  if (words.size() > 3) out.name = words[3];
  if (!isCondition(out.op)) return true;
  out.jump = words.size() > 3 ? static_cast<std::size_t>(std::strtoul(words[3].c_str(), nullptr, 10)) : 0u;
  return true;
}

}

GameScriptProgram parseGameScript(const std::string& source) { return parseGameScript(splitLines(source)); }

GameScriptProgram parseGameScript(const std::vector<std::string>& lines) {
  GameScriptProgram program;
  for (const std::string& rawLine : lines) {
    std::string line = trimmedText(rawLine);
    if (line.empty() || line.rfind("//", 0) == 0 || line.rfind("#", 0) == 0) continue;
    GameScriptAction action;
    if (!parseAction(line, action)) continue;
    program.actions.push_back(std::move(action));
  }
  return program;
}

bool gameScriptRunnable(const GameScriptProgram& program) {
  if (program.empty()) return false;
  for (const GameScriptAction& action : program.actions) {
    if (action.op == GameScriptOp::Set || action.op == GameScriptOp::Add || action.op == GameScriptOp::Sub ||
        action.op == GameScriptOp::Mul || action.op == GameScriptOp::Toggle) {
      if (action.target.empty()) return false;
    }
  }
  return true;
}

bool GameScriptRuntime::run(const GameScriptProgram& program) {
  error_.clear();
  steps_ = 0;
  std::size_t cursor = 0;
  while (cursor < program.actions.size()) {
    if (++steps_ > 10000u) {
      error_ = "script exceeded step budget";
      return false;
    }
    const GameScriptAction& action = program.actions[cursor];
    switch (action.op) {
      case GameScriptOp::Set: values_[action.target] = action.value; break;
      case GameScriptOp::Add: values_[action.target] = std::to_string(number(values_[action.target]) + number(action.value)); break;
      case GameScriptOp::Sub: values_[action.target] = std::to_string(number(values_[action.target]) - number(action.value)); break;
      case GameScriptOp::Mul: values_[action.target] = std::to_string(number(values_[action.target]) * number(action.value)); break;
      case GameScriptOp::Toggle: {
        const Scalar current = number(values_[action.target]);
        values_[action.target] = current > Scalar{0} ? "0" : "1";
        break;
      }
      case GameScriptOp::Swap: {
        const std::string left = read(action.target);
        const std::string right = read(action.value);
        if (lookup_) {
          values_[action.target] = right;
          values_[action.value] = left;
        }
        break;
      }
      case GameScriptOp::Remove:
        values_.erase(action.target);
        if (classHook_) classHook_(action.target, action.value, false);
        break;
      case GameScriptOp::Spawn:
        if (spawnHook_) spawnHook_(action.target, action.value);
        break;
      case GameScriptOp::Despawn:
        if (spawnHook_) spawnHook_(action.target, "despawn");
        break;
      case GameScriptOp::Emit:
        if (spawnHook_) spawnHook_(action.target, action.value);
        break;
      case GameScriptOp::Jump:
        cursor = action.jump < program.actions.size() ? action.jump : cursor + 1;
        continue;
      default: break;
    }
    if (isCondition(action.op)) {
      const std::string left = read(action.target);
      const std::string right = action.value;
      const bool result = action.op == GameScriptOp::IfClass ? left.find(right) != std::string::npos
                                                                : compare(action.op, left, right);
      cursor = result ? cursor + 1 : action.jump;
      continue;
    }
    ++cursor;
  }
  return true;
}

std::string GameScriptRuntime::read(const std::string& selector) {
  const auto found = values_.find(selector);
  if (found != values_.end()) return found->second;
  if (!lookup_) return std::string{};
  const std::string text = lookup_(selector);
  values_[selector] = text;
  return text;
}

Scalar GameScriptRuntime::number(const std::string& value) const { return static_cast<Scalar>(std::strtod(value.c_str(), nullptr)); }

bool GameScriptRuntime::compare(GameScriptOp op, const std::string& left, const std::string& right) const {
  if (op == GameScriptOp::IfEquals) {
    const Scalar leftValue = number(left);
    const Scalar rightValue = number(right);
    if (leftValue != Scalar{0} || rightValue != Scalar{0}) return leftValue == rightValue;
    return left == right;
  }
  const Scalar leftValue = number(left);
  const Scalar rightValue = number(right);
  return op == GameScriptOp::IfBelow ? leftValue < rightValue : leftValue > rightValue;
}

}
