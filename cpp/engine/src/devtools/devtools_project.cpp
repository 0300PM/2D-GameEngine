#include "b2d/devtools/devtools.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace b2d {

namespace {

std::string toLower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return value;
}

bool matches(const std::string& haystack, const std::string& needle) {
  if (needle.empty()) return true;
  return toLower(haystack).find(toLower(needle)) != std::string::npos;
}

std::string parentFolder(const std::string& path) {
  const std::size_t slash = path.find_last_of("/\\");
  return slash == std::string::npos ? std::string{} : path.substr(0, slash);
}

}

bool ProjectFileManager::add(ProjectFileEntry entry) {
  if (entry.path.empty()) return false;
  if (entry.kind.empty()) {
    const std::size_t dot = entry.path.find_last_of('.');
    entry.kind = dot == std::string::npos ? "file" : entry.path.substr(dot + 1);
  }
  entries_[entry.path] = std::move(entry);
  return true;
}

bool ProjectFileManager::remove(const std::string& path) { return entries_.erase(path) > 0; }

bool ProjectFileManager::rename(const std::string& from, const std::string& to) {
  const auto found = entries_.find(from);
  if (found == entries_.end() || to.empty() || entries_.find(to) != entries_.end()) return false;
  ProjectFileEntry entry = found->second;
  entry.path = to;
  entries_.erase(found);
  entries_[to] = std::move(entry);
  return true;
}

const ProjectFileEntry* ProjectFileManager::find(const std::string& path) const {
  const auto found = entries_.find(path);
  return found == entries_.end() ? nullptr : &found->second;
}

std::vector<ProjectFileEntry> ProjectFileManager::all() const {
  std::vector<ProjectFileEntry> result;
  result.reserve(entries_.size());
  for (const auto& [key, entry] : entries_) {
    (void)key;
    result.push_back(entry);
  }
  return result;
}

std::vector<ProjectFileEntry> ProjectFileManager::query(const ProjectFileQuery& request) const {
  std::vector<ProjectFileEntry> result;
  for (const auto& [key, entry] : entries_) {
    (void)key;
    if (!matches(entry.path, request.text)) continue;
    if (!request.kind.empty() && entry.kind != request.kind) continue;
    if (!request.folder.empty() && parentFolder(entry.path) != request.folder) continue;
    if (request.dirtyOnly && !entry.dirty) continue;
    result.push_back(entry);
  }
  return result;
}

std::vector<std::string> ProjectFileManager::folders() const {
  std::set<std::string> unique;
  for (const auto& [key, entry] : entries_) {
    (void)key;
    unique.insert(parentFolder(entry.path));
  }
  return std::vector<std::string>(unique.begin(), unique.end());
}

std::vector<std::string> ProjectFileManager::kinds() const {
  std::set<std::string> unique;
  for (const auto& [key, entry] : entries_) {
    (void)key;
    unique.insert(entry.kind);
  }
  return std::vector<std::string>(unique.begin(), unique.end());
}

std::size_t ProjectFileManager::totalBytes() const {
  std::size_t total = 0;
  for (const auto& [key, entry] : entries_) {
    (void)key;
    total += entry.bytes;
  }
  return total;
}

std::vector<ProjectFileEntry> ProjectFileManager::dirty() const {
  std::vector<ProjectFileEntry> result;
  for (const auto& [key, entry] : entries_) {
    (void)key;
    if (entry.dirty) result.push_back(entry);
  }
  return result;
}

bool ProjectFileManager::markDirty(const std::string& path, bool dirty) {
  const auto found = entries_.find(path);
  if (found == entries_.end()) return false;
  found->second.dirty = dirty;
  return true;
}

bool ProjectFileManager::markSaved(const std::string& path) { return markDirty(path, false); }

SaveValue ProjectFileManager::serialize() const {
  SaveValue root = SaveValue::makeArray();
  for (const auto& [key, entry] : entries_) {
    (void)key;
    SaveValue item = SaveValue::makeObject();
    item["path"] = SaveValue::makeString(entry.path);
    item["kind"] = SaveValue::makeString(entry.kind);
    item["bytes"] = SaveValue::makeNumber(static_cast<double>(entry.bytes));
    item["modified"] = SaveValue::makeNumber(static_cast<double>(entry.modified));
    item["folder"] = SaveValue::makeBool(entry.folder);
    item["dirty"] = SaveValue::makeBool(entry.dirty);
    root.push(item);
  }
  return root;
}

bool ProjectFileManager::deserialize(const SaveValue& value) {
  if (!value.isArray()) return false;
  clear();
  for (const SaveValue& item : value.array) {
    ProjectFileEntry entry;
    entry.path = item["path"].asString();
    entry.kind = item["kind"].asString();
    entry.bytes = static_cast<std::size_t>(item["bytes"].asNumber(0.0));
    entry.modified = static_cast<std::uint64_t>(item["modified"].asNumber(0.0));
    entry.folder = item["folder"].asBool(false);
    entry.dirty = item["dirty"].asBool(false);
    (void)add(std::move(entry));
  }
  return true;
}

void ProjectFileManager::clear() { entries_.clear(); }

std::uint64_t ProjectVersionControl::now() const { return clock_ ? clock_() : 0; }

std::uint64_t ProjectVersionControl::commit(const std::string& message, const std::vector<std::string>& files,
                                            const std::string& author) {
  VersionCommit entry;
  entry.revision = revision_ + 1;
  entry.message = message.empty() ? "snapshot" : message;
  entry.author = author.empty() ? "editor" : author;
  entry.created = now();
  entry.files = files;
  std::sort(entry.files.begin(), entry.files.end());
  entry.parent = commits_.empty() ? std::string{} : std::to_string(commits_.back().revision);
  for (const std::string& file : files) entry.bytes += file.size();
  revision_ = entry.revision;
  checkoutRevision_ = revision_;
  commits_.push_back(std::move(entry));
  return revision_;
}

bool ProjectVersionControl::checkout(std::uint64_t revision) {
  if (revision > revision_) return false;
  checkoutRevision_ = revision;
  return true;
}

bool ProjectVersionControl::tag(const std::string& name, const std::string& message) {
  if (name.empty() || findTag(name) != nullptr || commits_.empty()) return false;
  VersionTag entry;
  entry.name = name;
  entry.revision = revision_;
  entry.message = message;
  entry.created = now();
  tags_.push_back(std::move(entry));
  return true;
}

bool ProjectVersionControl::removeTag(const std::string& name) {
  const auto before = tags_.size();
  tags_.erase(std::remove_if(tags_.begin(), tags_.end(), [&name](const VersionTag& entry) { return entry.name == name; }),
              tags_.end());
  return tags_.size() != before;
}

const VersionTag* ProjectVersionControl::findTag(const std::string& name) const {
  for (const VersionTag& entry : tags_) {
    if (entry.name == name) return &entry;
  }
  return nullptr;
}

std::vector<VersionTag> ProjectVersionControl::tags() const { return tags_; }

std::vector<VersionCommit> ProjectVersionControl::history(std::size_t limit) const {
  std::vector<VersionCommit> result(commits_.rbegin(), commits_.rend());
  if (limit > 0 && result.size() > limit) result.resize(limit);
  return result;
}

const VersionCommit* ProjectVersionControl::head() const { return commits_.empty() ? nullptr : &commits_.back(); }

std::vector<std::string> ProjectVersionControl::filesAt(std::uint64_t revision) const {
  for (const VersionCommit& entry : commits_) {
    if (entry.revision == revision) return entry.files;
  }
  return {};
}

std::vector<VersionDiffEntry> ProjectVersionControl::diff(std::uint64_t from, std::uint64_t to) const {
  const std::vector<std::string> left = filesAt(from);
  const std::vector<std::string> right = filesAt(to);
  const std::set<std::string> leftSet(left.begin(), left.end());
  const std::set<std::string> rightSet(right.begin(), right.end());
  std::vector<VersionDiffEntry> result;
  for (const std::string& file : leftSet) {
    if (rightSet.count(file) == 0) result.push_back(VersionDiffEntry{file, "removed", 0, 1});
  }
  for (const std::string& file : rightSet) {
    if (leftSet.count(file) == 0) result.push_back(VersionDiffEntry{file, "added", 1, 0});
  }
  return result;
}

bool ProjectVersionControl::revert(std::uint64_t revision) {
  if (commits_.empty() || revision > revision_) return false;
  const std::vector<std::string> files = filesAt(revision);
  if (revision == 0) return false;
  (void)commit("revert to " + std::to_string(revision), files);
  return true;
}

SaveValue ProjectVersionControl::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["revision"] = SaveValue::makeNumber(static_cast<double>(revision_));
  root["checkout"] = SaveValue::makeNumber(static_cast<double>(checkoutRevision_));
  SaveValue commits = SaveValue::makeArray();
  for (const VersionCommit& entry : commits_) {
    SaveValue item = SaveValue::makeObject();
    item["revision"] = SaveValue::makeNumber(static_cast<double>(entry.revision));
    item["message"] = SaveValue::makeString(entry.message);
    item["author"] = SaveValue::makeString(entry.author);
    item["created"] = SaveValue::makeNumber(static_cast<double>(entry.created));
    item["bytes"] = SaveValue::makeNumber(static_cast<double>(entry.bytes));
    item["parent"] = SaveValue::makeString(entry.parent);
    SaveValue files = SaveValue::makeArray();
    for (const std::string& file : entry.files) files.push(SaveValue::makeString(file));
    item["files"] = files;
    commits.push(item);
  }
  root["commits"] = commits;
  SaveValue tags = SaveValue::makeArray();
  for (const VersionTag& entry : tags_) {
    SaveValue item = SaveValue::makeObject();
    item["name"] = SaveValue::makeString(entry.name);
    item["revision"] = SaveValue::makeNumber(static_cast<double>(entry.revision));
    item["message"] = SaveValue::makeString(entry.message);
    item["created"] = SaveValue::makeNumber(static_cast<double>(entry.created));
    tags.push(item);
  }
  root["tags"] = tags;
  return root;
}

bool ProjectVersionControl::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  revision_ = static_cast<std::uint64_t>(value["revision"].asNumber(0.0));
  checkoutRevision_ = static_cast<std::uint64_t>(value["checkout"].asNumber(static_cast<double>(revision_)));
  for (const SaveValue& item : value["commits"].array) {
    VersionCommit entry;
    entry.revision = static_cast<std::uint64_t>(item["revision"].asNumber(0.0));
    entry.message = item["message"].asString();
    entry.author = item["author"].asString("editor");
    entry.created = static_cast<std::uint64_t>(item["created"].asNumber(0.0));
    entry.bytes = static_cast<std::size_t>(item["bytes"].asNumber(0.0));
    entry.parent = item["parent"].asString();
    for (const SaveValue& file : item["files"].array) entry.files.push_back(file.asString());
    commits_.push_back(std::move(entry));
  }
  for (const SaveValue& item : value["tags"].array) {
    VersionTag entry;
    entry.name = item["name"].asString();
    entry.revision = static_cast<std::uint64_t>(item["revision"].asNumber(0.0));
    entry.message = item["message"].asString();
    entry.created = static_cast<std::uint64_t>(item["created"].asNumber(0.0));
    tags_.push_back(std::move(entry));
  }
  return true;
}

void ProjectVersionControl::clear() {
  commits_.clear();
  tags_.clear();
  revision_ = 0;
  checkoutRevision_ = 0;
}

const std::string& BackupManager::capture(const std::string& path, std::size_t bytes, bool automatic) {
  if (path.empty()) {
    static const std::string empty;
    return empty;
  }
  BackupEntry entry;
  entry.id = "backup" + std::to_string(nextId_++);
  entry.path = path;
  entry.bytes = bytes;
  entry.created = lastCapture_ + 1;
  entry.automatic = automatic;
  entries_.push_back(std::move(entry));
  (void)prune();
  return entries_.back().id;
}

bool BackupManager::restore(const std::string& id) {
  for (const BackupEntry& entry : entries_) {
    if (entry.id != id) continue;
    restoredPath_ = entry.path;
    return true;
  }
  return false;
}

bool BackupManager::remove(const std::string& id) {
  const auto before = entries_.size();
  entries_.erase(std::remove_if(entries_.begin(), entries_.end(),
                                [&id](const BackupEntry& entry) { return entry.id == id; }),
                 entries_.end());
  return entries_.size() != before;
}

std::vector<BackupEntry> BackupManager::all() const { return entries_; }

std::vector<BackupEntry> BackupManager::forPath(const std::string& path) const {
  std::vector<BackupEntry> result;
  for (const BackupEntry& entry : entries_) {
    if (entry.path == path) result.push_back(entry);
  }
  return result;
}

const BackupEntry* BackupManager::latest(const std::string& path) const {
  const BackupEntry* result = nullptr;
  for (const BackupEntry& entry : entries_) {
    if (entry.path != path) continue;
    if (result == nullptr || entry.created > result->created) result = &entry;
  }
  return result;
}

std::size_t BackupManager::totalBytes() const {
  std::size_t total = 0;
  for (const BackupEntry& entry : entries_) total += entry.bytes;
  return total;
}

std::size_t BackupManager::prune() {
  std::size_t removed = 0;
  while (entries_.size() > settings_.maxEntries && !entries_.empty()) {
    entries_.erase(entries_.begin());
    removed += 1;
  }
  while (totalBytes() > settings_.maxBytes && entries_.size() > 1) {
    entries_.erase(entries_.begin());
    removed += 1;
  }
  return removed;
}

bool BackupManager::due(std::uint64_t now) const {
  if (!settings_.enabled) return false;
  if (lastCapture_ == 0) return true;
  const std::uint64_t interval = static_cast<std::uint64_t>(std::max(settings_.intervalSeconds, 1));
  return now >= lastCapture_ + interval;
}

SaveValue BackupManager::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["enabled"] = SaveValue::makeBool(settings_.enabled);
  root["interval"] = SaveValue::makeNumber(static_cast<double>(settings_.intervalSeconds));
  root["maxEntries"] = SaveValue::makeNumber(static_cast<double>(settings_.maxEntries));
  root["maxBytes"] = SaveValue::makeNumber(static_cast<double>(settings_.maxBytes));
  root["onSave"] = SaveValue::makeBool(settings_.onSave);
  root["nextId"] = SaveValue::makeNumber(static_cast<double>(nextId_));
  root["lastCapture"] = SaveValue::makeNumber(static_cast<double>(lastCapture_));
  SaveValue list = SaveValue::makeArray();
  for (const BackupEntry& entry : entries_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(entry.id);
    item["path"] = SaveValue::makeString(entry.path);
    item["bytes"] = SaveValue::makeNumber(static_cast<double>(entry.bytes));
    item["created"] = SaveValue::makeNumber(static_cast<double>(entry.created));
    item["automatic"] = SaveValue::makeBool(entry.automatic);
    list.push(item);
  }
  root["entries"] = list;
  return root;
}

bool BackupManager::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  settings_.enabled = value["enabled"].asBool(true);
  settings_.intervalSeconds = static_cast<int>(value["interval"].asNumber(300.0));
  settings_.maxEntries = static_cast<std::size_t>(value["maxEntries"].asNumber(50.0));
  settings_.maxBytes = static_cast<std::size_t>(value["maxBytes"].asNumber(512.0 * 1024.0 * 1024.0));
  settings_.onSave = value["onSave"].asBool(true);
  nextId_ = static_cast<std::uint64_t>(value["nextId"].asNumber(1.0));
  lastCapture_ = static_cast<std::uint64_t>(value["lastCapture"].asNumber(0.0));
  for (const SaveValue& item : value["entries"].array) {
    BackupEntry entry;
    entry.id = item["id"].asString();
    entry.path = item["path"].asString();
    entry.bytes = static_cast<std::size_t>(item["bytes"].asNumber(0.0));
    entry.created = static_cast<std::uint64_t>(item["created"].asNumber(0.0));
    entry.automatic = item["automatic"].asBool(true);
    entries_.push_back(std::move(entry));
  }
  return true;
}

void BackupManager::clear() {
  entries_.clear();
  nextId_ = 1;
  lastCapture_ = 0;
  restoredPath_.clear();
}

}
