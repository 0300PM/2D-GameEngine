#include "b2d/audio/audio_manager.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

namespace {

constexpr double defaultSampleRate = 44100.0;

}

AudioManager::AudioManager() : backend_(&nullBackend_) {}

void AudioManager::setBackend(AudioBackend* backend) {
  backend_ = backend == nullptr ? static_cast<AudioBackend*>(&nullBackend_) : backend;
}

void AudioManager::registerClip(const AudioClip& clip) {
  if (clip.id.empty()) return;
  clips_[clip.id] = clip;
}

void AudioManager::registerTone(const std::string& id, double frequency, double duration, Scalar volume) {
  if (id.empty() || duration <= 0.0) return;
  AudioClip clip;
  clip.id = id;
  clip.duration = duration;
  clip.sampleRate = static_cast<int>(defaultSampleRate);
  clip.channels = 1;
  const auto sampleCount = static_cast<std::size_t>(duration * defaultSampleRate);
  clip.samples.resize(sampleCount);
  const double angular = 2.0 * 3.14159265358979323846 * frequency;
  for (std::size_t index = 0; index < sampleCount; ++index) {
    const double time = static_cast<double>(index) / defaultSampleRate;
    const double envelope = std::min(1.0, time * 40.0) * std::min(1.0, (duration - time) * 12.0);
    clip.samples[index] = static_cast<float>(std::sin(angular * time) * envelope * static_cast<double>(volume));
  }
  clips_[id] = std::move(clip);
}

void AudioManager::registerNoise(const std::string& id, double duration, Scalar volume) {
  if (id.empty() || duration <= 0.0) return;
  AudioClip clip;
  clip.id = id;
  clip.duration = duration;
  clip.sampleRate = static_cast<int>(defaultSampleRate);
  clip.channels = 1;
  const auto sampleCount = static_cast<std::size_t>(duration * defaultSampleRate);
  clip.samples.resize(sampleCount);
  std::uint32_t state = 0x1234567u;
  for (std::size_t index = 0; index < sampleCount; ++index) {
    state = state * 1664525u + 1013904223u;
    const double noise = static_cast<double>((state >> 8u) & 0xffffu) / 32768.0 - 1.0;
    const double time = static_cast<double>(index) / defaultSampleRate;
    const double envelope = std::min(1.0, (duration - time) * 8.0);
    clip.samples[index] = static_cast<float>(noise * envelope * static_cast<double>(volume));
  }
  clips_[id] = std::move(clip);
}

const AudioClip* AudioManager::clip(const std::string& id) const {
  const auto iterator = clips_.find(id);
  return iterator == clips_.end() ? nullptr : &iterator->second;
}

bool AudioManager::hasClip(const std::string& id) const { return clips_.find(id) != clips_.end(); }

std::vector<std::string> AudioManager::clipIds() const {
  std::vector<std::string> ids;
  ids.reserve(clips_.size());
  for (const auto& [id, clip] : clips_) ids.push_back(id);
  std::sort(ids.begin(), ids.end());
  return ids;
}

void AudioManager::removeClip(const std::string& id) { clips_.erase(id); }

SoundHandle AudioManager::play(const std::string& clipId, const PlaySoundOptions& options) {
  SoundHandle handle;
  const AudioClip* source = clip(clipId);
  if (source == nullptr) return handle;
  if (voices_.size() >= maxVoices_) enforceLimit();
  Voice voice;
  voice.id = nextVoiceId_++;
  voice.clipId = clipId;
  voice.options = options;
  voice.duration = source->duration;
  voice.currentVolume = options.volume;
  voice.active = true;
  voice.sequence = ++sequence_;
  voices_.push_back(voice);
  backend_->play(clipId, options, voice.id);
  handle.id = voice.id;
  handle.active = true;
  handle.channel = options.channel;
  if (options.channel == AudioChannel::Music) {
    musicHandle_ = handle;
    musicActive_ = true;
  }
  return handle;
}

SoundHandle AudioManager::playMusic(const std::string& clipId, const PlaySoundOptions& options) {
  PlaySoundOptions settings = options;
  settings.channel = AudioChannel::Music;
  settings.loop = true;
  return play(clipId, settings);
}

void AudioManager::stop(std::uint32_t voiceId) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->active = false;
  backend_->stop(voiceId);
  if (musicHandle_.id == voiceId) {
    musicActive_ = false;
    musicHandle_ = SoundHandle{};
  }
}

void AudioManager::stopChannel(AudioChannel channel) {
  for (auto& voice : voices_) {
    if (!voice.active || voice.options.channel != channel) continue;
    voice.active = false;
    backend_->stop(voice.id);
  }
  if (channel == AudioChannel::Music) {
    musicActive_ = false;
    musicHandle_ = SoundHandle{};
  }
}

void AudioManager::stopOwner(const std::string& owner) {
  for (auto& voice : voices_) {
    if (!voice.active || voice.options.owner != owner) continue;
    voice.active = false;
    backend_->stop(voice.id);
  }
}

void AudioManager::stopGroup(const std::string& group) {
  for (auto& voice : voices_) {
    if (!voice.active || voice.options.group != group) continue;
    voice.active = false;
    backend_->stop(voice.id);
  }
}

void AudioManager::stopAll() {
  for (auto& voice : voices_) {
    if (!voice.active) continue;
    voice.active = false;
    backend_->stop(voice.id);
  }
  backend_->stopAll();
  musicActive_ = false;
  musicHandle_ = SoundHandle{};
}

void AudioManager::pauseAll() {
  paused_ = true;
  backend_->pauseAll();
}

void AudioManager::resumeAll() {
  paused_ = false;
  backend_->resumeAll();
}

void AudioManager::setVolume(std::uint32_t voiceId, Scalar volume) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->currentVolume = clamp01(volume);
  backend_->setVolume(voiceId, voice->currentVolume * channelVolume(voice->options.channel));
}

void AudioManager::setChannelVolume(AudioChannel channel, Scalar volume) {
  const auto index = static_cast<std::size_t>(channel);
  if (index >= channelVolumes_.size()) return;
  channelVolumes_[index] = clamp01(volume);
  backend_->setChannelVolume(channel, channelVolumes_[index]);
}

Scalar AudioManager::channelVolume(AudioChannel channel) const {
  const auto index = static_cast<std::size_t>(channel);
  if (index >= channelVolumes_.size()) return Scalar{1};
  return channelVolumes_[index] * (muted_ ? Scalar{0} : Scalar{1});
}

void AudioManager::setMasterVolume(Scalar volume) { setChannelVolume(AudioChannel::Master, volume); }

void AudioManager::setMuted(bool muted) {
  muted_ = muted;
  backend_->setMasterMuted(muted);
}

bool AudioManager::isUnlocked() const { return backend_->isUnlocked(); }

bool AudioManager::unlock() {
  const bool success = backend_->unlock();
  if (success && unlockHandler_) unlockHandler_(true);
  return success;
}

void AudioManager::update(double deltaTime) {
  backend_->update(deltaTime);
  if (paused_ || deltaTime <= 0.0) return;
  for (auto& voice : voices_) {
    if (!voice.active || voice.paused) continue;
    voice.elapsed += deltaTime;
    if (voice.options.fadeIn > 0.0 && voice.elapsed < voice.options.fadeIn) {
      const Scalar ratio = static_cast<Scalar>(voice.elapsed / voice.options.fadeIn);
      backend_->setVolume(voice.id, voice.options.volume * ratio * channelVolume(voice.options.channel));
    }
    if (voice.options.fadeOut > 0.0 && voice.duration > 0.0) {
      const double remaining = voice.duration - voice.elapsed;
      if (remaining <= voice.options.fadeOut && remaining > 0.0) {
        const Scalar ratio = static_cast<Scalar>(remaining / voice.options.fadeOut);
        backend_->setVolume(voice.id, voice.options.volume * ratio * channelVolume(voice.options.channel));
      }
    }
    if (voice.options.loop || voice.duration <= 0.0) continue;
    if (voice.elapsed < voice.duration) continue;
    voice.active = false;
    backend_->stop(voice.id);
    if (musicHandle_.id == voice.id) {
      musicActive_ = false;
      musicHandle_ = SoundHandle{};
    }
  }
  voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& voice) { return !voice.active; }), voices_.end());
}

void AudioManager::detach() {
  stopAll();
  voices_.clear();
  backend_ = &nullBackend_;
}

std::size_t AudioManager::activeVoiceCount() const noexcept {
  std::size_t total = 0;
  for (const auto& voice : voices_) {
    if (voice.active) ++total;
  }
  return total;
}

bool AudioManager::isPlaying(std::uint32_t voiceId) const {
  for (const auto& voice : voices_) {
    if (voice.id == voiceId) return voice.active;
  }
  return false;
}

AudioManager::Voice* AudioManager::findVoice(std::uint32_t id) noexcept {
  for (auto& voice : voices_) {
    if (voice.id == id) return &voice;
  }
  return nullptr;
}

void AudioManager::enforceLimit() {
  std::size_t oldest = voices_.size();
  std::uint64_t sequence = static_cast<std::uint64_t>(-1);
  for (std::size_t index = 0; index < voices_.size(); ++index) {
    if (!voices_[index].active || voices_[index].options.channel == AudioChannel::Music) continue;
    if (voices_[index].sequence >= sequence) continue;
    sequence = voices_[index].sequence;
    oldest = index;
  }
  if (oldest >= voices_.size()) return;
  backend_->stop(voices_[oldest].id);
  voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(oldest));
}

}
