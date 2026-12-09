#pragma once

#include "b2d/core/event_bus.hpp"
#include "b2d/core/random.hpp"
#include "b2d/core/save_system.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

class Camera2D;

enum class NoiseKind : std::uint8_t { Value = 0, Gradient = 1, Simplex = 2, Worley = 3, Ridged = 4, Count = 5 };

[[nodiscard]] constexpr const char* noiseKindName(NoiseKind kind) noexcept {
  switch (kind) {
    case NoiseKind::Value: return "value";
    case NoiseKind::Gradient: return "gradient";
    case NoiseKind::Simplex: return "simplex";
    case NoiseKind::Worley: return "worley";
    case NoiseKind::Ridged: return "ridged";
    default: return "unknown";
  }
}

class Noise {
 public:
  Noise() = default;
  explicit Noise(std::uint32_t seed) : seed_(seed), permutation_(buildPermutation(seed)) {}

  void setSeed(std::uint32_t seed);
  [[nodiscard]] std::uint32_t seed() const noexcept { return seed_; }

  [[nodiscard]] Scalar value(Scalar x, Scalar y) const;
  [[nodiscard]] Scalar gradient(Scalar x, Scalar y) const;
  [[nodiscard]] Scalar simplex(Scalar x, Scalar y) const;
  [[nodiscard]] Scalar worley(Scalar x, Scalar y) const;
  [[nodiscard]] Scalar ridged(Scalar x, Scalar y) const;
  [[nodiscard]] Scalar sample(NoiseKind kind, Scalar x, Scalar y) const;

  [[nodiscard]] Scalar fractal(Scalar x, Scalar y, int octaves = 4, Scalar lacunarity = Scalar{2}, Scalar gain = Scalar{0.5f}) const;
  [[nodiscard]] Scalar fractal(NoiseKind kind, Scalar x, Scalar y, int octaves, Scalar lacunarity, Scalar gain) const;
  [[nodiscard]] Scalar turbulence(Scalar x, Scalar y, int octaves = 4) const;

 private:
  [[nodiscard]] static std::vector<std::uint8_t> buildPermutation(std::uint32_t seed);
  [[nodiscard]] std::uint8_t hash(int x, int y) const;

  std::uint32_t seed_ = 1337;
  std::vector<std::uint8_t> permutation_;
};

struct NoiseSettings {
  NoiseKind kind = NoiseKind::Simplex;
  std::uint32_t seed = 1337;
  Scalar frequency = Scalar{0.01f};
  int octaves = 4;
  Scalar lacunarity = Scalar{2};
  Scalar gain = Scalar{0.5f};
  Scalar amplitude = Scalar{1};
  Vec2 offset{};
};

class NoiseSampler {
 public:
  NoiseSampler() = default;
  explicit NoiseSampler(const NoiseSettings& settings) : settings_(settings), noise_(settings.seed) {}

  void setSettings(const NoiseSettings& settings);
  [[nodiscard]] const NoiseSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] Scalar sample(Scalar x, Scalar y) const;
  [[nodiscard]] Scalar sampleNormalized(Scalar x, Scalar y) const;

 private:
  NoiseSettings settings_{};
  Noise noise_{};
};

enum class RoomStyle : std::uint8_t { Rectangular = 0, Cellular = 1, Rooms = 2, Bsp = 3 };

struct ProceduralSettings {
  NoiseSettings noise{};
  int width = 128;
  int height = 128;
  Scalar fill = Scalar{0.45f};
  int smoothIterations = 4;
  RoomStyle roomStyle = RoomStyle::Rooms;
  int roomAttempts = 180;
  int roomMinSize = 6;
  int roomMaxSize = 18;
  int corridorWidth = 2;
  bool connectRooms = true;
  int bspDepth = 4;
  Scalar lootDensity = Scalar{0.05f};
  Scalar enemyDensity = Scalar{0.02f};
  std::uint32_t seed = 2024;
};

enum class CellType : std::uint8_t { Empty = 0, Floor = 1, Wall = 2, Water = 3, Loot = 4, Spawn = 5, Enemy = 6, Exit = 7, Count = 8 };

struct ProceduralRoom {
  Rect bounds{};
  Vec2 center{};
  bool connected = false;
  std::string kind;
};

struct ProceduralMap {
  int width = 0;
  int height = 0;
  std::vector<CellType> cells;
  std::vector<ProceduralRoom> rooms;
  Vec2 spawn{};
  Vec2 exit{};
  std::uint32_t seed = 0;

  [[nodiscard]] bool valid() const noexcept { return width > 0 && height > 0 && cells.size() == static_cast<std::size_t>(width) * static_cast<std::size_t>(height); }
  [[nodiscard]] CellType at(int x, int y) const;
  void set(int x, int y, CellType type);
  [[nodiscard]] bool walkable(int x, int y) const;
  [[nodiscard]] std::size_t count(CellType type) const;
  [[nodiscard]] std::vector<Vec2> positions(CellType type) const;
  [[nodiscard]] std::string toAscii() const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
};

class ProceduralGenerator {
 public:
  explicit ProceduralGenerator(const ProceduralSettings& settings = {}) : settings_(settings) {}

  void setSettings(const ProceduralSettings& settings) { settings_ = settings; }
  [[nodiscard]] const ProceduralSettings& settings() const noexcept { return settings_; }

  [[nodiscard]] ProceduralMap generateDungeon();
  [[nodiscard]] ProceduralMap generateCave();
  [[nodiscard]] ProceduralMap generateArena();
  [[nodiscard]] ProceduralMap generate();

  [[nodiscard]] static ProceduralMap generateFrom(std::uint32_t seed, int width, int height, RoomStyle style);
  [[nodiscard]] static std::vector<Vec2> scatter(const ProceduralMap& proceduralMap, CellType on, Scalar density, std::uint32_t seed);

 private:
  void carveRooms(ProceduralMap& map, Random& random);
  void carveBsp(ProceduralMap& map, Random& random);
  void carveCorridors(ProceduralMap& map, Random& random);
  void smooth(ProceduralMap& map, int iterations);
  void placeSpawnAndExit(ProceduralMap& map);
  void scatterEntities(ProceduralMap& proceduralMap, Random& random);

  ProceduralSettings settings_{};
};

enum class TerrainLayer : std::uint8_t { Surface = 0, Subsurface = 1, Deep = 2, Bedrock = 3 };

struct TerrainSettings {
  int width = 256;
  int height = 128;
  int tileSize = 16;
  Scalar amplitude = Scalar{28};
  Scalar frequency = Scalar{0.02f};
  int octaves = 5;
  Scalar caveDensity = Scalar{0.42f};
  int caveSmooth = 3;
  Scalar waterLevel = Scalar{0.62f};
  std::uint32_t seed = 7;
  bool erosion = true;
  int erosionPasses = 2;
  bool caves = true;
  bool oreVeins = true;
  Scalar oreDensity = Scalar{0.02f};
};

struct TerrainColumn {
  int groundHeight = 0;
  int surfaceTile = 0;
  int subsurfaceTile = 0;
  int deepTile = 0;
  bool water = false;
  bool cave = false;
};

struct Terrain {
  int width = 0;
  int height = 0;
  int tileSize = 16;
  std::vector<TerrainColumn> columns;
  std::vector<int> tiles;
  std::vector<Vec2> oreNodes;
  Vec2 spawn{};
  std::uint32_t seed = 0;

  [[nodiscard]] bool valid() const noexcept { return width > 0 && height > 0 && !columns.empty(); }
  [[nodiscard]] const TerrainColumn* column(int x) const;
  [[nodiscard]] int tile(int x, int y) const;
  void setTile(int x, int y, int value);
  [[nodiscard]] bool solid(int x, int y) const;
  [[nodiscard]] int heightAt(int x) const;
  [[nodiscard]] Scalar worldHeightAt(Scalar worldX) const;
  [[nodiscard]] Rect bounds() const;
  [[nodiscard]] std::string toAscii() const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
};

class TerrainGenerator {
 public:
  explicit TerrainGenerator(const TerrainSettings& settings = {}) : settings_(settings) {}

  void setSettings(const TerrainSettings& settings) { settings_ = settings; }
  [[nodiscard]] const TerrainSettings& settings() const noexcept { return settings_; }

  [[nodiscard]] Terrain generate();
  [[nodiscard]] static Terrain generateFrom(std::uint32_t seed, int width, int height, int tileSize);

 private:
  void applyErosion(Terrain& terrain, const Noise& noise);
  void carveCaves(Terrain& terrain, const Noise& noise);
  void placeOres(Terrain& terrain, Random& random);

  TerrainSettings settings_{};
};

struct WaterBody {
  std::string id;
  Rect bounds{};
  Scalar level = Scalar{0};
  Scalar depth = Scalar{0};
  Scalar flow = Scalar{0};
  Color shallow = Color{0.24f, 0.55f, 0.86f, 0.75f};
  Color deep = Color{0.05f, 0.16f, 0.38f, 0.92f};
  Scalar waveAmplitude = Scalar{3};
  Scalar waveLength = Scalar{64};
  Scalar waveSpeed = Scalar{1.2f};
  bool animated = true;
};

struct WaterSettings {
  Scalar gravity = Scalar{980};
  Scalar damping = Scalar{0.02f};
  Scalar spread = Scalar{0.25f};
  Scalar maxDepth = Scalar{1};
  Scalar buoyancy = Scalar{1.6f};
  Scalar drag = Scalar{2.4f};
  int surfaceSegments = 32;
};

class WaterSystem {
 public:
  WaterSystem() = default;
  explicit WaterSystem(const WaterSettings& settings) : settings_(settings) {}

  void setSettings(const WaterSettings& settings) { settings_ = settings; }
  [[nodiscard]] const WaterSettings& settings() const noexcept { return settings_; }

  void addBody(const WaterBody& body);
  [[nodiscard]] bool removeBody(const std::string& id);
  void clear();
  [[nodiscard]] WaterBody* body(const std::string& id);
  [[nodiscard]] const WaterBody* body(const std::string& id) const;
  [[nodiscard]] const std::vector<WaterBody>& bodies() const noexcept { return bodies_; }
  [[nodiscard]] std::size_t size() const noexcept { return bodies_.size(); }

  void update(Scalar deltaTime);
  void splash(const std::string& id, Scalar position, Scalar force);
  [[nodiscard]] Scalar heightAt(const std::string& id, Scalar position) const;
  [[nodiscard]] Scalar surfaceLevel(const std::string& id) const;
  [[nodiscard]] std::vector<Vec2> surface(const std::string& id) const;
  [[nodiscard]] Vec2 buoyancyAt(const std::string& id, const Vec2& point, Scalar volume, Scalar mass) const;
  [[nodiscard]] Scalar dragAt(const std::string& id, const Vec2& point) const;
  [[nodiscard]] bool inside(const std::string& id, const Vec2& point) const;
  void draw(DrawList& list) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] std::vector<Scalar>* heights(const std::string& id);
  [[nodiscard]] const std::vector<Scalar>* heights(const std::string& id) const;

  WaterSettings settings_{};
  std::vector<WaterBody> bodies_;
  std::unordered_map<std::string, std::vector<Scalar>> surfaceHeights_;
  std::unordered_map<std::string, std::vector<Scalar>> surfaceVelocity_;
  Scalar time_ = Scalar{0};
};

enum class WeatherKind : std::uint8_t { Clear = 0, Rain = 1, Snow = 2, Storm = 3, Fog = 4, Wind = 5, Sandstorm = 6, Count = 7 };

[[nodiscard]] constexpr const char* weatherKindName(WeatherKind kind) noexcept {
  switch (kind) {
    case WeatherKind::Clear: return "clear";
    case WeatherKind::Rain: return "rain";
    case WeatherKind::Snow: return "snow";
    case WeatherKind::Storm: return "storm";
    case WeatherKind::Fog: return "fog";
    case WeatherKind::Wind: return "wind";
    case WeatherKind::Sandstorm: return "sandstorm";
    default: return "unknown";
  }
}

struct WeatherParticle {
  Vec2 position{};
  Vec2 velocity{};
  Scalar life = Scalar{1};
  Scalar size = Scalar{2};
};

struct WeatherSettings {
  WeatherKind kind = WeatherKind::Clear;
  Scalar intensity = Scalar{1};
  Scalar wind = Scalar{0};
  Scalar gravity = Scalar{420};
  Scalar transitionSpeed = Scalar{0.6f};
  Scalar fogDensity = Scalar{0.35f};
  Color tint = Color::white();
  Color fogColor = Color{0.62f, 0.66f, 0.72f, 1.0f};
  int maxParticles = 600;
  Scalar lightningChance = Scalar{0.02f};
  std::uint32_t seed = 99;
  bool affectLights = true;
};

struct WeatherSample {
  WeatherKind kind = WeatherKind::Clear;
  Scalar intensity = Scalar{0};
  Scalar wind = Scalar{0};
  Scalar visibility = Scalar{1};
  Scalar wetness = Scalar{0};
  Color tint = Color::white();
  bool lightning = false;
};

class WeatherSystem {
 public:
  WeatherSystem() = default;
  explicit WeatherSystem(const WeatherSettings& settings);

  void setSettings(const WeatherSettings& settings);
  [[nodiscard]] const WeatherSettings& settings() const noexcept { return current_; }

  void setWeather(WeatherKind kind, Scalar intensity = Scalar{1}, Scalar blendTime = Scalar{1});
  [[nodiscard]] WeatherKind kind() const noexcept { return target_.kind; }
  [[nodiscard]] WeatherKind previousKind() const noexcept { return current_.kind; }
  [[nodiscard]] bool transitioning() const noexcept { return blend_ < Scalar{1}; }
  [[nodiscard]] Scalar blend() const noexcept { return blend_; }

  void setViewport(const Rect& viewport) { viewport_ = viewport; }
  [[nodiscard]] const Rect& viewport() const noexcept { return viewport_; }

  void update(Scalar deltaTime, const Vec2& focus = Vec2{});
  [[nodiscard]] WeatherSample sample() const;
  [[nodiscard]] const std::vector<WeatherParticle>& particles() const noexcept { return particles_; }
  [[nodiscard]] Scalar wetness() const noexcept { return wetness_; }
  [[nodiscard]] Scalar visibility() const;
  [[nodiscard]] Color ambientTint() const;
  [[nodiscard]] bool lightningFlash() const noexcept { return flash_ > Scalar{0}; }
  [[nodiscard]] Scalar flashIntensity() const noexcept { return flash_; }

  void draw(DrawList& list) const;
  void drawOverlay(DrawList& list) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  void respawn(WeatherParticle& particle, bool initial);
  [[nodiscard]] Scalar lerp(Scalar from, Scalar to) const;

  WeatherSettings current_{};
  WeatherSettings target_{};
  WeatherSettings from_{};
  Rect viewport_{0, 0, 1280, 720};
  std::vector<WeatherParticle> particles_;
  Random random_{99};
  Scalar blend_ = Scalar{1};
  Scalar blendDuration_ = Scalar{1};
  Scalar wetness_ = Scalar{0};
  Scalar flash_ = Scalar{0};
  Scalar time_ = Scalar{0};
};

enum class ParallaxBlend : std::uint8_t { Normal = 0, Additive = 1, Multiply = 2, Screen = 3 };

struct ParallaxLayer {
  std::string id;
  std::string textureId;
  Scalar factor = Scalar{0.5f};
  Scalar scale = Scalar{1};
  Vec2 offset{};
  Vec2 repeat{1, 1};
  bool tileX = true;
  bool tileY = false;
  bool scrollAuto = false;
  Vec2 autoScroll{};
  Color tint = Color::white();
  Scalar opacity = Scalar{1};
  int depth = 0;
  ParallaxBlend blend = ParallaxBlend::Normal;
};

struct ParallaxSettings {
  bool pixelSnap = true;
  Scalar zoomInfluence = Scalar{1};
  Scalar maxParallax = Scalar{2};
  Vec2 origin{};
};

class ParallaxSystem {
 public:
  ParallaxSystem() = default;

  void setSettings(const ParallaxSettings& settings) { settings_ = settings; }
  [[nodiscard]] const ParallaxSettings& settings() const noexcept { return settings_; }

  void addLayer(const ParallaxLayer& layer);
  [[nodiscard]] bool removeLayer(const std::string& id);
  void clear();
  [[nodiscard]] ParallaxLayer* layer(const std::string& id);
  [[nodiscard]] const std::vector<ParallaxLayer>& layers() const noexcept { return layers_; }
  [[nodiscard]] std::size_t size() const noexcept { return layers_.size(); }
  void setFactor(const std::string& id, Scalar factor);

  void update(Scalar deltaTime);
  void draw(DrawList& list, const Camera2D& camera) const;
  [[nodiscard]] Vec2 offsetFor(const ParallaxLayer& layer, const Camera2D& camera) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  ParallaxSettings settings_{};
  std::vector<ParallaxLayer> layers_;
  Scalar time_ = Scalar{0};
};

struct ShakeProfile {
  Scalar amplitude = Scalar{6};
  Scalar duration = Scalar{0.35f};
  Scalar frequency = Scalar{28};
  Scalar falloff = Scalar{2};
  Scalar rotation = Scalar{0.01f};
  bool traumaDecay = true;
  Scalar traumaDecayRate = Scalar{1.6f};
};

class ScreenShakeSystem {
 public:
  ScreenShakeSystem() = default;

  void setProfile(const ShakeProfile& profile) { profile_ = profile; }
  [[nodiscard]] const ShakeProfile& profile() const noexcept { return profile_; }

  void shake(Scalar intensity = Scalar{1}, Scalar duration = Scalar{-1}, Scalar frequency = Scalar{-1});
  void addTrauma(Scalar amount);
  [[nodiscard]] Scalar trauma() const noexcept { return trauma_; }
  void stop();
  [[nodiscard]] bool active() const noexcept { return trauma_ > Scalar{0} || time_ < duration_; }
  void update(Scalar deltaTime);
  [[nodiscard]] Vec2 offset() const noexcept { return offset_; }
  [[nodiscard]] Scalar rotation() const noexcept { return rotation_; }
  void apply(Camera2D& camera) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] Scalar envelope(Scalar progress) const;

  ShakeProfile profile_{};
  Scalar trauma_ = Scalar{0};
  Scalar time_ = Scalar{0};
  Scalar duration_ = Scalar{0};
  Scalar frequency_ = Scalar{28};
  Scalar intensity_ = Scalar{1};
  Vec2 offset_{};
  Scalar rotation_ = Scalar{0};
  Random random_{4242};
};

enum class PostEffectKind : std::uint8_t { Vignette = 0, ChromaticAberration = 1, Bloom = 2, ColorGrading = 3, Grain = 4, Scanlines = 5, Blur = 6, Pixelate = 7, Wave = 8, Count = 9 };

[[nodiscard]] constexpr const char* postEffectKindName(PostEffectKind kind) noexcept {
  switch (kind) {
    case PostEffectKind::Vignette: return "vignette";
    case PostEffectKind::ChromaticAberration: return "chromatic-aberration";
    case PostEffectKind::Bloom: return "bloom";
    case PostEffectKind::ColorGrading: return "color-grading";
    case PostEffectKind::Grain: return "grain";
    case PostEffectKind::Scanlines: return "scanlines";
    case PostEffectKind::Blur: return "blur";
    case PostEffectKind::Pixelate: return "pixelate";
    case PostEffectKind::Wave: return "wave";
    default: return "unknown";
  }
}

struct PostEffect {
  std::string id;
  PostEffectKind kind = PostEffectKind::Vignette;
  bool enabled = true;
  Scalar intensity = Scalar{1};
  Scalar threshold = Scalar{0.6f};
  Scalar radius = Scalar{0.75f};
  Scalar amount = Scalar{1};
  Scalar saturation = Scalar{1};
  Scalar contrast = Scalar{1};
  Scalar brightness = Scalar{0};
  Color color = Color::white();
  Vec2 direction{1, 0};
  int order = 0;
  std::unordered_map<std::string, Scalar> parameters;
};

class PostProcessingStack {
 public:
  PostProcessingStack() = default;

  void add(const PostEffect& effect);
  [[nodiscard]] bool remove(const std::string& id);
  void clear();
  void setEnabled(const std::string& id, bool enabled);
  [[nodiscard]] bool enabled(const std::string& id) const;
  void setIntensity(const std::string& id, Scalar intensity);
  [[nodiscard]] PostEffect* effect(const std::string& id);
  [[nodiscard]] const PostEffect* effect(const std::string& id) const;
  [[nodiscard]] const std::vector<PostEffect>& effects() const noexcept { return effects_; }
  [[nodiscard]] std::size_t size() const noexcept { return effects_.size(); }
  [[nodiscard]] std::size_t enabledCount() const;

  void apply(Color& color, const Vec2& uv, Scalar time) const;
  void applyImage(std::vector<Color>& pixels, int width, int height, Scalar time) const;
  void drawOverlay(DrawList& list, const Rect& viewport, Scalar time) const;
  [[nodiscard]] Color applyTo(const Color& color, const Vec2& uv, Scalar time) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  [[nodiscard]] static PostProcessingStack preset(const std::string& name);

 private:
  void sortEffects();

  std::vector<PostEffect> effects_;
};

enum class TransitionKind : std::uint8_t { None = 0, Fade = 1, Wipe = 2, Slide = 3, Circle = 4, Dissolve = 5, Pixelate = 6, Curtain = 7, Count = 8 };

[[nodiscard]] constexpr const char* transitionKindName(TransitionKind kind) noexcept {
  switch (kind) {
    case TransitionKind::None: return "none";
    case TransitionKind::Fade: return "fade";
    case TransitionKind::Wipe: return "wipe";
    case TransitionKind::Slide: return "slide";
    case TransitionKind::Circle: return "circle";
    case TransitionKind::Dissolve: return "dissolve";
    case TransitionKind::Pixelate: return "pixelate";
    case TransitionKind::Curtain: return "curtain";
    default: return "unknown";
  }
}

struct TransitionEffect {
  TransitionKind kind = TransitionKind::Fade;
  Scalar duration = Scalar{0.4f};
  Color color = Color::black();
  Vec2 direction{1, 0};
  Scalar smoothness = Scalar{0.1f};
  bool coverAndReveal = true;
  std::string label;
};

class TransitionSystem {
 public:
  TransitionSystem() = default;

  void play(const TransitionEffect& effect, std::function<void()> midpoint = {}, std::function<void()> finished = {});
  void stop();
  [[nodiscard]] bool active() const noexcept { return active_; }
  [[nodiscard]] Scalar progress() const noexcept { return progress_; }
  [[nodiscard]] bool covered() const noexcept { return progress_ >= Scalar{0.5f}; }
  [[nodiscard]] TransitionKind kind() const noexcept { return effect_.kind; }
  [[nodiscard]] const TransitionEffect& effect() const noexcept { return effect_; }

  void update(Scalar deltaTime);
  [[nodiscard]] Scalar coverage() const;
  void draw(DrawList& list, const Rect& viewport) const;
  [[nodiscard]] Color sample(const Vec2& uv) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  TransitionEffect effect_{};
  Scalar progress_ = Scalar{0};
  bool active_ = false;
  bool firedMidpoint_ = false;
  std::function<void()> midpoint_;
  std::function<void()> finished_;
};

struct Decal {
  std::string id;
  std::string textureId;
  Vec2 position{};
  Vec2 size{64, 64};
  Scalar rotation = Scalar{0};
  Color tint = Color::white();
  Scalar opacity = Scalar{1};
  Scalar fadeTime = Scalar{0};
  Scalar lifetime = Scalar{-1};
  int layer = 0;
  bool sticky = true;
  Scalar fadeAge = Scalar{0};
};

class DecalSystem {
 public:
  DecalSystem() = default;

  void setCapacity(std::size_t capacity) { capacity_ = capacity < 1 ? 1 : capacity; }
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

  std::string add(const Decal& decal);
  [[nodiscard]] bool remove(const std::string& id);
  void clear();
  [[nodiscard]] Decal* decal(const std::string& id);
  [[nodiscard]] const std::vector<Decal>& decals() const noexcept { return decals_; }
  [[nodiscard]] std::size_t size() const noexcept { return decals_.size(); }

  void update(Scalar deltaTime);
  [[nodiscard]] std::string stampAt(const Vec2& position, const std::string& textureId, const Vec2& size, Scalar lifetime = Scalar{-1});
  void draw(DrawList& list) const;
  [[nodiscard]] std::vector<std::string> overlapping(const Rect& area) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  std::size_t capacity_ = 256;
  std::vector<Decal> decals_;
  std::uint64_t nextId_ = 1;
};

enum class FogRevealShape : std::uint8_t { Circle = 0, Square = 1, Cone = 2 };

struct FogSettings {
  int cellSize = 16;
  int width = 0;
  int height = 0;
  Scalar fogAlpha = Scalar{0.92f};
  Color fogColor = Color{0.02f, 0.03f, 0.05f, 1.0f};
  bool smoothEdges = true;
  bool rememberExplored = true;
  Scalar exploredAlpha = Scalar{0.45f};
  Scalar revealRadius = Scalar{5};
  Scalar visionAngle = Scalar{1.2f};
  FogRevealShape shape = FogRevealShape::Circle;
};

class FogOfWar {
 public:
  FogOfWar() = default;
  explicit FogOfWar(const FogSettings& settings);

  void configure(const FogSettings& settings);
  [[nodiscard]] const FogSettings& settings() const noexcept { return settings_; }
  void reset();
  void clearExplored();
  [[nodiscard]] bool configured() const noexcept { return settings_.width > 0 && settings_.height > 0; }

  void reveal(int cellX, int cellY);
  void revealCircle(Scalar worldX, Scalar worldY, Scalar radius);
  void revealRect(const Rect& area);
  void revealCone(const Vec2& origin, Scalar angle, Scalar radius);
  void hide(int cellX, int cellY);
  [[nodiscard]] bool visible(int cellX, int cellY) const;
  [[nodiscard]] bool explored(int cellX, int cellY) const;
  [[nodiscard]] bool visibleWorld(const Vec2& world) const;
  [[nodiscard]] Scalar visibilityAt(const Vec2& world) const;
  [[nodiscard]] std::size_t visibleCount() const;
  [[nodiscard]] std::size_t exploredCount() const;

  void update(Scalar deltaTime);
  void draw(DrawList& list, const Rect& viewport) const;
  [[nodiscard]] std::string toAscii() const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] bool inBounds(int x, int y) const;

  FogSettings settings_{};
  std::vector<std::uint8_t> visible_;
  std::vector<std::uint8_t> explored_;
  Scalar time_ = Scalar{0};
};

struct Fragment {
  std::string id;
  std::string sourceId;
  Vec2 position{};
  Vec2 velocity{};
  Scalar rotation = Scalar{0};
  Scalar angularVelocity = Scalar{0};
  Vec2 size{8, 8};
  Color color = Color::white();
  Scalar lifetime = Scalar{2};
  Scalar age = Scalar{0};
  Scalar gravity = Scalar{600};
  Scalar drag = Scalar{0.2f};
  bool solid = true;
};

struct DestructionSettings {
  int pieces = 6;
  Scalar impulse = Scalar{220};
  Scalar lifetime = Scalar{2.5f};
  Scalar gravity = Scalar{700};
  Scalar minPieceSize = Scalar{2};
  bool spawnFragments = true;
  bool spawnDebris = true;
  Color debrisColor = Color{0.5f, 0.45f, 0.4f, 1};
  int debrisPerPiece = 2;
};

struct DestructionEvent {
  std::string objectId;
  Vec2 position{};
  Scalar force = Scalar{1};
  int pieces = 0;
  std::string source;
};

class DestructionSystem {
 public:
  DestructionSystem() = default;

  void setSettings(const DestructionSettings& settings) { settings_ = settings; }
  [[nodiscard]] const DestructionSettings& settings() const noexcept { return settings_; }
  void setBounds(const Rect& bounds) { bounds_ = bounds; }
  [[nodiscard]] const Rect& bounds() const noexcept { return bounds_; }

  void registerObject(const std::string& id, const Rect& area, Scalar health = Scalar{1}, bool indestructible = false);
  [[nodiscard]] bool destroy(const std::string& id, const Vec2& impact, Scalar force = Scalar{1});
  [[nodiscard]] bool damage(const std::string& id, Scalar amount, const Vec2& impact);
  [[nodiscard]] bool intact(const std::string& id) const;
  [[nodiscard]] Scalar health(const std::string& id) const;
  [[nodiscard]] std::size_t destroyedCount() const noexcept { return destroyedCount_; }

  void update(Scalar deltaTime);
  [[nodiscard]] const std::vector<Fragment>& fragments() const noexcept { return fragments_; }
  void draw(DrawList& list) const;
  void onDestroyed(std::function<void(const DestructionEvent&)> handler) { onDestroyed_ = std::move(handler); }
  [[nodiscard]] const std::vector<DestructionEvent>& events() const noexcept { return events_; }
  void clearEvents() { events_.clear(); }
  void clear();
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  struct TrackedObject {
    std::string id;
    Rect area{};
    Scalar health = Scalar{1};
    Scalar maximum = Scalar{1};
    bool intact = true;
    bool indestructible = false;
  };

  [[nodiscard]] TrackedObject* find(const std::string& id);

  DestructionSettings settings_{};
  Rect bounds_{0, 0, 4096, 4096};
  std::vector<TrackedObject> objects_;
  std::vector<Fragment> fragments_;
  std::vector<DestructionEvent> events_;
  std::function<void(const DestructionEvent&)> onDestroyed_;
  Random random_{777};
  std::uint64_t nextFragment_ = 1;
  std::size_t destroyedCount_ = 0;
};

struct RopeNode {
  Vec2 position{};
  Vec2 previous{};
  Vec2 acceleration{};
  Scalar mass = Scalar{1};
  bool pinned = false;
};

struct RopeSettings {
  int segments = 12;
  Scalar segmentLength = Scalar{12};
  int iterations = 8;
  Scalar gravity = Scalar{980};
  Scalar damping = Scalar{0.98f};
  Scalar stiffness = Scalar{0.85f};
  Scalar breakingForce = Scalar{0};
  int constraintOrder = 2;
};

struct Rope {
  std::string id;
  std::vector<RopeNode> nodes;
  RopeSettings settings{};
  bool broken = false;
  int brokenAt = -1;
  Color color = Color{0.72f, 0.6f, 0.42f, 1};
  Scalar thickness = Scalar{2};
};

class RopeSystem {
 public:
  RopeSystem() = default;

  void setSettings(const RopeSettings& settings) { settings_ = settings; }
  [[nodiscard]] const RopeSettings& settings() const noexcept { return settings_; }

  std::string create(const Vec2& start, const Vec2& end, const RopeSettings& settings = {});
  std::string createChain(const std::vector<Vec2>& anchors, const RopeSettings& settings = {});
  [[nodiscard]] bool remove(const std::string& id);
  void clear();
  [[nodiscard]] Rope* rope(const std::string& id);
  [[nodiscard]] const std::vector<Rope>& ropes() const noexcept { return ropes_; }
  [[nodiscard]] std::size_t size() const noexcept { return ropes_.size(); }

  void pin(const std::string& id, int index, const Vec2& position);
  void unpin(const std::string& id, int index);
  void movePinned(const std::string& id, int index, const Vec2& position);
  void applyForce(const std::string& id, int index, const Vec2& force);
  void cut(const std::string& id, int index);
  [[nodiscard]] Vec2 nodePosition(const std::string& id, int index) const;
  [[nodiscard]] Vec2 center(const std::string& id) const;
  [[nodiscard]] Scalar length(const std::string& id) const;

  void update(Scalar deltaTime);
  [[nodiscard]] std::vector<std::string> query(const Vec2& point, Scalar radius) const;
  void draw(DrawList& list) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  void solve(Rope& rope, Scalar deltaTime);
  void solveSegment(Rope& rope, int first, int second);

  RopeSettings settings_{};
  std::vector<Rope> ropes_;
  std::uint64_t nextId_ = 1;
};

struct SoftBodyVertex {
  Vec2 position{};
  Vec2 previous{};
  Vec2 rest{};
  Vec2 acceleration{};
  Scalar mass = Scalar{1};
  bool pinned = false;
};

struct SoftBodySpring {
  int a = 0;
  int b = 0;
  Scalar rest = Scalar{0};
  Scalar stiffness = Scalar{1};
  Scalar damping = Scalar{0.1f};
};

struct SoftBodySettings {
  int iterations = 6;
  Scalar gravity = Scalar{600};
  Scalar pressure = Scalar{0.6f};
  Scalar damping = Scalar{0.96f};
  Scalar stiffness = Scalar{0.9f};
  bool preserveVolume = true;
  bool collision = true;
};

struct SoftBody {
  std::string id;
  std::vector<SoftBodyVertex> vertices;
  std::vector<SoftBodySpring> springs;
  std::vector<std::array<int, 3>> triangles;
  SoftBodySettings settings{};
  Color color = Color{0.85f, 0.35f, 0.4f, 0.9f};
  Vec2 center{};
  Scalar area = Scalar{0};
};

class SoftBodySystem {
 public:
  SoftBodySystem() = default;

  void setSettings(const SoftBodySettings& settings) { settings_ = settings; }
  [[nodiscard]] const SoftBodySettings& settings() const noexcept { return settings_; }
  void setBounds(const Rect& bounds) { bounds_ = bounds; }

  std::string createBlob(const Vec2& center, Scalar radius, int segments = 12, const SoftBodySettings& settings = {});
  std::string createBox(const Rect& rect, int subdivisions = 2, const SoftBodySettings& settings = {});
  std::string createCloth(const Vec2& origin, int columns, int rows, Scalar spacing, const SoftBodySettings& settings = {});
  [[nodiscard]] bool remove(const std::string& id);
  void clear();
  [[nodiscard]] SoftBody* body(const std::string& id);
  [[nodiscard]] const std::vector<SoftBody>& bodies() const noexcept { return bodies_; }
  [[nodiscard]] std::size_t size() const noexcept { return bodies_.size(); }

  void applyForce(const std::string& id, const Vec2& force);
  void applyForceAt(const std::string& id, const Vec2& point, Scalar radius, const Vec2& force);
  void pin(const std::string& id, int index, const Vec2& position);
  [[nodiscard]] Vec2 centroid(const std::string& id) const;
  [[nodiscard]] Rect bounds(const std::string& id) const;
  [[nodiscard]] bool contains(const std::string& id, const Vec2& point) const;

  void update(Scalar deltaTime);
  void draw(DrawList& list) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  void buildSprings(SoftBody& body);
  void solve(SoftBody& body, Scalar deltaTime);
  void collide(SoftBody& body);

  SoftBodySettings settings_{};
  Rect bounds_{0, 0, 4096, 4096};
  std::vector<SoftBody> bodies_;
  std::uint64_t nextId_ = 1;
};

struct GameClockTime {
  int day = 1;
  int hour = 0;
  int minute = 0;
  Scalar second = Scalar{0};
  int weekday = 0;
  int season = 0;
  int year = 1;

  [[nodiscard]] Scalar dayFraction() const;
  [[nodiscard]] Scalar totalHours() const;
  [[nodiscard]] std::string toString() const;
  [[nodiscard]] bool isNight() const;
};

struct GameTimeSettings {
  Scalar dayLength = Scalar{600};
  Scalar nightLength = Scalar{240};
  Scalar timeScale = Scalar{1};
  int daysPerSeason = 28;
  int seasons = 4;
  int daysPerWeek = 7;
  bool paused = false;
  bool realtime = false;
  Scalar startHour = Scalar{8};
  bool autoAdvance = true;
};

class GameTimeSystem {
 public:
  GameTimeSystem() = default;
  explicit GameTimeSystem(const GameTimeSettings& settings) : settings_(settings) { sync(); }

  void setSettings(const GameTimeSettings& settings);
  [[nodiscard]] const GameTimeSettings& settings() const noexcept { return settings_; }
  [[nodiscard]] GameTimeSettings& settings() noexcept { return settings_; }

  void advance(Scalar deltaTime);
  void advanceHours(Scalar hours);
  void setTime(int day, Scalar hour);
  void setHour(Scalar hour);
  void pause() { settings_.paused = true; }
  void resume() { settings_.paused = false; }
  [[nodiscard]] bool paused() const noexcept { return settings_.paused; }
  void setTimeScale(Scalar scale) { settings_.timeScale = maxOf(scale, Scalar{0}); }

  [[nodiscard]] const GameClockTime& now() const noexcept { return now_; }
  [[nodiscard]] Scalar dayFraction() const { return now_.dayFraction(); }
  [[nodiscard]] bool isNight() const { return now_.isNight(); }
  [[nodiscard]] Scalar daylight() const;
  [[nodiscard]] Color skyColor() const;
  [[nodiscard]] Color ambientColor() const;
  [[nodiscard]] std::string phase() const;

  void onHour(std::function<void(int)> handler) { onHour_ = std::move(handler); }
  void onDay(std::function<void(int)> handler) { onDay_ = std::move(handler); }
  void onSeason(std::function<void(int)> handler) { onSeason_ = std::move(handler); }
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  void sync();
  void emitChanges(int previousDay, int previousHour, int previousSeason);

  GameTimeSettings settings_{};
  GameClockTime now_{};
  std::function<void(int)> onHour_;
  std::function<void(int)> onDay_;
  std::function<void(int)> onSeason_;
};

struct GlobalEvent {
  std::string id;
  std::string name;
  std::string scope = "global";
  int priority = 0;
  bool once = false;
  bool fired = false;
  bool enabled = true;
  int minDay = 0;
  int maxDay = 0;
  Scalar chance = Scalar{1};
  std::string tag;
  std::function<void()> action;
};

struct GlobalEventRecord {
  std::string id;
  std::string name;
  int day = 0;
  Scalar time = Scalar{0};
  std::string payload;
};

class GlobalEventSystem {
 public:
  GlobalEventSystem() = default;

  void registerEvent(const GlobalEvent& event);
  [[nodiscard]] bool unregisterEvent(const std::string& id);
  [[nodiscard]] GlobalEvent* event(const std::string& id);
  [[nodiscard]] const std::vector<GlobalEvent>& events() const noexcept { return events_; }
  [[nodiscard]] std::size_t size() const noexcept { return events_.size(); }
  void setEnabled(const std::string& id, bool enabled);
  void clear();

  [[nodiscard]] bool fire(const std::string& id, const std::string& payload = {});
  [[nodiscard]] std::size_t fireTag(const std::string& tag, const std::string& payload = {});
  void update(const GameClockTime& clock, Scalar deltaTime);
  [[nodiscard]] const std::vector<GlobalEventRecord>& history() const noexcept { return history_; }
  void clearHistory() { history_.clear(); }
  void setHistoryLimit(std::size_t limit) { historyLimit_ = limit < 1 ? 1 : limit; }
  void onFired(std::function<void(const GlobalEventRecord&)> handler) { onFired_ = std::move(handler); }
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] bool eligible(const GlobalEvent& event, const GameClockTime& clock) const;

  std::vector<GlobalEvent> events_;
  std::vector<GlobalEventRecord> history_;
  std::function<void(const GlobalEventRecord&)> onFired_;
  Random random_{1234};
  Scalar elapsed_ = Scalar{0};
  std::size_t historyLimit_ = 256;
};

struct WorldSettings {
  bool enabled = true;
  bool deterministic = true;
  std::uint32_t seed = 1337;
  Scalar fixedStep = Scalar{1.0f / 60.0f};
  Rect bounds{-4096, -4096, 8192, 8192};
};

class WorldSystems {
 public:
  WorldSystems() = default;
  explicit WorldSystems(const WorldSettings& settings);

  void setSettings(const WorldSettings& settings) { settings_ = settings; }
  [[nodiscard]] const WorldSettings& settings() const noexcept { return settings_; }

  [[nodiscard]] ProceduralGenerator& procedural() noexcept { return procedural_; }
  [[nodiscard]] TerrainGenerator& terrain() noexcept { return terrain_; }
  [[nodiscard]] WaterSystem& water() noexcept { return water_; }
  [[nodiscard]] WeatherSystem& weather() noexcept { return weather_; }
  [[nodiscard]] ParallaxSystem& parallax() noexcept { return parallax_; }
  [[nodiscard]] ScreenShakeSystem& shake() noexcept { return shake_; }
  [[nodiscard]] PostProcessingStack& post() noexcept { return post_; }
  [[nodiscard]] TransitionSystem& transitions() noexcept { return transitions_; }
  [[nodiscard]] DecalSystem& decals() noexcept { return decals_; }
  [[nodiscard]] FogOfWar& fog() noexcept { return fog_; }
  [[nodiscard]] DestructionSystem& destruction() noexcept { return destruction_; }
  [[nodiscard]] RopeSystem& ropes() noexcept { return ropes_; }
  [[nodiscard]] SoftBodySystem& softBodies() noexcept { return softBodies_; }
  [[nodiscard]] GameTimeSystem& clock() noexcept { return clock_; }
  [[nodiscard]] GlobalEventSystem& events() noexcept { return events_; }

  [[nodiscard]] const ProceduralGenerator& procedural() const noexcept { return procedural_; }
  [[nodiscard]] const TerrainGenerator& terrain() const noexcept { return terrain_; }
  [[nodiscard]] const WaterSystem& water() const noexcept { return water_; }
  [[nodiscard]] const WeatherSystem& weather() const noexcept { return weather_; }
  [[nodiscard]] const ParallaxSystem& parallax() const noexcept { return parallax_; }
  [[nodiscard]] const ScreenShakeSystem& shake() const noexcept { return shake_; }
  [[nodiscard]] const PostProcessingStack& post() const noexcept { return post_; }
  [[nodiscard]] const TransitionSystem& transitions() const noexcept { return transitions_; }
  [[nodiscard]] const DecalSystem& decals() const noexcept { return decals_; }
  [[nodiscard]] const FogOfWar& fog() const noexcept { return fog_; }
  [[nodiscard]] const DestructionSystem& destruction() const noexcept { return destruction_; }
  [[nodiscard]] const RopeSystem& ropes() const noexcept { return ropes_; }
  [[nodiscard]] const SoftBodySystem& softBodies() const noexcept { return softBodies_; }
  [[nodiscard]] const GameTimeSystem& clock() const noexcept { return clock_; }
  [[nodiscard]] const GlobalEventSystem& events() const noexcept { return events_; }

  void setViewport(const Rect& viewport);
  [[nodiscard]] const Rect& viewport() const noexcept { return viewport_; }

  void update(Scalar deltaTime);
  void updatePhysics(Scalar fixedDelta);
  void draw(DrawList& list, Camera2D& camera) const;
  void drawOverlay(DrawList& list) const;
  [[nodiscard]] bool anyActive() const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  WorldSettings settings_{};
  Rect viewport_{0, 0, 1280, 720};
  ProceduralGenerator procedural_{};
  TerrainGenerator terrain_{};
  WaterSystem water_{};
  WeatherSystem weather_{};
  ParallaxSystem parallax_{};
  ScreenShakeSystem shake_{};
  PostProcessingStack post_{};
  TransitionSystem transitions_{};
  DecalSystem decals_{};
  FogOfWar fog_{};
  DestructionSystem destruction_{};
  RopeSystem ropes_{};
  SoftBodySystem softBodies_{};
  GameTimeSystem clock_{};
  GlobalEventSystem events_{};
  Scalar accumulator_ = Scalar{0};
};

}
