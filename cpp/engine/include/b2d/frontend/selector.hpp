#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace b2d {

struct CompoundSelector {
  std::string tag;
  std::string id;
  std::vector<std::string> classes;
  std::vector<std::pair<std::string, std::string>> attributes;
  std::vector<std::string> pseudo;

  [[nodiscard]] bool empty() const noexcept {
    return tag.empty() && id.empty() && classes.empty() && attributes.empty() && pseudo.empty();
  }
  [[nodiscard]] int specificity() const noexcept;
  [[nodiscard]] std::string key() const;
};

enum class Combinator : std::uint8_t { None = 0, Descendant = 1, Child = 2, Adjacent = 3, Sibling = 4 };

struct SelectorStep {
  Combinator combinator = Combinator::Descendant;
  CompoundSelector compound;
};

struct Selector {
  std::vector<SelectorStep> steps;
  [[nodiscard]] bool empty() const noexcept { return steps.empty(); }
  [[nodiscard]] int specificity() const noexcept;
  [[nodiscard]] const CompoundSelector& subject() const;
};

[[nodiscard]] bool parseSelector(const std::string& source, Selector& out);
[[nodiscard]] std::vector<Selector> parseSelectorList(const std::string& source);
[[nodiscard]] bool matchesSelector(const class Node* node, const std::string& selector);
[[nodiscard]] bool matchesSelector(const class Node* node, const Selector& selector);
[[nodiscard]] bool matchesCompound(const class Node* node, const CompoundSelector& compound);
[[nodiscard]] bool selectorIsSimple(const std::string& selector) noexcept;

}
