#pragma once

#include "b2d/math/scalar.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class AudioChannel : std::uint8_t { Master = 0, Music = 1, Sfx = 2, Ui = 3, Voice = 4, Ambience = 5, Count = 6 };

[[nodiscard]] constexpr const char* audioChannelName(AudioChannel channel) noexcept {
  switch (channel) {
    case AudioChannel::Master: return "master";
    case AudioChannel::Music: return "music";
    case AudioChannel::Sfx: return "sfx";
    case AudioChannel::Ui: return "ui";
    case AudioChannel::Voice: return "voice";
    case AudioChannel::Ambience: return "ambience";
    default: return "unknown";
  }
}

struct PlaySoundOptions {
  AudioChannel channel = AudioChannel::Sfx;
  Scalar volume = Scalar{1};
  Scalar rate = Scalar{1};
  Scalar pan = Scalar{0};
  bool loop = false;
  double fadeIn = 0.0;
  double fadeOut = 0.0;
  std::string owner;
  std::string group;
};

struct SoundHandle {
  std::uint32_t id = 0;
  bool active = false;
  AudioChannel channel = AudioChannel::Sfx;

  [[nodiscard]] bool valid() const noexcept { return id != 0u && active; }
};

struct AudioClip {
  std::string id;
  double duration = 0.0;
  std::vector<float> samples;
  int sampleRate = 44100;
  int channels = 1;
};

class AudioBackend {
 public:
  virtual ~AudioBackend() = default;
  virtual void play(const std::string& clipId, const PlaySoundOptions& options, std::uint32_t voiceId) = 0;
  virtual void stop(std::uint32_t voiceId) = 0;
  virtual void setVolume(std::uint32_t voiceId, Scalar volume) = 0;
  virtual void setRate(std::uint32_t voiceId, Scalar rate) = 0;
  virtual void setPan(std::uint32_t voiceId, Scalar pan) = 0;
  virtual void pauseAll() {}
  virtual void resumeAll() {}
  virtual void stopAll() {}
  virtual void setChannelVolume(AudioChannel channel, Scalar volume) {
    (void)channel;
    (void)volume;
  }
  virtual void setMasterMuted(bool muted) { (void)muted; }
  virtual void update(double deltaTime) { (void)deltaTime; }
  [[nodiscard]] virtual bool isUnlocked() const { return true; }
  virtual bool unlock() { return true; }
};

class NullAudioBackend final : public AudioBackend {
 public:
  void play(const std::string& clipId, const PlaySoundOptions& options, std::uint32_t voiceId) override {
    (void)clipId;
    (void)options;
    (void)voiceId;
  }
  void stop(std::uint32_t voiceId) override { (void)voiceId; }
  void setVolume(std::uint32_t voiceId, Scalar volume) override {
    (void)voiceId;
    (void)volume;
  }
  void setRate(std::uint32_t voiceId, Scalar rate) override {
    (void)voiceId;
    (void)rate;
  }
  void setPan(std::uint32_t voiceId, Scalar pan) override {
    (void)voiceId;
    (void)pan;
  }
};

class AudioManager {
 public:
  AudioManager();
  AudioManager(const AudioManager&) = delete;
  AudioManager& operator=(const AudioManager&) = delete;

  void setBackend(AudioBackend* backend);
  [[nodiscard]] AudioBackend* backend() const noexcept { return backend_; }

  void registerClip(const AudioClip& clip);
  void registerTone(const std::string& id, double frequency, double duration, Scalar volume = Scalar{0.5f});
  void registerNoise(const std::string& id, double duration, Scalar volume = Scalar{0.3f});
  [[nodiscard]] const AudioClip* clip(const std::string& id) const;
  [[nodiscard]] bool hasClip(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> clipIds() const;
  void removeClip(const std::string& id);

  [[nodiscard]] SoundHandle play(const std::string& clipId, const PlaySoundOptions& options = {});
  [[nodiscard]] SoundHandle playMusic(const std::string& clipId, const PlaySoundOptions& options = {});
  void stop(std::uint32_t voiceId);
  void stopChannel(AudioChannel channel);
  void stopOwner(const std::string& owner);
  void stopGroup(const std::string& group);
  void stopAll();
  void pauseAll();
  void resumeAll();

  void setVolume(std::uint32_t voiceId, Scalar volume);
  void setChannelVolume(AudioChannel channel, Scalar volume);
  [[nodiscard]] Scalar channelVolume(AudioChannel channel) const;
  void setMasterVolume(Scalar volume);
  [[nodiscard]] Scalar masterVolume() const noexcept { return channelVolumes_[0]; }
  void setMuted(bool muted);
  [[nodiscard]] bool muted() const noexcept { return muted_; }
  void toggleMute() { setMuted(!muted_); }

  [[nodiscard]] bool isUnlocked() const;
  bool unlock();
  void onUnlock(std::function<void(bool)> handler) { unlockHandler_ = std::move(handler); }

  void update(double deltaTime);
  void detach();

  [[nodiscard]] std::size_t activeVoiceCount() const noexcept;
  [[nodiscard]] bool isPlaying(std::uint32_t voiceId) const;
  [[nodiscard]] const SoundHandle* music() const noexcept { return musicActive_ ? &musicHandle_ : nullptr; }

  void setMaxVoices(std::size_t count) noexcept { maxVoices_ = count < 4u ? 4u : count; }
  [[nodiscard]] std::size_t maxVoices() const noexcept { return maxVoices_; }

 private:
  struct Voice {
    std::uint32_t id = 0;
    std::string clipId;
    PlaySoundOptions options;
    double elapsed = 0.0;
    double duration = 0.0;
    Scalar currentVolume = Scalar{1};
    bool active = false;
    bool paused = false;
    std::uint64_t sequence = 0;
  };

  [[nodiscard]] Voice* findVoice(std::uint32_t id) noexcept;
  void enforceLimit();

  AudioBackend* backend_ = nullptr;
  NullAudioBackend nullBackend_{};
  std::unordered_map<std::string, AudioClip> clips_;
  std::vector<Voice> voices_;
  std::array<Scalar, static_cast<std::size_t>(AudioChannel::Count)> channelVolumes_{Scalar{1}, Scalar{0.8f}, Scalar{1}, Scalar{0.9f},
                                                                                    Scalar{1}, Scalar{0.7f}};
  SoundHandle musicHandle_{};
  bool musicActive_ = false;
  bool muted_ = false;
  bool paused_ = false;
  std::uint32_t nextVoiceId_ = 1;
  std::uint64_t sequence_ = 0;
  std::size_t maxVoices_ = 32;
  std::function<void(bool)> unlockHandler_;
};

}
