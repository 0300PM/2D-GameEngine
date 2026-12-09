#include "b2d/core/log.hpp"

#include <algorithm>
#include <cstdio>
#include <sstream>

namespace b2d {

void ConsoleSink::write(const LogEntry& entry) {
  const char* prefix = colored_ ? "" : "";
  if (colored_) {
    switch (entry.level) {
      case LogLevel::Trace: prefix = "\x1b[90m"; break;
      case LogLevel::Debug: prefix = "\x1b[36m"; break;
      case LogLevel::Info: prefix = "\x1b[32m"; break;
      case LogLevel::Warn: prefix = "\x1b[33m"; break;
      case LogLevel::Error: prefix = "\x1b[31m"; break;
      default: prefix = ""; break;
    }
  }
  const char* suffix = colored_ ? "\x1b[0m" : "";
  if (entry.scope.empty()) {
    std::printf("%s[%s]%s %s\n", prefix, logLevelName(entry.level), suffix, entry.message.c_str());
  } else {
    std::printf("%s[%s][%s]%s %s\n", prefix, logLevelName(entry.level), entry.scope.c_str(), suffix, entry.message.c_str());
  }
  std::fflush(stdout);
}

void MemorySink::write(const LogEntry& entry) {
  if (entries_.size() < capacity_) {
    entries_.push_back(entry);
    next_ = entries_.size() % capacity_;
    return;
  }
  entries_[next_] = entry;
  next_ = (next_ + 1) % capacity_;
}

std::vector<LogEntry> MemorySink::filter(LogLevel minimum) const {
  std::vector<LogEntry> out;
  out.reserve(entries_.size());
  for (const auto& entry : entries_) {
    if (levelAtLeast(entry.level, minimum)) out.push_back(entry);
  }
  std::sort(out.begin(), out.end(), [](const LogEntry& left, const LogEntry& right) { return left.sequence < right.sequence; });
  return out;
}

std::vector<LogEntry> MemorySink::search(const std::string& needle) const {
  std::vector<LogEntry> out;
  if (needle.empty()) return out;
  for (const auto& entry : entries_) {
    if (entry.message.find(needle) != std::string::npos) out.push_back(entry);
  }
  std::sort(out.begin(), out.end(), [](const LogEntry& left, const LogEntry& right) { return left.sequence < right.sequence; });
  return out;
}

std::size_t MemorySink::count(LogLevel level) const noexcept {
  std::size_t total = 0;
  for (const auto& entry : entries_) {
    if (entry.level == level) ++total;
  }
  return total;
}

void MemorySink::setCapacity(std::size_t capacity) {
  capacity_ = capacity < 16u ? 16u : capacity;
  if (entries_.size() <= capacity_) return;
  std::vector<LogEntry> kept;
  kept.reserve(capacity_);
  const std::size_t excess = entries_.size() - capacity_;
  for (std::size_t index = excess; index < entries_.size(); ++index) kept.push_back(entries_[index]);
  entries_ = std::move(kept);
  next_ = 0;
}

Logger::Logger(std::string scope, LogLevel level) : scope_(std::move(scope)), level_(level) {}

void Logger::addSink(LogSink* sink) {
  if (sink == nullptr) return;
  if (std::find(sinks_.begin(), sinks_.end(), sink) != sinks_.end()) return;
  sinks_.push_back(sink);
}

void Logger::removeSink(LogSink* sink) {
  const auto iterator = std::find(sinks_.begin(), sinks_.end(), sink);
  if (iterator != sinks_.end()) sinks_.erase(iterator);
}

void Logger::clearSinks() { sinks_.clear(); }

void Logger::trace(const std::string& message) { log(LogLevel::Trace, message); }
void Logger::debug(const std::string& message) { log(LogLevel::Debug, message); }
void Logger::info(const std::string& message) { log(LogLevel::Info, message); }
void Logger::warn(const std::string& message) { log(LogLevel::Warn, message); }
void Logger::error(const std::string& message) { log(LogLevel::Error, message); }

void Logger::log(LogLevel level, const std::string& message) {
  if (!enabled(level)) return;
  dispatch(level, message);
}

void Logger::dispatch(LogLevel level, const std::string& message) {
  LogEntry entry;
  entry.level = level;
  entry.message = message;
  entry.scope = scope_;
  entry.timestamp = clock_ ? clock_() : 0.0;
  entry.frame = frameProvider_ ? frameProvider_() : 0u;
  entry.sequence = ++sequence_;
  for (LogSink* sink : sinks_) {
    if (sink == nullptr) continue;
    sink->write(entry);
  }
}

std::string Logger::toText(double value) {
  std::ostringstream stream;
  stream.precision(6);
  stream << value;
  return stream.str();
}

std::string Logger::toText(int value) { return std::to_string(value); }
std::string Logger::toText(long value) { return std::to_string(value); }
std::string Logger::toText(unsigned value) { return std::to_string(value); }
std::string Logger::toText(unsigned long long value) { return std::to_string(value); }

Logger& globalLogger() {
  static Logger logger("b2d", LogLevel::Info);
  return logger;
}

}
