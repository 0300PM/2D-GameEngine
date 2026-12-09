#include "b2d/studio/studio_bridge.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "b2d/animation/advanced_animation.hpp"
#include "b2d/animation/easing.hpp"
#include "b2d/core/save_system.hpp"
#include "b2d/render/lighting.hpp"

namespace b2d::studio {
namespace detail {

using b2d::studio::ModuleAction;
using b2d::studio::ModuleColumn;
using b2d::studio::ModuleMetric;
using b2d::studio::ModuleParam;
using b2d::studio::ModuleSection;
using b2d::studio::ModuleTab;
using b2d::studio::ModuleView;

using Clock = std::chrono::steady_clock;

[[nodiscard]] double secondsSince(const Clock::time_point& start) {
  return std::chrono::duration<double>(Clock::now() - start).count();
}

void str(std::string& out, const std::string& value) {
  out += '"';
  for (const char character : value) {
    switch (character) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (static_cast<unsigned char>(character) < 0x20u) {
          char buffer[8];
          std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(character));
          out += buffer;
        } else {
          out += character;
        }
    }
  }
  out += '"';
}

void key(std::string& out, const char* name, bool first) {
  if (!first) out += ',';
  str(out, name);
  out += ':';
}

void appendString(std::string& out, const char* name, const std::string& value, bool first) {
  key(out, name, first);
  str(out, value);
}

void appendNumber(std::string& out, const char* name, double value, bool first) {
  key(out, name, first);
  if (!std::isfinite(value)) {
    out += '0';
    return;
  }
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.4f", value);
  out += buffer;
}

void appendInt(std::string& out, const char* name, long long value, bool first) {
  key(out, name, first);
  out += std::to_string(value);
}

void appendBool(std::string& out, const char* name, bool value, bool first) {
  key(out, name, first);
  out += value ? "true" : "false";
}

void appendStringList(std::string& out, const char* name, const std::vector<std::string>& values, bool first) {
  key(out, name, first);
  out += '[';
  for (std::size_t index = 0; index < values.size(); ++index) {
    if (index > 0) out += ',';
    str(out, values[index]);
  }
  out += ']';
}

[[nodiscard]] std::string numberText(double value, int precision = 2) {
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.*f", precision, std::isfinite(value) ? value : 0.0);
  return buffer;
}

[[nodiscard]] std::string boolText(bool value) {
  return value ? "true" : "false";
}

[[nodiscard]] int toInt(Scalar value) {
  return static_cast<int>(std::lround(static_cast<double>(value)));
}

[[nodiscard]] Scalar toScalar(int value) {
  return static_cast<Scalar>(value);
}

[[nodiscard]] std::string colorHex(const Color& color) {
  const auto channel = [](Scalar value) {
    const int scaled = static_cast<int>(std::lround(static_cast<double>(clamp01(value)) * 255.0));
    return std::clamp(scaled, 0, 255);
  };
  char buffer[16];
  std::snprintf(buffer, sizeof(buffer), "#%02x%02x%02x%02x", channel(color.r), channel(color.g), channel(color.b), channel(color.a));
  return buffer;
}

[[nodiscard]] Color colorFromHex(const std::string& text) {
  if (text.size() < 7u || text.front() != '#') return Color::white();
  const auto component = [&text](std::size_t offset) {
    const std::string slice = text.substr(offset, 2);
    return static_cast<Scalar>(std::stoi(slice, nullptr, 16)) / Scalar{255};
  };
  Color color = Color::white();
  color.r = component(1);
  color.g = component(3);
  color.b = component(5);
  if (text.size() >= 9u) color.a = component(7);
  return color;
}

struct JsonCursor {
  const std::string& text;
  std::size_t position = 0;

  void skip() {
    while (position < text.size() && std::isspace(static_cast<unsigned char>(text[position])) != 0) ++position;
  }

  [[nodiscard]] bool take(char expected) {
    skip();
    if (position < text.size() && text[position] == expected) {
      ++position;
      return true;
    }
    return false;
  }

  [[nodiscard]] std::string readString() {
    skip();
    std::string out;
    if (position >= text.size() || text[position] != '"') return out;
    ++position;
    while (position < text.size() && text[position] != '"') {
      const char character = text[position++];
      if (character == '\\' && position < text.size()) {
        const char escape = text[position++];
        switch (escape) {
          case 'n': out += '\n'; break;
          case 't': out += '\t'; break;
          case 'r': out += '\r'; break;
          case 'u': position += 4; break;
          default: out += escape; break;
        }
      } else {
        out += character;
      }
    }
    if (position < text.size()) ++position;
    return out;
  }

  [[nodiscard]] double readNumber() {
    skip();
    const std::size_t start = position;
    while (position < text.size() && (std::isdigit(static_cast<unsigned char>(text[position])) != 0 || text[position] == '-' ||
                                      text[position] == '+' || text[position] == '.' || text[position] == 'e' || text[position] == 'E')) {
      ++position;
    }
    if (start == position) return 0.0;
    return std::stod(text.substr(start, position - start));
  }

  [[nodiscard]] bool readBool() {
    skip();
    if (text.compare(position, 4, "true") == 0) {
      position += 4;
      return true;
    }
    if (text.compare(position, 5, "false") == 0) {
      position += 5;
      return false;
    }
    return false;
  }
};

[[nodiscard]] std::string jsonGet(const std::string& payload, const std::string& wanted) {
  JsonCursor cursor{payload};
  if (!cursor.take('{')) return {};
  while (true) {
    cursor.skip();
    if (cursor.position >= payload.size() || payload[cursor.position] == '}') break;
    const std::string name = cursor.readString();
    if (!cursor.take(':')) break;
    cursor.skip();
    if (cursor.position < payload.size() && payload[cursor.position] == '"') {
      const std::string value = cursor.readString();
      if (name == wanted) return value;
    } else if (cursor.position < payload.size() && (payload[cursor.position] == 't' || payload[cursor.position] == 'f')) {
      const bool value = cursor.readBool();
      if (name == wanted) return boolText(value);
    } else if (cursor.position < payload.size() && payload[cursor.position] == '[') {
      int depth = 0;
      const std::size_t start = cursor.position;
      while (cursor.position < payload.size()) {
        if (payload[cursor.position] == '[') ++depth;
        if (payload[cursor.position] == ']') {
          --depth;
          if (depth == 0) {
            ++cursor.position;
            break;
          }
        }
        ++cursor.position;
      }
      if (name == wanted) return payload.substr(start, cursor.position - start);
    } else {
      const double value = cursor.readNumber();
      if (name == wanted) return numberText(value, 4);
    }
    cursor.skip();
    if (cursor.position < payload.size() && payload[cursor.position] == ',') ++cursor.position;
  }
  return {};
}

[[nodiscard]] double jsonNumber(const std::string& payload, const std::string& name, double fallback) {
  const std::string raw = jsonGet(payload, name);
  if (raw.empty()) return fallback;
  try {
    return std::stod(raw);
  } catch (...) {
    return fallback;
  }
}

[[nodiscard]] int jsonInt(const std::string& payload, const std::string& name, int fallback) {
  return static_cast<int>(std::lround(jsonNumber(payload, name, static_cast<double>(fallback))));
}

[[nodiscard]] bool jsonBool(const std::string& payload, const std::string& name, bool fallback) {
  const std::string raw = jsonGet(payload, name);
  if (raw.empty()) return fallback;
  return raw == "true";
}

[[nodiscard]] std::string quoted(const std::string& value) {
  std::string out;
  str(out, value);
  return out;
}

[[nodiscard]] std::string jsonText(const std::string& payload, const std::string& name, const std::string& fallback = {}) {
  const std::string raw = jsonGet(payload, name);
  return raw.empty() ? fallback : raw;
}

[[nodiscard]] ModuleParam param(const std::string& key, const std::string& label, const std::string& type, const std::string& value,
                                const std::string& unit = {}, const std::string& hint = {}) {
  ModuleParam entry;
  entry.key = key;
  entry.label = label;
  entry.type = type;
  entry.value = value;
  entry.unit = unit;
  entry.hint = hint;
  return entry;
}

[[nodiscard]] ModuleParam slider(const std::string& key, const std::string& label, double value, double minimum, double maximum,
                                 const std::string& unit = {}) {
  ModuleParam entry = param(key, label, "range", numberText(value, 3), unit);
  entry.minimum = minimum;
  entry.maximum = maximum;
  return entry;
}

[[nodiscard]] ModuleParam toggle(const std::string& key, const std::string& label, bool value) {
  return param(key, label, "bool", boolText(value));
}

[[nodiscard]] ModuleParam choice(const std::string& key, const std::string& label, const std::string& value,
                                 const std::vector<std::string>& options) {
  ModuleParam entry = param(key, label, "select", value);
  entry.options = options;
  return entry;
}

[[nodiscard]] ModuleParam colorParam(const std::string& key, const std::string& label, const Color& value) {
  return param(key, label, "color", colorHex(value));
}

[[nodiscard]] ModuleAction act(const std::string& id, const std::string& label, const std::string& kind = "ghost",
                               const std::string& hint = {}) {
  ModuleAction entry;
  entry.id = id;
  entry.label = label;
  entry.kind = kind;
  entry.hint = hint;
  return entry;
}

[[nodiscard]] ModuleMetric met(const std::string& id, const std::string& label, const std::string& value, const std::string& tone = "muted") {
  ModuleMetric entry;
  entry.id = id;
  entry.label = label;
  entry.value = value;
  entry.tone = tone;
  return entry;
}

[[nodiscard]] ModuleSection sec(const std::string& id, const std::string& title, std::vector<ModuleParam> params,
                                const std::string& hint = {}) {
  ModuleSection entry;
  entry.id = id;
  entry.title = title;
  entry.params = std::move(params);
  entry.hint = hint;
  return entry;
}

[[nodiscard]] ModuleColumn col(const std::string& key, const std::string& label, const std::string& type = "text") {
  ModuleColumn entry;
  entry.key = key;
  entry.label = label;
  entry.type = type;
  return entry;
}

}

using detail::colorHex;
using detail::param;
using detail::slider;
using detail::toggle;
using detail::choice;
using detail::colorParam;
using detail::act;
using detail::met;
using detail::sec;
using detail::col;

using detail::appendBool;
using detail::appendInt;
using detail::appendNumber;
using detail::appendString;
using detail::appendStringList;
using detail::boolText;
using detail::colorFromHex;
using detail::colorHex;
using detail::jsonBool;
using detail::jsonInt;
using detail::jsonNumber;
using detail::jsonText;
using detail::key;
using detail::str;
using detail::toggle;
using detail::choice;
using detail::colorParam;
using detail::act;
using detail::met;
using detail::numberText;
using detail::toInt;
using detail::toScalar;
using detail::param;
using detail::slider;
using detail::sec;
using detail::col;

std::string okPayload() {
  return "{\"ok\":true}";
}

std::string encodeModules(const std::vector<ModuleView>& views) {
  std::string out = "{\"ok\":true,\"modules\":[";
  for (std::size_t moduleIndex = 0; moduleIndex < views.size(); ++moduleIndex) {
    const ModuleView& view = views[moduleIndex];
    if (moduleIndex > 0) out += ',';
    out += '{';
    appendString(out, "id", view.id, true);
    appendString(out, "title", view.title, false);
    appendString(out, "group", view.group, false);
    appendString(out, "summary", view.summary, false);
    appendString(out, "api", view.api, false);
    appendString(out, "icon", view.icon, false);
    key(out, "tabs", false);
    out += '[';
    for (std::size_t tabIndex = 0; tabIndex < view.tabs.size(); ++tabIndex) {
      const ModuleTab& tab = view.tabs[tabIndex];
      if (tabIndex > 0) out += ',';
      out += '{';
      appendString(out, "id", tab.id, true);
      appendString(out, "label", tab.label, false);
      key(out, "sections", false);
      out += '[';
      for (std::size_t sectionIndex = 0; sectionIndex < tab.sections.size(); ++sectionIndex) {
        const ModuleSection& section = tab.sections[sectionIndex];
        if (sectionIndex > 0) out += ',';
        out += '{';
        appendString(out, "id", section.id, true);
        appendString(out, "title", section.title, false);
        appendString(out, "hint", section.hint, false);
        key(out, "params", false);
        out += '[';
        for (std::size_t paramIndex = 0; paramIndex < section.params.size(); ++paramIndex) {
          const ModuleParam& entry = section.params[paramIndex];
          if (paramIndex > 0) out += ',';
          out += '{';
          appendString(out, "key", entry.key, true);
          appendString(out, "label", entry.label, false);
          appendString(out, "type", entry.type, false);
          appendString(out, "value", entry.value, false);
          appendNumber(out, "min", entry.minimum, false);
          appendNumber(out, "max", entry.maximum, false);
          appendString(out, "unit", entry.unit, false);
          appendString(out, "hint", entry.hint, false);
          appendStringList(out, "options", entry.options, false);
          out += '}';
        }
        out += "]}";
      }
      out += "],";
      key(out, "actions", false);
      out += '[';
      for (std::size_t actionIndex = 0; actionIndex < tab.actions.size(); ++actionIndex) {
        const ModuleAction& entry = tab.actions[actionIndex];
        if (actionIndex > 0) out += ',';
        out += '{';
        appendString(out, "id", entry.id, true);
        appendString(out, "label", entry.label, false);
        appendString(out, "kind", entry.kind, false);
        appendString(out, "hint", entry.hint, false);
        out += '}';
      }
      out += "],";
      key(out, "metrics", false);
      out += '[';
      for (std::size_t metricIndex = 0; metricIndex < tab.metrics.size(); ++metricIndex) {
        const ModuleMetric& entry = tab.metrics[metricIndex];
        if (metricIndex > 0) out += ',';
        out += '{';
        appendString(out, "id", entry.id, true);
        appendString(out, "label", entry.label, false);
        appendString(out, "value", entry.value, false);
        appendString(out, "tone", entry.tone, false);
        out += '}';
      }
      out += "],";
      appendStringList(out, "notes", tab.notes, false);
      out += ',';
      appendBool(out, "hasTable", tab.hasTable, false);
      if (tab.hasTable) {
        out += ',';
        key(out, "table", false);
        out += '{';
        appendString(out, "id", tab.table.id, true);
        appendString(out, "title", tab.table.title, false);
        appendString(out, "emptyHint", tab.table.emptyHint, false);
        appendString(out, "addLabel", tab.table.addLabel, false);
        key(out, "columns", false);
        out += '[';
        for (std::size_t columnIndex = 0; columnIndex < tab.table.columns.size(); ++columnIndex) {
          const ModuleColumn& entry = tab.table.columns[columnIndex];
          if (columnIndex > 0) out += ',';
          out += '{';
          appendString(out, "key", entry.key, true);
          appendString(out, "label", entry.label, false);
          appendString(out, "type", entry.type, false);
          out += '}';
        }
        out += "],";
        key(out, "rows", false);
        out += '[';
        for (std::size_t rowIndex = 0; rowIndex < tab.table.rows.size(); ++rowIndex) {
          const std::vector<std::string>& row = tab.table.rows[rowIndex];
          if (rowIndex > 0) out += ',';
          out += '[';
          for (std::size_t cellIndex = 0; cellIndex < row.size(); ++cellIndex) {
            if (cellIndex > 0) out += ',';
            str(out, row[cellIndex]);
          }
          out += ']';
        }
        out += "]}";
      }
      out += '}';
    }
    out += "]}";
  }
  out += "]}";
  return out;
}

std::string encodeState(const std::string& moduleId, const std::vector<ModuleParam>& params, const std::vector<ModuleMetric>& metrics,
                        const std::vector<std::vector<std::string>>& rows, const std::vector<std::string>& notes) {
  std::string out = "{\"ok\":true,\"module\":";
  str(out, moduleId);
  out += ',';
  key(out, "params", false);
  out += '{';
  for (std::size_t index = 0; index < params.size(); ++index) {
    if (index > 0) out += ',';
    str(out, params[index].key);
    out += ':';
    str(out, params[index].value);
  }
  out += "},";
  key(out, "metrics", false);
  out += '[';
  for (std::size_t index = 0; index < metrics.size(); ++index) {
    if (index > 0) out += ',';
    out += '{';
    appendString(out, "id", metrics[index].id, true);
    appendString(out, "label", metrics[index].label, false);
    appendString(out, "value", metrics[index].value, false);
    appendString(out, "tone", metrics[index].tone, false);
    out += '}';
  }
  out += "],";
  key(out, "rows", false);
  out += '[';
  for (std::size_t rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
    if (rowIndex > 0) out += ',';
    out += '[';
    for (std::size_t cellIndex = 0; cellIndex < rows[rowIndex].size(); ++cellIndex) {
      if (cellIndex > 0) out += ',';
      str(out, rows[rowIndex][cellIndex]);
    }
    out += ']';
  }
  out += "],";
  appendStringList(out, "notes", notes, false);
  out += '}';
  return out;
}

}
