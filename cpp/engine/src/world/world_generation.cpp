#include "b2d/world/world_systems.hpp"

#include <algorithm>
#include <cmath>
#include <queue>

namespace b2d {

namespace {

constexpr Scalar kPi = pi;
constexpr Scalar kTwoPi = pi * Scalar{2};

[[nodiscard]] Scalar fract(Scalar value) noexcept { return value - std::floorf(value); }

[[nodiscard]] Scalar smoothstep(Scalar edge0, Scalar edge1, Scalar value) noexcept {
  if (edge0 == edge1) return value < edge0 ? Scalar{0} : Scalar{1};
  const Scalar t = clamp01((value - edge0) / (edge1 - edge0));
  return t * t * (Scalar{3} - Scalar{2} * t);
}

[[nodiscard]] Color mixColor(const Color& from, const Color& to, Scalar t) noexcept {
  const Scalar factor = clamp01(t);
  return Color{from.r + (to.r - from.r) * factor, from.g + (to.g - from.g) * factor, from.b + (to.b - from.b) * factor,
               from.a + (to.a - from.a) * factor};
}

[[nodiscard]] Color scaleColor(const Color& color, Scalar factor) noexcept {
  return Color{clamp01(color.r * factor), clamp01(color.g * factor), clamp01(color.b * factor), color.a};
}

[[nodiscard]] Scalar luminance(const Color& color) noexcept { return color.r * Scalar{0.299f} + color.g * Scalar{0.587f} + color.b * Scalar{0.114f}; }

[[nodiscard]] Scalar b2dDistanceSquared(const Vec2& a, const Vec2& b) noexcept {
  const Scalar dx = a.x - b.x;
  const Scalar dy = a.y - b.y;
  return dx * dx + dy * dy;
}

[[nodiscard]] Vec2 normalizedOr(const Vec2& value, const Vec2& fallback) noexcept {
  const Scalar length = value.length();
  if (length <= epsilon) return fallback;
  return Vec2{value.x / length, value.y / length};
}

[[nodiscard]] std::uint8_t clampByte(int value) noexcept { return static_cast<std::uint8_t>(std::min(std::max(value, 0), 255)); }

[[nodiscard]] std::uint32_t hashCell(int x, int y, std::uint32_t seed) noexcept {
  std::uint32_t hash = static_cast<std::uint32_t>(x) * 374761393u + static_cast<std::uint32_t>(y) * 668265263u + seed * 2246822519u;
  hash = (hash ^ (hash >> 13u)) * 1274126177u;
  return hash ^ (hash >> 16u);
}

[[nodiscard]] Scalar hashUnit(int x, int y, std::uint32_t seed) noexcept {
  return static_cast<Scalar>(hashCell(x, y, seed) & 0xffffffu) / static_cast<Scalar>(0xffffff);
}

}

std::vector<std::uint8_t> Noise::buildPermutation(std::uint32_t seed) {
  std::vector<std::uint8_t> table(512);
  std::uint32_t state = seed == 0 ? 1u : seed;
  for (int index = 0; index < 256; ++index) table[static_cast<std::size_t>(index)] = static_cast<std::uint8_t>(index);
  for (int index = 255; index > 0; --index) {
    state = state * 1664525u + 1013904223u;
    const int other = static_cast<int>((state >> 16u) % static_cast<std::uint32_t>(index + 1));
    std::swap(table[static_cast<std::size_t>(index)], table[static_cast<std::size_t>(other)]);
  }
  for (int index = 0; index < 256; ++index) table[static_cast<std::size_t>(index + 256)] = table[static_cast<std::size_t>(index)];
  return table;
}

void Noise::setSeed(std::uint32_t seed) {
  seed_ = seed;
  permutation_ = buildPermutation(seed);
}

std::uint8_t Noise::hash(int x, int y) const {
  if (permutation_.size() < 512) return static_cast<std::uint8_t>(hashCell(x, y, seed_) & 0xffu);
  const int wrapped = permutation_[static_cast<std::size_t>(x & 0xff)] + (y & 0xff);
  return permutation_[static_cast<std::size_t>(wrapped & 0x1ff)];
}

Scalar Noise::value(Scalar x, Scalar y) const {
  const int x0 = static_cast<int>(std::floorf(x));
  const int y0 = static_cast<int>(std::floorf(y));
  const Scalar fx = x - static_cast<Scalar>(x0);
  const Scalar fy = y - static_cast<Scalar>(y0);
  const Scalar u = fx * fx * (Scalar{3} - Scalar{2} * fx);
  const Scalar v = fy * fy * (Scalar{3} - Scalar{2} * fy);
  const auto corner = [this](int cx, int cy) { return static_cast<Scalar>(hash(cx, cy)) / Scalar{255}; };
  const Scalar a = corner(x0, y0);
  const Scalar b = corner(x0 + 1, y0);
  const Scalar c = corner(x0, y0 + 1);
  const Scalar d = corner(x0 + 1, y0 + 1);
  const Scalar top = a + (b - a) * u;
  const Scalar bottom = c + (d - c) * u;
  return top + (bottom - top) * v;
}

Scalar Noise::gradient(Scalar x, Scalar y) const {
  const int x0 = static_cast<int>(std::floorf(x));
  const int y0 = static_cast<int>(std::floorf(y));
  const Scalar fx = x - static_cast<Scalar>(x0);
  const Scalar fy = y - static_cast<Scalar>(y0);
  const auto dotGradient = [this](int cx, int cy, Scalar dx, Scalar dy) {
    const std::uint8_t angle = static_cast<std::uint8_t>(hash(cx, cy) & 7u);
    const Scalar gx = (angle & 1u) != 0u ? Scalar{1} : Scalar{-1};
    const Scalar gy = (angle & 2u) != 0u ? Scalar{1} : Scalar{-1};
    const Scalar scale = (angle & 4u) != 0u ? Scalar{0.5f} : Scalar{1};
    return (gx * dx + gy * dy) * scale;
  };
  const Scalar n00 = dotGradient(x0, y0, fx, fy);
  const Scalar n10 = dotGradient(x0 + 1, y0, fx - Scalar{1}, fy);
  const Scalar n01 = dotGradient(x0, y0 + 1, fx, fy - Scalar{1});
  const Scalar n11 = dotGradient(x0 + 1, y0 + 1, fx - Scalar{1}, fy - Scalar{1});
  const Scalar u = fx * fx * fx * (fx * (fx * Scalar{6} - Scalar{15}) + Scalar{10});
  const Scalar v = fy * fy * fy * (fy * (fy * Scalar{6} - Scalar{15}) + Scalar{10});
  const Scalar nx0 = n00 + (n10 - n00) * u;
  const Scalar nx1 = n01 + (n11 - n01) * u;
  return clamp01((nx0 + (nx1 - nx0) * v) * Scalar{0.5f} + Scalar{0.5f});
}

Scalar Noise::simplex(Scalar x, Scalar y) const {
  constexpr Scalar skew = Scalar{0.36602540378f};
  constexpr Scalar unskew = Scalar{0.2113248654f};
  const Scalar s = (x + y) * skew;
  const int i = static_cast<int>(std::floorf(x + s));
  const int j = static_cast<int>(std::floorf(y + s));
  const Scalar t = static_cast<Scalar>(i + j) * unskew;
  const Scalar x0 = x - static_cast<Scalar>(i) + t;
  const Scalar y0 = y - static_cast<Scalar>(j) + t;
  const int i1 = x0 > y0 ? 1 : 0;
  const int j1 = x0 > y0 ? 0 : 1;
  const Scalar x1 = x0 - static_cast<Scalar>(i1) + unskew;
  const Scalar y1 = y0 - static_cast<Scalar>(j1) + unskew;
  const Scalar x2 = x0 - Scalar{1} + Scalar{2} * unskew;
  const Scalar y2 = y0 - Scalar{1} + Scalar{2} * unskew;
  const auto contribution = [this](int cx, int cy, Scalar dx, Scalar dy) {
    Scalar attenuation = Scalar{0.5f} - dx * dx - dy * dy;
    if (attenuation <= Scalar{0}) return Scalar{0};
    attenuation *= attenuation;
    const std::uint8_t angle = static_cast<std::uint8_t>(hash(cx, cy) & 7u);
    const Scalar gx = (angle & 1u) != 0u ? Scalar{1} : Scalar{-1};
    const Scalar gy = (angle & 2u) != 0u ? Scalar{1} : Scalar{-1};
    return attenuation * attenuation * (gx * dx + gy * dy);
  };
  const Scalar total = contribution(i, j, x0, y0) + contribution(i + i1, j + j1, x1, y1) + contribution(i + 1, j + 1, x2, y2);
  return clamp01(total * Scalar{0.5f} + Scalar{0.5f});
}

Scalar Noise::worley(Scalar x, Scalar y) const {
  const int cx = static_cast<int>(std::floorf(x));
  const int cy = static_cast<int>(std::floorf(y));
  Scalar best = Scalar{1e9f};
  for (int offsetY = -1; offsetY <= 1; ++offsetY) {
    for (int offsetX = -1; offsetX <= 1; ++offsetX) {
      const int cellX = cx + offsetX;
      const int cellY = cy + offsetY;
      const Scalar pointX = static_cast<Scalar>(cellX) + hashUnit(cellX, cellY, seed_);
      const Scalar pointY = static_cast<Scalar>(cellY) + hashUnit(cellX, cellY, seed_ ^ 0x9e3779b9u);
      const Scalar dx = pointX - x;
      const Scalar dy = pointY - y;
      best = minOf(best, dx * dx + dy * dy);
    }
  }
  return clamp01(std::sqrtf(best));
}

Scalar Noise::ridged(Scalar x, Scalar y) const {
  const Scalar base = gradient(x, y);
  return clamp01(Scalar{1} - std::fabsf(base * Scalar{2} - Scalar{1}));
}

Scalar Noise::sample(NoiseKind kind, Scalar x, Scalar y) const {
  switch (kind) {
    case NoiseKind::Value: return value(x, y);
    case NoiseKind::Gradient: return gradient(x, y);
    case NoiseKind::Simplex: return simplex(x, y);
    case NoiseKind::Worley: return worley(x, y);
    case NoiseKind::Ridged: return ridged(x, y);
    default: return value(x, y);
  }
}

Scalar Noise::fractal(Scalar x, Scalar y, int octaves, Scalar lacunarity, Scalar gain) const {
  return fractal(NoiseKind::Simplex, x, y, octaves, lacunarity, gain);
}

Scalar Noise::fractal(NoiseKind kind, Scalar x, Scalar y, int octaves, Scalar lacunarity, Scalar gain) const {
  Scalar total = Scalar{0};
  Scalar amplitude = Scalar{1};
  Scalar normalization = Scalar{0};
  Scalar frequency = Scalar{1};
  const int passes = maxOf(octaves, 1);
  for (int octave = 0; octave < passes; ++octave) {
    total += sample(kind, x * frequency, y * frequency) * amplitude;
    normalization += amplitude;
    amplitude *= gain;
    frequency *= lacunarity;
  }
  return normalization > Scalar{0} ? clamp01(total / normalization) : Scalar{0};
}

Scalar Noise::turbulence(Scalar x, Scalar y, int octaves) const {
  Scalar total = Scalar{0};
  Scalar amplitude = Scalar{1};
  Scalar frequency = Scalar{1};
  Scalar normalization = Scalar{0};
  const int passes = maxOf(octaves, 1);
  for (int octave = 0; octave < passes; ++octave) {
    total += std::fabsf(sample(NoiseKind::Simplex, x * frequency, y * frequency) * Scalar{2} - Scalar{1}) * amplitude;
    normalization += amplitude;
    amplitude *= Scalar{0.5f};
    frequency *= Scalar{2};
  }
  return normalization > Scalar{0} ? clamp01(total / normalization) : Scalar{0};
}

void NoiseSampler::setSettings(const NoiseSettings& settings) {
  settings_ = settings;
  noise_.setSeed(settings.seed);
}

Scalar NoiseSampler::sample(Scalar x, Scalar y) const {
  const Scalar sx = (x + settings_.offset.x) * settings_.frequency;
  const Scalar sy = (y + settings_.offset.y) * settings_.frequency;
  return noise_.fractal(settings_.kind, sx, sy, settings_.octaves, settings_.lacunarity, settings_.gain) * settings_.amplitude;
}

Scalar NoiseSampler::sampleNormalized(Scalar x, Scalar y) const {
  const Scalar value_ = sample(x, y);
  if (settings_.amplitude <= Scalar{0}) return Scalar{0};
  return clamp01(value_ / settings_.amplitude);
}

CellType ProceduralMap::at(int x, int y) const {
  if (x < 0 || y < 0 || x >= width || y >= height) return CellType::Wall;
  return cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}

void ProceduralMap::set(int x, int y, CellType type) {
  if (x < 0 || y < 0 || x >= width || y >= height) return;
  cells[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = type;
}

bool ProceduralMap::walkable(int x, int y) const {
  const CellType cell = at(x, y);
  return cell == CellType::Floor || cell == CellType::Loot || cell == CellType::Spawn || cell == CellType::Enemy || cell == CellType::Exit;
}

std::size_t ProceduralMap::count(CellType type) const {
  return static_cast<std::size_t>(std::count(cells.begin(), cells.end(), type));
}

std::vector<Vec2> ProceduralMap::positions(CellType type) const {
  std::vector<Vec2> list;
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      if (at(x, y) == type) list.push_back(Vec2{static_cast<Scalar>(x) + Scalar{0.5f}, static_cast<Scalar>(y) + Scalar{0.5f}});
    }
  }
  return list;
}

std::string ProceduralMap::toAscii() const {
  std::string text;
  text.reserve(static_cast<std::size_t>(width + 1) * static_cast<std::size_t>(height));
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      switch (at(x, y)) {
        case CellType::Empty: text += ' '; break;
        case CellType::Floor: text += '.'; break;
        case CellType::Wall: text += '#'; break;
        case CellType::Water: text += '~'; break;
        case CellType::Loot: text += '$'; break;
        case CellType::Spawn: text += '@'; break;
        case CellType::Enemy: text += 'e'; break;
        case CellType::Exit: text += '>'; break;
        default: text += '?'; break;
      }
    }
    text += '\n';
  }
  return text;
}

SaveValue ProceduralMap::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["width"] = SaveValue::makeNumber(width);
  value["height"] = SaveValue::makeNumber(height);
  value["seed"] = SaveValue::makeNumber(seed);
  std::string packed;
  packed.reserve(cells.size());
  for (const CellType cell : cells) packed += static_cast<char>('0' + static_cast<int>(cell));
  value["cells"] = SaveValue::makeString(packed);
  SaveValue roomList = SaveValue::makeArray();
  for (const auto& room : rooms) {
    SaveValue entry = SaveValue::makeObject();
    entry["x"] = SaveValue::makeNumber(room.bounds.x);
    entry["y"] = SaveValue::makeNumber(room.bounds.y);
    entry["w"] = SaveValue::makeNumber(room.bounds.width);
    entry["h"] = SaveValue::makeNumber(room.bounds.height);
    entry["connected"] = SaveValue::makeBool(room.connected);
    entry["kind"] = SaveValue::makeString(room.kind);
    roomList.push(entry);
  }
  value["rooms"] = roomList;
  SaveValue spawnValue = SaveValue::makeObject();
  spawnValue["x"] = SaveValue::makeNumber(spawn.x);
  spawnValue["y"] = SaveValue::makeNumber(spawn.y);
  value["spawn"] = spawnValue;
  SaveValue exitValue = SaveValue::makeObject();
  exitValue["x"] = SaveValue::makeNumber(exit.x);
  exitValue["y"] = SaveValue::makeNumber(exit.y);
  value["exit"] = exitValue;
  return value;
}

bool ProceduralMap::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  const int newWidth = static_cast<int>(value["width"].asNumber(0));
  const int newHeight = static_cast<int>(value["height"].asNumber(0));
  if (newWidth <= 0 || newHeight <= 0) return false;
  const std::string packed = value["cells"].asString();
  if (packed.size() != static_cast<std::size_t>(newWidth) * static_cast<std::size_t>(newHeight)) return false;
  width = newWidth;
  height = newHeight;
  seed = static_cast<std::uint32_t>(value["seed"].asNumber(0));
  cells.resize(packed.size());
  for (std::size_t index = 0; index < packed.size(); ++index) {
    const int code = packed[index] - '0';
    cells[index] = (code >= 0 && code < static_cast<int>(CellType::Count)) ? static_cast<CellType>(code) : CellType::Empty;
  }
  rooms.clear();
  if (value.has("rooms") && value["rooms"].isArray()) {
    for (const auto& entry : value["rooms"].array) {
      ProceduralRoom room{};
      room.bounds = Rect{static_cast<Scalar>(entry["x"].asNumber(0)), static_cast<Scalar>(entry["y"].asNumber(0)),
                         static_cast<Scalar>(entry["w"].asNumber(0)), static_cast<Scalar>(entry["h"].asNumber(0))};
      room.center = Vec2{room.bounds.centerX(), room.bounds.centerY()};
      room.connected = entry["connected"].asBool(false);
      room.kind = entry["kind"].asString();
      rooms.push_back(room);
    }
  }
  spawn = Vec2{static_cast<Scalar>(value["spawn"]["x"].asNumber(0)), static_cast<Scalar>(value["spawn"]["y"].asNumber(0))};
  exit = Vec2{static_cast<Scalar>(value["exit"]["x"].asNumber(0)), static_cast<Scalar>(value["exit"]["y"].asNumber(0))};
  return true;
}

ProceduralMap ProceduralGenerator::generateDungeon() {
  ProceduralSettings settings = settings_;
  settings.roomStyle = RoomStyle::Rooms;
  const ProceduralSettings saved = settings_;
  settings_ = settings;
  ProceduralMap proceduralMap = generate();
  settings_ = saved;
  return proceduralMap;
}

ProceduralMap ProceduralGenerator::generateCave() {
  ProceduralSettings settings = settings_;
  settings.roomStyle = RoomStyle::Cellular;
  const ProceduralSettings saved = settings_;
  settings_ = settings;
  ProceduralMap proceduralMap = generate();
  settings_ = saved;
  return proceduralMap;
}

ProceduralMap ProceduralGenerator::generateArena() {
  ProceduralSettings settings = settings_;
  settings.roomStyle = RoomStyle::Rectangular;
  settings.roomAttempts = 1;
  settings.roomMinSize = maxOf(settings.roomMinSize, minOf(settings.width, settings.height) / 2);
  settings.roomMaxSize = maxOf(settings.roomMaxSize, minOf(settings.width, settings.height) - 2);
  const ProceduralSettings saved = settings_;
  settings_ = settings;
  ProceduralMap proceduralMap = generate();
  settings_ = saved;
  return proceduralMap;
}

ProceduralMap ProceduralGenerator::generate() {
  ProceduralMap proceduralMap;
  proceduralMap.width = maxOf(settings_.width, 8);
  proceduralMap.height = maxOf(settings_.height, 8);
  proceduralMap.seed = settings_.seed;
  proceduralMap.cells.assign(static_cast<std::size_t>(proceduralMap.width) * static_cast<std::size_t>(proceduralMap.height), CellType::Wall);
  Random random(settings_.seed);
  for (int y = 0; y < proceduralMap.height; ++y) {
    for (int x = 0; x < proceduralMap.width; ++x) {
      if (x == 0 || y == 0 || x == proceduralMap.width - 1 || y == proceduralMap.height - 1) proceduralMap.set(x, y, CellType::Wall);
    }
  }
  switch (settings_.roomStyle) {
    case RoomStyle::Cellular: {
      Noise noise(settings_.seed);
      for (int y = 1; y < proceduralMap.height - 1; ++y) {
        for (int x = 1; x < proceduralMap.width - 1; ++x) {
          const Scalar value = noise.fractal(NoiseKind::Simplex, static_cast<Scalar>(x) * Scalar{0.12f}, static_cast<Scalar>(y) * Scalar{0.12f}, 4,
                                             Scalar{2}, Scalar{0.5f});
          proceduralMap.set(x, y, value > Scalar{0.5f} ? CellType::Floor : CellType::Wall);
        }
      }
      smooth(proceduralMap, settings_.smoothIterations);
      break;
    }
    case RoomStyle::Bsp: {
      carveBsp(proceduralMap, random);
      break;
    }
    case RoomStyle::Rectangular:
    case RoomStyle::Rooms: {
      carveRooms(proceduralMap, random);
      break;
    }
    default:
      break;
  }
  if (settings_.roomStyle != RoomStyle::Cellular) {
    if (settings_.connectRooms) carveCorridors(proceduralMap, random);
  } else {
    for (int pass = 0; pass < 2; ++pass) smooth(proceduralMap, 1);
  }
  for (int y = 1; y < proceduralMap.height - 1; ++y) {
    for (int x = 1; x < proceduralMap.width - 1; ++x) {
      if (proceduralMap.at(x, y) == CellType::Wall) continue;
      bool touchesBorder = false;
      for (int dy = -1; dy <= 1 && !touchesBorder; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
          if (x + dx == 0 || y + dy == 0 || x + dx == proceduralMap.width - 1 || y + dy == proceduralMap.height - 1) {
            touchesBorder = true;
            break;
          }
        }
      }
      if (touchesBorder) proceduralMap.set(x, y, CellType::Wall);
    }
  }
  placeSpawnAndExit(proceduralMap);
  scatterEntities(proceduralMap, random);
  return proceduralMap;
}

ProceduralMap ProceduralGenerator::generateFrom(std::uint32_t seed, int width, int height, RoomStyle style) {
  ProceduralSettings settings{};
  settings.seed = seed;
  settings.width = width;
  settings.height = height;
  settings.roomStyle = style;
  ProceduralGenerator generator(settings);
  return generator.generate();
}

std::vector<Vec2> ProceduralGenerator::scatter(const ProceduralMap& proceduralMap, CellType on, Scalar density, std::uint32_t seed) {
  std::vector<Vec2> list;
  if (density <= Scalar{0}) return list;
  const Scalar threshold = clamp01(density);
  for (int y = 0; y < proceduralMap.height; ++y) {
    for (int x = 0; x < proceduralMap.width; ++x) {
      if (proceduralMap.at(x, y) != on) continue;
      const Scalar roll = static_cast<Scalar>(hashCell(x, y, seed) & 0xffffu) / static_cast<Scalar>(0xffff);
      if (roll < threshold) list.push_back(Vec2{static_cast<Scalar>(x) + Scalar{0.5f}, static_cast<Scalar>(y) + Scalar{0.5f}});
    }
  }
  return list;
}

void ProceduralGenerator::carveRooms(ProceduralMap& proceduralMap, Random& random) {
  const int attempts = maxOf(settings_.roomAttempts, 1);
  for (int attempt = 0; attempt < attempts; ++attempt) {
    const int roomWidth = random.intRange(settings_.roomMinSize, settings_.roomMaxSize);
    const int roomHeight = random.intRange(settings_.roomMinSize, settings_.roomMaxSize);
    if (roomWidth + 2 >= proceduralMap.width || roomHeight + 2 >= proceduralMap.height) continue;
    const int x = random.intRange(1, proceduralMap.width - roomWidth - 2);
    const int y = random.intRange(1, proceduralMap.height - roomHeight - 2);
    const Rect candidate{static_cast<Scalar>(x - 1), static_cast<Scalar>(y - 1), static_cast<Scalar>(roomWidth + 2), static_cast<Scalar>(roomHeight + 2)};
    bool overlaps = false;
    for (const auto& room : proceduralMap.rooms) {
      if (candidate.x < room.bounds.right() + 1 && candidate.right() + 1 > room.bounds.x && candidate.y < room.bounds.bottom() + 1 &&
          candidate.bottom() + 1 > room.bounds.y) {
        overlaps = true;
        break;
      }
    }
    if (overlaps) continue;
    for (int row = y; row < y + roomHeight; ++row) {
      for (int column = x; column < x + roomWidth; ++column) proceduralMap.set(column, row, CellType::Floor);
    }
    ProceduralRoom room{};
    room.bounds = Rect{static_cast<Scalar>(x), static_cast<Scalar>(y), static_cast<Scalar>(roomWidth), static_cast<Scalar>(roomHeight)};
    room.center = Vec2{room.bounds.centerX(), room.bounds.centerY()};
    room.kind = proceduralMap.rooms.empty() ? "spawn" : (proceduralMap.rooms.size() + 1 == static_cast<std::size_t>(attempts) ? "exit" : "hall");
    proceduralMap.rooms.push_back(room);
  }
  if (proceduralMap.rooms.empty()) {
    const int x = proceduralMap.width / 4;
    const int y = proceduralMap.height / 4;
    const int roomWidth = maxOf(3, proceduralMap.width / 2);
    const int roomHeight = maxOf(3, proceduralMap.height / 2);
    for (int row = y; row < y + roomHeight && row < proceduralMap.height - 1; ++row) {
      for (int column = x; column < x + roomWidth && column < proceduralMap.width - 1; ++column) proceduralMap.set(column, row, CellType::Floor);
    }
    ProceduralRoom room{};
    room.bounds = Rect{static_cast<Scalar>(x), static_cast<Scalar>(y), static_cast<Scalar>(roomWidth), static_cast<Scalar>(roomHeight)};
    room.center = Vec2{room.bounds.centerX(), room.bounds.centerY()};
    room.kind = "spawn";
    proceduralMap.rooms.push_back(room);
  }
}

void ProceduralGenerator::carveBsp(ProceduralMap& proceduralMap, Random& random) {
  struct Node {
    Rect area{};
    int depth = 0;
  };
  std::vector<Node> leaves;
  std::vector<Node> stack;
  stack.push_back({Rect{1, 1, static_cast<Scalar>(proceduralMap.width - 2), static_cast<Scalar>(proceduralMap.height - 2)}, 0});
  const int maxDepth = maxOf(settings_.bspDepth, 1);
  while (!stack.empty()) {
    const Node node = stack.back();
    stack.pop_back();
    const bool canSplitVertical = node.area.width > static_cast<Scalar>(settings_.roomMaxSize * 2);
    const bool canSplitHorizontal = node.area.height > static_cast<Scalar>(settings_.roomMaxSize * 2);
    if (node.depth >= maxDepth || (!canSplitVertical && !canSplitHorizontal)) {
      leaves.push_back(node);
      continue;
    }
    const bool vertical = canSplitVertical && (!canSplitHorizontal || random.boolean());
    if (vertical) {
      const int split = random.intRange(static_cast<int>(node.area.x + node.area.width * Scalar{0.35f}),
                                        static_cast<int>(node.area.x + node.area.width * Scalar{0.65f}));
      stack.push_back({Rect{node.area.x, node.area.y, static_cast<Scalar>(split) - node.area.x, node.area.height}, node.depth + 1});
      stack.push_back({Rect{static_cast<Scalar>(split), node.area.y, node.area.right() - static_cast<Scalar>(split), node.area.height}, node.depth + 1});
    } else {
      const int split = random.intRange(static_cast<int>(node.area.y + node.area.height * Scalar{0.35f}),
                                        static_cast<int>(node.area.y + node.area.height * Scalar{0.65f}));
      stack.push_back({Rect{node.area.x, node.area.y, node.area.width, static_cast<Scalar>(split) - node.area.y}, node.depth + 1});
      stack.push_back({Rect{node.area.x, static_cast<Scalar>(split), node.area.width, node.area.bottom() - static_cast<Scalar>(split)}, node.depth + 1});
    }
  }
  for (const auto& leaf : leaves) {
    const int marginX = random.intRange(1, maxOf(1, static_cast<int>(leaf.area.width) / 4));
    const int marginY = random.intRange(1, maxOf(1, static_cast<int>(leaf.area.height) / 4));
    const int x = static_cast<int>(leaf.area.x) + marginX;
    const int y = static_cast<int>(leaf.area.y) + marginY;
    const int roomWidth = maxOf(3, static_cast<int>(leaf.area.width) - marginX * 2);
    const int roomHeight = maxOf(3, static_cast<int>(leaf.area.height) - marginY * 2);
    for (int row = y; row < y + roomHeight && row < proceduralMap.height - 1; ++row) {
      for (int column = x; column < x + roomWidth && column < proceduralMap.width - 1; ++column) proceduralMap.set(column, row, CellType::Floor);
    }
    ProceduralRoom room{};
    room.bounds = Rect{static_cast<Scalar>(x), static_cast<Scalar>(y), static_cast<Scalar>(roomWidth), static_cast<Scalar>(roomHeight)};
    room.center = Vec2{room.bounds.centerX(), room.bounds.centerY()};
    room.kind = proceduralMap.rooms.empty() ? "spawn" : "hall";
    proceduralMap.rooms.push_back(room);
  }
  if (!proceduralMap.rooms.empty()) proceduralMap.rooms.back().kind = "exit";
}

void ProceduralGenerator::carveCorridors(ProceduralMap& proceduralMap, Random& random) {
  if (proceduralMap.rooms.size() < 2) return;
  const int width = maxOf(settings_.corridorWidth, 1);
  for (std::size_t index = 1; index < proceduralMap.rooms.size(); ++index) {
    const Vec2 from = proceduralMap.rooms[index - 1].center;
    const Vec2 to = proceduralMap.rooms[index].center;
    const int startX = static_cast<int>(from.x);
    const int startY = static_cast<int>(from.y);
    const int endX = static_cast<int>(to.x);
    const int endY = static_cast<int>(to.y);
    const bool horizontalFirst = random.boolean();
    const auto carveHorizontal = [&proceduralMap, width](int y, int x0, int x1) {
      const int low = minOf(x0, x1);
      const int high = maxOf(x0, x1);
      for (int offset = 0; offset < width; ++offset) {
        for (int x = low; x <= high; ++x) {
          if (proceduralMap.at(x, y + offset) == CellType::Wall) proceduralMap.set(x, y + offset, CellType::Floor);
        }
      }
    };
    const auto carveVertical = [&proceduralMap, width](int x, int y0, int y1) {
      const int low = minOf(y0, y1);
      const int high = maxOf(y0, y1);
      for (int offset = 0; offset < width; ++offset) {
        for (int y = low; y <= high; ++y) {
          if (proceduralMap.at(x + offset, y) == CellType::Wall) proceduralMap.set(x + offset, y, CellType::Floor);
        }
      }
    };
    if (horizontalFirst) {
      carveHorizontal(startY, startX, endX);
      carveVertical(endX, startY, endY);
    } else {
      carveVertical(startX, startY, endY);
      carveHorizontal(endY, startX, endX);
    }
    proceduralMap.rooms[index - 1].connected = true;
    proceduralMap.rooms[index].connected = true;
  }
}

void ProceduralGenerator::smooth(ProceduralMap& proceduralMap, int iterations) {
  if (proceduralMap.cells.empty()) return;
  std::vector<CellType> buffer = proceduralMap.cells;
  for (int pass = 0; pass < iterations; ++pass) {
    for (int y = 1; y < proceduralMap.height - 1; ++y) {
      for (int x = 1; x < proceduralMap.width - 1; ++x) {
        int walls = 0;
        for (int dy = -1; dy <= 1; ++dy) {
          for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            if (proceduralMap.at(x + dx, y + dy) == CellType::Wall) ++walls;
          }
        }
        CellType& target = buffer[static_cast<std::size_t>(y) * static_cast<std::size_t>(proceduralMap.width) + static_cast<std::size_t>(x)];
        if (walls >= 5) {
          target = CellType::Wall;
        } else if (walls <= 2) {
          target = CellType::Floor;
        }
      }
    }
    proceduralMap.cells = buffer;
  }
}

void ProceduralGenerator::placeSpawnAndExit(ProceduralMap& proceduralMap) {
  if (proceduralMap.rooms.empty()) {
    proceduralMap.spawn = Vec2{static_cast<Scalar>(proceduralMap.width) * Scalar{0.5f}, static_cast<Scalar>(proceduralMap.height) * Scalar{0.5f}};
    proceduralMap.exit = proceduralMap.spawn;
    return;
  }
  std::size_t spawnIndex = 0;
  std::size_t exitIndex = 0;
  Scalar bestDistance = Scalar{-1};
  for (std::size_t a = 0; a < proceduralMap.rooms.size(); ++a) {
    for (std::size_t b = 0; b < proceduralMap.rooms.size(); ++b) {
      if (a == b) continue;
      const Scalar distance = b2dDistanceSquared(proceduralMap.rooms[a].center, proceduralMap.rooms[b].center);
      if (distance > bestDistance) {
        bestDistance = distance;
        spawnIndex = a;
        exitIndex = b;
      }
    }
  }
  proceduralMap.spawn = proceduralMap.rooms[spawnIndex].center;
  proceduralMap.exit = proceduralMap.rooms[exitIndex].center;
  proceduralMap.set(static_cast<int>(proceduralMap.spawn.x), static_cast<int>(proceduralMap.spawn.y), CellType::Spawn);
  proceduralMap.set(static_cast<int>(proceduralMap.exit.x), static_cast<int>(proceduralMap.exit.y), CellType::Exit);
}

void ProceduralGenerator::scatterEntities(ProceduralMap& proceduralMap, Random& random) {
  if (settings_.lootDensity > Scalar{0}) {
    const std::vector<Vec2> candidates = proceduralMap.positions(CellType::Floor);
    for (const auto& position : candidates) {
      if (random.next() < settings_.lootDensity) {
        proceduralMap.set(static_cast<int>(position.x), static_cast<int>(position.y), CellType::Loot);
      }
    }
  }
  if (settings_.enemyDensity > Scalar{0}) {
    const std::vector<Vec2> candidates = proceduralMap.positions(CellType::Floor);
    for (const auto& position : candidates) {
      if (b2dDistanceSquared(position, proceduralMap.spawn) < Scalar{36}) continue;
      if (random.next() < settings_.enemyDensity) {
        proceduralMap.set(static_cast<int>(position.x), static_cast<int>(position.y), CellType::Enemy);
      }
    }
  }
}

const TerrainColumn* Terrain::column(int x) const {
  if (x < 0 || x >= width || columns.empty()) return nullptr;
  return &columns[static_cast<std::size_t>(x)];
}

int Terrain::tile(int x, int y) const {
  if (x < 0 || y < 0 || x >= width || y >= height) return -1;
  return tiles[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)];
}

void Terrain::setTile(int x, int y, int value) {
  if (x < 0 || y < 0 || x >= width || y >= height) return;
  tiles[static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(x)] = value;
}

bool Terrain::solid(int x, int y) const { return tile(x, y) >= 0; }

int Terrain::heightAt(int x) const {
  const TerrainColumn* columnData = column(x);
  return columnData == nullptr ? 0 : columnData->groundHeight;
}

Scalar Terrain::worldHeightAt(Scalar worldX) const {
  if (tileSize <= 0 || columns.empty()) return Scalar{0};
  const Scalar grid = worldX / static_cast<Scalar>(tileSize);
  const int index = static_cast<int>(std::floorf(grid));
  const int clamped = minOf(maxOf(index, 0), width - 1);
  const int next = minOf(clamped + 1, width - 1);
  const Scalar t = clamp01(grid - static_cast<Scalar>(clamped));
  const Scalar a = static_cast<Scalar>(columns[static_cast<std::size_t>(clamped)].groundHeight) * static_cast<Scalar>(tileSize);
  const Scalar b = static_cast<Scalar>(columns[static_cast<std::size_t>(next)].groundHeight) * static_cast<Scalar>(tileSize);
  return a + (b - a) * t;
}

Rect Terrain::bounds() const {
  return Rect{0, 0, static_cast<Scalar>(width) * static_cast<Scalar>(tileSize), static_cast<Scalar>(height) * static_cast<Scalar>(tileSize)};
}

std::string Terrain::toAscii() const {
  std::string text;
  text.reserve(static_cast<std::size_t>(width + 1) * static_cast<std::size_t>(height));
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const int value = tile(x, y);
      text += value < 0 ? ' ' : (value == 0 ? '#' : (value == 1 ? '=' : (value == 2 ? 'o' : '+')));
    }
    text += '\n';
  }
  return text;
}

SaveValue Terrain::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["width"] = SaveValue::makeNumber(width);
  value["height"] = SaveValue::makeNumber(height);
  value["tileSize"] = SaveValue::makeNumber(tileSize);
  value["seed"] = SaveValue::makeNumber(seed);
  std::string packed;
  packed.reserve(tiles.size());
  for (int value_ : tiles) packed += static_cast<char>('0' + minOf(maxOf(value_ + 1, 0), 9));
  value["tiles"] = SaveValue::makeString(packed);
  SaveValue columnList = SaveValue::makeArray();
  for (const auto& entry : columns) {
    SaveValue item = SaveValue::makeObject();
    item["ground"] = SaveValue::makeNumber(entry.groundHeight);
    item["surface"] = SaveValue::makeNumber(entry.surfaceTile);
    item["subsurface"] = SaveValue::makeNumber(entry.subsurfaceTile);
    item["deep"] = SaveValue::makeNumber(entry.deepTile);
    item["water"] = SaveValue::makeBool(entry.water);
    item["cave"] = SaveValue::makeBool(entry.cave);
    columnList.push(item);
  }
  value["columns"] = columnList;
  SaveValue oreList = SaveValue::makeArray();
  for (const auto& ore : oreNodes) {
    SaveValue item = SaveValue::makeObject();
    item["x"] = SaveValue::makeNumber(ore.x);
    item["y"] = SaveValue::makeNumber(ore.y);
    oreList.push(item);
  }
  value["ores"] = oreList;
  SaveValue spawnValue = SaveValue::makeObject();
  spawnValue["x"] = SaveValue::makeNumber(spawn.x);
  spawnValue["y"] = SaveValue::makeNumber(spawn.y);
  value["spawn"] = spawnValue;
  return value;
}

bool Terrain::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  const int newWidth = static_cast<int>(value["width"].asNumber(0));
  const int newHeight = static_cast<int>(value["height"].asNumber(0));
  if (newWidth <= 0 || newHeight <= 0) return false;
  const std::string packed = value["tiles"].asString();
  if (packed.size() != static_cast<std::size_t>(newWidth) * static_cast<std::size_t>(newHeight)) return false;
  width = newWidth;
  height = newHeight;
  tileSize = static_cast<int>(value["tileSize"].asNumber(16));
  seed = static_cast<std::uint32_t>(value["seed"].asNumber(0));
  tiles.resize(packed.size());
  for (std::size_t index = 0; index < packed.size(); ++index) tiles[index] = (packed[index] - '0') - 1;
  columns.clear();
  if (value.has("columns") && value["columns"].isArray()) {
    for (const auto& entry : value["columns"].array) {
      TerrainColumn column{};
      column.groundHeight = static_cast<int>(entry["ground"].asNumber(0));
      column.surfaceTile = static_cast<int>(entry["surface"].asNumber(0));
      column.subsurfaceTile = static_cast<int>(entry["subsurface"].asNumber(1));
      column.deepTile = static_cast<int>(entry["deep"].asNumber(2));
      column.water = entry["water"].asBool(false);
      column.cave = entry["cave"].asBool(false);
      columns.push_back(column);
    }
  }
  oreNodes.clear();
  if (value.has("ores") && value["ores"].isArray()) {
    for (const auto& entry : value["ores"].array) {
      oreNodes.push_back(Vec2{static_cast<Scalar>(entry["x"].asNumber(0)), static_cast<Scalar>(entry["y"].asNumber(0))});
    }
  }
  spawn = Vec2{static_cast<Scalar>(value["spawn"]["x"].asNumber(0)), static_cast<Scalar>(value["spawn"]["y"].asNumber(0))};
  return true;
}

Terrain TerrainGenerator::generate() {
  Terrain terrain;
  terrain.width = maxOf(settings_.width, 8);
  terrain.height = maxOf(settings_.height, 8);
  terrain.tileSize = maxOf(settings_.tileSize, 1);
  terrain.seed = settings_.seed;
  terrain.tiles.assign(static_cast<std::size_t>(terrain.width) * static_cast<std::size_t>(terrain.height), -1);
  terrain.columns.resize(static_cast<std::size_t>(terrain.width));
  Noise noise(settings_.seed);
  const int baseHeight = terrain.height / 2;
  for (int x = 0; x < terrain.width; ++x) {
    const Scalar value = noise.fractal(NoiseKind::Simplex, static_cast<Scalar>(x) * settings_.frequency, Scalar{0}, settings_.octaves, Scalar{2}, Scalar{0.5f});
    const Scalar offset = (value - Scalar{0.5f}) * Scalar{2} * settings_.amplitude;
    const int ground = minOf(maxOf(static_cast<int>(std::lroundf(static_cast<Scalar>(baseHeight) + offset)), 4), terrain.height - 2);
    TerrainColumn& column = terrain.columns[static_cast<std::size_t>(x)];
    column.groundHeight = ground;
    column.surfaceTile = 0;
    column.subsurfaceTile = 1;
    column.deepTile = 2;
    const Scalar waterHeight = static_cast<Scalar>(terrain.height) * settings_.waterLevel;
    column.water = static_cast<Scalar>(ground) > waterHeight;
    for (int y = 0; y < terrain.height; ++y) {
      int tileValue = -1;
      if (y == ground) {
        tileValue = 0;
      } else if (y > ground && y <= ground + 4) {
        tileValue = 1;
      } else if (y > ground + 4) {
        tileValue = 2;
      }
      terrain.setTile(x, y, tileValue);
    }
    for (int y = 0; y < ground; ++y) {
      if (column.water && static_cast<Scalar>(y) >= waterHeight) terrain.setTile(x, y, 3);
    }
  }
  if (settings_.erosion) applyErosion(terrain, noise);
  if (settings_.caves) carveCaves(terrain, noise);
  if (settings_.oreVeins) {
    Random random(settings_.seed ^ 0x51ed270bu);
    placeOres(terrain, random);
  }
  const int spawnX = terrain.width / 2;
  terrain.spawn = Vec2{static_cast<Scalar>(spawnX) * static_cast<Scalar>(terrain.tileSize),
                       static_cast<Scalar>(terrain.heightAt(spawnX) - 1) * static_cast<Scalar>(terrain.tileSize)};
  return terrain;
}

Terrain TerrainGenerator::generateFrom(std::uint32_t seed, int width, int height, int tileSize) {
  TerrainSettings settings{};
  settings.seed = seed;
  settings.width = width;
  settings.height = height;
  settings.tileSize = tileSize;
  TerrainGenerator generator(settings);
  return generator.generate();
}

void TerrainGenerator::applyErosion(Terrain& terrain, const Noise& noise) {
  const int passes = maxOf(settings_.erosionPasses, 1);
  std::vector<int> heights(static_cast<std::size_t>(terrain.width));
  for (int x = 0; x < terrain.width; ++x) heights[static_cast<std::size_t>(x)] = terrain.columns[static_cast<std::size_t>(x)].groundHeight;
  for (int pass = 0; pass < passes; ++pass) {
    std::vector<int> next = heights;
    for (int x = 1; x < terrain.width - 1; ++x) {
      const int average = (heights[static_cast<std::size_t>(x - 1)] + heights[static_cast<std::size_t>(x)] + heights[static_cast<std::size_t>(x + 1)]) / 3;
      next[static_cast<std::size_t>(x)] = average;
    }
    heights.swap(next);
  }
  for (int x = 0; x < terrain.width; ++x) {
    TerrainColumn& column = terrain.columns[static_cast<std::size_t>(x)];
    const int previous = column.groundHeight;
    const int ground = minOf(maxOf(heights[static_cast<std::size_t>(x)], 4), terrain.height - 2);
    if (ground == previous) continue;
    for (int y = 0; y < terrain.height; ++y) {
      int tileValue = -1;
      if (y == ground) {
        tileValue = 0;
      } else if (y > ground && y <= ground + 4) {
        tileValue = 1;
      } else if (y > ground + 4) {
        tileValue = 2;
      }
      terrain.setTile(x, y, tileValue);
    }
    column.groundHeight = ground;
    const Scalar waterHeight = static_cast<Scalar>(terrain.height) * settings_.waterLevel;
    column.water = static_cast<Scalar>(ground) > waterHeight;
    for (int y = 0; y < ground; ++y) {
      if (column.water && static_cast<Scalar>(y) >= waterHeight) terrain.setTile(x, y, 3);
    }
  }
  (void)noise;
}

void TerrainGenerator::carveCaves(Terrain& terrain, const Noise& noise) {
  for (int x = 1; x < terrain.width - 1; ++x) {
    const int ground = terrain.columns[static_cast<std::size_t>(x)].groundHeight;
    for (int y = ground + 6; y < terrain.height - 1; ++y) {
      const Scalar value = noise.fractal(NoiseKind::Simplex, static_cast<Scalar>(x) * Scalar{0.09f}, static_cast<Scalar>(y) * Scalar{0.09f}, 3, Scalar{2},
                                         Scalar{0.5f});
      if (value < settings_.caveDensity) {
        terrain.setTile(x, y, -1);
        if (y == ground + 6) terrain.columns[static_cast<std::size_t>(x)].cave = true;
      }
    }
  }
}

void TerrainGenerator::placeOres(Terrain& terrain, Random& random) {
  const int attempts = static_cast<int>(static_cast<Scalar>(terrain.width * terrain.height) * settings_.oreDensity);
  for (int attempt = 0; attempt < attempts; ++attempt) {
    const int x = random.intRange(1, maxOf(1, terrain.width - 2));
    const int ground = terrain.columns[static_cast<std::size_t>(x)].groundHeight;
    if (ground + 3 >= terrain.height) continue;
    const int y = random.intRange(ground + 3, terrain.height - 2);
    if (terrain.tile(x, y) < 0) continue;
    terrain.setTile(x, y, 4);
    terrain.oreNodes.push_back(Vec2{static_cast<Scalar>(x) * static_cast<Scalar>(terrain.tileSize) + static_cast<Scalar>(terrain.tileSize) * Scalar{0.5f},
                                    static_cast<Scalar>(y) * static_cast<Scalar>(terrain.tileSize) + static_cast<Scalar>(terrain.tileSize) * Scalar{0.5f}});
  }
}

}
