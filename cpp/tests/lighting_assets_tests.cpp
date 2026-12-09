#include "b2d/assets/asset_manager.hpp"
#include "b2d/assets/asset_pipeline.hpp"
#include "b2d/render/lighting.hpp"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

void testLightmap() {
  b2d::Lightmap map;
  map.resize(8, 8);
  map.fill(b2d::Color::black());
  expect(map.width() == 8 && map.height() == 8, "lightmap resized");
  expect(map.pixelCount() == 64, "lightmap pixel count");
  expect(map.sample(b2d::Scalar{0}, b2d::Scalar{0}).r == b2d::Scalar{0}, "empty lightmap is dark");
  map.pixels()[9] = b2d::Color::white();
  expect(map.at(1, 1).r == b2d::Scalar{1}, "lightmap write and read");
  expect(map.checksum() != 0, "lightmap checksum");
}

void testAttenuation() {
  using b2d::LightAttenuation;
  using b2d::LightFalloff;
  expect(LightAttenuation::evaluate(LightFalloff::Linear, b2d::Scalar{0}, b2d::Scalar{2}) == b2d::Scalar{1}, "linear at centre");
  expect(LightAttenuation::evaluate(LightFalloff::Linear, b2d::Scalar{1}, b2d::Scalar{2}) == b2d::Scalar{0}, "linear at edge");
  const b2d::Scalar half = LightAttenuation::evaluate(LightFalloff::Smooth, b2d::Scalar{0.5f}, b2d::Scalar{2});
  expect(half > b2d::Scalar{0} && half < b2d::Scalar{1}, "smooth falls off");
  expect(LightAttenuation::evaluate(LightFalloff::None, b2d::Scalar{0.9f}, b2d::Scalar{2}) == b2d::Scalar{1}, "no falloff stays flat");
}

void testLightSystem() {
  b2d::LightSystem lights;
  b2d::LightmapConfig config;
  config.width = 32;
  config.height = 32;
  config.ambient = b2d::Color::black();
  lights.configure(config);
  lights.setViewport(b2d::Aabb{b2d::Vec2{0, 0}, b2d::Vec2{320, 320}});
  const std::uint32_t id = lights.addLight(b2d::Light::point(b2d::Vec2{160, 160}, b2d::Scalar{120}, b2d::Color::white(), b2d::Scalar{1}));
  expect(lights.lightCount() == 1, "one light registered");
  const b2d::Lightmap& map = lights.bake();
  expect(!map.empty(), "lightmap baked");
  const b2d::Aabb view{b2d::Vec2{0, 0}, b2d::Vec2{320, 320}};
  const b2d::Color centre = map.sampleWorld(b2d::Vec2{160, 160}, view);
  expect(centre.r > b2d::Scalar{0.2f}, "centre of light is bright");
  const b2d::Color corner = map.sampleWorld(b2d::Vec2{0, 0}, view);
  expect(corner.r < b2d::Scalar{0.1f}, "corner of light is dark");
  expect(lights.stats().activeLights == 1, "stats count active lights");
  expect(lights.stats().litPixels > 0, "stats count lit pixels");

  b2d::Light* light = lights.light(id);
  expect(light != nullptr, "light lookup");
  if (light != nullptr) {
    light->enabled = false;
    const b2d::Lightmap& rebaked = lights.bake(true);
    expect(rebaked.sampleWorld(b2d::Vec2{160, 160}, view).r < b2d::Scalar{0.1f}, "disabled light stops contributing");
  }
  expect(lights.removeLight(id), "light removed");
  expect(lights.lightCount() == 0, "no lights left");
}

void testLightShadows() {
  b2d::LightSystem lights;
  b2d::LightmapConfig config;
  config.width = 16;
  config.height = 16;
  lights.configure(config);
  lights.setViewport(b2d::Aabb{b2d::Vec2{0, 0}, b2d::Vec2{160, 160}});
  b2d::Light light = b2d::Light::point(b2d::Vec2{20, 80}, b2d::Scalar{400}, b2d::Color::white(), b2d::Scalar{1});
  light.castsShadows = true;
  (void)lights.addLight(light);
  const std::uint32_t occluder = lights.addOccluder({b2d::Vec2{60, 40}, b2d::Vec2{60, 120}});
  expect(lights.occluderCount() == 1, "occluder registered");
  const b2d::Lightmap& map = lights.bake();
  const b2d::Aabb view{b2d::Vec2{0, 0}, b2d::Vec2{160, 160}};
  expect(map.sampleWorld(b2d::Vec2{20, 80}, view).r > b2d::Scalar{0.1f}, "light side is lit");
  expect(map.sampleWorld(b2d::Vec2{150, 80}, view).r < b2d::Scalar{0.1f}, "shadow behind occluder");
  expect(lights.removeOccluder(occluder), "occluder removed");
}

void testImageCodec() {
  const b2d::ImageData solid = b2d::ImageCodec::solid(4, 3, b2d::Color::red());
  expect(solid.width == 4 && solid.height == 3, "solid image sized");
  expect(solid.pixels.size() == 12, "solid image pixels");
  expect(b2d::Color::unpackRgba(solid.pixels.front()).r == b2d::Scalar{1}, "solid image colour");

  const b2d::ImageData checker = b2d::ImageCodec::checkerboard(8, 8, 4, b2d::Color::black(), b2d::Color::white());
  expect(checker.pixels.size() == 64, "checkerboard sized");
  expect(b2d::Color::unpackRgba(checker.pixels.front()).r == b2d::Scalar{0}, "checkerboard starts black");
  expect(b2d::Color::unpackRgba(checker.pixels[4]).r == b2d::Scalar{1}, "checkerboard alternates");

  std::string ppm = "P6\n2 2\n255\n";
  ppm.append("\xff\x00\x00\x00\xff\x00\x00\x00\xff\xff\xff\xff", 12);
  const b2d::ImageData decoded = b2d::ImageCodec::decode(std::vector<std::uint8_t>(ppm.begin(), ppm.end()));
  expect(decoded.width == 2 && decoded.height == 2, "ppm decoded size");
  expect(b2d::Color::unpackRgba(decoded.pixels[0]).r == b2d::Scalar{1}, "ppm first pixel red");

  expect(!b2d::ImageCodec::decode(std::vector<std::uint8_t>{1, 2, 3, 4}).valid(), "unknown format rejected");
}

void testAssetPipeline() {
  b2d::AssetManager manager;
  b2d::AssetPipeline pipeline;
  pipeline.setAssetManager(&manager);
  pipeline.setReadFile([](const std::string& path, std::vector<std::uint8_t>& out) {
    if (path.find("tiles") != std::string::npos) {
      out.assign({1, 2, 3});
      return true;
    }
    return false;
  });
  const std::string manifest =
      "[bundle]\n"
      "name = demo\n"
      "[level1]\n"
      "hero = tiles/hero.ppm\n"
      "ground = tiles/ground.ppm\n"
      "[menu]\n"
      "logo = tiles/logo.ppm\n";
  expect(pipeline.loadBundle(manifest), "bundle parsed");
  expect(pipeline.bundle().entries.size() == 3, "bundle entries");
  expect(pipeline.bundle().groupIds("level1").size() == 2, "bundle groups");
  const auto descriptors = pipeline.bundle().toDescriptors();
  expect(descriptors.size() == 3, "descriptors built");
  expect(descriptors.front().type == b2d::AssetType::Image, "image type inferred");
  manager.registerMany(descriptors);
  expect(manager.count() == 3, "assets registered in manager");
  expect(pipeline.loadGroup("level1") == 0, "invalid image data rejected");
  expect(pipeline.reload("hero") == false, "reload of invalid image fails");
  expect(pipeline.image("hero") == nullptr, "no image stored");
}

}

int main() {
  testLightmap();
  testAttenuation();
  testLightSystem();
  testLightShadows();
  testImageCodec();
  testAssetPipeline();
  if (failures == 0) std::printf("lighting and assets tests passed\n");
  return failures == 0 ? 0 : 1;
}
