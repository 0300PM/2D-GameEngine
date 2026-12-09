#include "b2d/assets/resource_manager.hpp"
#include "b2d/script/script_system.hpp"

#include <cstdlib>
#include <stdexcept>
#include <iostream>
#include <string>

using b2d::Scalar;

namespace {

int failures = 0;

void check(bool condition, const std::string& label) {
  if (condition) {
    std::cout << "  ok   " << label << "\n";
  } else {
    std::cout << "  FAIL " << label << "\n";
    ++failures;
  }
}

void checkNear(double actual, double expected, double tolerance, const std::string& label) {
  const double delta = actual > expected ? actual - expected : expected - actual;
  if (delta <= tolerance) {
    std::cout << "  ok   " << label << "\n";
  } else {
    std::cout << "  FAIL " << label << " (" << actual << " != " << expected << ")\n";
    ++failures;
  }
}

std::vector<std::uint8_t> makeWav(int sampleRate, int channels, int frames) {
  const int dataSize = frames * channels * 2;
  std::vector<std::uint8_t> bytes(44 + static_cast<std::size_t>(dataSize), 0);
  const char riff[] = "RIFF";
  const char wave[] = "WAVE";
  const char fmt[] = "fmt ";
  const char data[] = "data";
  for (int index = 0; index < 4; ++index) {
    bytes[static_cast<std::size_t>(index)] = static_cast<std::uint8_t>(riff[index]);
    bytes[static_cast<std::size_t>(8 + index)] = static_cast<std::uint8_t>(wave[index]);
    bytes[static_cast<std::size_t>(12 + index)] = static_cast<std::uint8_t>(fmt[index]);
    bytes[static_cast<std::size_t>(36 + index)] = static_cast<std::uint8_t>(data[index]);
  }
  const std::uint32_t total = static_cast<std::uint32_t>(36 + dataSize);
  bytes[4] = static_cast<std::uint8_t>(total & 0xFF);
  bytes[5] = static_cast<std::uint8_t>((total >> 8) & 0xFF);
  bytes[6] = static_cast<std::uint8_t>((total >> 16) & 0xFF);
  bytes[7] = static_cast<std::uint8_t>((total >> 24) & 0xFF);
  bytes[16] = 16;
  bytes[20] = 1;
  bytes[22] = static_cast<std::uint8_t>(channels);
  bytes[24] = static_cast<std::uint8_t>(sampleRate & 0xFF);
  bytes[25] = static_cast<std::uint8_t>((sampleRate >> 8) & 0xFF);
  bytes[26] = static_cast<std::uint8_t>((sampleRate >> 16) & 0xFF);
  bytes[27] = static_cast<std::uint8_t>((sampleRate >> 24) & 0xFF);
  bytes[34] = 16;
  bytes[40] = static_cast<std::uint8_t>(dataSize & 0xFF);
  bytes[41] = static_cast<std::uint8_t>((dataSize >> 8) & 0xFF);
  bytes[42] = static_cast<std::uint8_t>((dataSize >> 16) & 0xFF);
  bytes[43] = static_cast<std::uint8_t>((dataSize >> 24) & 0xFF);
  for (int index = 0; index < frames * channels; ++index) {
    const std::int16_t value = static_cast<std::int16_t>((index % 64) * 500 - 16000);
    bytes[44 + static_cast<std::size_t>(index) * 2] = static_cast<std::uint8_t>(value & 0xFF);
    bytes[45 + static_cast<std::size_t>(index) * 2] = static_cast<std::uint8_t>((value >> 8) & 0xFF);
  }
  return bytes;
}

void testResources() {
  std::cout << "[resources]\n";
  b2d::ResourceManager manager;
  manager.setCacheCapacity(16u * 1024u * 1024u);

  const b2d::ImageData checker = b2d::ImageCodec::checkerboard(32, 32, 8, b2d::Color::white(), b2d::Color::rgb(0x203040));
  b2d::ImportSettings settings;
  settings.compression = b2d::CompressionMode::Rle;
  const b2d::ResourceHandle textureHandle = manager.importTexture("hero", checker, settings);
  check(textureHandle.valid(), "tekstura zaimportowana");
  check(manager.texture(textureHandle) != nullptr, "tekstura dostepna");
  check(manager.texture(textureHandle)->width == 32, "szerokosc tekstury");
  check(manager.texture(textureHandle)->compressed, "tekstura skompresowana");
  check(manager.texture(textureHandle)->compressionRatio() < 1.0, "kompresja zmniejsza rozmiar");
  check(manager.texture(textureHandle)->memoryUsage() > 0, "zuzycie pamieci policzone");
  const b2d::Color sampled = manager.texture(textureHandle)->sample(0, 0);
  check(sampled.a > b2d::Scalar{0.9f}, "probkowanie piksela");

  b2d::SoundResource sound;
  sound.sampleRate = 22050;
  sound.channels = 1;
  sound.samples.resize(22050, 0.5f);
  sound.duration = 1.0;
  sound.loopable = true;
  const b2d::ResourceHandle soundHandle = manager.importSound("beep", sound);
  check(soundHandle.valid(), "dzwiek zaimportowany");
  checkNear(manager.sound(soundHandle)->sampleAt(0.5), 0.5, 0.001, "probkowanie dzwieku");
  checkNear(manager.sound(soundHandle)->sampleAt(1.5), 0.5, 0.001, "petla dzwieku");

  b2d::FontResource font;
  font.family = "Default";
  font.size = 16;
  font.lineHeight = 19;
  font.glyphs['A'] = b2d::GlyphInfo{'A', 8, 12, 9, 0, 10, 0, 0};
  font.glyphs['B'] = b2d::GlyphInfo{'B', 8, 12, 8, 0, 10, 8, 0};
  const b2d::ResourceHandle fontHandle = manager.importFont("ui_font", font);
  check(fontHandle.valid(), "font zaimportowany");
  check(manager.font(fontHandle)->measure("AB") == 17, "pomiar tekstu");
  check(manager.font(fontHandle)->glyph('A') != nullptr, "glif dostepny");

  const b2d::ResourceHandle animationHandle = manager.importAnimationStrip("hero_walk", "hero", 16, 16, 4, b2d::Scalar{0.1f});
  check(animationHandle.valid(), "animacja zaimportowana");
  const b2d::AnimationResource* animation = manager.animation(animationHandle);
  check(animation != nullptr && animation->frames.size() == 4, "cztery klatki");
  checkNear(animation->duration(), 0.4, 0.001, "czas trwania animacji");
  check(animation->frameAt(0.25) == 2, "klatka w czasie");

  const std::vector<std::uint8_t> wav = makeWav(8000, 1, 800);
  manager.setFileReader([&wav](const std::string& path, std::vector<std::uint8_t>& out) {
    if (path != "sounds/ping.wav") return false;
    out = wav;
    return true;
  });
  const b2d::ResourceHandle wavHandle = manager.importSoundFile("ping", "sounds/ping.wav");
  check(wavHandle.valid(), "wav zaimportowany");
  check(manager.sound(wavHandle)->sampleRate == 8000, "probkowanie wav");
  checkNear(manager.sound(wavHandle)->duration, 0.1, 0.001, "dlugosc wav");

  check(manager.find("hero") == textureHandle, "wyszukiwanie po id");
  check(manager.kindOf(textureHandle) == b2d::ResourceKind::Texture, "rodzaj zasobu");
  check(manager.idOf(fontHandle) == "ui_font", "id zasobu");

  const std::vector<b2d::AssetBrowserEntry> browser = manager.browser();
  check(browser.size() == 5, "asset browser pokazuje zasoby");
  check(manager.folders().size() == 1, "folder wykryty");

  b2d::ResourceStats stats = manager.stats();
  check(stats.live == 5, "statystyki live");
  check(stats.textures == 1 && stats.animations == 1, "statystyki typow");
  check(stats.memoryBytes > 0, "pamiec zasobow");

  int reloads = 0;
  manager.setOnReload([&reloads](b2d::ResourceHandle, const std::string&) { ++reloads; });
  manager.setStampProvider([](const std::string& path) { return path == "sounds/ping.wav" ? 7u : 1u; });
  manager.setHotReload(true);
  check(manager.pollChanges() == 0, "brak zmian bez roznicy");
  manager.setStampProvider([](const std::string& path) { return path == "sounds/ping.wav" ? 9u : 1u; });
  check(manager.pollChanges() == 1, "hot reload wykryl zmiane");
  check(reloads == 1, "callback reload wywolany");
  check(manager.stats().reloads == 1, "licznik reload");

  check(manager.release(soundHandle), "zwolnienie zasobu");
  check(!manager.alive(soundHandle), "uchwyt nieaktywny po zwolnieniu");
  check(manager.find("beep") == b2d::ResourceHandle{}, "brak zasobu po zwolnieniu");

  manager.setCacheCapacity(1024);
  check(manager.cache().used() >= 0, "cache dziala");
  manager.unloadUnused();
  manager.collectGarbage();
  check(manager.handleCount() > 0, "uchwyty po GC");
}

void testScripts() {
  std::cout << "[scripts]\n";
  b2d::ScriptSystem system;
  check(system.api().size() >= 8, "api silnika zarejestrowane");
  check(system.api().has("log"), "api ma log");
  b2d::ScriptContext apiContext;
  const b2d::ScriptValue clamped = system.api().call(apiContext, "clamp",
                                                     {b2d::ScriptValue::of(5.0), b2d::ScriptValue::of(0.0),
                                                      b2d::ScriptValue::of(3.0)});
  checkNear(clamped.asNumber(), 3.0, 1e-6, "clamp w api");

  const std::uint32_t playerId = system.createScript("player", "function OnUpdate() end", b2d::ScriptLanguage::Lua);
  const std::uint32_t enemyId = system.createScript("enemy", "function OnUpdate() end", b2d::ScriptLanguage::CSharp);
  check(system.scriptCount() == 2, "dwa skrypty");
  check(system.script(playerId) != nullptr, "skrypt player istnieje");
  check(std::string(b2d::scriptLanguageName(b2d::ScriptLanguage::CSharp)) == "csharp", "nazwa jezyka");

  check(system.attach(playerId, "player_entity"), "skrypt przypiety do encji");
  check(system.scriptsFor("player_entity").size() == 1, "skrypty encji");
  check(system.detach(playerId), "odpiety");

  int updates = 0;
  (void)system.bindFunction(playerId, b2d::ScriptEvent::OnUpdate, [&updates](b2d::ScriptContext& context, const b2d::ScriptArgs&) {
    ++updates;
    context.setGlobal("ticks", b2d::ScriptValue::of(static_cast<double>(updates)));
    return b2d::ScriptValue::nil();
  });
  int starts = 0;
  (void)system.bindFunction(playerId, b2d::ScriptEvent::OnStart, [&starts](b2d::ScriptContext&, const b2d::ScriptArgs&) {
    ++starts;
    return b2d::ScriptValue::nil();
  });
  check(system.start(playerId), "skrypt uruchomiony");
  check(system.script(playerId)->state == b2d::ScriptState::Running, "stan running");
  check(starts == 1, "lifecycle OnStart");
  system.update(0.016);
  system.update(0.016);
  check(updates == 2, "OnUpdate wywolany");
  checkNear(system.field(playerId, "ticks").asNumber(), 2.0, 1e-6, "pole skryptu aktualizowane");

  (void)system.bindFunction(enemyId, "takeDamage", [](b2d::ScriptContext&, const b2d::ScriptArgs& args) {
    const double amount = args.empty() ? 0.0 : args[0].asNumber();
    return b2d::ScriptValue::of(100.0 - amount);
  });
  check(system.start(enemyId), "skrypt enemy uruchomiony");
  const b2d::ScriptValue health = system.callBetween(playerId, "takeDamage", enemyId, {b2d::ScriptValue::of(30.0)});
  checkNear(health.asNumber(), 70.0, 1e-6, "wywolanie miedzy skryptami");
  check(system.hasFunction(enemyId, "takeDamage"), "funkcja istnieje");

  int dispatched = 0;
  (void)system.events().subscribe("player_hit", "test", [&dispatched](const b2d::ScriptArgs&) { ++dispatched; }, 5);
  check(system.events().emit("player_hit") == 1, "event wyslany");
  check(dispatched == 1, "handler eventu");
  check(system.events().listenerCount("player_hit") == 1, "licznik listenerow");

  b2d::ScriptDescriptor component;
  component.name = "Rotator";
  component.language = b2d::ScriptLanguage::Lua;
  component.source = "rotate";
  component.executionOrder = 2;
  component.fields["speed"] = b2d::ScriptValue::of(90.0);
  check(system.addComponent(component) > 0, "komponent dodany");
  check(system.component("Rotator") != nullptr, "komponent dostepny");
  check(system.instantiateComponent("Rotator", "spinner"), "komponent zinstancjonowany");
  check(system.componentCount() == 1, "liczba komponentow");
  check(system.componentNames().size() == 1, "nazwy komponentow");

  (void)system.setField(enemyId, "health", b2d::ScriptValue::of(50.0));
  checkNear(system.field(enemyId, "health").asNumber(), 50.0, 1e-6, "pole ustawione");

  const std::uint32_t brokenId = system.createScript("broken", "", b2d::ScriptLanguage::Lua);
  (void)system.bindFunction(brokenId, b2d::ScriptEvent::OnUpdate, [](b2d::ScriptContext&, const b2d::ScriptArgs&) -> b2d::ScriptReturn {
    throw std::runtime_error("boom");
  });
  int errors = 0;
  system.setOnError([&errors](std::uint32_t, const std::string&) { ++errors; });
  (void)system.start(brokenId);
  system.update(0.016);
  check(errors == 1, "blad skryptu zgloszony");
  check(system.script(brokenId)->state == b2d::ScriptState::Failed, "stan failed");

  (void)system.bindFunction(playerId, "tick", [](b2d::ScriptContext&, const b2d::ScriptArgs&) {
    return b2d::ScriptValue::of(1.0);
  });
  check(system.setBreakpoint(playerId, "tick"), "breakpoint ustawiony");
  (void)system.callFunction(playerId, "tick");
  check(system.paused(playerId), "skrypt zatrzymany na breakpoincie");
  check(system.resume(playerId), "wznowienie");
  check(!system.paused(playerId), "skrypt wznowiony");
  check(system.clearBreakpoints(playerId), "breakpoint usuniety");

  (void)system.log(playerId, "hello from test");
  check(!system.debugInfo(playerId).logLines.empty(), "logi debugowania");
  check(system.debugSnapshot().size() >= 3, "snapshot debug");

  std::string fileSource = "function OnUpdate() end";
  std::uint64_t stamp = 3;
  system.setFileReader([&fileSource](const std::string& path, std::string& out) {
    if (path != "scripts/player.lua") return false;
    out = fileSource;
    return true;
  });
  system.setStampProvider([&stamp](const std::string&) { return stamp; });
  system.setHotReload(true);
  int scriptReloads = 0;
  system.setOnReload([&scriptReloads](std::uint32_t, const std::string&) { ++scriptReloads; });
  const std::uint32_t fileId = system.createScript("file_script", "", b2d::ScriptLanguage::Lua);
  b2d::ScriptInstance* fileInstance = system.script(fileId);
  fileInstance->filePath = "scripts/player.lua";
  fileInstance->stamp = 3;
  check(system.pollChanges() == 0, "brak zmian pliku");
  fileSource = "function OnUpdate() print('v2') end";
  stamp = 4;
  check(system.pollChanges() == 1, "hot reload skryptu wykryl zmiane");
  check(scriptReloads == 1, "callback reload skryptu");
  check(system.script(fileId)->revisions == 1, "rewizja skryptu");

  const b2d::ScriptStats stats = system.stats();
  check(stats.instances == 5, "statystyki instancji");
  check(stats.running >= 1, "statystyki running");
  check(stats.components == 1, "statystyki komponentow");
  check(system.removeScript(brokenId), "skrypt usuniety");
  check(system.scriptCount() == 4, "liczba skryptow po usunieciu");
}

}

int main() {
  testResources();
  testScripts();
  std::cout << "\n" << (failures == 0 ? "ALL PASSED" : "FAILURES") << " failures=" << failures << "\n";
  return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
