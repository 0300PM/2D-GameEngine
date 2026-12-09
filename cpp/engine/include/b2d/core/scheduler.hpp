#pragma once

#include "b2d/ecs/component.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace b2d {

using TaskId = std::uint32_t;
inline constexpr TaskId nullTask = 0u;

enum class TaskState : std::uint8_t { Pending = 0, Running = 1, Paused = 2, Completed = 3, Cancelled = 4 };

struct TaskOptions {
  double delay = 0.0;
  double interval = 0.0;
  int repeatCount = -1;
  bool paused = false;
  std::uint32_t tag = 0u;
  std::function<void()> onComplete;
  std::function<void()> onCancel;
};

class Scheduler {
 public:
  Scheduler() = default;
  Scheduler(const Scheduler&) = delete;
  Scheduler& operator=(const Scheduler&) = delete;

  [[nodiscard]] TaskId schedule(std::function<void()> callback, TaskOptions options = {});
  [[nodiscard]] TaskId delay(double seconds, std::function<void()> callback);
  [[nodiscard]] TaskId interval(double seconds, std::function<void()> callback, int repeatCount = -1);
  [[nodiscard]] TaskId nextFrame(std::function<void()> callback);
  [[nodiscard]] TaskId afterFrames(std::uint32_t frames, std::function<void()> callback);

  [[nodiscard]] bool cancel(TaskId id);
  void cancelTag(std::uint32_t tag);
  void cancelAll();

  [[nodiscard]] bool pause(TaskId id);
  [[nodiscard]] bool resume(TaskId id);

  void update(double deltaTime);

  [[nodiscard]] std::size_t pendingCount() const noexcept;
  [[nodiscard]] std::size_t taskCount() const noexcept { return tasks_.size(); }
  [[nodiscard]] std::uint64_t executedCount() const noexcept { return executed_; }
  [[nodiscard]] TaskState state(TaskId id) const;
  [[nodiscard]] double remaining(TaskId id) const;

  void clear();
  [[nodiscard]] bool empty() const noexcept { return tasks_.empty(); }

  void setErrorHandler(std::function<void(TaskId, const std::string&)> handler) { errorHandler_ = std::move(handler); }

 private:
  struct Task {
    TaskId id = nullTask;
    std::function<void()> callback;
    double remaining = 0.0;
    double interval = 0.0;
    int repeatsLeft = -1;
    std::uint32_t framesLeft = 0;
    std::uint32_t tag = 0;
    TaskState state = TaskState::Pending;
    std::function<void()> onComplete;
    std::function<void()> onCancel;
    std::uint64_t sequence = 0;
  };

  [[nodiscard]] Task* find(TaskId id) noexcept;
  [[nodiscard]] const Task* find(TaskId id) const noexcept;
  void run(Task& task);

  std::vector<Task> tasks_;
  TaskId nextId_ = 1;
  std::uint64_t sequence_ = 0;
  std::uint64_t executed_ = 0;
  std::function<void(TaskId, const std::string&)> errorHandler_;
};

class Timer {
 public:
  Timer(Scheduler& scheduler, std::uint32_t tag = 0u) noexcept;

  [[nodiscard]] TaskId after(double seconds, std::function<void()> callback);
  [[nodiscard]] TaskId every(double seconds, std::function<void()> callback, int repeatCount = -1);
  [[nodiscard]] TaskId once(std::function<void()> callback);
  [[nodiscard]] TaskId frames(std::uint32_t count, std::function<void()> callback);
  void cancel(TaskId id);
  void clear();

  [[nodiscard]] std::uint32_t tag() const noexcept { return tag_; }
  [[nodiscard]] std::size_t activeCount() const noexcept { return active_.size(); }

 private:
  Scheduler& scheduler_;
  std::uint32_t tag_;
  std::vector<TaskId> active_;
};

}
