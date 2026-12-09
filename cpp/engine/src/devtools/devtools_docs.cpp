#include "b2d/devtools/devtools.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace b2d {

namespace {

std::string toLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

bool containsFold(const std::string& haystack, const std::string& needle) {
  if (needle.empty()) return true;
  return toLower(haystack).find(toLower(needle)) != std::string::npos;
}

}

const char* ApiDocumentation::kindName(DocKind kind) noexcept {
  switch (kind) {
    case DocKind::Class: return "class";
    case DocKind::Function: return "function";
    case DocKind::Enum: return "enum";
    case DocKind::Concept: return "concept";
    case DocKind::Module: return "module";
    default: return "unknown";
  }
}

DocKind ApiDocumentation::kindFromName(const std::string& name) noexcept {
  const std::string lower = toLower(name);
  if (lower == "class") return DocKind::Class;
  if (lower == "enum") return DocKind::Enum;
  if (lower == "concept") return DocKind::Concept;
  if (lower == "module") return DocKind::Module;
  return DocKind::Function;
}

bool ApiDocumentation::add(DocEntry entry) {
  if (entry.qualifiedName.empty()) return false;
  if (entry.name.empty()) entry.name = entry.qualifiedName;
  entries_[entry.qualifiedName] = std::move(entry);
  return true;
}

bool ApiDocumentation::remove(const std::string& qualifiedName) { return entries_.erase(qualifiedName) > 0; }

const DocEntry* ApiDocumentation::find(const std::string& qualifiedName) const {
  const auto found = entries_.find(qualifiedName);
  return found == entries_.end() ? nullptr : &found->second;
}

std::vector<DocEntry> ApiDocumentation::all() const {
  std::vector<DocEntry> result;
  result.reserve(entries_.size());
  for (const auto& [key, entry] : entries_) {
    (void)key;
    result.push_back(entry);
  }
  return result;
}

std::vector<DocEntry> ApiDocumentation::byKind(DocKind kind) const {
  std::vector<DocEntry> result;
  for (const auto& [key, entry] : entries_) {
    (void)key;
    if (entry.kind == kind) result.push_back(entry);
  }
  return result;
}

std::vector<DocEntry> ApiDocumentation::byTag(const std::string& tag) const {
  std::vector<DocEntry> result;
  for (const auto& [key, entry] : entries_) {
    (void)key;
    if (std::find(entry.tags.begin(), entry.tags.end(), tag) != entry.tags.end()) result.push_back(entry);
  }
  return result;
}

std::vector<DocSearchResult> ApiDocumentation::search(const std::string& query, std::size_t limit) const {
  std::vector<DocSearchResult> results;
  const std::string needle = toLower(query);
  for (const auto& [key, entry] : entries_) {
    (void)key;
    int score = 0;
    const std::string lowerName = toLower(entry.name);
    const std::string lowerQualified = toLower(entry.qualifiedName);
    const std::string lowerSummary = toLower(entry.summary);
    if (needle.empty()) {
      score = 1;
    } else {
      if (lowerName == needle) score += 100;
      if (lowerName.rfind(needle, 0) == 0) score += 50;
      if (lowerName.find(needle) != std::string::npos) score += 25;
      if (lowerQualified.find(needle) != std::string::npos) score += 15;
      if (lowerSummary.find(needle) != std::string::npos) score += 5;
      for (const std::string& tag : entry.tags) {
        if (containsFold(tag, needle)) score += 3;
      }
    }
    if (score <= 0) continue;
    results.push_back(DocSearchResult{entry.qualifiedName, entry.kind, entry.summary, score});
  }
  std::sort(results.begin(), results.end(), [](const DocSearchResult& left, const DocSearchResult& right) {
    if (left.score != right.score) return left.score > right.score;
    return left.qualifiedName < right.qualifiedName;
  });
  if (limit > 0 && results.size() > limit) results.resize(limit);
  return results;
}

std::string ApiDocumentation::renderMarkdown() const {
  std::ostringstream out;
  out << "# API reference\n\n";
  for (const DocKind kind : {DocKind::Module, DocKind::Concept, DocKind::Class, DocKind::Enum, DocKind::Function}) {
    const std::vector<DocEntry> group = byKind(kind);
    if (group.empty()) continue;
    out << "## " << kindName(kind) << "s\n\n";
    for (const DocEntry& entry : group) {
      out << "### `" << entry.qualifiedName << "`\n\n";
      if (!entry.summary.empty()) out << entry.summary << "\n\n";
      if (!entry.returns.empty()) out << "**Returns:** " << entry.returns << "\n\n";
      if (!entry.parameters.empty()) {
        out << "| Parameter | Type | Default | Description |\n|---|---|---|---|\n";
        for (const DocParameter& parameter : entry.parameters) {
          out << "| " << parameter.name << " | `" << parameter.type << "` | "
              << (parameter.optional ? parameter.defaultValue : std::string{"-"}) << " | "
              << parameter.description << " |\n";
        }
        out << "\n";
      }
      if (!entry.related.empty()) {
        out << "Related: ";
        for (std::size_t index = 0; index < entry.related.size(); ++index) {
          if (index > 0) out << ", ";
          out << '`' << entry.related[index] << '`';
        }
        out << "\n\n";
      }
    }
  }
  if (undocumented_ > 0) out << "Undocumented symbols: " << undocumented_ << "\n";
  return out.str();
}

std::string ApiDocumentation::renderMarkdown(DocKind kind) const {
  std::ostringstream out;
  out << "# " << kindName(kind) << "s\n\n";
  for (const DocEntry& entry : byKind(kind)) {
    out << "- `" << entry.qualifiedName << "`";
    if (!entry.summary.empty()) out << " — " << entry.summary;
    out << "\n";
  }
  return out.str();
}

SaveValue ApiDocumentation::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["undocumented"] = SaveValue::makeNumber(static_cast<double>(undocumented_));
  SaveValue list = SaveValue::makeArray();
  for (const auto& [key, entry] : entries_) {
    (void)key;
    SaveValue item = SaveValue::makeObject();
    item["name"] = SaveValue::makeString(entry.name);
    item["qualifiedName"] = SaveValue::makeString(entry.qualifiedName);
    item["kind"] = SaveValue::makeString(kindName(entry.kind));
    item["summary"] = SaveValue::makeString(entry.summary);
    item["returns"] = SaveValue::makeString(entry.returns);
    item["since"] = SaveValue::makeString(entry.since);
    SaveValue tags = SaveValue::makeArray();
    for (const std::string& tag : entry.tags) tags.push(SaveValue::makeString(tag));
    item["tags"] = tags;
    SaveValue parameters = SaveValue::makeArray();
    for (const DocParameter& parameter : entry.parameters) {
      SaveValue param = SaveValue::makeObject();
      param["name"] = SaveValue::makeString(parameter.name);
      param["type"] = SaveValue::makeString(parameter.type);
      param["description"] = SaveValue::makeString(parameter.description);
      param["optional"] = SaveValue::makeBool(parameter.optional);
      param["default"] = SaveValue::makeString(parameter.defaultValue);
      parameters.push(param);
    }
    item["parameters"] = parameters;
    SaveValue related = SaveValue::makeArray();
    for (const std::string& link : entry.related) related.push(SaveValue::makeString(link));
    item["related"] = related;
    list.push(item);
  }
  root["entries"] = list;
  return root;
}

bool ApiDocumentation::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  undocumented_ = static_cast<std::size_t>(value["undocumented"].asNumber(0.0));
  const SaveValue& list = value["entries"];
  if (!list.isArray()) return true;
  for (const SaveValue& item : list.array) {
    DocEntry entry;
    entry.name = item["name"].asString();
    entry.qualifiedName = item["qualifiedName"].asString();
    entry.kind = kindFromName(item["kind"].asString("function"));
    entry.summary = item["summary"].asString();
    entry.returns = item["returns"].asString();
    entry.since = item["since"].asString();
    for (const SaveValue& tag : item["tags"].array) entry.tags.push_back(tag.asString());
    for (const SaveValue& param : item["parameters"].array) {
      DocParameter parameter;
      parameter.name = param["name"].asString();
      parameter.type = param["type"].asString();
      parameter.description = param["description"].asString();
      parameter.optional = param["optional"].asBool();
      parameter.defaultValue = param["default"].asString();
      entry.parameters.push_back(std::move(parameter));
    }
    for (const SaveValue& link : item["related"].array) entry.related.push_back(link.asString());
    (void)add(std::move(entry));
  }
  return true;
}

void ApiDocumentation::clear() {
  entries_.clear();
  undocumented_ = 0;
}

}
