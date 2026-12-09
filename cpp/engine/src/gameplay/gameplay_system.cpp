#include "b2d/gameplay/gameplay_system.hpp"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace b2d {

namespace {

constexpr std::size_t damageTypeCount = static_cast<std::size_t>(DamageType::Count);
constexpr std::size_t statCount = static_cast<std::size_t>(StatKind::Count);

[[nodiscard]] std::size_t indexOf(DamageType type) noexcept {
  const auto index = static_cast<std::size_t>(type);
  return index < damageTypeCount ? index : 0u;
}

[[nodiscard]] std::size_t indexOf(StatKind kind) noexcept {
  const auto index = static_cast<std::size_t>(kind);
  return index < statCount ? index : 0u;
}

[[nodiscard]] std::size_t indexOf(EquipmentSlot slot) noexcept {
  const auto index = static_cast<std::size_t>(slot);
  return index < static_cast<std::size_t>(EquipmentSlot::Count) ? index : 0u;
}

[[nodiscard]] SaveValue vecToValue(const Vec2& value) {
  SaveValue out = SaveValue::makeArray();
  out.push(SaveValue::makeNumber(value.x));
  out.push(SaveValue::makeNumber(value.y));
  return out;
}

[[nodiscard]] Vec2 valueToVec(const SaveValue& value, const Vec2& fallback = {}) {
  if (!value.isArray() || value.array.size() < 2u) return fallback;
  return Vec2{static_cast<Scalar>(value.array[0].asNumber(fallback.x)),
              static_cast<Scalar>(value.array[1].asNumber(fallback.y))};
}

[[nodiscard]] SaveValue stringsToValue(const std::vector<std::string>& values) {
  SaveValue out = SaveValue::makeArray();
  for (const auto& value : values) out.push(SaveValue::makeString(value));
  return out;
}

[[nodiscard]] std::vector<std::string> valueToStrings(const SaveValue& value) {
  std::vector<std::string> out;
  if (!value.isArray()) return out;
  for (const auto& entry : value.array) {
    if (entry.isString()) out.push_back(entry.string);
  }
  return out;
}

[[nodiscard]] SaveValue mapToValue(const std::map<std::string, Scalar>& values) {
  SaveValue out = SaveValue::makeObject();
  for (const auto& entry : values) out[entry.first] = SaveValue::makeNumber(entry.second);
  return out;
}

[[nodiscard]] std::map<std::string, Scalar> valueToMap(const SaveValue& value) {
  std::map<std::string, Scalar> out;
  if (!value.isObject()) return out;
  for (const auto& entry : value.object) out[entry.first] = static_cast<Scalar>(entry.second.asNumber(0.0));
  return out;
}

[[nodiscard]] std::string trimmed(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return {};
  const auto last = text.find_last_not_of(" \t\r\n");
  return text.substr(first, last - first + 1u);
}

[[nodiscard]] bool parseCondition(const std::string& condition, const std::map<std::string, Scalar>& variables,
                                  Scalar fallback = Scalar{0}) {
  const std::string expression = trimmed(condition);
  if (expression.empty()) return true;
  std::string left;
  std::string op;
  std::string right;
  for (std::size_t index = 0; index < expression.size(); ++index) {
    const char character = expression[index];
    if (character == '>' || character == '<' || character == '=' || character == '!') {
      const std::size_t width = (index + 1u < expression.size() && expression[index + 1u] == '=') ? 2u : 1u;
      op = expression.substr(index, width);
      left = trimmed(expression.substr(0u, index));
      right = trimmed(expression.substr(index + op.size()));
      break;
    }
  }
  if (op.empty()) {
    const auto position = variables.find(expression);
    const Scalar value = position == variables.end() ? fallback : position->second;
    return value != Scalar{0};
  }
  const auto leftPosition = variables.find(left);
  const Scalar leftValue = leftPosition == variables.end() ? fallback : leftPosition->second;
  Scalar rightValue = fallback;
  try {
    rightValue = static_cast<Scalar>(std::stod(right));
  } catch (...) {
    const auto rightPosition = variables.find(right);
    rightValue = rightPosition == variables.end() ? fallback : rightPosition->second;
  }
  if (op == ">") return leftValue > rightValue;
  if (op == ">=") return leftValue >= rightValue;
  if (op == "<") return leftValue < rightValue;
  if (op == "<=") return leftValue <= rightValue;
  if (op == "==" || op == "=") return std::fabs(leftValue - rightValue) <= epsilon;
  if (op == "!=") return std::fabs(leftValue - rightValue) > epsilon;
  return false;
}

[[nodiscard]] std::uint32_t mixBits(std::uint32_t value) noexcept {
  value ^= value << 13u;
  value ^= value >> 17u;
  value ^= value << 5u;
  return value;
}

}

ResistanceTable::ResistanceTable() { setAll(Scalar{1}); }

void ResistanceTable::set(DamageType type, Scalar multiplier) noexcept {
  multipliers[indexOf(type)] = b2d::maxOf(multiplier, Scalar{0});
}

Scalar ResistanceTable::get(DamageType type) const noexcept { return multipliers[indexOf(type)]; }

void ResistanceTable::setAll(Scalar multiplier) noexcept {
  for (auto& entry : multipliers) entry = b2d::maxOf(multiplier, Scalar{0});
}

ResistanceTable ResistanceTable::all(Scalar multiplier) noexcept {
  ResistanceTable table;
  table.setAll(multiplier);
  return table;
}

StatBlock::StatBlock() {
  base[static_cast<std::size_t>(StatKind::MaxHealth)] = Scalar{100};
  base[static_cast<std::size_t>(StatKind::MaxMana)] = Scalar{100};
  base[static_cast<std::size_t>(StatKind::Attack)] = Scalar{10};
  base[static_cast<std::size_t>(StatKind::Defense)] = Scalar{5};
  base[static_cast<std::size_t>(StatKind::Speed)] = Scalar{100};
  base[static_cast<std::size_t>(StatKind::CriticalChance)] = Scalar{0.05f};
  base[static_cast<std::size_t>(StatKind::CriticalMultiplier)] = Scalar{2};
  base[static_cast<std::size_t>(StatKind::Luck)] = Scalar{0};
}

void StatBlock::set(StatKind kind, Scalar value) noexcept {
  setBase(kind, value);
  bonus[indexOf(kind)] = Scalar{0};
}

void StatBlock::setBase(StatKind kind, Scalar value) noexcept { base[indexOf(kind)] = value; }

void StatBlock::addBonus(StatKind kind, Scalar value) noexcept { bonus[indexOf(kind)] += value; }

void StatBlock::clearBonuses() noexcept {
  for (auto& entry : bonus) entry = Scalar{0};
}

Scalar StatBlock::baseOf(StatKind kind) const noexcept { return base[indexOf(kind)]; }

Scalar StatBlock::bonusOf(StatKind kind) const noexcept { return bonus[indexOf(kind)]; }

Scalar StatBlock::total(StatKind kind) const noexcept { return base[indexOf(kind)] + bonus[indexOf(kind)]; }

const char* StatBlock::nameOf(StatKind kind) noexcept {
  switch (kind) {
    case StatKind::MaxHealth: return "max_health";
    case StatKind::MaxMana: return "max_mana";
    case StatKind::Attack: return "attack";
    case StatKind::Defense: return "defense";
    case StatKind::Speed: return "speed";
    case StatKind::CriticalChance: return "critical_chance";
    case StatKind::CriticalMultiplier: return "critical_multiplier";
    case StatKind::Luck: return "luck";
    default: return "unknown";
  }
}

HealthComponent::HealthComponent(Scalar maximum) {
  config_.maximum = b2d::maxOf(maximum, Scalar{1});
  config_.current = config_.maximum;
}

void HealthComponent::setMaximum(Scalar value) {
  config_.maximum = b2d::maxOf(value, Scalar{1});
  config_.current = b2d::clamp(config_.current, Scalar{0}, config_.maximum);
}

void HealthComponent::setCurrent(Scalar value) {
  config_.current = b2d::clamp(value, Scalar{0}, config_.maximum);
  config_.dead = config_.current <= epsilon;
}

void HealthComponent::setShield(Scalar value) { config_.shield = b2d::maxOf(value, Scalar{0}); }

void HealthComponent::addShield(Scalar value) { setShield(config_.shield + value); }

Scalar HealthComponent::ratio() const noexcept {
  return config_.maximum <= epsilon ? Scalar{0} : clamp01(config_.current / config_.maximum);
}

DamageResult HealthComponent::apply(const DamageInfo& info) {
  DamageResult result;
  result.raw = b2d::maxOf(info.amount, Scalar{0});
  result.type = info.type;
  if (config_.dead || (invulnerable() && !info.ignoreInvulnerability) || result.raw <= epsilon) {
    result.blocked = config_.dead || invulnerable();
    return result;
  }
  if (blockChance_ > epsilon && info.type != DamageType::True) {
    const auto roll = static_cast<Scalar>(std::fmod(std::fabs(std::sin(static_cast<double>(config_.current) * 12.9898)), 1.0));
    if (roll < blockChance_) {
      result.blocked = true;
      return result;
    }
  }
  Scalar value = result.raw;
  if (info.criticalChance > epsilon) {
    const auto roll = static_cast<Scalar>(std::fmod(std::fabs(std::cos(static_cast<double>(config_.current) * 78.233)), 1.0));
    if (roll < info.criticalChance) {
      result.critical = true;
      value *= b2d::maxOf(info.criticalMultiplier, Scalar{1});
    }
  }
  if (!info.ignoreDefense && info.type != DamageType::True && armor_ > epsilon) {
    value *= Scalar{100} / (Scalar{100} + armor_);
  }
  value *= resistances_.get(info.type);
  result.mitigated = b2d::maxOf(value, Scalar{0});
  if (config_.shield > epsilon) {
    const Scalar absorbed = b2d::minOf(config_.shield, result.mitigated);
    config_.shield -= absorbed;
    result.absorbed = absorbed;
    result.mitigated -= absorbed;
  }
  result.applied = b2d::minOf(config_.current, result.mitigated);
  config_.current = b2d::maxOf(config_.current - result.applied, Scalar{0});
  if (config_.current <= epsilon) {
    config_.dead = true;
    result.killed = true;
  }
  return result;
}

Scalar HealthComponent::heal(Scalar amount) {
  if (config_.dead || amount <= epsilon) return Scalar{0};
  const Scalar before = config_.current;
  config_.current = b2d::minOf(config_.maximum, config_.current + amount);
  return config_.current - before;
}

bool HealthComponent::kill() {
  if (config_.dead) return false;
  config_.current = Scalar{0};
  config_.dead = true;
  return true;
}

bool HealthComponent::revive(Scalar ratio) {
  if (!config_.dead) return false;
  config_.dead = false;
  config_.current = b2d::maxOf(config_.maximum * clamp01(ratio), Scalar{1});
  return true;
}

void HealthComponent::update(Scalar deltaTime) {
  if (deltaTime <= epsilon) return;
  if (config_.invulnerability > epsilon) {
    invulnerabilityTimer_ += deltaTime;
    if (invulnerabilityTimer_ >= config_.invulnerability) {
      config_.invulnerability = Scalar{0};
      invulnerabilityTimer_ = Scalar{0};
    }
  }
  if (config_.dead) return;
  if (config_.regeneration > epsilon) (void)heal(config_.regeneration * deltaTime);
  if (config_.shieldRegeneration > epsilon) addShield(config_.shieldRegeneration * deltaTime);
}

void HealthComponent::reset() {
  config_.current = config_.maximum;
  config_.shield = Scalar{0};
  config_.dead = false;
  config_.invulnerability = Scalar{0};
  invulnerabilityTimer_ = Scalar{0};
}

SaveValue HealthComponent::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["maximum"] = SaveValue::makeNumber(config_.maximum);
  out["current"] = SaveValue::makeNumber(config_.current);
  out["shield"] = SaveValue::makeNumber(config_.shield);
  out["regeneration"] = SaveValue::makeNumber(config_.regeneration);
  out["shieldRegeneration"] = SaveValue::makeNumber(config_.shieldRegeneration);
  out["invulnerability"] = SaveValue::makeNumber(config_.invulnerability);
  out["dead"] = SaveValue::makeBool(config_.dead);
  out["armor"] = SaveValue::makeNumber(armor_);
  out["blockChance"] = SaveValue::makeNumber(blockChance_);
  SaveValue resistances = SaveValue::makeArray();
  for (const auto& multiplier : resistances_.multipliers) resistances.push(SaveValue::makeNumber(multiplier));
  out["resistances"] = std::move(resistances);
  return out;
}

bool HealthComponent::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  config_.maximum = b2d::maxOf(static_cast<Scalar>(value["maximum"].asNumber(100.0)), Scalar{1});
  config_.current = b2d::clamp(static_cast<Scalar>(value["current"].asNumber(config_.maximum)), Scalar{0}, config_.maximum);
  config_.shield = static_cast<Scalar>(value["shield"].asNumber(0.0));
  config_.regeneration = static_cast<Scalar>(value["regeneration"].asNumber(0.0));
  config_.shieldRegeneration = static_cast<Scalar>(value["shieldRegeneration"].asNumber(0.0));
  config_.invulnerability = static_cast<Scalar>(value["invulnerability"].asNumber(0.0));
  config_.dead = value["dead"].asBool(false);
  armor_ = static_cast<Scalar>(value["armor"].asNumber(0.0));
  blockChance_ = static_cast<Scalar>(value["blockChance"].asNumber(0.0));
  const SaveValue& resistances = value["resistances"];
  for (std::size_t index = 0; index < resistances.array.size() && index < damageTypeCount; ++index) {
    resistances_.multipliers[index] = static_cast<Scalar>(resistances.array[index].asNumber(1.0));
  }
  return true;
}

void StatusEffectSystem::registerEffect(const StatusEffectDefinition& definition) {
  if (definition.id.empty()) return;
  definitions_[definition.id] = definition;
}

bool StatusEffectSystem::hasDefinition(const std::string& id) const { return definitions_.find(id) != definitions_.end(); }

const StatusEffectDefinition* StatusEffectSystem::definition(const std::string& id) const {
  const auto position = definitions_.find(id);
  return position == definitions_.end() ? nullptr : &position->second;
}

std::vector<std::string> StatusEffectSystem::definitions() const {
  std::vector<std::string> out;
  out.reserve(definitions_.size());
  for (const auto& entry : definitions_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

bool StatusEffectSystem::apply(const std::string& id, const std::string& source, int stacks) {
  const StatusEffectDefinition* definitionValue = definition(id);
  if (definitionValue == nullptr) return false;
  auto position = active_.find(id);
  if (position == active_.end()) {
    StatusEffectInstance instance;
    instance.id = id;
    instance.duration = definitionValue->duration;
    instance.remaining = definitionValue->duration;
    const Scalar limit = static_cast<Scalar>(b2d::maxOf(definitionValue->maxStacks, 1));
    instance.stacks = definitionValue->stackable
                          ? static_cast<int>(b2d::clamp(static_cast<Scalar>(stacks), Scalar{1}, limit))
                          : 1;
    instance.source = source;
    active_[id] = instance;
    if (onApply_) onApply_(active_[id]);
    return true;
  }
  StatusEffectInstance& instance = position->second;
  if (definitionValue->stackable) {
    instance.stacks = b2d::minOf(instance.stacks + b2d::maxOf(stacks, 1), b2d::maxOf(definitionValue->maxStacks, 1));
  }
  if (definitionValue->refreshOnApply) {
    instance.duration = definitionValue->duration;
    instance.remaining = definitionValue->duration;
  }
  instance.source = source;
  if (onApply_) onApply_(instance);
  return true;
}

bool StatusEffectSystem::remove(const std::string& id) { return active_.erase(id) > 0u; }

bool StatusEffectSystem::removeAll(bool debuffsOnly) {
  if (!debuffsOnly) {
    const bool had = !active_.empty();
    active_.clear();
    return had;
  }
  bool removed = false;
  for (auto iterator = active_.begin(); iterator != active_.end();) {
    const StatusEffectDefinition* definitionValue = definition(iterator->first);
    if (definitionValue != nullptr && definitionValue->debuff) {
      iterator = active_.erase(iterator);
      removed = true;
    } else {
      ++iterator;
    }
  }
  return removed;
}

void StatusEffectSystem::clear() { active_.clear(); }

bool StatusEffectSystem::refresh(const std::string& id) {
  const auto position = active_.find(id);
  if (position == active_.end()) return false;
  const StatusEffectDefinition* definitionValue = definition(id);
  if (definitionValue == nullptr) return false;
  position->second.duration = definitionValue->duration;
  position->second.remaining = definitionValue->duration;
  position->second.tickTimer = Scalar{0};
  return true;
}

bool StatusEffectSystem::has(const std::string& id) const { return active_.find(id) != active_.end(); }

int StatusEffectSystem::stacks(const std::string& id) const {
  const auto position = active_.find(id);
  return position == active_.end() ? 0 : position->second.stacks;
}

Scalar StatusEffectSystem::remaining(const std::string& id) const {
  const auto position = active_.find(id);
  return position == active_.end() ? Scalar{0} : position->second.remaining;
}

std::vector<StatusEffectInstance> StatusEffectSystem::active() const {
  std::vector<StatusEffectInstance> out;
  out.reserve(active_.size());
  for (const auto& entry : active_) out.push_back(entry.second);
  return out;
}

std::vector<StatusEffectInstance> StatusEffectSystem::activeOf(bool debuff) const {
  std::vector<StatusEffectInstance> out;
  for (const auto& entry : active_) {
    const StatusEffectDefinition* definitionValue = definition(entry.first);
    if (definitionValue != nullptr && definitionValue->debuff == debuff) out.push_back(entry.second);
  }
  return out;
}

void StatusEffectSystem::update(Scalar deltaTime, HealthComponent* health) {
  if (deltaTime <= epsilon) return;
  std::vector<std::string> expired;
  for (auto& entry : active_) {
    StatusEffectInstance& instance = entry.second;
    const StatusEffectDefinition* definitionValue = definition(entry.first);
    if (definitionValue == nullptr) {
      expired.push_back(entry.first);
      continue;
    }
    instance.remaining -= deltaTime;
    if (definitionValue->tickInterval > epsilon) {
      instance.tickTimer += deltaTime;
      while (instance.tickTimer >= definitionValue->tickInterval) {
        instance.tickTimer -= definitionValue->tickInterval;
        const Scalar tickDamage = definitionValue->damagePerTick * static_cast<Scalar>(instance.stacks);
        const Scalar tickHeal = definitionValue->healPerTick * static_cast<Scalar>(instance.stacks);
        if (health != nullptr) {
          if (tickDamage > epsilon) {
            DamageInfo info;
            info.amount = tickDamage;
            info.type = definitionValue->damageType;
            info.ignoreDefense = true;
            info.source = instance.source;
            info.cause = instance.id;
            (void)health->apply(info);
          }
          if (tickHeal > epsilon) (void)health->heal(tickHeal);
        }
        if (onTick_) onTick_(instance, tickDamage - tickHeal);
      }
    }
    if (instance.remaining <= epsilon) expired.push_back(entry.first);
  }
  for (const auto& id : expired) {
    const auto position = active_.find(id);
    if (position == active_.end()) continue;
    const StatusEffectInstance instance = position->second;
    active_.erase(position);
    if (onExpire_) onExpire_(instance);
  }
}

Scalar StatusEffectSystem::speedMultiplier() const {
  Scalar total = Scalar{1};
  for (const auto& entry : active_) {
    const StatusEffectDefinition* definitionValue = definition(entry.first);
    if (definitionValue == nullptr) continue;
    const Scalar factor = std::pow(definitionValue->speedMultiplier, static_cast<Scalar>(entry.second.stacks));
    total *= factor;
  }
  return total;
}

Scalar StatusEffectSystem::attackMultiplier() const {
  Scalar total = Scalar{1};
  for (const auto& entry : active_) {
    const StatusEffectDefinition* definitionValue = definition(entry.first);
    if (definitionValue == nullptr) continue;
    total *= std::pow(definitionValue->attackMultiplier, static_cast<Scalar>(entry.second.stacks));
  }
  return total;
}

Scalar StatusEffectSystem::defenseMultiplier() const {
  Scalar total = Scalar{1};
  for (const auto& entry : active_) {
    const StatusEffectDefinition* definitionValue = definition(entry.first);
    if (definitionValue == nullptr) continue;
    total *= std::pow(definitionValue->defenseMultiplier, static_cast<Scalar>(entry.second.stacks));
  }
  return total;
}

Scalar StatusEffectSystem::totalDamagePerSecond() const {
  Scalar total = Scalar{0};
  for (const auto& entry : active_) {
    const StatusEffectDefinition* definitionValue = definition(entry.first);
    if (definitionValue == nullptr || definitionValue->tickInterval <= epsilon) continue;
    total += (definitionValue->damagePerTick / definitionValue->tickInterval) * static_cast<Scalar>(entry.second.stacks);
  }
  return total;
}

SaveValue StatusEffectSystem::serialize() const {
  SaveValue out = SaveValue::makeArray();
  for (const auto& entry : active_) {
    SaveValue node = SaveValue::makeObject();
    node["id"] = SaveValue::makeString(entry.second.id);
    node["remaining"] = SaveValue::makeNumber(entry.second.remaining);
    node["duration"] = SaveValue::makeNumber(entry.second.duration);
    node["tickTimer"] = SaveValue::makeNumber(entry.second.tickTimer);
    node["stacks"] = SaveValue::makeNumber(entry.second.stacks);
    node["source"] = SaveValue::makeString(entry.second.source);
    out.push(std::move(node));
  }
  return out;
}

bool StatusEffectSystem::deserialize(const SaveValue& value) {
  if (!value.isArray()) return false;
  active_.clear();
  for (const auto& node : value.array) {
    StatusEffectInstance instance;
    instance.id = node["id"].asString();
    if (instance.id.empty()) continue;
    instance.remaining = static_cast<Scalar>(node["remaining"].asNumber(0.0));
    instance.duration = static_cast<Scalar>(node["duration"].asNumber(0.0));
    instance.tickTimer = static_cast<Scalar>(node["tickTimer"].asNumber(0.0));
    instance.stacks = static_cast<int>(node["stacks"].asNumber(1.0));
    instance.source = node["source"].asString();
    active_[instance.id] = instance;
  }
  return true;
}

void CooldownSystem::registerCooldown(const std::string& id, Scalar duration, Scalar charges) {
  if (id.empty()) return;
  CooldownEntry entry;
  entry.id = id;
  entry.duration = b2d::maxOf(duration, Scalar{0});
  entry.maximumCharges = b2d::maxOf(charges, Scalar{1});
  entry.charges = entry.maximumCharges;
  entry.recharge = entry.duration;
  entry.ready = true;
  entries_[id] = entry;
}

bool CooldownSystem::has(const std::string& id) const { return entries_.find(id) != entries_.end(); }

bool CooldownSystem::ready(const std::string& id) const {
  const auto position = entries_.find(id);
  if (position == entries_.end()) return false;
  return position->second.charges >= Scalar{1};
}

bool CooldownSystem::trigger(const std::string& id) {
  const auto position = entries_.find(id);
  if (position == entries_.end()) return false;
  CooldownEntry& entry = position->second;
  if (entry.charges < Scalar{1}) return false;
  if (entry.charges >= entry.maximumCharges) entry.recharge = entry.duration;
  entry.charges -= Scalar{1};
  entry.remaining = entry.duration;
  entry.ready = entry.charges >= Scalar{1};
  return true;
}

void CooldownSystem::reset(const std::string& id) {
  const auto position = entries_.find(id);
  if (position == entries_.end()) return;
  position->second.charges = position->second.maximumCharges;
  position->second.remaining = Scalar{0};
  position->second.recharge = position->second.duration;
  position->second.ready = true;
}

void CooldownSystem::resetAll() {
  for (auto& entry : entries_) {
    entry.second.charges = entry.second.maximumCharges;
    entry.second.remaining = Scalar{0};
    entry.second.recharge = entry.second.duration;
    entry.second.ready = true;
  }
}

void CooldownSystem::setDuration(const std::string& id, Scalar duration) {
  const auto position = entries_.find(id);
  if (position == entries_.end()) return;
  position->second.duration = b2d::maxOf(duration, Scalar{0});
}

void CooldownSystem::addCharges(const std::string& id, Scalar amount) {
  const auto position = entries_.find(id);
  if (position == entries_.end()) return;
  position->second.charges = b2d::clamp(position->second.charges + amount, Scalar{0}, position->second.maximumCharges);
  position->second.ready = position->second.charges >= Scalar{1};
}

Scalar CooldownSystem::remaining(const std::string& id) const {
  const auto position = entries_.find(id);
  return position == entries_.end() ? Scalar{0} : position->second.remaining;
}

Scalar CooldownSystem::progress(const std::string& id) const {
  const auto position = entries_.find(id);
  if (position == entries_.end() || position->second.duration <= epsilon) return Scalar{1};
  return clamp01(Scalar{1} - position->second.remaining / position->second.duration);
}

Scalar CooldownSystem::charges(const std::string& id) const {
  const auto position = entries_.find(id);
  return position == entries_.end() ? Scalar{0} : position->second.charges;
}

std::vector<CooldownEntry> CooldownSystem::entries() const {
  std::vector<CooldownEntry> out;
  out.reserve(entries_.size());
  for (const auto& entry : entries_) out.push_back(entry.second);
  return out;
}

void CooldownSystem::update(Scalar deltaTime) {
  if (deltaTime <= epsilon) return;
  const Scalar step = deltaTime * speed_;
  for (auto& entry : entries_) {
    CooldownEntry& cooldown = entry.second;
    if (cooldown.charges >= cooldown.maximumCharges) {
      cooldown.remaining = Scalar{0};
      cooldown.ready = true;
      continue;
    }
    cooldown.remaining = b2d::maxOf(cooldown.remaining - step, Scalar{0});
    if (cooldown.remaining <= epsilon) {
      cooldown.charges = b2d::minOf(cooldown.charges + Scalar{1}, cooldown.maximumCharges);
      cooldown.recharge = cooldown.duration;
      cooldown.remaining = cooldown.charges >= cooldown.maximumCharges ? Scalar{0} : cooldown.duration;
    }
    cooldown.ready = cooldown.charges >= Scalar{1};
  }
}

SaveValue CooldownSystem::serialize() const {
  SaveValue out = SaveValue::makeArray();
  for (const auto& entry : entries_) {
    SaveValue node = SaveValue::makeObject();
    node["id"] = SaveValue::makeString(entry.second.id);
    node["duration"] = SaveValue::makeNumber(entry.second.duration);
    node["remaining"] = SaveValue::makeNumber(entry.second.remaining);
    node["charges"] = SaveValue::makeNumber(entry.second.charges);
    node["maximumCharges"] = SaveValue::makeNumber(entry.second.maximumCharges);
    out.push(std::move(node));
  }
  return out;
}

bool CooldownSystem::deserialize(const SaveValue& value) {
  if (!value.isArray()) return false;
  for (const auto& node : value.array) {
    const std::string id = node["id"].asString();
    if (id.empty()) continue;
    registerCooldown(id, static_cast<Scalar>(node["duration"].asNumber(1.0)),
                     static_cast<Scalar>(node["maximumCharges"].asNumber(1.0)));
    CooldownEntry& entry = entries_[id];
    entry.remaining = static_cast<Scalar>(node["remaining"].asNumber(0.0));
    entry.charges = static_cast<Scalar>(node["charges"].asNumber(entry.maximumCharges));
    entry.ready = entry.charges >= Scalar{1};
  }
  return true;
}

void ItemDatabase::registerItem(const ItemDefinition& definition) {
  if (definition.id.empty()) return;
  items_[definition.id] = definition;
}

bool ItemDatabase::has(const std::string& id) const { return items_.find(id) != items_.end(); }

const ItemDefinition* ItemDatabase::item(const std::string& id) const {
  const auto position = items_.find(id);
  return position == items_.end() ? nullptr : &position->second;
}

std::vector<std::string> ItemDatabase::ids() const {
  std::vector<std::string> out;
  out.reserve(items_.size());
  for (const auto& entry : items_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

std::vector<std::string> ItemDatabase::byCategory(const std::string& category) const {
  std::vector<std::string> out;
  for (const auto& entry : items_) {
    if (entry.second.category == category) out.push_back(entry.first);
  }
  std::sort(out.begin(), out.end());
  return out;
}

void ItemDatabase::clear() { items_.clear(); }

Inventory::Inventory(int capacity, const ItemDatabase* database)
    : capacity_(b2d::maxOf(capacity, 0)), database_(database) {
  slots_.resize(static_cast<std::size_t>(capacity_));
  for (int index = 0; index < capacity_; ++index) slots_[static_cast<std::size_t>(index)].index = index;
}

void Inventory::setCapacity(int capacity) {
  capacity_ = b2d::maxOf(capacity, 0);
  slots_.resize(static_cast<std::size_t>(capacity_));
  for (int index = 0; index < capacity_; ++index) slots_[static_cast<std::size_t>(index)].index = index;
}

int Inventory::maxStackOf(const std::string& itemId) const {
  if (database_ == nullptr) return 1;
  const ItemDefinition* definition = database_->item(itemId);
  return definition == nullptr ? 1 : b2d::maxOf(definition->maxStack, 1);
}

bool Inventory::accepts(const std::string& itemId) const {
  if (database_ == nullptr) return true;
  const ItemDefinition* definition = database_->item(itemId);
  if (definition == nullptr) return true;
  return !filter_ || filter_(*definition);
}

void Inventory::notify() {
  if (onChanged_) onChanged_();
}

int Inventory::add(const std::string& itemId, int quantity) {
  if (itemId.empty() || quantity <= 0 || !accepts(itemId)) return 0;
  const int stackLimit = maxStackOf(itemId);
  int remaining = quantity;
  for (auto& slot : slots_) {
    if (remaining <= 0) break;
    if (slot.stack.itemId != itemId) continue;
    const int space = stackLimit - slot.stack.quantity;
    if (space <= 0) continue;
    const int moved = b2d::minOf(space, remaining);
    slot.stack.quantity += moved;
    remaining -= moved;
  }
  for (auto& slot : slots_) {
    if (remaining <= 0) break;
    if (!slot.empty()) continue;
    const int moved = b2d::minOf(stackLimit, remaining);
    slot.stack.itemId = itemId;
    slot.stack.quantity = moved;
    remaining -= moved;
  }
  const int added = quantity - remaining;
  if (added > 0) notify();
  return added;
}

int Inventory::remove(const std::string& itemId, int quantity) {
  if (itemId.empty() || quantity <= 0) return 0;
  int remaining = quantity;
  for (auto& slot : slots_) {
    if (remaining <= 0) break;
    if (slot.stack.itemId != itemId) continue;
    const int taken = b2d::minOf(slot.stack.quantity, remaining);
    slot.stack.quantity -= taken;
    remaining -= taken;
    if (slot.stack.quantity <= 0) slot.stack = ItemStack{};
  }
  const int removed = quantity - remaining;
  if (removed > 0) notify();
  return removed;
}

int Inventory::count(const std::string& itemId) const {
  int total = 0;
  for (const auto& slot : slots_) {
    if (slot.stack.itemId == itemId) total += slot.stack.quantity;
  }
  return total;
}

bool Inventory::has(const std::string& itemId, int quantity) const { return count(itemId) >= quantity; }

bool Inventory::contains(const std::string& itemId) const { return count(itemId) > 0; }

bool Inventory::transferTo(Inventory& target, const std::string& itemId, int quantity) {
  const int available = count(itemId);
  if (available < quantity || quantity <= 0) return false;
  const int added = target.add(itemId, quantity);
  if (added <= 0) return false;
  (void)remove(itemId, added);
  return added == quantity;
}

bool Inventory::swap(int first, int second) {
  if (first < 0 || second < 0 || first >= capacity_ || second >= capacity_) return false;
  std::swap(slots_[static_cast<std::size_t>(first)].stack, slots_[static_cast<std::size_t>(second)].stack);
  notify();
  return true;
}

bool Inventory::moveTo(int from, int to) {
  if (from == to) return false;
  if (from < 0 || to < 0 || from >= capacity_ || to >= capacity_) return false;
  InventorySlot& source = slots_[static_cast<std::size_t>(from)];
  InventorySlot& target = slots_[static_cast<std::size_t>(to)];
  if (source.empty()) return false;
  if (target.empty()) {
    target.stack = source.stack;
    source.stack = ItemStack{};
    notify();
    return true;
  }
  if (target.stack.itemId == source.stack.itemId) {
    const int stackLimit = maxStackOf(source.stack.itemId);
    const int space = stackLimit - target.stack.quantity;
    const int moved = b2d::minOf(space, source.stack.quantity);
    target.stack.quantity += moved;
    source.stack.quantity -= moved;
    if (source.stack.quantity <= 0) source.stack = ItemStack{};
    if (moved > 0) notify();
    return moved > 0;
  }
  return swap(from, to);
}

bool Inventory::split(int index, int quantity) {
  if (index < 0 || index >= capacity_ || quantity <= 0) return false;
  InventorySlot& source = slots_[static_cast<std::size_t>(index)];
  if (source.stack.quantity <= quantity) return false;
  for (auto& slot : slots_) {
    if (!slot.empty()) continue;
    slot.stack.itemId = source.stack.itemId;
    slot.stack.quantity = quantity;
    slot.stack.modifiers = source.stack.modifiers;
    source.stack.quantity -= quantity;
    notify();
    return true;
  }
  return false;
}

const InventorySlot* Inventory::slot(int index) const {
  if (index < 0 || index >= capacity_) return nullptr;
  return &slots_[static_cast<std::size_t>(index)];
}

std::vector<InventorySlot> Inventory::slots() const { return slots_; }

std::vector<InventorySlot> Inventory::used() const {
  std::vector<InventorySlot> out;
  for (const auto& slot : slots_) {
    if (!slot.empty()) out.push_back(slot);
  }
  return out;
}

int Inventory::usedSlots() const {
  int total = 0;
  for (const auto& slot : slots_) {
    if (!slot.empty()) ++total;
  }
  return total;
}

int Inventory::freeSlots() const { return capacity_ - usedSlots(); }

int Inventory::totalItems() const {
  int total = 0;
  for (const auto& slot : slots_) total += slot.stack.quantity;
  return total;
}

Scalar Inventory::totalWeight() const {
  if (database_ == nullptr) return Scalar{0};
  Scalar total = Scalar{0};
  for (const auto& slot : slots_) {
    if (slot.empty()) continue;
    const ItemDefinition* definition = database_->item(slot.stack.itemId);
    if (definition == nullptr) continue;
    total += definition->weight * static_cast<Scalar>(slot.stack.quantity);
  }
  return total;
}

Scalar Inventory::totalValue() const {
  if (database_ == nullptr) return Scalar{0};
  Scalar total = Scalar{0};
  for (const auto& slot : slots_) {
    if (slot.empty()) continue;
    const ItemDefinition* definition = database_->item(slot.stack.itemId);
    if (definition == nullptr) continue;
    total += definition->value * static_cast<Scalar>(slot.stack.quantity);
  }
  return total;
}

bool Inventory::full() const { return freeSlots() == 0; }

bool Inventory::empty() const { return usedSlots() == 0; }

void Inventory::clear() {
  for (auto& slot : slots_) slot.stack = ItemStack{};
  notify();
}

void Inventory::sort(bool byName) {
  std::vector<InventorySlot> filled;
  for (const auto& slot : slots_) {
    if (!slot.empty()) filled.push_back(slot);
  }
  std::sort(filled.begin(), filled.end(), [byName](const InventorySlot& left, const InventorySlot& right) {
    if (byName) return left.stack.itemId < right.stack.itemId;
    return left.stack.quantity > right.stack.quantity;
  });
  for (auto& slot : slots_) slot.stack = ItemStack{};
  for (std::size_t index = 0; index < filled.size(); ++index) {
    slots_[index].stack = filled[index].stack;
  }
  notify();
}

SaveValue Inventory::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["capacity"] = SaveValue::makeNumber(capacity_);
  SaveValue items = SaveValue::makeArray();
  for (const auto& slot : slots_) {
    if (slot.empty()) continue;
    SaveValue node = SaveValue::makeObject();
    node["index"] = SaveValue::makeNumber(slot.index);
    node["item"] = SaveValue::makeString(slot.stack.itemId);
    node["quantity"] = SaveValue::makeNumber(slot.stack.quantity);
    node["modifiers"] = mapToValue(slot.stack.modifiers);
    items.push(std::move(node));
  }
  out["items"] = std::move(items);
  return out;
}

bool Inventory::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  setCapacity(static_cast<int>(value["capacity"].asNumber(capacity_)));
  for (auto& slot : slots_) slot.stack = ItemStack{};
  for (const auto& node : value["items"].array) {
    const int index = static_cast<int>(node["index"].asNumber(-1.0));
    const std::string itemId = node["item"].asString();
    const int quantity = static_cast<int>(node["quantity"].asNumber(0.0));
    if (index < 0 || index >= capacity_ || itemId.empty() || quantity <= 0) continue;
    slots_[static_cast<std::size_t>(index)].stack.itemId = itemId;
    slots_[static_cast<std::size_t>(index)].stack.quantity = quantity;
    slots_[static_cast<std::size_t>(index)].stack.modifiers = valueToMap(node["modifiers"]);
  }
  notify();
  return true;
}

EquipmentStats EquipmentStats::operator+(const EquipmentStats& other) const noexcept {
  EquipmentStats out = *this;
  out.attack += other.attack;
  out.defense += other.defense;
  out.health += other.health;
  out.speed += other.speed;
  out.criticalChance += other.criticalChance;
  out.weight += other.weight;
  return out;
}

EquipmentStats EquipmentStats::operator-(const EquipmentStats& other) const noexcept {
  EquipmentStats out = *this;
  out.attack -= other.attack;
  out.defense -= other.defense;
  out.health -= other.health;
  out.speed -= other.speed;
  out.criticalChance -= other.criticalChance;
  out.weight -= other.weight;
  return out;
}

const char* Equipment::nameOf(EquipmentSlot slot) noexcept {
  switch (slot) {
    case EquipmentSlot::Head: return "head";
    case EquipmentSlot::Chest: return "chest";
    case EquipmentSlot::Legs: return "legs";
    case EquipmentSlot::Feet: return "feet";
    case EquipmentSlot::MainHand: return "main_hand";
    case EquipmentSlot::OffHand: return "off_hand";
    case EquipmentSlot::Ring: return "ring";
    case EquipmentSlot::Amulet: return "amulet";
    default: return "unknown";
  }
}

bool Equipment::equip(const EquipmentItem& item) {
  if (item.itemId.empty() || item.level < levelRequirement_ || !slotEnabled(item.slot)) return false;
  equipped_[item.slot] = item;
  if (onChanged_) onChanged_(item.slot, &equipped_[item.slot]);
  return true;
}

bool Equipment::unequip(EquipmentSlot slot) {
  const auto position = equipped_.find(slot);
  if (position == equipped_.end()) return false;
  equipped_.erase(position);
  if (onChanged_) onChanged_(slot, nullptr);
  return true;
}

bool Equipment::swap(const EquipmentItem& item, EquipmentItem& out) {
  if (item.itemId.empty() || item.level < levelRequirement_ || !slotEnabled(item.slot)) return false;
  const auto position = equipped_.find(item.slot);
  if (position == equipped_.end()) {
    equipped_[item.slot] = item;
    if (onChanged_) onChanged_(item.slot, &equipped_[item.slot]);
    return true;
  }
  out = position->second;
  position->second = item;
  if (onChanged_) onChanged_(item.slot, &position->second);
  return true;
}

bool Equipment::has(EquipmentSlot slot) const { return equipped_.find(slot) != equipped_.end(); }

const EquipmentItem* Equipment::get(EquipmentSlot slot) const {
  const auto position = equipped_.find(slot);
  return position == equipped_.end() ? nullptr : &position->second;
}

std::vector<EquipmentItem> Equipment::items() const {
  std::vector<EquipmentItem> out;
  out.reserve(equipped_.size());
  for (const auto& entry : equipped_) out.push_back(entry.second);
  return out;
}

EquipmentStats Equipment::totalStats() const {
  EquipmentStats total;
  for (const auto& entry : equipped_) total = total + entry.second.stats;
  return total;
}

std::vector<std::string> Equipment::activeEffects() const {
  std::vector<std::string> out;
  for (const auto& entry : equipped_) {
    for (const auto& effect : entry.second.effects) {
      if (std::find(out.begin(), out.end(), effect) == out.end()) out.push_back(effect);
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

int Equipment::equippedCount() const { return static_cast<int>(equipped_.size()); }

void Equipment::clear() { equipped_.clear(); }

void Equipment::setSlotEnabled(EquipmentSlot slot, bool enabled) { disabled_[slot] = !enabled; }

bool Equipment::slotEnabled(EquipmentSlot slot) const {
  const auto position = disabled_.find(slot);
  return position == disabled_.end() ? true : !position->second;
}

SaveValue Equipment::serialize() const {
  SaveValue out = SaveValue::makeArray();
  for (const auto& entry : equipped_) {
    SaveValue node = SaveValue::makeObject();
    node["item"] = SaveValue::makeString(entry.second.itemId);
    node["slot"] = SaveValue::makeNumber(static_cast<double>(static_cast<int>(entry.second.slot)));
    node["level"] = SaveValue::makeNumber(entry.second.level);
    node["attack"] = SaveValue::makeNumber(entry.second.stats.attack);
    node["defense"] = SaveValue::makeNumber(entry.second.stats.defense);
    node["health"] = SaveValue::makeNumber(entry.second.stats.health);
    node["speed"] = SaveValue::makeNumber(entry.second.stats.speed);
    node["criticalChance"] = SaveValue::makeNumber(entry.second.stats.criticalChance);
    node["weight"] = SaveValue::makeNumber(entry.second.stats.weight);
    node["effects"] = stringsToValue(entry.second.effects);
    out.push(std::move(node));
  }
  return out;
}

bool Equipment::deserialize(const SaveValue& value) {
  if (!value.isArray()) return false;
  equipped_.clear();
  for (const auto& node : value.array) {
    EquipmentItem item;
    item.itemId = node["item"].asString();
    if (item.itemId.empty()) continue;
    item.slot = static_cast<EquipmentSlot>(static_cast<int>(node["slot"].asNumber(0.0)));
    item.level = static_cast<int>(node["level"].asNumber(1.0));
    item.stats.attack = static_cast<Scalar>(node["attack"].asNumber(0.0));
    item.stats.defense = static_cast<Scalar>(node["defense"].asNumber(0.0));
    item.stats.health = static_cast<Scalar>(node["health"].asNumber(0.0));
    item.stats.speed = static_cast<Scalar>(node["speed"].asNumber(0.0));
    item.stats.criticalChance = static_cast<Scalar>(node["criticalChance"].asNumber(0.0));
    item.stats.weight = static_cast<Scalar>(node["weight"].asNumber(0.0));
    item.effects = valueToStrings(node["effects"]);
    equipped_[item.slot] = item;
  }
  return true;
}

void LootSystem::registerTable(const LootTable& table) {
  if (table.id.empty()) return;
  tables_[table.id] = table;
}

bool LootSystem::has(const std::string& id) const { return tables_.find(id) != tables_.end(); }

const LootTable* LootSystem::table(const std::string& id) const {
  const auto position = tables_.find(id);
  return position == tables_.end() ? nullptr : &position->second;
}

std::vector<std::string> LootSystem::tables() const {
  std::vector<std::string> out;
  out.reserve(tables_.size());
  for (const auto& entry : tables_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

Scalar LootSystem::nextRandom() {
  state_ = mixBits(state_ == 0u ? seed_ : state_);
  return static_cast<Scalar>(state_ % 100000u) / static_cast<Scalar>(100000);
}

LootResult LootSystem::roll(const std::string& id, Scalar luck) {
  const LootTable* found = table(id);
  if (found == nullptr) return LootResult{};
  return rollTable(*found, luck);
}

LootResult LootSystem::rollTable(const LootTable& table, Scalar luck) {
  LootResult result;
  if (table.chanceNone > epsilon && nextRandom() < table.chanceNone) return result;
  const int rolls = b2d::maxOf(table.rolls, 1);
  for (int roll = 0; roll < rolls; ++roll) {
    for (const auto& entry : table.entries) {
      const Scalar chance = entry.guaranteed ? Scalar{1} : clamp01(entry.chance + luck * table.luckScale);
      if (!entry.guaranteed && nextRandom() > chance) continue;
      const int minimum = b2d::maxOf(entry.minimum, 1);
      const int maximum = b2d::maxOf(entry.maximum, minimum);
      const int span = maximum - minimum + 1;
      const int quantity = minimum + static_cast<int>(nextRandom() * static_cast<Scalar>(span)) % span;
      if (table.unique) {
        const bool present = std::any_of(result.items.begin(), result.items.end(),
                                         [&entry](const ItemStack& stack) { return stack.itemId == entry.itemId; });
        if (present) continue;
      }
      auto position = std::find_if(result.items.begin(), result.items.end(),
                                   [&entry](const ItemStack& stack) { return stack.itemId == entry.itemId; });
      if (position != result.items.end()) {
        position->quantity += quantity;
      } else {
        ItemStack stack;
        stack.itemId = entry.itemId;
        stack.quantity = quantity;
        result.items.push_back(std::move(stack));
      }
    }
  }
  result.empty = result.items.empty();
  result.weight = static_cast<Scalar>(result.items.size());
  return result;
}

LootResult LootSystem::rollMany(const std::vector<std::string>& ids, Scalar luck) {
  LootResult merged;
  for (const auto& id : ids) {
    const LootResult single = roll(id, luck);
    for (const auto& stack : single.items) {
      auto position = std::find_if(merged.items.begin(), merged.items.end(),
                                   [&stack](const ItemStack& existing) { return existing.itemId == stack.itemId; });
      if (position != merged.items.end()) {
        position->quantity += stack.quantity;
      } else {
        merged.items.push_back(stack);
      }
    }
  }
  merged.empty = merged.items.empty();
  merged.weight = static_cast<Scalar>(merged.items.size());
  return merged;
}

bool LootSystem::grant(const LootResult& result, Inventory& inventory) {
  bool granted = false;
  for (const auto& stack : result.items) {
    if (inventory.add(stack.itemId, stack.quantity) > 0) granted = true;
  }
  return granted;
}

SaveValue LootSystem::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["seed"] = SaveValue::makeNumber(seed_);
  out["state"] = SaveValue::makeNumber(state_);
  return out;
}

bool LootSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  seed_ = static_cast<std::uint32_t>(value["seed"].asNumber(static_cast<double>(seed_)));
  state_ = static_cast<std::uint32_t>(value["state"].asNumber(static_cast<double>(state_)));
  return true;
}

void GameplayCheckpointSystem::registerCheckpoint(const CheckpointData& data) {
  if (data.id.empty()) return;
  CheckpointData stored = data;
  auto position = checkpoints_.find(data.id);
  if (position != checkpoints_.end()) stored.reached = position->second.reached;
  checkpoints_[data.id] = stored;
}

bool GameplayCheckpointSystem::has(const std::string& id) const { return checkpoints_.find(id) != checkpoints_.end(); }

const CheckpointData* GameplayCheckpointSystem::checkpoint(const std::string& id) const {
  const auto position = checkpoints_.find(id);
  return position == checkpoints_.end() ? nullptr : &position->second;
}

bool GameplayCheckpointSystem::reach(const std::string& id) {
  const auto position = checkpoints_.find(id);
  if (position == checkpoints_.end()) return false;
  position->second.reached = true;
  position->second.timestamp = clock_ ? clock_() : 0.0;
  latest_ = id;
  if (onReach_) onReach_(position->second);
  return true;
}

bool GameplayCheckpointSystem::reached(const std::string& id) const {
  const auto position = checkpoints_.find(id);
  return position != checkpoints_.end() && position->second.reached;
}

std::string GameplayCheckpointSystem::latest() const { return latest_; }

const CheckpointData* GameplayCheckpointSystem::latestData() const { return latest_.empty() ? nullptr : checkpoint(latest_); }

bool GameplayCheckpointSystem::restore(const std::string& id) {
  const auto position = checkpoints_.find(id);
  if (position == checkpoints_.end()) return false;
  if (onRestore_) onRestore_(position->second);
  return true;
}

bool GameplayCheckpointSystem::restoreLatest() {
  if (latest_.empty()) return false;
  return restore(latest_);
}

std::vector<CheckpointData> GameplayCheckpointSystem::all() const {
  std::vector<CheckpointData> out;
  out.reserve(checkpoints_.size());
  for (const auto& entry : checkpoints_) out.push_back(entry.second);
  return out;
}

int GameplayCheckpointSystem::reachedCount() const {
  int total = 0;
  for (const auto& entry : checkpoints_) {
    if (entry.second.reached) ++total;
  }
  return total;
}

void GameplayCheckpointSystem::clear() {
  checkpoints_.clear();
  latest_.clear();
}

SaveValue GameplayCheckpointSystem::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["latest"] = SaveValue::makeString(latest_);
  SaveValue entries = SaveValue::makeArray();
  for (const auto& entry : checkpoints_) {
    SaveValue node = SaveValue::makeObject();
    node["id"] = SaveValue::makeString(entry.second.id);
    node["scene"] = SaveValue::makeString(entry.second.scene);
    node["position"] = vecToValue(entry.second.position);
    node["health"] = SaveValue::makeNumber(entry.second.health);
    node["label"] = SaveValue::makeString(entry.second.label);
    node["timestamp"] = SaveValue::makeNumber(entry.second.timestamp);
    node["reached"] = SaveValue::makeBool(entry.second.reached);
    node["values"] = mapToValue(entry.second.values);
    entries.push(std::move(node));
  }
  out["checkpoints"] = std::move(entries);
  return out;
}

bool GameplayCheckpointSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  checkpoints_.clear();
  latest_ = value["latest"].asString();
  for (const auto& node : value["checkpoints"].array) {
    CheckpointData data;
    data.id = node["id"].asString();
    if (data.id.empty()) continue;
    data.scene = node["scene"].asString();
    data.position = valueToVec(node["position"]);
    data.health = static_cast<Scalar>(node["health"].asNumber(0.0));
    data.label = node["label"].asString();
    data.timestamp = node["timestamp"].asNumber(0.0);
    data.reached = node["reached"].asBool(false);
    data.values = valueToMap(node["values"]);
    checkpoints_[data.id] = data;
  }
  return true;
}

void AchievementSystem::registerAchievement(const Achievement& achievement) {
  if (achievement.id.empty()) return;
  achievements_[achievement.id] = achievement;
  if (progress_.find(achievement.id) == progress_.end()) {
    AchievementProgress state;
    state.id = achievement.id;
    state.target = b2d::maxOf(achievement.target, Scalar{1});
    progress_[achievement.id] = state;
  }
}

bool AchievementSystem::has(const std::string& id) const { return achievements_.find(id) != achievements_.end(); }

const Achievement* AchievementSystem::achievement(const std::string& id) const {
  const auto position = achievements_.find(id);
  return position == achievements_.end() ? nullptr : &position->second;
}

bool AchievementSystem::progress(const std::string& id, Scalar amount) {
  if (!has(id) || amount <= epsilon) return false;
  AchievementProgress& state = progress_[id];
  if (state.unlocked) return false;
  state.progress = b2d::minOf(state.progress + amount, state.target);
  if (onProgress_) onProgress_(state);
  if (state.progress >= state.target) return unlock(id);
  return false;
}

bool AchievementSystem::setProgress(const std::string& id, Scalar value) {
  if (!has(id)) return false;
  AchievementProgress& state = progress_[id];
  if (state.unlocked) return false;
  state.progress = b2d::clamp(value, Scalar{0}, state.target);
  if (onProgress_) onProgress_(state);
  if (state.progress >= state.target) return unlock(id);
  return false;
}

bool AchievementSystem::unlock(const std::string& id) {
  const Achievement* definition = achievement(id);
  if (definition == nullptr) return false;
  AchievementProgress& state = progress_[id];
  if (state.unlocked) return false;
  state.unlocked = true;
  state.progress = state.target;
  state.unlockedAt = clock_ ? clock_() : 0.0;
  if (onUnlock_) onUnlock_(*definition);
  return true;
}

bool AchievementSystem::unlocked(const std::string& id) const {
  const auto position = progress_.find(id);
  return position != progress_.end() && position->second.unlocked;
}

AchievementProgress AchievementSystem::state(const std::string& id) const {
  const auto position = progress_.find(id);
  if (position != progress_.end()) return position->second;
  AchievementProgress empty;
  empty.id = id;
  return empty;
}

std::vector<AchievementProgress> AchievementSystem::states() const {
  std::vector<AchievementProgress> out;
  out.reserve(progress_.size());
  for (const auto& entry : progress_) out.push_back(entry.second);
  return out;
}

std::vector<AchievementProgress> AchievementSystem::unlockedList() const {
  std::vector<AchievementProgress> out;
  for (const auto& entry : progress_) {
    if (entry.second.unlocked) out.push_back(entry.second);
  }
  return out;
}

int AchievementSystem::unlockedCount() const {
  int total = 0;
  for (const auto& entry : progress_) {
    if (entry.second.unlocked) ++total;
  }
  return total;
}

int AchievementSystem::totalPoints() const {
  int total = 0;
  for (const auto& entry : progress_) {
    if (!entry.second.unlocked) continue;
    const Achievement* definition = achievement(entry.first);
    if (definition != nullptr) total += definition->points;
  }
  return total;
}

int AchievementSystem::maximumPoints() const {
  int total = 0;
  for (const auto& entry : achievements_) total += entry.second.points;
  return total;
}

Scalar AchievementSystem::completion() const {
  if (achievements_.empty()) return Scalar{1};
  return static_cast<Scalar>(unlockedCount()) / static_cast<Scalar>(achievements_.size());
}

void AchievementSystem::reset() {
  for (auto& entry : progress_) {
    entry.second.progress = Scalar{0};
    entry.second.unlocked = false;
    entry.second.unlockedAt = 0.0;
  }
}

SaveValue AchievementSystem::serialize() const {
  SaveValue out = SaveValue::makeArray();
  for (const auto& entry : progress_) {
    SaveValue node = SaveValue::makeObject();
    node["id"] = SaveValue::makeString(entry.second.id);
    node["progress"] = SaveValue::makeNumber(entry.second.progress);
    node["target"] = SaveValue::makeNumber(entry.second.target);
    node["unlocked"] = SaveValue::makeBool(entry.second.unlocked);
    node["unlockedAt"] = SaveValue::makeNumber(entry.second.unlockedAt);
    out.push(std::move(node));
  }
  return out;
}

bool AchievementSystem::deserialize(const SaveValue& value) {
  if (!value.isArray()) return false;
  for (const auto& node : value.array) {
    const std::string id = node["id"].asString();
    if (id.empty()) continue;
    AchievementProgress& state = progress_[id];
    state.id = id;
    state.progress = static_cast<Scalar>(node["progress"].asNumber(0.0));
    state.target = static_cast<Scalar>(node["target"].asNumber(1.0));
    state.unlocked = node["unlocked"].asBool(false);
    state.unlockedAt = node["unlockedAt"].asNumber(0.0);
  }
  return true;
}

void DialogueSystem::registerDialogue(const std::string& id, const std::vector<DialogueNode>& nodes) {
  if (id.empty() || nodes.empty()) return;
  dialogues_[id] = nodes;
}

bool DialogueSystem::has(const std::string& id) const { return dialogues_.find(id) != dialogues_.end(); }

std::vector<std::string> DialogueSystem::dialogues() const {
  std::vector<std::string> out;
  out.reserve(dialogues_.size());
  for (const auto& entry : dialogues_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

const DialogueNode* DialogueSystem::node(const std::string& dialogue, const std::string& nodeId) const {
  const auto position = dialogues_.find(dialogue);
  if (position == dialogues_.end()) return nullptr;
  for (const auto& entry : position->second) {
    if (entry.id == nodeId) return &entry;
  }
  return nullptr;
}

bool DialogueSystem::start(const std::string& id, const std::string& entry) {
  const auto position = dialogues_.find(id);
  if (position == dialogues_.end() || position->second.empty()) return false;
  session_ = DialogueSession{};
  session_.dialogue = id;
  session_.node = entry.empty() ? position->second.front().id : entry;
  const DialogueNode* current = node(id, session_.node);
  if (current == nullptr) {
    session_ = DialogueSession{};
    return false;
  }
  if (onNode_) onNode_(*current);
  if (!current->action.empty() && onAction_) onAction_(current->action);
  return true;
}

bool DialogueSystem::advance() {
  if (!active()) return false;
  const DialogueNode* current = this->current();
  if (current == nullptr || current->end || current->next.empty()) {
    end();
    return false;
  }
  return jump(current->next.front());
}

bool DialogueSystem::choose(int index) {
  if (!active()) return false;
  const DialogueNode* current = this->current();
  if (current == nullptr || index < 0 || static_cast<std::size_t>(index) >= current->choices.size()) return false;
  if (onChoice_) onChoice_(session_.dialogue, index);
  session_.choice = index;
  if (static_cast<std::size_t>(index) >= current->next.size()) {
    end();
    return false;
  }
  return jump(current->next[static_cast<std::size_t>(index)]);
}

bool DialogueSystem::jump(const std::string& nodeId) {
  if (!active()) return false;
  const DialogueNode* target = node(session_.dialogue, nodeId);
  if (target == nullptr) {
    end();
    return false;
  }
  session_.node = nodeId;
  session_.choice = -1;
  if (onNode_) onNode_(*target);
  if (!target->action.empty() && onAction_) onAction_(target->action);
  if (target->end) session_.finished = true;
  return true;
}

void DialogueSystem::end() {
  if (!active()) return;
  const std::string id = session_.dialogue;
  session_ = DialogueSession{};
  if (onEnd_) onEnd_(id);
}

const DialogueNode* DialogueSystem::current() const {
  if (!active()) return nullptr;
  return node(session_.dialogue, session_.node);
}

std::vector<std::string> DialogueSystem::choices() const {
  const DialogueNode* currentNode = current();
  return currentNode == nullptr ? std::vector<std::string>{} : currentNode->choices;
}

Scalar DialogueSystem::variable(const std::string& name) const {
  const auto position = variables_.find(name);
  return position == variables_.end() ? Scalar{0} : position->second;
}

bool DialogueSystem::evaluate(const std::string& condition) const { return parseCondition(condition, variables_); }

SaveValue DialogueSystem::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["dialogue"] = SaveValue::makeString(session_.dialogue);
  out["node"] = SaveValue::makeString(session_.node);
  out["choice"] = SaveValue::makeNumber(session_.choice);
  out["finished"] = SaveValue::makeBool(session_.finished);
  out["variables"] = mapToValue(variables_);
  return out;
}

bool DialogueSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  session_.dialogue = value["dialogue"].asString();
  session_.node = value["node"].asString();
  session_.choice = static_cast<int>(value["choice"].asNumber(-1.0));
  session_.finished = value["finished"].asBool(false);
  variables_ = valueToMap(value["variables"]);
  return true;
}

bool InteractionSystem::add(const InteractionTarget& target) {
  if (target.id.empty()) return false;
  targets_[target.id] = target;
  return true;
}

bool InteractionSystem::remove(const std::string& id) {
  used_.erase(id);
  return targets_.erase(id) > 0u;
}

bool InteractionSystem::has(const std::string& id) const { return targets_.find(id) != targets_.end(); }

const InteractionTarget* InteractionSystem::get(const std::string& id) const {
  const auto position = targets_.find(id);
  return position == targets_.end() ? nullptr : &position->second;
}

std::vector<InteractionTarget> InteractionSystem::all() const {
  std::vector<InteractionTarget> out;
  out.reserve(targets_.size());
  for (const auto& entry : targets_) out.push_back(entry.second);
  return out;
}

void InteractionSystem::clear() {
  targets_.clear();
  used_.clear();
  inside_.clear();
}

bool InteractionSystem::eligible(const InteractionTarget& target) const {
  if (!target.enabled) return false;
  if (target.once && used(target.id)) return false;
  if (filter_ && !filter_(target)) return false;
  return true;
}

std::vector<InteractionTarget> InteractionSystem::nearby() const {
  std::vector<InteractionTarget> out;
  for (const auto& entry : targets_) {
    if (!eligible(entry.second)) continue;
    const Scalar radius = entry.second.radius <= epsilon ? range_ : entry.second.radius;
    if ((entry.second.position - origin_).length() <= radius) out.push_back(entry.second);
  }
  std::sort(out.begin(), out.end(), [this](const InteractionTarget& left, const InteractionTarget& right) {
    return (left.position - origin_).length() < (right.position - origin_).length();
  });
  return out;
}

std::string InteractionSystem::best() {
  const std::vector<InteractionTarget> candidates = nearby();
  if (candidates.empty()) {
    if (!inside_.empty() && onExit_) {
      const InteractionTarget* previous = get(inside_);
      if (previous != nullptr) onExit_(*previous);
    }
    inside_.clear();
    return {};
  }
  const std::string chosen = candidates.front().id;
  if (chosen != inside_) {
    if (!inside_.empty() && onExit_) {
      const InteractionTarget* previous = get(inside_);
      if (previous != nullptr) onExit_(*previous);
    }
    if (onEnter_) onEnter_(candidates.front());
    inside_ = chosen;
  }
  return chosen;
}

std::string InteractionSystem::prompt() {
  const std::string chosen = best();
  if (chosen.empty()) return {};
  const InteractionTarget* target = get(chosen);
  return target == nullptr ? std::string{} : target->prompt;
}

bool InteractionSystem::interact() {
  const std::string chosen = best();
  if (chosen.empty()) return false;
  return interact(chosen);
}

bool InteractionSystem::interact(const std::string& id) {
  const auto position = targets_.find(id);
  if (position == targets_.end() || !eligible(position->second)) return false;
  used_[id] = true;
  if (onInteract_) onInteract_(position->second);
  return true;
}

bool InteractionSystem::used(const std::string& id) const {
  const auto position = used_.find(id);
  return position != used_.end() && position->second;
}

SaveValue InteractionSystem::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["origin"] = vecToValue(origin_);
  out["range"] = SaveValue::makeNumber(range_);
  SaveValue used = SaveValue::makeArray();
  for (const auto& entry : used_) {
    if (!entry.second) continue;
    used.push(SaveValue::makeString(entry.first));
  }
  out["used"] = std::move(used);
  return out;
}

bool InteractionSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  origin_ = valueToVec(value["origin"], origin_);
  range_ = static_cast<Scalar>(value["range"].asNumber(static_cast<double>(range_)));
  used_.clear();
  for (const auto& id : value["used"].array) {
    if (id.isString()) used_[id.string] = true;
  }
  return true;
}

void BuffSystem::registerBuff(const BuffDefinition& definition) {
  if (definition.id.empty()) return;
  definitions_[definition.id] = definition;
}

bool BuffSystem::has(const std::string& id) const { return definitions_.find(id) != definitions_.end(); }

const BuffDefinition* BuffSystem::buff(const std::string& id) const {
  const auto position = definitions_.find(id);
  return position == definitions_.end() ? nullptr : &position->second;
}

std::vector<std::string> BuffSystem::buffs() const {
  std::vector<std::string> out;
  out.reserve(definitions_.size());
  for (const auto& entry : definitions_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

bool BuffSystem::apply(const std::string& id, const std::string& source, int stacks) {
  const BuffDefinition* definitionValue = buff(id);
  if (definitionValue == nullptr) return false;
  auto position = active_.find(id);
  if (position == active_.end()) {
    StatusEffectInstance instance;
    instance.id = id;
    instance.duration = definitionValue->duration;
    instance.remaining = definitionValue->duration;
    instance.stacks = static_cast<int>(
        b2d::clamp(static_cast<Scalar>(stacks), Scalar{1}, static_cast<Scalar>(b2d::maxOf(definitionValue->maxStacks, 1))));
    instance.source = source;
    active_[id] = instance;
    return true;
  }
  position->second.stacks =
      b2d::minOf(position->second.stacks + b2d::maxOf(stacks, 1), b2d::maxOf(definitionValue->maxStacks, 1));
  position->second.remaining = definitionValue->duration;
  return true;
}

bool BuffSystem::remove(const std::string& id) { return active_.erase(id) > 0u; }

bool BuffSystem::removeAll(bool debuffsOnly) {
  if (!debuffsOnly) {
    const bool had = !active_.empty();
    active_.clear();
    return had;
  }
  bool removed = false;
  for (auto iterator = active_.begin(); iterator != active_.end();) {
    const BuffDefinition* definitionValue = buff(iterator->first);
    if (definitionValue != nullptr && definitionValue->debuff) {
      iterator = active_.erase(iterator);
      removed = true;
    } else {
      ++iterator;
    }
  }
  return removed;
}

bool BuffSystem::hasActive(const std::string& id) const { return active_.find(id) != active_.end(); }

int BuffSystem::stacks(const std::string& id) const {
  const auto position = active_.find(id);
  return position == active_.end() ? 0 : position->second.stacks;
}

void BuffSystem::update(Scalar deltaTime, HealthComponent* health) {
  if (deltaTime <= epsilon) return;
  std::vector<std::string> expired;
  for (auto& entry : active_) {
    entry.second.remaining -= deltaTime;
    const BuffDefinition* definitionValue = buff(entry.first);
    if (definitionValue == nullptr) {
      expired.push_back(entry.first);
      continue;
    }
    if (health != nullptr && definitionValue->damagePerSecond > epsilon) {
      DamageInfo info;
      info.amount = definitionValue->damagePerSecond * deltaTime * static_cast<Scalar>(entry.second.stacks);
      info.type = definitionValue->damageType;
      info.ignoreDefense = true;
      info.cause = entry.first;
      (void)health->apply(info);
    }
    if (entry.second.remaining <= epsilon) expired.push_back(entry.first);
  }
  for (const auto& id : expired) {
    active_.erase(id);
    if (onExpire_) onExpire_(id);
  }
}

void BuffSystem::clear() { active_.clear(); }

Scalar BuffSystem::attackMultiplier() const {
  Scalar total = Scalar{1};
  for (const auto& entry : active_) {
    const BuffDefinition* definitionValue = buff(entry.first);
    if (definitionValue == nullptr) continue;
    total *= std::pow(definitionValue->attackMultiplier, static_cast<Scalar>(entry.second.stacks));
  }
  return total;
}

Scalar BuffSystem::defenseMultiplier() const {
  Scalar total = Scalar{1};
  for (const auto& entry : active_) {
    const BuffDefinition* definitionValue = buff(entry.first);
    if (definitionValue == nullptr) continue;
    total *= std::pow(definitionValue->defenseMultiplier, static_cast<Scalar>(entry.second.stacks));
  }
  return total;
}

Scalar BuffSystem::speedMultiplier() const {
  Scalar total = Scalar{1};
  for (const auto& entry : active_) {
    const BuffDefinition* definitionValue = buff(entry.first);
    if (definitionValue == nullptr) continue;
    total *= std::pow(definitionValue->speedMultiplier, static_cast<Scalar>(entry.second.stacks));
  }
  return total;
}

Scalar BuffSystem::flatAttack() const {
  Scalar total = Scalar{0};
  for (const auto& entry : active_) {
    const BuffDefinition* definitionValue = buff(entry.first);
    if (definitionValue == nullptr) continue;
    total += definitionValue->flatAttack * static_cast<Scalar>(entry.second.stacks);
  }
  return total;
}

Scalar BuffSystem::flatDefense() const {
  Scalar total = Scalar{0};
  for (const auto& entry : active_) {
    const BuffDefinition* definitionValue = buff(entry.first);
    if (definitionValue == nullptr) continue;
    total += definitionValue->flatDefense * static_cast<Scalar>(entry.second.stacks);
  }
  return total;
}

Scalar BuffSystem::totalDamagePerSecond() const {
  Scalar total = Scalar{0};
  for (const auto& entry : active_) {
    const BuffDefinition* definitionValue = buff(entry.first);
    if (definitionValue == nullptr) continue;
    total += definitionValue->damagePerSecond * static_cast<Scalar>(entry.second.stacks);
  }
  return total;
}

std::vector<StatusEffectInstance> BuffSystem::active() const {
  std::vector<StatusEffectInstance> out;
  out.reserve(active_.size());
  for (const auto& entry : active_) out.push_back(entry.second);
  return out;
}

SaveValue BuffSystem::serialize() const {
  SaveValue out = SaveValue::makeArray();
  for (const auto& entry : active_) {
    SaveValue node = SaveValue::makeObject();
    node["id"] = SaveValue::makeString(entry.second.id);
    node["remaining"] = SaveValue::makeNumber(entry.second.remaining);
    node["duration"] = SaveValue::makeNumber(entry.second.duration);
    node["stacks"] = SaveValue::makeNumber(entry.second.stacks);
    node["source"] = SaveValue::makeString(entry.second.source);
    out.push(std::move(node));
  }
  return out;
}

bool BuffSystem::deserialize(const SaveValue& value) {
  if (!value.isArray()) return false;
  active_.clear();
  for (const auto& node : value.array) {
    StatusEffectInstance instance;
    instance.id = node["id"].asString();
    if (instance.id.empty()) continue;
    instance.remaining = static_cast<Scalar>(node["remaining"].asNumber(0.0));
    instance.duration = static_cast<Scalar>(node["duration"].asNumber(0.0));
    instance.stacks = static_cast<int>(node["stacks"].asNumber(1.0));
    instance.source = node["source"].asString();
    active_[instance.id] = instance;
  }
  return true;
}

SkillSystem::SkillSystem(CooldownSystem* cooldowns) : cooldowns_(cooldowns) {}

bool SkillSystem::learn(const SkillDefinition& skill) {
  if (skill.id.empty()) return false;
  skills_[skill.id] = skill;
  if (levels_.find(skill.id) == levels_.end()) levels_[skill.id] = 1;
  if (cooldowns_ != nullptr && !cooldowns_->has(skill.id)) {
    cooldowns_->registerCooldown(skill.id, skill.cost.cooldown, static_cast<Scalar>(b2d::maxOf(skill.cost.charges, 1)));
  }
  return true;
}

bool SkillSystem::forget(const std::string& id) {
  levels_.erase(id);
  return skills_.erase(id) > 0u;
}

bool SkillSystem::has(const std::string& id) const { return skills_.find(id) != skills_.end(); }

const SkillDefinition* SkillSystem::skill(const std::string& id) const {
  const auto position = skills_.find(id);
  return position == skills_.end() ? nullptr : &position->second;
}

std::vector<std::string> SkillSystem::skills() const {
  std::vector<std::string> out;
  out.reserve(skills_.size());
  for (const auto& entry : skills_) out.push_back(entry.first);
  std::sort(out.begin(), out.end());
  return out;
}

bool SkillSystem::levelUp(const std::string& id, int amount) {
  const SkillDefinition* definition = skill(id);
  if (definition == nullptr || amount <= 0) return false;
  int& level = levels_[id];
  const int next = b2d::minOf(level + amount, b2d::maxOf(definition->maxLevel, 1));
  if (next == level) return false;
  level = next;
  return true;
}

int SkillSystem::level(const std::string& id) const {
  const auto position = levels_.find(id);
  return position == levels_.end() ? 0 : position->second;
}

bool SkillSystem::ready(const std::string& id) const {
  if (!has(id)) return false;
  if (!globalReady()) return false;
  if (cooldowns_ == nullptr) return true;
  return cooldowns_->ready(id);
}

SkillUseResult SkillSystem::canUse(const std::string& id) const {
  SkillUseResult result;
  result.skill = id;
  const SkillDefinition* definition = skill(id);
  if (definition == nullptr) {
    result.reason = "unknown skill";
    return result;
  }
  if (!globalReady()) {
    result.reason = "global cooldown";
    return result;
  }
  if (cooldowns_ != nullptr && !cooldowns_->ready(id)) {
    result.reason = "cooldown";
    return result;
  }
  if (mana_ < definition->cost.mana) {
    result.reason = "not enough mana";
    return result;
  }
  for (const auto& requirement : definition->requiredBuffs) {
    if (std::find(requiredBuffs_.begin(), requiredBuffs_.end(), requirement) == requiredBuffs_.end()) {
      result.reason = "missing buff " + requirement;
      return result;
    }
  }
  result.used = true;
  return result;
}

SkillUseResult SkillSystem::use(const std::string& id) {
  SkillUseResult result = canUse(id);
  if (!result.used) {
    if (onFail_) onFail_(id, result.reason);
    return result;
  }
  const SkillDefinition* definition = skill(id);
  mana_ = b2d::maxOf(mana_ - definition->cost.mana, Scalar{0});
  result.mana = definition->cost.mana;
  result.health = definition->cost.health;
  if (cooldowns_ != nullptr) (void)cooldowns_->trigger(id);
  globalRemaining_ = globalCooldown_;
  if (onUse_) onUse_(*definition, result);
  return result;
}

void SkillSystem::restoreMana(Scalar amount) { mana_ = b2d::minOf(maximumMana_, mana_ + b2d::maxOf(amount, Scalar{0})); }

void SkillSystem::update(Scalar deltaTime) {
  if (deltaTime <= epsilon) return;
  if (globalRemaining_ > epsilon) globalRemaining_ = b2d::maxOf(globalRemaining_ - deltaTime, Scalar{0});
  if (cooldowns_ != nullptr) cooldowns_->update(deltaTime);
}

SaveValue SkillSystem::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["mana"] = SaveValue::makeNumber(mana_);
  out["maximumMana"] = SaveValue::makeNumber(maximumMana_);
  out["globalCooldown"] = SaveValue::makeNumber(globalCooldown_);
  out["globalRemaining"] = SaveValue::makeNumber(globalRemaining_);
  SaveValue levels = SaveValue::makeObject();
  for (const auto& entry : levels_) levels[entry.first] = SaveValue::makeNumber(entry.second);
  out["levels"] = std::move(levels);
  return out;
}

bool SkillSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  mana_ = static_cast<Scalar>(value["mana"].asNumber(static_cast<double>(mana_)));
  maximumMana_ = static_cast<Scalar>(value["maximumMana"].asNumber(static_cast<double>(maximumMana_)));
  globalCooldown_ = static_cast<Scalar>(value["globalCooldown"].asNumber(static_cast<double>(globalCooldown_)));
  globalRemaining_ = static_cast<Scalar>(value["globalRemaining"].asNumber(0.0));
  for (const auto& entry : value["levels"].object) {
    levels_[entry.first] = static_cast<int>(entry.second.asNumber(1.0));
  }
  return true;
}

SaveValue GameplayContext::serialize() const {
  SaveValue out = SaveValue::makeObject();
  out["statusEffects"] = statusEffects.serialize();
  out["buffs"] = buffs.serialize();
  out["cooldowns"] = cooldowns.serialize();
  out["equipment"] = equipment.serialize();
  out["loot"] = loot.serialize();
  out["checkpoints"] = checkpoints.serialize();
  out["achievements"] = achievements.serialize();
  out["dialogue"] = dialogue.serialize();
  out["interaction"] = interaction.serialize();
  return out;
}

bool GameplayContext::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  (void)statusEffects.deserialize(value["statusEffects"]);
  (void)buffs.deserialize(value["buffs"]);
  (void)cooldowns.deserialize(value["cooldowns"]);
  (void)equipment.deserialize(value["equipment"]);
  (void)loot.deserialize(value["loot"]);
  (void)checkpoints.deserialize(value["checkpoints"]);
  (void)achievements.deserialize(value["achievements"]);
  (void)dialogue.deserialize(value["dialogue"]);
  (void)interaction.deserialize(value["interaction"]);
  return true;
}

}
