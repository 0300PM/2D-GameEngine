#include "b2d/assets/resource_manager.hpp"
#include "b2d/script/script_system.hpp"

#include <iostream>

int main() {
  b2d::ResourceManager resources;
  resources.setCacheCapacity(32u * 1024u * 1024u);

  const b2d::ImageData atlas = b2d::ImageCodec::checkerboard(64, 64, 16, b2d::Color::white(), b2d::Color::rgb(0x334455));
  b2d::ImportSettings textureSettings;
  textureSettings.compression = b2d::CompressionMode::Deflate;
  textureSettings.generateMipmaps = true;
  const b2d::ResourceHandle heroTexture = resources.importTexture("hero_atlas", atlas, textureSettings);

  b2d::SoundResource hit;
  hit.sampleRate = 22050;
  hit.channels = 1;
  hit.samples.assign(4410, 0.25f);
  hit.duration = 0.2;
  const b2d::ResourceHandle hitSound = resources.importSound("hit", hit);

  b2d::FontResource font;
  font.family = "Pixel";
  font.size = 12;
  font.lineHeight = 14;
  for (int code = 32; code < 127; ++code) font.glyphs[code] = b2d::GlyphInfo{code, 6, 10, 7, 0, 8, (code % 16) * 6, (code / 16) * 10};
  const b2d::ResourceHandle uiFont = resources.importFont("pixel_font", font);

  const b2d::ResourceHandle walk = resources.importAnimationStrip("hero_walk", "hero_atlas", 16, 16, 8, b2d::Scalar{0.08f});

  b2d::ScriptSystem scripts;
  const std::uint32_t player = scripts.createScript("player", "OnUpdate: move", b2d::ScriptLanguage::Lua);
  const std::uint32_t weapon = scripts.createScript("weapon", "OnHit: damage", b2d::ScriptLanguage::CSharp);
  (void)scripts.attach(player, "hero_entity");

  (void)scripts.bindFunction(player, b2d::ScriptEvent::OnUpdate, [&resources, heroTexture](b2d::ScriptContext& context, const b2d::ScriptArgs&) {
    const b2d::TextureResource* texture = resources.texture(heroTexture);
    if (texture != nullptr) context.setGlobal("atlasWidth", b2d::ScriptValue::of(texture->width));
    return b2d::ScriptValue::nil();
  });
  (void)scripts.bindFunction(player, "attack", [](b2d::ScriptContext&, const b2d::ScriptArgs& args) {
    return b2d::ScriptValue::of(args.empty() ? 0.0 : args[0].asNumber() * 2.0);
  });
  (void)scripts.bindFunction(weapon, "damage", [](b2d::ScriptContext&, const b2d::ScriptArgs& args) {
    return b2d::ScriptValue::of((args.empty() ? 0.0 : args[0].asNumber()) + 5.0);
  });
  (void)scripts.start(player);
  (void)scripts.start(weapon);
  scripts.update(0.016);
  scripts.update(0.016);
  const b2d::ScriptValue damage = scripts.callBetween(player, "damage", weapon, {b2d::ScriptValue::of(7.0)});

  b2d::ScriptDescriptor component;
  component.name = "FollowCamera";
  component.source = "follow";
  component.executionOrder = 3;
  component.fields["smoothing"] = b2d::ScriptValue::of(0.25);
  (void)scripts.addComponent(component);
  (void)scripts.instantiateComponent("FollowCamera", "camera_entity");

  int events = 0;
  (void)scripts.events().subscribe("damage_dealt", "demo", [&events](const b2d::ScriptArgs& args) {
    if (!args.empty()) ++events;
  }, 10);
  (void)scripts.events().emit("damage_dealt", {b2d::ScriptValue::of(12.0)});

  const b2d::ResourceStats resourceStats = resources.stats();
  const b2d::ScriptStats scriptStats = scripts.stats();
  const b2d::TextureResource* texture = resources.texture(heroTexture);

  std::cout << "resources: live=" << resourceStats.live << " textures=" << resourceStats.textures
            << " sounds=" << resourceStats.sounds << " fonts=" << resourceStats.fonts
            << " animations=" << resourceStats.animations << " compressed=" << resourceStats.compressed << "\n";
  std::cout << "texture: " << (texture == nullptr ? 0 : texture->width) << "x" << (texture == nullptr ? 0 : texture->height)
            << " ratio=" << (texture == nullptr ? 0.0 : texture->compressionRatio()) << " mips="
            << (texture == nullptr ? 0 : texture->mipLevels) << "\n";
  std::cout << "font: measure(\"Score\")=" << resources.font(uiFont)->measure("Score")
            << " glyphs=" << resources.font(uiFont)->glyphs.size() << "\n";
  std::cout << "animation: frames=" << resources.animation(walk)->frames.size()
            << " duration=" << resources.animation(walk)->duration() << " frame@0.2=" << resources.animation(walk)->frameAt(0.2) << "\n";
  std::cout << "sound: id=" << hitSound.id << " sample@0.1=" << resources.sound(hitSound)->sampleAt(0.1) << "\n";
  std::cout << "browser: entries=" << resources.browser().size() << " folders=" << resources.folders().size() << "\n";
  std::cout << "scripts: instances=" << scriptStats.instances << " running=" << scriptStats.running
            << " components=" << scriptStats.components << " bindings=" << scriptStats.bindings << "\n";
  b2d::ScriptContext apiContext;
  const b2d::ScriptValue lerped = scripts.api().call(apiContext, "lerp",
                                                     {b2d::ScriptValue::of(0.0), b2d::ScriptValue::of(10.0),
                                                      b2d::ScriptValue::of(0.5)});
  std::cout << "scripts: damage=" << damage.asNumber() << " events=" << events
            << " api(\"lerp\")=" << lerped.asNumber() << "\n";
  std::cout << "scripts: state(player)=" << b2d::scriptStateName(scripts.script(player)->state)
            << " entity=" << scripts.script(player)->entity << "\n";
  return 0;
}
