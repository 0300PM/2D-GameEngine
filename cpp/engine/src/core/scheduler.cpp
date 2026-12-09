#include "b2d/core/scheduler.hpp"

#include <algorithm>
#include <exception>

namespace b2d {

TaskId Scheduler::schedule(std::function<void()> callback, TaskOptions options) {
  if (!callback) return nullTask;
  Task task;
  task.id = nextId_++;
  task.callback = std::move(callback);
  task.remaining = options.delay > 0.0 ? options.delay : 0.0;
  task.interval = options.interval > 0.0 ? options.interval : 0.0;
  task.repeatsLeft = task.interval > 0.0 ? (options.repeatCount < 0 ? -1 : options.repeatCount) : 0;
  task.tag = options.tag;
  task.onComplete = std::move(options.onComplete);
  task.onCancel = std::move(options.onCancel);
  task.state = options.paused ? TaskState::Paused : TaskState::Pending;
  task.sequence = ++sequence_;
  tasks_.push_back(std::move(task));
  return tasks_.back().id;
}

TaskId Scheduler::delay(double seconds, std::function<void()> callback) {
  TaskOptions options;
  options.delay = seconds;
  return schedule(std::move(callback), std::move(options));
}

TaskId Scheduler::interval(double seconds, std::function<void()> callback, int repeatCount) {
  TaskOptions options;
  options.interval = seconds;
  options.delay = seconds;
  options.repeatCount = repeatCount;
  return schedule(std::move(callback), std::move(options));
}

TaskId Scheduler::nextFrame(std::function<void()> callback) { return afterFrames(1u, std::move(callback)); }

TaskId Scheduler::afterFrames(std::uint32_t frames, std::function<void()> callback) {
  TaskOptions options;
  const TaskId id = schedule(std::move(callback), std::move(options));
  Task* task = find(id);
  if (task != nullptr) task->framesLeft = frames == 0u ? 1u : frames;
  return id;
}

bool Scheduler::cancel(TaskId id) {
  Task* task = find(id);
  if (task == nullptr || task->state == TaskState::Completed || task->state == TaskState::Cancelled) return false;
  task->state = TaskState::Cancelled;
  if (task->onCancel) task->onCancel();
  task->callback = nullptr;
  task->onComplete = nullptr;
  task->onCancel = nullptr;
  return true;
}

void Scheduler::cancelTag(std::uint32_t tag) {
  for (auto& task : tasks_) {
    if (task.tag != tag) continue;
    if (task.state == TaskState::Completed || task.state == TaskState::Cancelled) continue;
    task.state = TaskState::Cancelled;
    if (task.onCancel) task.onCancel();
    task.callback = nullptr;
  }
}

void Scheduler::cancelAll() {
  for (auto& task : tasks_) {
    if (task.state == TaskState::Completed || task.state == TaskState::Cancelled) continue;
    task.state = TaskState::Cancelled;
    if (task.onCancel) task.onCancel();
    task.callback = nullptr;
  }
  tasks_.clear();
}

bool Scheduler::pause(TaskId id) {
  Task* task = find(id);
  if (task == nullptr || task->state != TaskState::Pending) return false;
  task->state = TaskState::Paused;
  return true;
}

bool Scheduler::resume(TaskId id) {
  Task* task = find(id);
  if (task == nullptr || task->state != TaskState::Paused) return false;
  task->state = TaskState::Pending;
  return true;
}

void Scheduler::update(double deltaTime) {
  if (tasks_.empty()) return;
  const double delta = deltaTime > 0.0 ? deltaTime : 0.0;
  for (auto& task : tasks_) {
    if (task.state != TaskState::Pending) continue;
    if (task.framesLeft > 0u) {
      --task.framesLeft;
      if (task.framesLeft == 0u) run(task);
      continue;
    }
    if (task.remaining > 0.0) {
      task.remaining -= delta;
      if (task.remaining > 0.0) continue;
    }
    run(task);
  }
  tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(),
                              [](const Task& task) {
                                return task.state == TaskState::Completed || task.state == TaskState::Cancelled;
                              }),
               tasks_.end());
}

std::size_t Scheduler::pendingCount() const noexcept {
  std::size_t total = 0;
  for (const auto& task : tasks_) {
    if (task.state == TaskState::Pending) ++total;
  }
  return total;
}

TaskState Scheduler::state(TaskId id) const {
  const Task* task = find(id);
  return task == nullptr ? TaskState::Cancelled : task->state;
}

double Scheduler::remaining(TaskId id) const {
  const Task* task = find(id);
  return task == nullptr ? 0.0 : task->remaining;
}

void Scheduler::clear() {
  tasks_.clear();
  nextId_ = 1;
  sequence_ = 0;
  executed_ = 0;
}

Scheduler::Task* Scheduler::find(TaskId id) noexcept {
  for (auto& task : tasks_) {
    if (task.id == id) return &task;
  }
  return nullptr;
}

const Scheduler::Task* Scheduler::find(TaskId id) const noexcept {
  for (const auto& task : tasks_) {
    if (task.id == id) return &task;
  }
  return nullptr;
}

void Scheduler::run(Task& task) {
  auto callback = task.callback;
  ++executed_;
  if (task.repeatsLeft > 0) {
    --task.repeatsLeft;
    task.remaining = task.interval;
    if (task.repeatsLeft == 0) {
      task.state = TaskState::Completed;
      task.callback = nullptr;
    }
  } else if (task.repeatsLeft == 0 && task.interval > 0.0) {
    task.state = TaskState::Completed;
    task.callback = nullptr;
  } else if (task.interval > 0.0) {
    task.remaining = task.interval;
  } else {
    task.state = TaskState::Completed;
    task.callback = nullptr;
  }
  try {
    if (callback) callback();
  } catch (const std::exception& error) {
    if (errorHandler_) errorHandler_(task.id, error.what());
  } catch (...) {
    if (errorHandler_) errorHandler_(task.id, "unknown error");
  }
  if (task.state == TaskState::Completed && task.onComplete) {
    auto completion = task.onComplete;
    task.onComplete = nullptr;
    completion();
  }
}

Timer::Timer(Scheduler& scheduler, std::uint32_t tag) noexcept : scheduler_(scheduler), tag_(tag) {}

TaskId Timer::after(double seconds, std::function<void()> callback) {
  TaskOptions options;
  options.delay = seconds;
  options.tag = tag_;
  const TaskId id = scheduler_.schedule(std::move(callback), std::move(options));
  active_.push_back(id);
  return id;
}

TaskId Timer::every(double seconds, std::function<void()> callback, int repeatCount) {
  TaskOptions options;
  options.interval = seconds;
  options.delay = seconds;
  options.repeatCount = repeatCount;
  options.tag = tag_;
  const TaskId id = scheduler_.schedule(std::move(callback), std::move(options));
  active_.push_back(id);
  return id;
}

TaskId Timer::once(std::function<void()> callback) { return after(0.0, std::move(callback)); }

TaskId Timer::frames(std::uint32_t count, std::function<void()> callback) {
  const TaskId id = scheduler_.afterFrames(count, std::move(callback));
  active_.push_back(id);
  return id;
}

void Timer::cancel(TaskId id) { (void)scheduler_.cancel(id); }

void Timer::clear() {
  for (const TaskId id : active_) (void)scheduler_.cancel(id);
  active_.clear();
}

}
