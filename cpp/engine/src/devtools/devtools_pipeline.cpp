#include "b2d/devtools/devtools.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>

namespace b2d {

namespace {

double elapsedMilliseconds(std::chrono::steady_clock::time_point start) {
  const auto end = std::chrono::steady_clock::now();
  return std::chrono::duration<double, std::milli>(end - start).count();
}

}

bool TestRunner::add(const std::string& suite, const std::string& name, TestBody body) {
  if (name.empty() || !body) return false;
  for (const Entry& entry : tests_) {
    if (entry.name == name) return false;
  }
  tests_.push_back(Entry{suite.empty() ? "default" : suite, name, std::move(body)});
  return true;
}

bool TestRunner::remove(const std::string& name) {
  const auto before = tests_.size();
  tests_.erase(std::remove_if(tests_.begin(), tests_.end(), [&name](const Entry& entry) { return entry.name == name; }),
               tests_.end());
  return tests_.size() != before;
}

std::vector<std::string> TestRunner::tests() const {
  std::vector<std::string> result;
  result.reserve(tests_.size());
  for (const Entry& entry : tests_) result.push_back(entry.name);
  return result;
}

TestRunSummary TestRunner::run(const std::string& filter) {
  TestRunSummary summary;
  const auto start = std::chrono::steady_clock::now();
  for (const Entry& entry : tests_) {
    if (!filter.empty() && entry.name.find(filter) == std::string::npos && entry.suite.find(filter) == std::string::npos) {
      continue;
    }
    TestCaseResult result;
    result.name = entry.name;
    result.suite = entry.suite;
    const auto caseStart = std::chrono::steady_clock::now();
    try {
      entry.body();
      result.passed = true;
    } catch (const std::exception& error) {
      result.passed = false;
      result.message = error.what();
    } catch (...) {
      result.passed = false;
      result.message = "unknown exception";
    }
    result.durationMs = elapsedMilliseconds(caseStart);
    summary.total += 1;
    if (result.passed) {
      summary.passed += 1;
    } else {
      summary.failed += 1;
      if (failureHook_) failureHook_(entry.name + ": " + result.message);
    }
    summary.cases.push_back(std::move(result));
  }
  summary.durationMs = elapsedMilliseconds(start);
  return summary;
}

TestRunSummary TestRunner::runSuite(const std::string& suite) { return run(suite); }

void TestRunner::clear() { tests_.clear(); }

void IntegrationSuite::step(std::string name, std::function<bool()> action) {
  if (!action) return;
  steps_.push_back(IntegrationStep{std::move(name), std::move(action)});
}

TestRunSummary IntegrationSuite::run() {
  TestRunSummary summary;
  const auto start = std::chrono::steady_clock::now();
  for (const IntegrationStep& entry : steps_) {
    TestCaseResult result;
    result.name = entry.name;
    result.suite = name_;
    const auto caseStart = std::chrono::steady_clock::now();
    try {
      result.passed = entry.action();
      if (!result.passed) result.message = "step returned false";
    } catch (const std::exception& error) {
      result.passed = false;
      result.message = error.what();
    } catch (...) {
      result.passed = false;
      result.message = "unknown exception";
    }
    result.durationMs = elapsedMilliseconds(caseStart);
    summary.total += 1;
    if (result.passed) {
      summary.passed += 1;
    } else {
      summary.failed += 1;
    }
    summary.cases.push_back(std::move(result));
  }
  summary.durationMs = elapsedMilliseconds(start);
  return summary;
}

BenchmarkSample BenchmarkSystem::measure(const std::string& name, std::size_t iterations, const std::function<void()>& body) {
  return measure(name, iterations, 0, body);
}

BenchmarkSample BenchmarkSystem::measure(const std::string& name, std::size_t iterations, std::size_t warmup,
                                         const std::function<void()>& body) {
  BenchmarkSample sample;
  sample.name = name;
  sample.iterations = iterations;
  if (!body || iterations == 0) {
    for (BenchmarkSample& existing : samples_) {
      if (existing.name == name) existing = sample;
    }
    return sample;
  }
  for (std::size_t index = 0; index < warmup; ++index) body();
  double minimum = 0.0;
  double maximum = 0.0;
  const auto start = std::chrono::steady_clock::now();
  for (std::size_t index = 0; index < iterations; ++index) {
    const auto iterationStart = std::chrono::steady_clock::now();
    body();
    const double iterationMs = elapsedMilliseconds(iterationStart);
    if (index == 0 || iterationMs < minimum) minimum = iterationMs;
    if (index == 0 || iterationMs > maximum) maximum = iterationMs;
  }
  sample.totalMs = elapsedMilliseconds(start);
  sample.averageMs = sample.totalMs / static_cast<double>(iterations);
  sample.minMs = minimum;
  sample.maxMs = maximum;
  sample.opsPerSecond = sample.averageMs > 0.0 ? 1000.0 / sample.averageMs : 0.0;
  bool replaced = false;
  for (BenchmarkSample& existing : samples_) {
    if (existing.name != name) continue;
    existing = sample;
    replaced = true;
  }
  if (!replaced) samples_.push_back(sample);
  return sample;
}

const BenchmarkSample* BenchmarkSystem::find(const std::string& name) const {
  for (const BenchmarkSample& sample : samples_) {
    if (sample.name == name) return &sample;
  }
  return nullptr;
}

std::vector<BenchmarkSample> BenchmarkSystem::all() const { return samples_; }

std::string BenchmarkSystem::report() const {
  std::ostringstream out;
  out << "| Benchmark | Iterations | Total ms | Avg ms | Min ms | Max ms | Ops/s |\n";
  out << "|---|---|---|---|---|---|---|\n";
  out << std::fixed << std::setprecision(4);
  for (const BenchmarkSample& sample : samples_) {
    out << "| " << sample.name << " | " << sample.iterations << " | " << sample.totalMs << " | "
        << sample.averageMs << " | " << sample.minMs << " | " << sample.maxMs << " | " << sample.opsPerSecond
        << " |\n";
  }
  return out.str();
}

const std::string& CrashReporter::capture(CrashReport report) {
  if (report.id.empty()) report.id = "crash" + std::to_string(nextId_++);
  if (report.created == 0) report.created = clock_ ? clock_() : 0;
  reports_.push_back(std::move(report));
  prune();
  if (sink_) sink_(reports_.back());
  return reports_.back().id;
}

void CrashReporter::prune() {
  while (reports_.size() > capacity_ && !reports_.empty()) reports_.erase(reports_.begin());
}

const CrashReport* CrashReporter::find(const std::string& id) const {
  for (const CrashReport& report : reports_) {
    if (report.id == id) return &report;
  }
  return nullptr;
}

std::vector<CrashReport> CrashReporter::all() const { return reports_; }

bool CrashReporter::markHandled(const std::string& id) {
  for (CrashReport& report : reports_) {
    if (report.id != id) continue;
    report.handled = true;
    return true;
  }
  return false;
}

bool CrashReporter::remove(const std::string& id) {
  const auto before = reports_.size();
  reports_.erase(std::remove_if(reports_.begin(), reports_.end(),
                                [&id](const CrashReport& report) { return report.id == id; }),
                 reports_.end());
  return reports_.size() != before;
}

std::string CrashReporter::exportMarkdown(const std::string& id) const {
  const CrashReport* report = find(id);
  if (report == nullptr) return {};
  std::ostringstream out;
  out << "# Crash " << report->id << "\n\n";
  out << "**Summary:** " << report->summary << "\n\n";
  if (!report->description.empty()) out << report->description << "\n\n";
  out << "- Severity: " << static_cast<int>(report->severity) << "\n";
  out << "- Created: " << report->created << "\n";
  out << "- Build: " << report->buildVersion << "\n";
  out << "- Platform: " << report->platform << "\n";
  out << "- Handled: " << (report->handled ? "yes" : "no") << "\n\n";
  if (!report->stack.empty()) {
    out << "## Stack\n\n```\n";
    for (const CrashFrame& frame : report->stack) {
      out << frame.function << " (" << frame.module << ") +0x" << std::hex << frame.address << std::dec;
      if (frame.line > 0) out << ":" << frame.line;
      out << "\n";
    }
    out << "```\n\n";
  }
  if (!report->context.empty()) {
    out << "## Context\n\n";
    for (const auto& [key, value] : report->context) out << "- " << key << ": " << value << "\n";
  }
  return out.str();
}

SaveValue CrashReporter::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["nextId"] = SaveValue::makeNumber(static_cast<double>(nextId_));
  root["capacity"] = SaveValue::makeNumber(static_cast<double>(capacity_));
  SaveValue list = SaveValue::makeArray();
  for (const CrashReport& report : reports_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(report.id);
    item["summary"] = SaveValue::makeString(report.summary);
    item["description"] = SaveValue::makeString(report.description);
    item["severity"] = SaveValue::makeNumber(static_cast<double>(report.severity));
    item["created"] = SaveValue::makeNumber(static_cast<double>(report.created));
    item["buildVersion"] = SaveValue::makeString(report.buildVersion);
    item["platform"] = SaveValue::makeString(report.platform);
    item["minidump"] = SaveValue::makeString(report.minidumpPath);
    item["handled"] = SaveValue::makeBool(report.handled);
    SaveValue stack = SaveValue::makeArray();
    for (const CrashFrame& frame : report.stack) {
      SaveValue entry = SaveValue::makeObject();
      entry["function"] = SaveValue::makeString(frame.function);
      entry["module"] = SaveValue::makeString(frame.module);
      entry["address"] = SaveValue::makeNumber(static_cast<double>(frame.address));
      entry["line"] = SaveValue::makeNumber(static_cast<double>(frame.line));
      stack.push(entry);
    }
    item["stack"] = stack;
    SaveValue context = SaveValue::makeObject();
    for (const auto& [key, value] : report.context) context[key] = SaveValue::makeString(value);
    item["context"] = context;
    list.push(item);
  }
  root["reports"] = list;
  return root;
}

bool CrashReporter::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  nextId_ = static_cast<std::uint64_t>(value["nextId"].asNumber(1.0));
  capacity_ = static_cast<std::size_t>(value["capacity"].asNumber(static_cast<double>(capacity_)));
  for (const SaveValue& item : value["reports"].array) {
    CrashReport report;
    report.id = item["id"].asString();
    report.summary = item["summary"].asString();
    report.description = item["description"].asString();
    report.severity = static_cast<CrashSeverity>(static_cast<int>(item["severity"].asNumber(2.0)));
    report.created = static_cast<std::uint64_t>(item["created"].asNumber(0.0));
    report.buildVersion = item["buildVersion"].asString();
    report.platform = item["platform"].asString();
    report.minidumpPath = item["minidump"].asString();
    report.handled = item["handled"].asBool(false);
    for (const SaveValue& frameValue : item["stack"].array) {
      CrashFrame frame;
      frame.function = frameValue["function"].asString();
      frame.module = frameValue["module"].asString();
      frame.address = static_cast<std::uint64_t>(frameValue["address"].asNumber(0.0));
      frame.line = static_cast<int>(frameValue["line"].asNumber(0.0));
      report.stack.push_back(std::move(frame));
    }
    for (const auto& [key, entry] : item["context"].object) report.context[key] = entry.asString();
    reports_.push_back(std::move(report));
  }
  return true;
}

void CrashReporter::clear() { reports_.clear(); }

bool HotReloader::watch(const std::string& plugin, const std::string& path) {
  if (plugin.empty() || path.empty()) return false;
  watched_[plugin] = path;
  return true;
}

bool HotReloader::unwatch(const std::string& plugin) { return watched_.erase(plugin) > 0; }

std::vector<std::string> HotReloader::watched() const {
  std::vector<std::string> result;
  result.reserve(watched_.size());
  for (const auto& [key, path] : watched_) {
    (void)path;
    result.push_back(key);
  }
  return result;
}

bool HotReloader::change(const std::string& plugin, const std::string& path, bool compileOk) {
  if (!settings_.enabled) return false;
  const auto found = watched_.find(plugin);
  if (found == watched_.end()) return false;
  if (!path.empty()) found->second = path;
  HotReloadEvent event;
  event.plugin = plugin;
  event.path = found->second;
  event.stage = compileOk ? "reloaded" : "failed";
  event.success = compileOk;
  event.message = compileOk ? (settings_.preserveState ? "state preserved" : "state reset") : "compilation failed";
  event.sequence = ++sequence_;
  events_.push_back(std::move(event));
  return compileOk;
}

std::vector<HotReloadEvent> HotReloader::events(std::size_t limit) const {
  std::vector<HotReloadEvent> result(events_.rbegin(), events_.rend());
  if (limit > 0 && result.size() > limit) result.resize(limit);
  return result;
}

const HotReloadEvent* HotReloader::last() const { return events_.empty() ? nullptr : &events_.back(); }

SaveValue HotReloader::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["enabled"] = SaveValue::makeBool(settings_.enabled);
  root["recompile"] = SaveValue::makeBool(settings_.recompileOnChange);
  root["preserveState"] = SaveValue::makeBool(settings_.preserveState);
  root["debounce"] = SaveValue::makeNumber(static_cast<double>(settings_.debounceMs));
  SaveValue watched = SaveValue::makeObject();
  for (const auto& [plugin, path] : watched_) watched[plugin] = SaveValue::makeString(path);
  root["watched"] = watched;
  SaveValue events = SaveValue::makeArray();
  for (const HotReloadEvent& event : events_) {
    SaveValue item = SaveValue::makeObject();
    item["plugin"] = SaveValue::makeString(event.plugin);
    item["path"] = SaveValue::makeString(event.path);
    item["stage"] = SaveValue::makeString(event.stage);
    item["success"] = SaveValue::makeBool(event.success);
    item["message"] = SaveValue::makeString(event.message);
    item["sequence"] = SaveValue::makeNumber(static_cast<double>(event.sequence));
    events.push(item);
  }
  root["events"] = events;
  return root;
}

bool HotReloader::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  settings_.enabled = value["enabled"].asBool(true);
  settings_.recompileOnChange = value["recompile"].asBool(true);
  settings_.preserveState = value["preserveState"].asBool(true);
  settings_.debounceMs = static_cast<int>(value["debounce"].asNumber(250.0));
  for (const auto& [plugin, path] : value["watched"].object) watched_[plugin] = path.asString();
  for (const SaveValue& item : value["events"].array) {
    HotReloadEvent event;
    event.plugin = item["plugin"].asString();
    event.path = item["path"].asString();
    event.stage = item["stage"].asString();
    event.success = item["success"].asBool(false);
    event.message = item["message"].asString();
    event.sequence = static_cast<std::uint64_t>(item["sequence"].asNumber(0.0));
    sequence_ = std::max(sequence_, event.sequence);
    events_.push_back(std::move(event));
  }
  return true;
}

void HotReloader::clear() {
  watched_.clear();
  events_.clear();
  sequence_ = 0;
}

}
