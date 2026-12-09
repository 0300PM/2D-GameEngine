#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/core/game_save.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

using GameplayId = std::uint64_t;
inline constexpr GameplayId nullGameplayId = 0u;

enum class DamageType : std::uint8_t {
  Physical = 0,
  Fire = 1,
  Ice = 2,
  Lightning = 3,
  Poison = 4,
  Holy = 5,
  Shadow = 6,
  True = 7,
  Count = 8
};

enum class StatKind : std::uint8_t {
  MaxHealth = 0,
  MaxMana = 1,
  Attack = 2,
  Defense = 3,
  Speed = 4,
  CriticalChance = 5,
  CriticalMultiplier = 6,
  Luck = 7,
  Count = 8
};

struct DamageInfo {
  Scalar amount = Scalar{0};
  DamageType type = DamageType::Physical;
  Scalar criticalChance = Scalar{0};
  Scalar criticalMultiplier = Scalar{2};
  bool ignoreDefense = false;
  bool ignoreInvulnerability = false;
  std::string source;
  std::string cause;
};

struct DamageResult {
  Scalar raw = Scalar{0};
  Scalar mitigated = Scalar{0};
  Scalar applied = Scalar{0};
  Scalar absorbed = Scalar{0};
  bool critical = false;
  bool killed = false;
  bool blocked = false;
  DamageType type = DamageType::Physical;
};

struct ResistanceTable {
  Scalar multipliers[static_cast<std::size_t>(DamageType::Count)]{};

  ResistanceTable();
  void set(DamageType type, Scalar multiplier) noexcept;
  [[nodiscard]] Scalar get(DamageType type) const noexcept;
  void setAll(Scalar multiplier) noexcept;
  [[nodiscard]] static ResistanceTable all(Scalar multiplier) noexcept;
};

struct StatBlock {
  Scalar base[static_cast<std::size_t>(StatKind::Count)]{};
  Scalar bonus[static_cast<std::size_t>(StatKind::Count)]{};

  StatBlock();
  void set(StatKind kind, Scalar value) noexcept;
  void setBase(StatKind kind, Scalar value) noexcept;
  void addBonus(StatKind kind, Scalar value) noexcept;
  void clearBonuses() noexcept;
  [[nodiscard]] Scalar baseOf(StatKind kind) const noexcept;
  [[nodiscard]] Scalar bonusOf(StatKind kind) const noexcept;
  [[nodiscard]] Scalar total(StatKind kind) const noexcept;

  [[nodiscard]] static const char* nameOf(StatKind kind) noexcept;
};

struct HealthConfig {
  Scalar maximum = Scalar{100};
  Scalar current = Scalar{100};
  Scalar regeneration = Scalar{0};
  Scalar invulnerability = Scalar{0};
  Scalar shield = Scalar{0};
  Scalar shieldRegeneration = Scalar{0};
  bool dead = false;
};

class HealthComponent {
 public:
  HealthComponent() = default;
  explicit HealthComponent(Scalar maximum);

  [[nodiscard]] Scalar maximum() const noexcept { return config_.maximum; }
  void setMaximum(Scalar value);
  [[nodiscard]] Scalar current() const noexcept { return config_.current; }
  void setCurrent(Scalar value);
  [[nodiscard]] Scalar shield() const noexcept { return config_.shield; }
  void setShield(Scalar value);
  void addShield(Scalar value);

  [[nodiscard]] Scalar ratio() const noexcept;
  [[nodiscard]] bool alive() const noexcept { return !config_.dead; }
  [[nodiscard]] bool dead() const noexcept { return config_.dead; }
  [[nodiscard]] bool invulnerable() const noexcept { return config_.invulnerability > epsilon; }

  void setResistances(const ResistanceTable& table) { resistances_ = table; }
  [[nodiscard]] const ResistanceTable& resistances() const noexcept { return resistances_; }

  [[nodiscard]] DamageResult apply(const DamageInfo& info);
  [[nodiscard]] Scalar heal(Scalar amount);
  [[nodiscard]] bool kill();
  [[nodiscard]] bool revive(Scalar ratio = Scalar{1});
  void update(Scalar deltaTime);
  void reset();

  void setBlockChance(Scalar chance) noexcept { blockChance_ = clamp01(chance); }
  [[nodiscard]] Scalar blockChance() const noexcept { return blockChance_; }
  void setArmor(Scalar armor) noexcept { armor_ = b2d::maxOf(armor, Scalar{0}); }
  [[nodiscard]] Scalar armor() const noexcept { return armor_; }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  HealthConfig config_{};
  ResistanceTable resistances_{};
  Scalar armor_ = Scalar{0};
  Scalar blockChance_ = Scalar{0};
  Scalar invulnerabilityTimer_ = Scalar{0};
};

struct StatusEffectDefinition {
  std::string id;
  std::string name;
  Scalar duration = Scalar{1};
  Scalar tickInterval = Scalar{0};
  Scalar damagePerTick = Scalar{0};
  Scalar healPerTick = Scalar{0};
  Scalar speedMultiplier = Scalar{1};
  Scalar attackMultiplier = Scalar{1};
  Scalar defenseMultiplier = Scalar{1};
  DamageType damageType = DamageType::Poison;
  int stacks = 1;
  int maxStacks = 1;
  bool stackable = false;
  bool refreshOnApply = true;
  bool dispellable = true;
  bool debuff = true;
  bool persistAfterDeath = false;
  Color color = Color::white();
};

struct StatusEffectInstance {
  std::string id;
  Scalar remaining = Scalar{0};
  Scalar duration = Scalar{0};
  Scalar tickTimer = Scalar{0};
  int stacks = 1;
  std::string source;
};

class StatusEffectSystem {
 public:
  void registerEffect(const StatusEffectDefinition& definition);
  [[nodiscard]] bool hasDefinition(const std::string& id) const;
  [[nodiscard]] const StatusEffectDefinition* definition(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> definitions() const;

  bool apply(const std::string& id, const std::string& source = {}, int stacks = 1);
  bool remove(const std::string& id);
  bool removeAll(bool debuffsOnly = false);
  void clear();
  bool refresh(const std::string& id);

  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] int stacks(const std::string& id) const;
  [[nodiscard]] Scalar remaining(const std::string& id) const;
  [[nodiscard]] std::size_t count() const noexcept { return active_.size(); }
  [[nodiscard]] std::vector<StatusEffectInstance> active() const;
  [[nodiscard]] std::vector<StatusEffectInstance> activeOf(bool debuff) const;

  void update(Scalar deltaTime, HealthComponent* health = nullptr);
  [[nodiscard]] Scalar speedMultiplier() const;
  [[nodiscard]] Scalar attackMultiplier() const;
  [[nodiscard]] Scalar defenseMultiplier() const;
  [[nodiscard]] Scalar totalDamagePerSecond() const;

  void onTick(std::function<void(const StatusEffectInstance&, Scalar)> handler) { onTick_ = std::move(handler); }
  void onExpire(std::function<void(const StatusEffectInstance&)> handler) { onExpire_ = std::move(handler); }
  void onApply(std::function<void(const StatusEffectInstance&)> handler) { onApply_ = std::move(handler); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::unordered_map<std::string, StatusEffectDefinition> definitions_;
  std::map<std::string, StatusEffectInstance> active_;
  std::function<void(const StatusEffectInstance&, Scalar)> onTick_;
  std::function<void(const StatusEffectInstance&)> onExpire_;
  std::function<void(const StatusEffectInstance&)> onApply_;
};

struct CooldownEntry {
  std::string id;
  Scalar duration = Scalar{1};
  Scalar remaining = Scalar{0};
  Scalar charges = Scalar{1};
  Scalar maximumCharges = Scalar{1};
  Scalar recharge = Scalar{1};
  bool ready = true;
};

class CooldownSystem {
 public:
  void setClock(std::function<Scalar()> clock) { clock_ = std::move(clock); }
  void registerCooldown(const std::string& id, Scalar duration, Scalar charges = Scalar{1});
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] bool ready(const std::string& id) const;
  [[nodiscard]] bool trigger(const std::string& id);
  void reset(const std::string& id);
  void resetAll();
  void setDuration(const std::string& id, Scalar duration);
  void setSpeedMultiplier(Scalar multiplier) noexcept { speed_ = b2d::maxOf(multiplier, Scalar{0}); }
  [[nodiscard]] Scalar speedMultiplier() const noexcept { return speed_; }
  void addCharges(const std::string& id, Scalar amount);
  [[nodiscard]] Scalar remaining(const std::string& id) const;
  [[nodiscard]] Scalar progress(const std::string& id) const;
  [[nodiscard]] Scalar charges(const std::string& id) const;
  [[nodiscard]] std::vector<CooldownEntry> entries() const;
  [[nodiscard]] std::size_t count() const noexcept { return entries_.size(); }
  void update(Scalar deltaTime);

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::map<std::string, CooldownEntry> entries_;
  Scalar speed_ = Scalar{1};
  std::function<Scalar()> clock_;
};

struct ItemDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::string icon;
  std::string category;
  int maxStack = 1;
  Scalar weight = Scalar{0};
  Scalar value = Scalar{0};
  bool consumable = false;
  bool quest = false;
  bool unique = false;
  std::map<std::string, Scalar> stats;
};

class ItemDatabase {
 public:
  void registerItem(const ItemDefinition& definition);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const ItemDefinition* item(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> ids() const;
  [[nodiscard]] std::vector<std::string> byCategory(const std::string& category) const;
  [[nodiscard]] std::size_t count() const noexcept { return items_.size(); }
  void clear();

 private:
  std::unordered_map<std::string, ItemDefinition> items_;
};

struct ItemStack {
  std::string itemId;
  int quantity = 0;
  std::map<std::string, Scalar> modifiers;
};

struct InventorySlot {
  int index = 0;
  ItemStack stack{};
  [[nodiscard]] bool empty() const noexcept { return stack.quantity <= 0 || stack.itemId.empty(); }
};

class Inventory {
 public:
  explicit Inventory(int capacity = 20, const ItemDatabase* database = nullptr);

  void setDatabase(const ItemDatabase* database) noexcept { database_ = database; }
  [[nodiscard]] const ItemDatabase* database() const noexcept { return database_; }
  [[nodiscard]] int capacity() const noexcept { return capacity_; }
  void setCapacity(int capacity);
  [[nodiscard]] Scalar weightLimit() const noexcept { return weightLimit_; }
  void setWeightLimit(Scalar limit) noexcept { weightLimit_ = limit; }

  [[nodiscard]] int add(const std::string& itemId, int quantity = 1);
  [[nodiscard]] int remove(const std::string& itemId, int quantity = 1);
  [[nodiscard]] int count(const std::string& itemId) const;
  [[nodiscard]] bool has(const std::string& itemId, int quantity = 1) const;
  [[nodiscard]] bool contains(const std::string& itemId) const;
  [[nodiscard]] bool transferTo(Inventory& target, const std::string& itemId, int quantity = 1);
  [[nodiscard]] bool swap(int first, int second);
  [[nodiscard]] bool moveTo(int from, int to);
  [[nodiscard]] bool split(int index, int quantity);

  [[nodiscard]] const InventorySlot* slot(int index) const;
  [[nodiscard]] std::vector<InventorySlot> slots() const;
  [[nodiscard]] std::vector<InventorySlot> used() const;
  [[nodiscard]] int usedSlots() const;
  [[nodiscard]] int freeSlots() const;
  [[nodiscard]] int totalItems() const;
  [[nodiscard]] Scalar totalWeight() const;
  [[nodiscard]] Scalar totalValue() const;
  [[nodiscard]] bool full() const;
  [[nodiscard]] bool empty() const;
  void clear();

  void setFilter(std::function<bool(const ItemDefinition&)> filter) { filter_ = std::move(filter); }
  void sort(bool byName = true);
  void onChanged(std::function<void()> handler) { onChanged_ = std::move(handler); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] int maxStackOf(const std::string& itemId) const;
  [[nodiscard]] bool accepts(const std::string& itemId) const;
  void notify();

  int capacity_ = 20;
  Scalar weightLimit_ = Scalar{0};
  const ItemDatabase* database_ = nullptr;
  std::vector<InventorySlot> slots_;
  std::function<bool(const ItemDefinition&)> filter_;
  std::function<void()> onChanged_;
};

enum class EquipmentSlot : std::uint8_t {
  Head = 0,
  Chest = 1,
  Legs = 2,
  Feet = 3,
  MainHand = 4,
  OffHand = 5,
  Ring = 6,
  Amulet = 7,
  Count = 8
};

struct EquipmentStats {
  Scalar attack = Scalar{0};
  Scalar defense = Scalar{0};
  Scalar health = Scalar{0};
  Scalar speed = Scalar{0};
  Scalar criticalChance = Scalar{0};
  Scalar weight = Scalar{0};

  [[nodiscard]] EquipmentStats operator+(const EquipmentStats& other) const noexcept;
  [[nodiscard]] EquipmentStats operator-(const EquipmentStats& other) const noexcept;
};

struct EquipmentItem {
  std::string itemId;
  EquipmentSlot slot = EquipmentSlot::MainHand;
  EquipmentStats stats{};
  std::vector<std::string> effects;
  int level = 1;
};

class Equipment {
 public:
  [[nodiscard]] bool equip(const EquipmentItem& item);
  [[nodiscard]] bool unequip(EquipmentSlot slot);
  [[nodiscard]] bool swap(const EquipmentItem& item, EquipmentItem& out);
  [[nodiscard]] bool has(EquipmentSlot slot) const;
  [[nodiscard]] const EquipmentItem* get(EquipmentSlot slot) const;
  [[nodiscard]] std::vector<EquipmentItem> items() const;
  [[nodiscard]] EquipmentStats totalStats() const;
  [[nodiscard]] std::vector<std::string> activeEffects() const;
  [[nodiscard]] int equippedCount() const;
  void clear();

  void setLevelRequirement(int level) noexcept { levelRequirement_ = level; }
  [[nodiscard]] int levelRequirement() const noexcept { return levelRequirement_; }
  void setSlotEnabled(EquipmentSlot slot, bool enabled);
  [[nodiscard]] bool slotEnabled(EquipmentSlot slot) const;
  void onChanged(std::function<void(EquipmentSlot, const EquipmentItem*)> handler) { onChanged_ = std::move(handler); }

  [[nodiscard]] static const char* nameOf(EquipmentSlot slot) noexcept;

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::map<EquipmentSlot, EquipmentItem> equipped_;
  std::map<EquipmentSlot, bool> disabled_;
  int levelRequirement_ = 1;
  std::function<void(EquipmentSlot, const EquipmentItem*)> onChanged_;
};

struct LootEntry {
  std::string itemId;
  int minimum = 1;
  int maximum = 1;
  Scalar chance = Scalar{1};
  bool guaranteed = false;
  std::string condition;
};

struct LootTable {
  std::string id;
  std::vector<LootEntry> entries;
  int rolls = 1;
  Scalar chanceNone = Scalar{0};
  Scalar luckScale = Scalar{1};
  bool unique = false;
};

struct LootResult {
  std::vector<ItemStack> items;
  Scalar weight = Scalar{0};
  bool empty = true;
};

class LootSystem {
 public:
  void setSeed(std::uint32_t seed) noexcept { seed_ = seed; }
  [[nodiscard]] std::uint32_t seed() const noexcept { return seed_; }
  void registerTable(const LootTable& table);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const LootTable* table(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> tables() const;

  [[nodiscard]] LootResult roll(const std::string& id, Scalar luck = Scalar{0});
  [[nodiscard]] LootResult rollTable(const LootTable& table, Scalar luck = Scalar{0});
  [[nodiscard]] LootResult rollMany(const std::vector<std::string>& ids, Scalar luck = Scalar{0});
  [[nodiscard]] bool grant(const LootResult& result, Inventory& inventory);

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] Scalar nextRandom();

  std::unordered_map<std::string, LootTable> tables_;
  std::uint32_t seed_ = 0x2545f491u;
  std::uint32_t state_ = 0x2545f491u;
};

struct CheckpointData {
  std::string id;
  std::string scene;
  Vec2 position{};
  Scalar health = Scalar{0};
  std::string label;
  double timestamp = 0.0;
  std::map<std::string, Scalar> values;
  bool reached = false;
};

class GameplayCheckpointSystem {
 public:
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }
  void registerCheckpoint(const CheckpointData& data);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const CheckpointData* checkpoint(const std::string& id) const;
  [[nodiscard]] bool reach(const std::string& id);
  [[nodiscard]] bool reached(const std::string& id) const;
  [[nodiscard]] std::string latest() const;
  [[nodiscard]] const CheckpointData* latestData() const;
  [[nodiscard]] bool restore(const std::string& id);
  [[nodiscard]] bool restoreLatest();
  [[nodiscard]] std::vector<CheckpointData> all() const;
  [[nodiscard]] std::size_t count() const noexcept { return checkpoints_.size(); }
  [[nodiscard]] int reachedCount() const;
  void clear();

  void onReach(std::function<void(const CheckpointData&)> handler) { onReach_ = std::move(handler); }
  void onRestore(std::function<void(const CheckpointData&)> handler) { onRestore_ = std::move(handler); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::map<std::string, CheckpointData> checkpoints_;
  std::string latest_;
  std::function<double()> clock_;
  std::function<void(const CheckpointData&)> onReach_;
  std::function<void(const CheckpointData&)> onRestore_;
};

struct Achievement {
  std::string id;
  std::string name;
  std::string description;
  std::string category;
  int points = 10;
  bool hidden = false;
  Scalar target = Scalar{1};
};

struct AchievementProgress {
  std::string id;
  Scalar progress = Scalar{0};
  Scalar target = Scalar{1};
  bool unlocked = false;
  double unlockedAt = 0.0;
};

class AchievementSystem {
 public:
  void setClock(std::function<double()> clock) { clock_ = std::move(clock); }
  void registerAchievement(const Achievement& achievement);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const Achievement* achievement(const std::string& id) const;
  [[nodiscard]] bool progress(const std::string& id, Scalar amount);
  [[nodiscard]] bool setProgress(const std::string& id, Scalar value);
  [[nodiscard]] bool unlock(const std::string& id);
  [[nodiscard]] bool unlocked(const std::string& id) const;
  [[nodiscard]] AchievementProgress state(const std::string& id) const;
  [[nodiscard]] std::vector<AchievementProgress> states() const;
  [[nodiscard]] std::vector<AchievementProgress> unlockedList() const;
  [[nodiscard]] int unlockedCount() const;
  [[nodiscard]] int totalPoints() const;
  [[nodiscard]] int maximumPoints() const;
  [[nodiscard]] Scalar completion() const;
  [[nodiscard]] std::size_t count() const noexcept { return achievements_.size(); }
  void reset();

  void onUnlock(std::function<void(const Achievement&)> handler) { onUnlock_ = std::move(handler); }
  void onProgress(std::function<void(const AchievementProgress&)> handler) { onProgress_ = std::move(handler); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::map<std::string, Achievement> achievements_;
  std::map<std::string, AchievementProgress> progress_;
  std::function<double()> clock_;
  std::function<void(const Achievement&)> onUnlock_;
  std::function<void(const AchievementProgress&)> onProgress_;
};

struct DialogueNode {
  std::string id;
  std::string speaker;
  std::string text;
  std::vector<std::string> choices;
  std::vector<std::string> next;
  std::string condition;
  std::string action;
  bool end = false;
};

struct DialogueSession {
  std::string dialogue;
  std::string node;
  int choice = -1;
  bool finished = false;
};

class DialogueSystem {
 public:
  void registerDialogue(const std::string& id, const std::vector<DialogueNode>& nodes);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> dialogues() const;
  [[nodiscard]] const DialogueNode* node(const std::string& dialogue, const std::string& node) const;

  [[nodiscard]] bool start(const std::string& id, const std::string& entry = {});
  [[nodiscard]] bool advance();
  [[nodiscard]] bool choose(int index);
  [[nodiscard]] bool jump(const std::string& node);
  void end();
  [[nodiscard]] bool active() const noexcept { return !session_.dialogue.empty(); }
  [[nodiscard]] const DialogueSession& session() const noexcept { return session_; }
  [[nodiscard]] const DialogueNode* current() const;
  [[nodiscard]] std::vector<std::string> choices() const;

  void setVariable(const std::string& name, Scalar value) { variables_[name] = value; }
  [[nodiscard]] Scalar variable(const std::string& name) const;
  [[nodiscard]] bool evaluate(const std::string& condition) const;
  void clearVariables() { variables_.clear(); }

  void onNode(std::function<void(const DialogueNode&)> handler) { onNode_ = std::move(handler); }
  void onChoice(std::function<void(const std::string&, int)> handler) { onChoice_ = std::move(handler); }
  void onEnd(std::function<void(const std::string&)> handler) { onEnd_ = std::move(handler); }
  void onAction(std::function<void(const std::string&)> handler) { onAction_ = std::move(handler); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::map<std::string, std::vector<DialogueNode>> dialogues_;
  std::map<std::string, Scalar> variables_;
  DialogueSession session_{};
  std::function<void(const DialogueNode&)> onNode_;
  std::function<void(const std::string&, int)> onChoice_;
  std::function<void(const std::string&)> onEnd_;
  std::function<void(const std::string&)> onAction_;
};

enum class InteractionKind : std::uint8_t { Use = 0, Talk = 1, Pickup = 2, Open = 3, Enter = 4, Custom = 5 };

struct InteractionTarget {
  std::string id;
  std::string prompt;
  InteractionKind kind = InteractionKind::Use;
  Vec2 position{};
  Scalar radius = Scalar{48};
  bool enabled = true;
  bool once = false;
  std::string condition;
  std::string action;
};

class InteractionSystem {
 public:
  [[nodiscard]] bool add(const InteractionTarget& target);
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const InteractionTarget* get(const std::string& id) const;
  [[nodiscard]] std::vector<InteractionTarget> all() const;
  [[nodiscard]] std::size_t count() const noexcept { return targets_.size(); }
  void clear();

  void setOrigin(const Vec2& origin) noexcept { origin_ = origin; }
  [[nodiscard]] const Vec2& origin() const noexcept { return origin_; }
  void setRange(Scalar range) noexcept { range_ = range; }
  [[nodiscard]] Scalar range() const noexcept { return range_; }

  [[nodiscard]] std::vector<InteractionTarget> nearby() const;
  std::string best();
  [[nodiscard]] std::string prompt();
  [[nodiscard]] bool interact();
  [[nodiscard]] bool interact(const std::string& id);
  [[nodiscard]] bool used(const std::string& id) const;

  void onInteract(std::function<void(const InteractionTarget&)> handler) { onInteract_ = std::move(handler); }
  void onEnter(std::function<void(const InteractionTarget&)> handler) { onEnter_ = std::move(handler); }
  void onExit(std::function<void(const InteractionTarget&)> handler) { onExit_ = std::move(handler); }
  void setFilter(std::function<bool(const InteractionTarget&)> filter) { filter_ = std::move(filter); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] bool eligible(const InteractionTarget& target) const;

  std::map<std::string, InteractionTarget> targets_;
  std::map<std::string, bool> used_;
  Vec2 origin_{};
  Scalar range_ = Scalar{96};
  std::string inside_;
  std::function<void(const InteractionTarget&)> onInteract_;
  std::function<void(const InteractionTarget&)> onEnter_;
  std::function<void(const InteractionTarget&)> onExit_;
  std::function<bool(const InteractionTarget&)> filter_;
};

struct BuffDefinition {
  std::string id;
  std::string name;
  bool debuff = false;
  Scalar duration = Scalar{5};
  int maxStacks = 1;
  Scalar attackMultiplier = Scalar{1};
  Scalar defenseMultiplier = Scalar{1};
  Scalar speedMultiplier = Scalar{1};
  Scalar flatAttack = Scalar{0};
  Scalar flatDefense = Scalar{0};
  Scalar damagePerSecond = Scalar{0};
  DamageType damageType = DamageType::Physical;
  Color color = Color::white();
  bool dispellable = true;
};

class BuffSystem {
 public:
  void registerBuff(const BuffDefinition& definition);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const BuffDefinition* buff(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> buffs() const;

  [[nodiscard]] bool apply(const std::string& id, const std::string& source = {}, int stacks = 1);
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] bool removeAll(bool debuffsOnly = true);
  [[nodiscard]] bool hasActive(const std::string& id) const;
  [[nodiscard]] int stacks(const std::string& id) const;
  [[nodiscard]] std::size_t activeCount() const noexcept { return active_.size(); }
  void update(Scalar deltaTime, HealthComponent* health = nullptr);
  void clear();

  [[nodiscard]] Scalar attackMultiplier() const;
  [[nodiscard]] Scalar defenseMultiplier() const;
  [[nodiscard]] Scalar speedMultiplier() const;
  [[nodiscard]] Scalar flatAttack() const;
  [[nodiscard]] Scalar flatDefense() const;
  [[nodiscard]] Scalar totalDamagePerSecond() const;
  [[nodiscard]] std::vector<StatusEffectInstance> active() const;

  void onExpire(std::function<void(const std::string&)> handler) { onExpire_ = std::move(handler); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::map<std::string, BuffDefinition> definitions_;
  std::map<std::string, StatusEffectInstance> active_;
  std::function<void(const std::string&)> onExpire_;
};

struct SkillCost {
  Scalar mana = Scalar{0};
  Scalar health = Scalar{0};
  Scalar cooldown = Scalar{1};
  int charges = 1;
};

struct SkillEffect {
  std::string id;
  Scalar amount = Scalar{0};
  Scalar radius = Scalar{0};
  Scalar duration = Scalar{0};
  DamageType damageType = DamageType::Physical;
  std::string target;
};

struct SkillDefinition {
  std::string id;
  std::string name;
  std::string description;
  std::string icon;
  SkillCost cost{};
  std::vector<SkillEffect> effects;
  std::vector<std::string> requiredBuffs;
  Scalar range = Scalar{0};
  int level = 1;
  int maxLevel = 1;
  bool passive = false;
  std::string animation;
};

struct SkillUseResult {
  bool used = false;
  std::string reason;
  std::string skill;
  Scalar mana = Scalar{0};
  Scalar health = Scalar{0};
};

class SkillSystem {
 public:
  explicit SkillSystem(CooldownSystem* cooldowns = nullptr);

  void setCooldowns(CooldownSystem* cooldowns) noexcept { cooldowns_ = cooldowns; }
  [[nodiscard]] CooldownSystem* cooldowns() const noexcept { return cooldowns_; }

  [[nodiscard]] bool learn(const SkillDefinition& skill);
  [[nodiscard]] bool forget(const std::string& id);
  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] const SkillDefinition* skill(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> skills() const;
  [[nodiscard]] bool levelUp(const std::string& id, int amount = 1);
  [[nodiscard]] int level(const std::string& id) const;

  [[nodiscard]] bool ready(const std::string& id) const;
  [[nodiscard]] SkillUseResult use(const std::string& id);
  [[nodiscard]] SkillUseResult canUse(const std::string& id) const;

  void setMana(Scalar mana) noexcept { mana_ = b2d::maxOf(mana, Scalar{0}); }
  [[nodiscard]] Scalar mana() const noexcept { return mana_; }
  void setMaxMana(Scalar maximum) noexcept { maximumMana_ = b2d::maxOf(maximum, Scalar{0}); }
  [[nodiscard]] Scalar maxMana() const noexcept { return maximumMana_; }
  void restoreMana(Scalar amount);
  void setGlobalCooldown(Scalar seconds) noexcept { globalCooldown_ = b2d::maxOf(seconds, Scalar{0}); }
  [[nodiscard]] Scalar globalCooldown() const noexcept { return globalCooldown_; }
  [[nodiscard]] bool globalReady() const noexcept { return globalRemaining_ <= epsilon; }

  void update(Scalar deltaTime);
  [[nodiscard]] const std::vector<std::string>& activeBuffs() const noexcept { return requiredBuffs_; }
  void onUse(std::function<void(const SkillDefinition&, const SkillUseResult&)> handler) { onUse_ = std::move(handler); }
  void onFail(std::function<void(const std::string&, const std::string&)> handler) { onFail_ = std::move(handler); }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::map<std::string, SkillDefinition> skills_;
  std::map<std::string, int> levels_;
  std::vector<std::string> requiredBuffs_;
  CooldownSystem* cooldowns_ = nullptr;
  Scalar mana_ = Scalar{100};
  Scalar maximumMana_ = Scalar{100};
  Scalar globalCooldown_ = Scalar{0.5f};
  Scalar globalRemaining_ = Scalar{0};
  std::function<void(const SkillDefinition&, const SkillUseResult&)> onUse_;
  std::function<void(const std::string&, const std::string&)> onFail_;
};

class GameplayContext {
 public:
  ItemDatabase items;
  StatusEffectSystem statusEffects;
  BuffSystem buffs;
  CooldownSystem cooldowns;
  Equipment equipment;
  LootSystem loot;
  GameplayCheckpointSystem checkpoints;
  AchievementSystem achievements;
  DialogueSystem dialogue;
  InteractionSystem interaction;

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
};

}
