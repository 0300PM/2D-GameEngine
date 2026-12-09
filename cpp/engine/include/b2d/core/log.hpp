#pragma once

#include "b2d/math/scalar.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace b2d {

enum class LogLevel : std::uint8_t { Trace = 0, Debug = 1, Info = 2, Warn = 3, Error = 4, Off = 5 };

[[nodiscard]] constexpr const char* logLevelName(LogLevel level) noexcept {
  switch (level) {
    case LogLevel::Trace: return "trace";
    case LogLevel::Debug: return "debug";
    case LogLevel::Info: return "info";
    case LogLevel::Warn: return "warn";
    case LogLevel::Error: return "error";
    default: return "off";
  }
}

[[nodiscard]] constexpr LogLevel parseLogLevel(const std::string& text) noexcept {
  if (text == "trace") return LogLevel::Trace;
  if (text == "debug") return LogLevel::Debug;
  if (text == "info") return LogLevel::Info;
  if (text == "warn") return LogLevel::Warn;
  if (text == "error") return LogLevel::Error;
  return LogLevel::Off;
}

[[nodiscard]] constexpr bool levelAtLeast(LogLevel level, LogLevel threshold) noexcept {
  return static_cast<std::uint8_t>(level) >= static_cast<std::uint8_t>(threshold);
}

struct LogEntry {
  LogLevel level = LogLevel::Info;
  std::string message;
  std::string scope;
  double timestamp = 0.0;
  std::uint32_t frame = 0;
  std::uint32_t sequence = 0;
};

class LogSink {
 public:
  virtual ~LogSink() = default;
  virtual void write(const LogEntry& entry) = 0;
};

class ConsoleSink final : public LogSink {
 public:
  explicit ConsoleSink(bool colored = true) noexcept : colored_(colored) {}
  void write(const LogEntry& entry) override;
  void setColored(bool colored) noexcept { colored_ = colored; }

 private:
  bool colored_;
};

class MemorySink final : public LogSink {
 public:
  explicit MemorySink(std::size_t capacity = 512) : capacity_(capacity < 16u ? 16u : capacity) { entries_.reserve(capacity_); }

  void write(const LogEntry& entry) override;

  [[nodiscard]] const std::vector<LogEntry>& entries() const noexcept { return entries_; }
  [[nodiscard]] std::vector<LogEntry> filter(LogLevel minimum) const;
  [[nodiscard]] std::vector<LogEntry> search(const std::string& needle) const;
  [[nodiscard]] std::size_t count(LogLevel level) const noexcept;
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  void clear() noexcept { entries_.clear(); next_ = 0; }
  void setCapacity(std::size_t capacity);

 private:
  std::vector<LogEntry> entries_;
  std::size_t capacity_;
  std::size_t next_ = 0;
};

class Logger {
 public:
  explicit Logger(std::string scope = "engine", LogLevel level = LogLevel::Info);

  void setLevel(LogLevel level) noexcept { level_ = level; }
  [[nodiscard]] LogLevel level() const noexcept { return level_; }
  [[nodiscard]] bool enabled(LogLevel level) const noexcept { return levelAtLeast(level, level_); }

  void setScope(std::string scope) { scope_ = std::move(scope); }
  [[nodiscard]] const std::string& scope() const noexcept { return scope_; }

  void addSink(LogSink* sink);
  void removeSink(LogSink* sink);
  void clearSinks();

  void trace(const std::string& message);
  void debug(const std::string& message);
  void info(const std::string& message);
  void warn(const std::string& message);
  void error(const std::string& message);
  void log(LogLevel level, const std::string& message);

  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }
  void setFrameProvider(std::function<std::uint32_t()> provider) { frameProvider_ = std::move(provider); }

  [[nodiscard]] std::uint32_t messageCount() const noexcept { return sequence_; }

  template <typename... Args>
  void formatted(LogLevel level, const std::string& message, Args&&... args) {
    if (!enabled(level)) return;
    std::string buffer = message;
    std::size_t index = 0;
    const auto append = [&buffer, &index](const std::string& value) {
      const std::string token = "{" + std::to_string(index) + "}";
      const auto position = buffer.find(token);
      if (position == std::string::npos) {
        buffer += " ";
        buffer += value;
      } else {
        buffer.replace(position, token.size(), value);
      }
      ++index;
    };
    (append(toText(args)), ...);
    log(level, buffer);
  }

 private:
  [[nodiscard]] static std::string toText(const std::string& value) { return value; }
  [[nodiscard]] static std::string toText(const char* value) { return value == nullptr ? std::string{} : std::string{value}; }
  [[nodiscard]] static std::string toText(double value);
  [[nodiscard]] static std::string toText(float value) { return toText(static_cast<double>(value)); }
  [[nodiscard]] static std::string toText(int value);
  [[nodiscard]] static std::string toText(long value);
  [[nodiscard]] static std::string toText(unsigned value);
  [[nodiscard]] static std::string toText(unsigned long long value);
  [[nodiscard]] static std::string toText(bool value) { return value ? "true" : "false"; }

  void dispatch(LogLevel level, const std::string& message);

  std::vector<LogSink*> sinks_;
  std::string scope_;
  LogLevel level_;
  std::uint32_t sequence_ = 0;
  std::function<double()> clock_;
  std::function<std::uint32_t()> frameProvider_;
};

Logger& globalLogger();

}
