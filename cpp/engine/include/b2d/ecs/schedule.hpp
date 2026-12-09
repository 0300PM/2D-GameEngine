#pragma once

#include "b2d/ecs/entity.hpp"

#include <cstdint>
#include <vector>

namespace b2d {

class World;
class Component;

enum class SystemPhase : std::uint8_t { Input = 0, Behavior = 1, Physics = 2, Animation = 3, Render = 4, Count = 5 };

[[nodiscard]] constexpr std::uint32_t phaseRank(SystemPhase phase) noexcept { return static_cast<std::uint32_t>(phase); }
[[nodiscard]] const char* phaseName(SystemPhase phase) noexcept;

struct ScheduleEntry {
  EntityId owner = nullEntity;
  Component* component = nullptr;
  SystemPhase phase = SystemPhase::Behavior;
  int order = 0;
  std::uint32_t sequence = 0;
};

class Schedule {
 public:
  void rebuild(World& world);
  void markDirty() noexcept { dirty_ = true; }
  [[nodiscard]] bool dirty() const noexcept { return dirty_; }
  [[nodiscard]] std::uint32_t revision() const noexcept { return revision_; }
  [[nodiscard]] const std::vector<ScheduleEntry>& entries() noexcept { return entries_; }
  [[nodiscard]] std::vector<Component*> phaseComponents(SystemPhase phase);
  void clear() noexcept;

  [[nodiscard]] static bool before(const ScheduleEntry& left, const ScheduleEntry& right) noexcept {
    const std::uint32_t leftRank = phaseRank(left.phase);
    const std::uint32_t rightRank = phaseRank(right.phase);
    if (leftRank != rightRank) return leftRank < rightRank;
    if (left.order != right.order) return left.order < right.order;
    return left.sequence < right.sequence;
  }

 private:
  std::vector<ScheduleEntry> entries_;
  std::vector<std::uint32_t> phaseRanges_{};
  bool dirty_ = true;
  std::uint32_t revision_ = 0;
};

}
