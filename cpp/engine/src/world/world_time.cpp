#include "b2d/world/world_systems.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

[[nodiscard]] Color mixColor(const Color& from, const Color& to, Scalar t) noexcept {
  const Scalar factor = clamp01(t);
  return Color{from.r + (to.r - from.r) * factor, from.g + (to.g - from.g) * factor, from.b + (to.b - from.b) * factor,
               from.a + (to.a - from.a) * factor};
}

[[nodiscard]] const char* seasonName(int season) noexcept {
  switch (season % 4) {
    case 0: return "spring";
    case 1: return "summer";
    case 2: return "autumn";
    default: return "winter";
  }
}

[[nodiscard]] const char* weekdayName(int weekday) noexcept {
  switch (weekday % 7) {
    case 0: return "monday";
    case 1: return "tuesday";
    case 2: return "wednesday";
    case 3: return "thursday";
    case 4: return "friday";
    case 5: return "saturday";
    default: return "sunday";
  }
}

}

Scalar GameClockTime::dayFraction() const {
  const Scalar hours = static_cast<Scalar>(hour) + static_cast<Scalar>(minute) / Scalar{60} + second / Scalar{3600};
  return clamp01(hours / Scalar{24});
}

Scalar GameClockTime::totalHours() const {
  return static_cast<Scalar>(day - 1) * Scalar{24} + static_cast<Scalar>(hour) + static_cast<Scalar>(minute) / Scalar{60} + second / Scalar{3600};
}

std::string GameClockTime::toString() const {
  std::string text = "Y";
  text += std::to_string(year);
  text += " ";
  text += seasonName(season);
  text += " D";
  text += std::to_string(day);
  text += " ";
  text += weekdayName(weekday);
  text += " ";
  if (hour < 10) text += '0';
  text += std::to_string(hour);
  text += ":";
  if (minute < 10) text += '0';
  text += std::to_string(minute);
  return text;
}

bool GameClockTime::isNight() const { return hour < 6 || hour >= 20; }

void GameTimeSystem::setSettings(const GameTimeSettings& settings) {
  settings_ = settings;
  settings_.dayLength = maxOf(settings_.dayLength, Scalar{1});
  settings_.nightLength = maxOf(settings_.nightLength, Scalar{1});
  settings_.timeScale = maxOf(settings_.timeScale, Scalar{0});
  settings_.daysPerSeason = maxOf(settings_.daysPerSeason, 1);
  settings_.seasons = maxOf(settings_.seasons, 1);
  settings_.daysPerWeek = maxOf(settings_.daysPerWeek, 1);
  sync();
}

void GameTimeSystem::sync() {
  const Scalar hours = clamp01(settings_.startHour / Scalar{24}) * Scalar{24};
  now_.hour = minOf(static_cast<int>(hours), 23);
  now_.minute = minOf(static_cast<int>((hours - static_cast<Scalar>(now_.hour)) * Scalar{60}), 59);
  now_.second = Scalar{0};
}

void GameTimeSystem::advance(Scalar deltaTime) {
  if (settings_.paused || deltaTime <= Scalar{0}) return;
  const Scalar hoursPerSecond = Scalar{24} / maxOf(settings_.dayLength, Scalar{1});
  advanceHours(deltaTime * hoursPerSecond * settings_.timeScale);
}

void GameTimeSystem::advanceHours(Scalar hours) {
  if (hours <= Scalar{0}) return;
  const int previousDay = now_.day;
  const int previousHour = now_.hour;
  const int previousSeason = now_.season;
  Scalar total = now_.totalHours() + hours;
  const Scalar totalDays = std::floorf(total / Scalar{24});
  int dayIndex = static_cast<int>(totalDays);
  total -= static_cast<Scalar>(dayIndex) * Scalar{24};
  const Scalar wholeHours = std::floorf(total);
  now_.hour = minOf(static_cast<int>(wholeHours), 23);
  const Scalar fraction = total - wholeHours;
  now_.minute = minOf(static_cast<int>(fraction * Scalar{60}), 59);
  now_.second = (fraction * Scalar{60} - static_cast<Scalar>(now_.minute)) * Scalar{60};
  if (now_.second >= Scalar{60}) now_.second = Scalar{59.999f};
  const int dayOfYear = dayIndex;
  now_.year = dayOfYear / (settings_.daysPerSeason * settings_.seasons) + 1;
  const int withinYear = dayOfYear % (settings_.daysPerSeason * settings_.seasons);
  now_.season = withinYear / settings_.daysPerSeason;
  now_.day = dayOfYear + 1;
  now_.weekday = dayOfYear % settings_.daysPerWeek;
  emitChanges(previousDay, previousHour, previousSeason);
}

void GameTimeSystem::setTime(int day, Scalar hour) {
  const int previousDay = now_.day;
  const int previousHour = now_.hour;
  const int previousSeason = now_.season;
  const int dayIndex = maxOf(day, 1) - 1;
  const Scalar clampedHour = clamp01(hour / Scalar{24}) * Scalar{24};
  now_.hour = minOf(static_cast<int>(clampedHour), 23);
  now_.minute = minOf(static_cast<int>((clampedHour - static_cast<Scalar>(now_.hour)) * Scalar{60}), 59);
  now_.second = Scalar{0};
  now_.year = dayIndex / (settings_.daysPerSeason * settings_.seasons) + 1;
  const int withinYear = dayIndex % (settings_.daysPerSeason * settings_.seasons);
  now_.season = withinYear / settings_.daysPerSeason;
  now_.day = dayIndex + 1;
  now_.weekday = dayIndex % settings_.daysPerWeek;
  emitChanges(previousDay, previousHour, previousSeason);
}

void GameTimeSystem::setHour(Scalar hour) { setTime(now_.day, hour); }

void GameTimeSystem::emitChanges(int previousDay, int previousHour, int previousSeason) {
  if (previousHour != now_.hour && onHour_) onHour_(now_.hour);
  if (previousDay != now_.day && onDay_) onDay_(now_.day);
  if (previousSeason != now_.season && onSeason_) onSeason_(now_.season);
}

Scalar GameTimeSystem::daylight() const {
  const Scalar hourValue = static_cast<Scalar>(now_.hour) + static_cast<Scalar>(now_.minute) / Scalar{60};
  if (hourValue >= Scalar{6} && hourValue <= Scalar{18}) return Scalar{1};
  if (hourValue < Scalar{5} || hourValue > Scalar{19}) return Scalar{0};
  if (hourValue < Scalar{6}) return clamp01(hourValue - Scalar{5});
  return clamp01(Scalar{19} - hourValue);
}

Color GameTimeSystem::skyColor() const {
  const Scalar light = daylight();
  const Color night{0.03f, 0.05f, 0.12f, 1};
  const Color dawn{0.85f, 0.55f, 0.42f, 1};
  const Color day{0.45f, 0.72f, 0.95f, 1};
  if (light >= Scalar{1}) return day;
  if (light <= Scalar{0}) return night;
  if (light < Scalar{0.5f}) return mixColor(night, dawn, light * Scalar{2});
  return mixColor(dawn, day, (light - Scalar{0.5f}) * Scalar{2});
}

Color GameTimeSystem::ambientColor() const {
  const Scalar light = daylight();
  const Color night{0.35f, 0.42f, 0.62f, 1};
  const Color day{1, 1, 1, 1};
  return mixColor(night, day, light);
}

std::string GameTimeSystem::phase() const {
  const int hourValue = now_.hour;
  if (hourValue >= 5 && hourValue < 8) return "dawn";
  if (hourValue >= 8 && hourValue < 17) return "day";
  if (hourValue >= 17 && hourValue < 20) return "dusk";
  return "night";
}

SaveValue GameTimeSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["day"] = SaveValue::makeNumber(now_.day);
  value["hour"] = SaveValue::makeNumber(now_.hour);
  value["minute"] = SaveValue::makeNumber(now_.minute);
  value["second"] = SaveValue::makeNumber(now_.second);
  value["season"] = SaveValue::makeNumber(now_.season);
  value["year"] = SaveValue::makeNumber(now_.year);
  value["weekday"] = SaveValue::makeNumber(now_.weekday);
  value["timeScale"] = SaveValue::makeNumber(settings_.timeScale);
  value["dayLength"] = SaveValue::makeNumber(settings_.dayLength);
  value["nightLength"] = SaveValue::makeNumber(settings_.nightLength);
  value["paused"] = SaveValue::makeBool(settings_.paused);
  value["daysPerSeason"] = SaveValue::makeNumber(settings_.daysPerSeason);
  return value;
}

bool GameTimeSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  settings_.timeScale = static_cast<Scalar>(value["timeScale"].asNumber(settings_.timeScale));
  settings_.dayLength = static_cast<Scalar>(value["dayLength"].asNumber(settings_.dayLength));
  settings_.nightLength = static_cast<Scalar>(value["nightLength"].asNumber(settings_.nightLength));
  settings_.paused = value["paused"].asBool(settings_.paused);
  settings_.daysPerSeason = maxOf(static_cast<int>(value["daysPerSeason"].asNumber(settings_.daysPerSeason)), 1);
  setSettings(settings_);
  const int day = maxOf(static_cast<int>(value["day"].asNumber(1)), 1);
  const Scalar hour = static_cast<Scalar>(value["hour"].asNumber(0)) + static_cast<Scalar>(value["minute"].asNumber(0)) / Scalar{60};
  setTime(day, hour);
  now_.second = static_cast<Scalar>(value["second"].asNumber(now_.second));
  return true;
}

void GlobalEventSystem::registerEvent(const GlobalEvent& event) {
  for (auto& existing : events_) {
    if (existing.id == event.id) {
      existing = event;
      return;
    }
  }
  events_.push_back(event);
  std::stable_sort(events_.begin(), events_.end(), [](const GlobalEvent& a, const GlobalEvent& b) { return a.priority > b.priority; });
}

bool GlobalEventSystem::unregisterEvent(const std::string& id) {
  const auto found = std::find_if(events_.begin(), events_.end(), [&id](const GlobalEvent& event) { return event.id == id; });
  if (found == events_.end()) return false;
  events_.erase(found);
  return true;
}

GlobalEvent* GlobalEventSystem::event(const std::string& id) {
  const auto found = std::find_if(events_.begin(), events_.end(), [&id](const GlobalEvent& entry) { return entry.id == id; });
  return found == events_.end() ? nullptr : &*found;
}

void GlobalEventSystem::setEnabled(const std::string& id, bool enabled) {
  if (GlobalEvent* entry = event(id)) entry->enabled = enabled;
}

void GlobalEventSystem::clear() {
  events_.clear();
  history_.clear();
}

bool GlobalEventSystem::fire(const std::string& id, const std::string& payload) {
  GlobalEvent* entry = event(id);
  if (entry == nullptr || !entry->enabled) return false;
  if (entry->once && entry->fired) return false;
  entry->fired = true;
  if (entry->action) entry->action();
  GlobalEventRecord record{};
  record.id = entry->id;
  record.name = entry->name;
  record.payload = payload;
  record.day = static_cast<int>(elapsed_ / Scalar{86400}) + 1;
  record.time = elapsed_;
  history_.push_back(record);
  if (history_.size() > historyLimit_) history_.erase(history_.begin(), history_.begin() + static_cast<std::ptrdiff_t>(history_.size() - historyLimit_));
  if (onFired_) onFired_(record);
  return true;
}

std::size_t GlobalEventSystem::fireTag(const std::string& tag, const std::string& payload) {
  std::size_t fired = 0;
  std::vector<std::string> ids;
  for (const auto& entry : events_) {
    if (entry.tag == tag) ids.push_back(entry.id);
  }
  for (const auto& id : ids) {
    if (fire(id, payload)) ++fired;
  }
  return fired;
}

bool GlobalEventSystem::eligible(const GlobalEvent& entry, const GameClockTime& clock) const {
  if (!entry.enabled) return false;
  if (entry.once && entry.fired) return false;
  if (entry.minDay > 0 && clock.day < entry.minDay) return false;
  if (entry.maxDay > 0 && clock.day > entry.maxDay) return false;
  return true;
}

void GlobalEventSystem::update(const GameClockTime& clock, Scalar deltaTime) {
  elapsed_ += maxOf(deltaTime, Scalar{0});
  std::vector<std::string> pending;
  for (const auto& entry : events_) {
    if (!eligible(entry, clock)) continue;
    if (entry.chance >= Scalar{1}) continue;
    if (random_.chance(static_cast<double>(entry.chance) * static_cast<double>(deltaTime))) pending.push_back(entry.id);
  }
  for (const auto& id : pending) (void)fire(id, "scheduled");
}

SaveValue GlobalEventSystem::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue list = SaveValue::makeArray();
  for (const auto& entry : events_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(entry.id);
    item["name"] = SaveValue::makeString(entry.name);
    item["tag"] = SaveValue::makeString(entry.tag);
    item["enabled"] = SaveValue::makeBool(entry.enabled);
    item["once"] = SaveValue::makeBool(entry.once);
    item["fired"] = SaveValue::makeBool(entry.fired);
    item["chance"] = SaveValue::makeNumber(entry.chance);
    item["priority"] = SaveValue::makeNumber(entry.priority);
    list.push(item);
  }
  value["events"] = list;
  SaveValue history = SaveValue::makeArray();
  for (const auto& record : history_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(record.id);
    item["name"] = SaveValue::makeString(record.name);
    item["day"] = SaveValue::makeNumber(record.day);
    item["time"] = SaveValue::makeNumber(record.time);
    item["payload"] = SaveValue::makeString(record.payload);
    history.push(item);
  }
  value["history"] = history;
  value["elapsed"] = SaveValue::makeNumber(elapsed_);
  return value;
}

bool GlobalEventSystem::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  if (value.has("events")) {
    for (const auto& item : value["events"].array) {
      const std::string id = item["id"].asString();
      if (id.empty()) continue;
      GlobalEvent* entry = event(id);
      if (entry == nullptr) {
        GlobalEvent created{};
        created.id = id;
        created.name = item["name"].asString(id);
        created.tag = item["tag"].asString();
        created.enabled = item["enabled"].asBool(true);
        created.once = item["once"].asBool(false);
        created.fired = item["fired"].asBool(false);
        created.chance = static_cast<Scalar>(item["chance"].asNumber(1.0));
        created.priority = static_cast<int>(item["priority"].asNumber(0));
        registerEvent(created);
      } else {
        entry->enabled = item["enabled"].asBool(entry->enabled);
        entry->fired = item["fired"].asBool(entry->fired);
        entry->chance = static_cast<Scalar>(item["chance"].asNumber(entry->chance));
      }
    }
  }
  history_.clear();
  if (value.has("history")) {
    for (const auto& item : value["history"].array) {
      GlobalEventRecord record{};
      record.id = item["id"].asString();
      record.name = item["name"].asString();
      record.day = static_cast<int>(item["day"].asNumber(0));
      record.time = static_cast<Scalar>(item["time"].asNumber(0));
      record.payload = item["payload"].asString();
      history_.push_back(record);
    }
  }
  elapsed_ = static_cast<Scalar>(value["elapsed"].asNumber(elapsed_));
  return true;
}

WorldSystems::WorldSystems(const WorldSettings& settings) : settings_(settings), clock_(GameTimeSettings{}) {
  weather_.setViewport(viewport_);
  weather_.setSettings(WeatherSettings{});
}

void WorldSystems::setViewport(const Rect& viewport) {
  viewport_ = viewport;
  weather_.setViewport(viewport);
}

void WorldSystems::update(Scalar deltaTime) {
  if (!settings_.enabled || deltaTime <= Scalar{0}) return;
  clock_.advance(deltaTime);
  weather_.update(deltaTime, Vec2{viewport_.centerX(), viewport_.centerY()});
  parallax_.update(deltaTime);
  shake_.update(deltaTime);
  water_.update(deltaTime);
  decals_.update(deltaTime);
  fog_.update(deltaTime);
  transitions_.update(deltaTime);
  destruction_.update(deltaTime);
  ropes_.update(deltaTime);
  softBodies_.update(deltaTime);
  events_.update(clock_.now(), deltaTime);
}

void WorldSystems::updatePhysics(Scalar fixedDelta) {
  if (!settings_.enabled || fixedDelta <= Scalar{0}) return;
  accumulator_ += fixedDelta;
  const Scalar step = maxOf(settings_.fixedStep, Scalar{1.0f / 240.0f});
  int guard = 0;
  while (accumulator_ >= step && guard < 8) {
    accumulator_ -= step;
    ++guard;
  }
}

void WorldSystems::draw(DrawList& list, Camera2D& camera) const {
  if (!settings_.enabled) return;
  parallax_.draw(list, camera);
  water_.draw(list);
  decals_.draw(list);
  ropes_.draw(list);
  softBodies_.draw(list);
  destruction_.draw(list);
  weather_.draw(list);
}

void WorldSystems::drawOverlay(DrawList& list) const {
  if (!settings_.enabled) return;
  fog_.draw(list, viewport_);
  weather_.drawOverlay(list);
  post_.drawOverlay(list, viewport_, clock_.now().dayFraction());
  transitions_.draw(list, viewport_);
}

bool WorldSystems::anyActive() const {
  return weather_.kind() != WeatherKind::Clear || shake_.active() || transitions_.active() || !water_.bodies().empty() || !ropes_.ropes().empty() ||
         !softBodies_.bodies().empty() || !destruction_.fragments().empty() || !decals_.decals().empty();
}

SaveValue WorldSystems::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["enabled"] = SaveValue::makeBool(settings_.enabled);
  value["seed"] = SaveValue::makeNumber(settings_.seed);
  value["water"] = water_.serialize();
  value["weather"] = weather_.serialize();
  value["parallax"] = parallax_.serialize();
  value["shake"] = shake_.serialize();
  value["post"] = post_.serialize();
  value["transitions"] = transitions_.serialize();
  value["decals"] = decals_.serialize();
  value["fog"] = fog_.serialize();
  value["destruction"] = destruction_.serialize();
  value["ropes"] = ropes_.serialize();
  value["softBodies"] = softBodies_.serialize();
  value["clock"] = clock_.serialize();
  value["events"] = events_.serialize();
  return value;
}

bool WorldSystems::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  settings_.enabled = value["enabled"].asBool(settings_.enabled);
  settings_.seed = static_cast<std::uint32_t>(value["seed"].asNumber(settings_.seed));
  bool ok = true;
  if (value.has("water")) ok = water_.deserialize(value["water"]) && ok;
  if (value.has("weather")) ok = weather_.deserialize(value["weather"]) && ok;
  if (value.has("parallax")) ok = parallax_.deserialize(value["parallax"]) && ok;
  if (value.has("shake")) ok = shake_.deserialize(value["shake"]) && ok;
  if (value.has("post")) ok = post_.deserialize(value["post"]) && ok;
  if (value.has("transitions")) ok = transitions_.deserialize(value["transitions"]) && ok;
  if (value.has("decals")) ok = decals_.deserialize(value["decals"]) && ok;
  if (value.has("fog")) ok = fog_.deserialize(value["fog"]) && ok;
  if (value.has("destruction")) ok = destruction_.deserialize(value["destruction"]) && ok;
  if (value.has("ropes")) ok = ropes_.deserialize(value["ropes"]) && ok;
  if (value.has("softBodies")) ok = softBodies_.deserialize(value["softBodies"]) && ok;
  if (value.has("clock")) ok = clock_.deserialize(value["clock"]) && ok;
  if (value.has("events")) ok = events_.deserialize(value["events"]) && ok;
  return ok;
}

}
