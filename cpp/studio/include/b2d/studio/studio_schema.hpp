#pragma once

#include "b2d/math/color.hpp"

#include <string>
#include <vector>

namespace b2d::studio {

struct ModuleAction;
struct ModuleColumn;
struct ModuleMetric;
struct ModuleParam;
struct ModuleSection;

ModuleParam makeParam(const std::string& key, const std::string& label, const std::string& type, const std::string& value,
                      const std::string& unit = {}, const std::string& hint = {});
ModuleParam makeSlider(const std::string& key, const std::string& label, double value, double minimum, double maximum,
                       const std::string& unit = {});
ModuleParam makeColorParam(const std::string& key, const std::string& label, const b2d::Color& color);
std::string colorHexOf(const b2d::Color& color);
std::string formatNumber(double value, int precision = 2);
ModuleColumn makeColumn(const std::string& key, const std::string& label, const std::string& type = "text");
ModuleParam makeToggle(const std::string& key, const std::string& label, bool value);
ModuleParam makeChoice(const std::string& key, const std::string& label, const std::string& value,
                       const std::vector<std::string>& options);
ModuleAction makeAction(const std::string& id, const std::string& label, const std::string& kind = "ghost",
                        const std::string& hint = {});
ModuleMetric makeMetric(const std::string& id, const std::string& label, const std::string& value,
                        const std::string& tone = "muted");
ModuleSection makeSection(const std::string& id, const std::string& title, std::vector<ModuleParam> params,
                          const std::string& hint = {});

struct ModuleParam {
  std::string key;
  std::string label;
  std::string type;
  std::string value;
  double minimum = 0.0;
  double maximum = 1.0;
  std::string unit;
  std::string hint;
  std::vector<std::string> options;
};

struct ModuleAction {
  std::string id;
  std::string label;
  std::string kind;
  std::string hint;
};

struct ModuleMetric {
  std::string id;
  std::string label;
  std::string value;
  std::string tone;
};

struct ModuleColumn {
  std::string key;
  std::string label;
  std::string type;
};

struct ModuleTable {
  std::string id;
  std::string title;
  std::string emptyHint;
  std::string addLabel;
  std::vector<ModuleColumn> columns;
  std::vector<std::vector<std::string>> rows;
};

struct ModuleSection {
  std::string id;
  std::string title;
  std::string hint;
  std::vector<ModuleParam> params;
};

struct ModuleTab {
  std::string id;
  std::string label;
  std::vector<ModuleSection> sections;
  std::vector<ModuleAction> actions;
  std::vector<ModuleMetric> metrics;
  std::vector<std::string> notes;
  bool hasTable = false;
  ModuleTable table;
};

std::string failPayload(const std::string& message);
std::string okPayload();

struct ModuleView {
  std::string id;
  std::string title;
  std::string group;
  std::string summary;
  std::string api;
  std::string icon;
  std::vector<ModuleTab> tabs;
};

}
