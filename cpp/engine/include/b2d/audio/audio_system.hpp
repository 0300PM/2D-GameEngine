#pragma once

#include "b2d/audio/audio_manager.hpp"
#include "b2d/math/vec.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class AudioEffectType : std::uint8_t { None = 0, LowPass = 1, HighPass = 2, Echo = 3, Distortion = 4, Pitch = 5, Reverb = 6 };

struct AudioEffectSettings {
  AudioEffectType type = AudioEffectType::None;
  Scalar amount = Scalar{0.5f};
  Scalar secondary = Scalar{0};
  double delay = 0.25;
  bool enabled = true;
};

struct AudioBusDefinition {
  std::string name;
  Scalar volume = Scalar{1};
  bool muted = false;
  bool solo = false;
  std::string parent;
  std::vector<AudioEffectSettings> effects;
};

struct AudioBusState {
  std::string name;
  Scalar volume = Scalar{1};
  Scalar effectiveVolume = Scalar{1};
  bool muted = false;
  bool solo = false;
  std::size_t voices = 0;
  std::size_t effects = 0;
};

struct MusicTrack {
  std::string clipId;
  double duration = 0.0;
  double position = 0.0;
  Scalar volume = Scalar{1};
  bool loop = true;
  bool playing = false;
  bool paused = false;
  double fadeIn = 0.0;
  double fadeOut = 0.0;
  double fadeElapsed = 0.0;
  bool fadingOut = false;
  double crossfade = 0.0;
  bool fadeInFired = false;
};

struct SoundInstance {
  std::uint32_t voiceId = 0;
  std::string clipId;
  std::string bus;
  std::string owner;
  Scalar volume = Scalar{1};
  Scalar pitch = Scalar{1};
  Scalar pan = Scalar{0};
  Vec2 position{};
  bool positional = false;
  bool loop = false;
  bool playing = false;
  bool paused = false;
  double elapsed = 0.0;
  double duration = 0.0;
  double fadeIn = 0.0;
  double fadeOut = 0.0;
};

struct AudioListener {
  Vec2 position{};
  Vec2 velocity{};
  Scalar maxDistance = Scalar{1200};
  Scalar referenceDistance = Scalar{120};
  Scalar rolloff = Scalar{1};
};

class AudioSystem {
 public:
  AudioSystem() = default;

  void setManager(AudioManager* manager) noexcept { manager_ = manager; }
  [[nodiscard]] AudioManager* manager() const noexcept { return manager_; }
  [[nodiscard]] AudioManager& audio();

  void addBus(const AudioBusDefinition& definition);
  bool removeBus(const std::string& name);
  [[nodiscard]] bool hasBus(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> busNames() const;
  [[nodiscard]] const AudioBusDefinition* bus(const std::string& name) const;
  [[nodiscard]] AudioBusState busState(const std::string& name) const;
  [[nodiscard]] std::vector<AudioBusState> buses() const;

  void setBusVolume(const std::string& name, Scalar volume);
  [[nodiscard]] Scalar busVolume(const std::string& name) const;
  void setBusMuted(const std::string& name, bool muted);
  [[nodiscard]] bool busMuted(const std::string& name) const;
  void setBusSolo(const std::string& name, bool solo);
  [[nodiscard]] bool busSolo(const std::string& name) const;
  void addBusEffect(const std::string& name, const AudioEffectSettings& effect);
  void clearBusEffects(const std::string& name);

  void setMasterVolume(Scalar volume);
  [[nodiscard]] Scalar masterVolume() const;
  void setMuted(bool muted);
  [[nodiscard]] bool muted() const;

  [[nodiscard]] std::uint32_t playSound(const std::string& clipId, const std::string& bus = "sfx", Scalar volume = Scalar{1},
                                        bool loop = false);
  [[nodiscard]] std::uint32_t playAt(const std::string& clipId, const Vec2& position, const std::string& bus = "sfx",
                                     Scalar volume = Scalar{1});
  [[nodiscard]] std::uint32_t playMusic(const std::string& clipId, double fadeIn = 0.0, bool loop = true);
  [[nodiscard]] std::uint32_t playMusicCrossfade(const std::string& clipId, double crossfade = 1.0);
  void stopMusic(double fadeOut = 0.0);
  void pauseMusic();
  void resumeMusic();
  [[nodiscard]] const MusicTrack* music() const noexcept { return music_.playing || music_.paused ? &music_ : nullptr; }

  void stop(std::uint32_t voiceId, double fadeOut = 0.0);
  void stopAll(double fadeOut = 0.0);
  void stopBus(const std::string& bus, double fadeOut = 0.0);
  void stopOwner(const std::string& owner);
  void pause(std::uint32_t voiceId);
  void resume(std::uint32_t voiceId);
  void pauseAll();
  void resumeAll();
  void pauseBus(const std::string& bus);
  void resumeBus(const std::string& bus);

  void setVolume(std::uint32_t voiceId, Scalar volume);
  void setPitch(std::uint32_t voiceId, Scalar pitch);
  void setPan(std::uint32_t voiceId, Scalar pan);
  void setLoop(std::uint32_t voiceId, bool loop);
  void setPosition(std::uint32_t voiceId, const Vec2& position);

  [[nodiscard]] bool playing(std::uint32_t voiceId) const;
  [[nodiscard]] bool paused(std::uint32_t voiceId) const;
  [[nodiscard]] const SoundInstance* instance(std::uint32_t voiceId) const;
  [[nodiscard]] std::vector<SoundInstance> activeVoices() const;
  [[nodiscard]] std::size_t voiceCount() const noexcept { return voices_.size(); }
  [[nodiscard]] std::size_t activeVoiceCount() const noexcept;
  [[nodiscard]] std::size_t busVoiceCount(const std::string& bus) const;

  void setListener(const AudioListener& listener) noexcept { listener_ = listener; }
  [[nodiscard]] const AudioListener& listener() const noexcept { return listener_; }
  [[nodiscard]] Scalar attenuation(const Vec2& position) const;

  void setMaxVoices(std::size_t count) noexcept { maxVoices_ = count < 8u ? 8u : count; }
  [[nodiscard]] std::size_t maxVoices() const noexcept { return maxVoices_; }
  void setVoiceStealing(bool value) noexcept { steal_ = value; }
  [[nodiscard]] bool voiceStealing() const noexcept { return steal_; }

  void onVoiceStart(std::function<void(const SoundInstance&)> handler) { onStart_ = std::move(handler); }
  void onVoiceEnd(std::function<void(const SoundInstance&)> handler) { onEnd_ = std::move(handler); }
  void onMusicEnd(std::function<void(const std::string&)> handler) { onMusicEnd_ = std::move(handler); }

  void update(double deltaTime);
  void reset();

 private:
  struct Voice {
    SoundInstance instance;
    double fadeInRemaining = 0.0;
    double fadeOutRemaining = 0.0;
    Scalar targetVolume = Scalar{1};
    bool stopping = false;
  };

  [[nodiscard]] Voice* findVoice(std::uint32_t id);
  [[nodiscard]] const Voice* findVoice(std::uint32_t id) const;
  [[nodiscard]] Scalar effectiveVolume(const Voice& voice) const;
  void applyVolume(Voice& voice);
  void enforceLimit();
  void finishVoice(std::size_t index);

  AudioManager* manager_ = nullptr;
  AudioManager fallback_{};
  std::unordered_map<std::string, AudioBusDefinition> busDefinitions_;
  std::vector<std::string> busOrder_;
  std::vector<Voice> voices_;
  MusicTrack music_{};
  MusicTrack fadingMusic_{};
  AudioListener listener_{};
  std::uint32_t nextVoiceId_ = 1;
  std::size_t maxVoices_ = 32;
  bool steal_ = true;
  std::function<void(const SoundInstance&)> onStart_;
  std::function<void(const SoundInstance&)> onEnd_;
  std::function<void(const std::string&)> onMusicEnd_;
};

}
