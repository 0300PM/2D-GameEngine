#include "b2d/audio/audio_system.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

AudioManager& AudioSystem::audio() { return manager_ != nullptr ? *manager_ : fallback_; }

void AudioSystem::addBus(const AudioBusDefinition& definition) {
  if (definition.name.empty()) return;
  if (busDefinitions_.find(definition.name) == busDefinitions_.end()) busOrder_.push_back(definition.name);
  busDefinitions_[definition.name] = definition;
}

bool AudioSystem::removeBus(const std::string& name) {
  if (busDefinitions_.find(name) == busDefinitions_.end()) return false;
  busDefinitions_.erase(name);
  busOrder_.erase(std::remove(busOrder_.begin(), busOrder_.end(), name), busOrder_.end());
  stopBus(name, 0.0);
  return true;
}

bool AudioSystem::hasBus(const std::string& name) const { return busDefinitions_.find(name) != busDefinitions_.end(); }

std::vector<std::string> AudioSystem::busNames() const { return busOrder_; }

const AudioBusDefinition* AudioSystem::bus(const std::string& name) const {
  const auto found = busDefinitions_.find(name);
  return found == busDefinitions_.end() ? nullptr : &found->second;
}

AudioBusState AudioSystem::busState(const std::string& name) const {
  AudioBusState state;
  state.name = name;
  const AudioBusDefinition* definition = bus(name);
  if (definition != nullptr) {
    state.volume = definition->volume;
    state.muted = definition->muted;
    state.solo = definition->solo;
    state.effects = definition->effects.size();
  }
  Scalar effective = state.volume;
  if (state.muted) effective = Scalar{0};
  const bool anySolo = std::any_of(busDefinitions_.begin(), busDefinitions_.end(), [](const auto& entry) { return entry.second.solo; });
  if (anySolo && !state.solo) effective = Scalar{0};
  state.effectiveVolume = effective;
  state.voices = busVoiceCount(name);
  return state;
}

std::vector<AudioBusState> AudioSystem::buses() const {
  std::vector<AudioBusState> result;
  result.reserve(busOrder_.size());
  for (const std::string& name : busOrder_) result.push_back(busState(name));
  return result;
}

void AudioSystem::setBusVolume(const std::string& name, Scalar volume) {
  const auto found = busDefinitions_.find(name);
  if (found == busDefinitions_.end()) return;
  found->second.volume = volume < Scalar{0} ? Scalar{0} : (volume > Scalar{1} ? Scalar{1} : volume);
}

Scalar AudioSystem::busVolume(const std::string& name) const {
  const AudioBusDefinition* definition = bus(name);
  return definition == nullptr ? Scalar{1} : definition->volume;
}

void AudioSystem::setBusMuted(const std::string& name, bool muted) {
  const auto found = busDefinitions_.find(name);
  if (found == busDefinitions_.end()) return;
  found->second.muted = muted;
}

bool AudioSystem::busMuted(const std::string& name) const {
  const AudioBusDefinition* definition = bus(name);
  return definition != nullptr && definition->muted;
}

void AudioSystem::setBusSolo(const std::string& name, bool solo) {
  const auto found = busDefinitions_.find(name);
  if (found == busDefinitions_.end()) return;
  found->second.solo = solo;
}

bool AudioSystem::busSolo(const std::string& name) const {
  const AudioBusDefinition* definition = bus(name);
  return definition != nullptr && definition->solo;
}

void AudioSystem::addBusEffect(const std::string& name, const AudioEffectSettings& effect) {
  const auto found = busDefinitions_.find(name);
  if (found == busDefinitions_.end()) return;
  found->second.effects.push_back(effect);
}

void AudioSystem::clearBusEffects(const std::string& name) {
  const auto found = busDefinitions_.find(name);
  if (found == busDefinitions_.end()) return;
  found->second.effects.clear();
}

void AudioSystem::setMasterVolume(Scalar volume) { audio().setMasterVolume(volume); }

Scalar AudioSystem::masterVolume() const { return manager_ != nullptr ? manager_->masterVolume() : fallback_.masterVolume(); }

void AudioSystem::setMuted(bool muted) { audio().setMuted(muted); }

bool AudioSystem::muted() const { return manager_ != nullptr ? manager_->muted() : fallback_.muted(); }

std::uint32_t AudioSystem::playSound(const std::string& clipId, const std::string& busName, Scalar volume, bool loop) {
  const AudioClip* clip = audio().clip(clipId);
  if (clip == nullptr) return 0;
  if (voices_.size() >= maxVoices_ && steal_) enforceLimit();

  PlaySoundOptions options;
  options.channel = busName == "music" ? AudioChannel::Music : (busName == "ui" ? AudioChannel::Ui : AudioChannel::Sfx);
  options.volume = volume;
  options.loop = loop;
  const SoundHandle handle = audio().play(clipId, options);
  if (!handle.valid()) return 0;

  Voice voice;
  voice.instance.voiceId = nextVoiceId_++;
  voice.instance.clipId = clipId;
  voice.instance.bus = busName;
  voice.instance.volume = volume;
  voice.targetVolume = volume;
  voice.instance.loop = loop;
  voice.instance.playing = true;
  voice.instance.duration = clip->duration;
  voices_.push_back(std::move(voice));
  const SoundInstance& started = voices_.back().instance;
  if (onStart_) onStart_(started);
  return started.voiceId;
}

std::uint32_t AudioSystem::playAt(const std::string& clipId, const Vec2& position, const std::string& busName, Scalar volume) {
  const std::uint32_t id = playSound(clipId, busName, volume, false);
  if (id == 0) return 0;
  Voice* voice = findVoice(id);
  if (voice == nullptr) return 0;
  voice->instance.position = position;
  voice->instance.positional = true;
  applyVolume(*voice);
  return id;
}

std::uint32_t AudioSystem::playMusic(const std::string& clipId, double fadeIn, bool loop) {
  const AudioClip* clip = audio().clip(clipId);
  if (clip == nullptr) return 0;
  if (music_.playing || music_.paused) {
    fadingMusic_ = music_;
    fadingMusic_.fadingOut = true;
    fadingMusic_.fadeOut = 0.5;
    fadingMusic_.fadeElapsed = 0.0;
  }
  music_ = MusicTrack{};
  music_.clipId = clipId;
  music_.duration = clip->duration;
  music_.loop = loop;
  music_.playing = true;
  music_.fadeIn = fadeIn;
  music_.fadeElapsed = 0.0;
  PlaySoundOptions options;
  options.channel = AudioChannel::Music;
  options.loop = loop;
  options.volume = fadeIn > 0.0 ? Scalar{0} : Scalar{1};
  (void)audio().play(clipId, options);
  return 1;
}

std::uint32_t AudioSystem::playMusicCrossfade(const std::string& clipId, double crossfade) {
  if (music_.playing) {
    fadingMusic_ = music_;
    fadingMusic_.fadingOut = true;
    fadingMusic_.fadeOut = crossfade;
    fadingMusic_.fadeElapsed = 0.0;
  }
  return playMusic(clipId, crossfade, true);
}

void AudioSystem::stopMusic(double fadeOut) {
  if (!music_.playing && !music_.paused) return;
  if (fadeOut <= 0.0) {
    music_ = MusicTrack{};
    return;
  }
  music_.fadingOut = true;
  music_.fadeOut = fadeOut;
  music_.fadeElapsed = 0.0;
}

void AudioSystem::pauseMusic() {
  if (music_.playing) {
    music_.paused = true;
    music_.playing = false;
  }
}

void AudioSystem::resumeMusic() {
  if (music_.paused) {
    music_.paused = false;
    music_.playing = true;
  }
}

void AudioSystem::stop(std::uint32_t voiceId, double fadeOut) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  if (fadeOut <= 0.0) {
    audio().stop(voiceId);
    voice->instance.playing = false;
    if (onEnd_) onEnd_(voice->instance);
    voices_.erase(voices_.begin() + (voice - voices_.data()));
    return;
  }
  voice->stopping = true;
  voice->fadeOutRemaining = fadeOut;
}

void AudioSystem::stopAll(double fadeOut) {
  if (fadeOut <= 0.0) {
    for (const Voice& voice : voices_) audio().stop(voice.instance.voiceId);
    voices_.clear();
    return;
  }
  for (Voice& voice : voices_) {
    voice.stopping = true;
    voice.fadeOutRemaining = fadeOut;
  }
}

void AudioSystem::stopBus(const std::string& busName, double fadeOut) {
  for (Voice& voice : voices_) {
    if (voice.instance.bus != busName) continue;
    if (fadeOut <= 0.0) {
      voice.instance.playing = false;
      voice.stopping = true;
      voice.fadeOutRemaining = 0.0;
    } else {
      voice.stopping = true;
      voice.fadeOutRemaining = fadeOut;
    }
  }
}

void AudioSystem::stopOwner(const std::string& owner) {
  for (Voice& voice : voices_) {
    if (voice.instance.owner != owner) continue;
    voice.instance.playing = false;
    voice.stopping = true;
    voice.fadeOutRemaining = 0.0;
  }
}

void AudioSystem::pause(std::uint32_t voiceId) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->instance.paused = true;
}

void AudioSystem::resume(std::uint32_t voiceId) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->instance.paused = false;
}

void AudioSystem::pauseAll() {
  audio().pauseAll();
  for (Voice& voice : voices_) voice.instance.paused = true;
}

void AudioSystem::resumeAll() {
  audio().resumeAll();
  for (Voice& voice : voices_) voice.instance.paused = false;
}

void AudioSystem::pauseBus(const std::string& busName) {
  for (Voice& voice : voices_) {
    if (voice.instance.bus == busName) voice.instance.paused = true;
  }
}

void AudioSystem::resumeBus(const std::string& busName) {
  for (Voice& voice : voices_) {
    if (voice.instance.bus == busName) voice.instance.paused = false;
  }
}

void AudioSystem::setVolume(std::uint32_t voiceId, Scalar volume) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->instance.volume = volume;
  voice->targetVolume = volume;
  applyVolume(*voice);
}

void AudioSystem::setPitch(std::uint32_t voiceId, Scalar pitch) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->instance.pitch = pitch;
}

void AudioSystem::setPan(std::uint32_t voiceId, Scalar pan) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->instance.pan = pan;
}

void AudioSystem::setLoop(std::uint32_t voiceId, bool loop) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->instance.loop = loop;
}

void AudioSystem::setPosition(std::uint32_t voiceId, const Vec2& position) {
  Voice* voice = findVoice(voiceId);
  if (voice == nullptr) return;
  voice->instance.position = position;
  voice->instance.positional = true;
  applyVolume(*voice);
}

bool AudioSystem::playing(std::uint32_t voiceId) const {
  const Voice* voice = findVoice(voiceId);
  return voice != nullptr && voice->instance.playing && !voice->instance.paused;
}

bool AudioSystem::paused(std::uint32_t voiceId) const {
  const Voice* voice = findVoice(voiceId);
  return voice != nullptr && voice->instance.paused;
}

const SoundInstance* AudioSystem::instance(std::uint32_t voiceId) const {
  const Voice* voice = findVoice(voiceId);
  return voice == nullptr ? nullptr : &voice->instance;
}

std::vector<SoundInstance> AudioSystem::activeVoices() const {
  std::vector<SoundInstance> result;
  result.reserve(voices_.size());
  for (const Voice& voice : voices_) {
    if (voice.instance.playing) result.push_back(voice.instance);
  }
  return result;
}

std::size_t AudioSystem::activeVoiceCount() const noexcept {
  std::size_t total = 0;
  for (const Voice& voice : voices_) {
    if (voice.instance.playing && !voice.instance.paused) ++total;
  }
  return total;
}

std::size_t AudioSystem::busVoiceCount(const std::string& busName) const {
  std::size_t total = 0;
  for (const Voice& voice : voices_) {
    if (voice.instance.bus == busName && voice.instance.playing) ++total;
  }
  return total;
}

Scalar AudioSystem::attenuation(const Vec2& position) const {
  if (listener_.maxDistance <= Scalar{0}) return Scalar{1};
  const Scalar distance = (position - listener_.position).length();
  if (distance <= listener_.referenceDistance) return Scalar{1};
  if (distance >= listener_.maxDistance) return Scalar{0};
  const Scalar span = listener_.maxDistance - listener_.referenceDistance;
  if (span <= Scalar{0}) return Scalar{0};
  const Scalar normalized = (distance - listener_.referenceDistance) / span;
  const Scalar rolled = Scalar{1} - normalized;
  return rolled > Scalar{0} ? rolled * (Scalar{1} - listener_.rolloff * (Scalar{1} - rolled)) : Scalar{0};
}

void AudioSystem::update(double deltaTime) {
  const bool anySolo = std::any_of(busDefinitions_.begin(), busDefinitions_.end(), [](const auto& entry) { return entry.second.solo; });
  for (std::size_t index = 0; index < voices_.size();) {
    Voice& voice = voices_[index];
    voice.instance.elapsed += deltaTime;
    if (voice.instance.fadeIn > 0.0 && voice.instance.elapsed < voice.instance.fadeIn) {
      const Scalar progress = static_cast<Scalar>(voice.instance.elapsed / voice.instance.fadeIn);
      voice.instance.volume = voice.targetVolume * progress;
    } else if (voice.instance.fadeIn > 0.0) {
      voice.instance.volume = voice.targetVolume;
    }
    if (voice.stopping) {
      voice.fadeOutRemaining -= deltaTime;
      if (voice.fadeOutRemaining > 0.0) {
        const Scalar ratio = voice.instance.fadeOut > 0.0 ? static_cast<Scalar>(voice.fadeOutRemaining / voice.instance.fadeOut) : Scalar{0};
        voice.instance.volume = voice.targetVolume * ratio;
      } else {
        audio().stop(voice.instance.voiceId);
        if (onEnd_) onEnd_(voice.instance);
        voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(index));
        continue;
      }
    }
    if (!voice.instance.loop && voice.instance.duration > 0.0 && voice.instance.elapsed >= voice.instance.duration) {
      audio().stop(voice.instance.voiceId);
      if (onEnd_) onEnd_(voice.instance);
      voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(index));
      continue;
    }
    Scalar effective = voice.instance.volume;
    const AudioBusDefinition* definition = bus(voice.instance.bus);
    if (definition != nullptr) {
      if (definition->muted || (anySolo && !definition->solo)) effective = Scalar{0};
      effective = effective * definition->volume;
    }
    if (voice.instance.positional) effective = effective * attenuation(voice.instance.position);
    audio().setVolume(voice.instance.voiceId, effective);
    ++index;
  }

  if (music_.playing || music_.paused) {
    if (music_.playing) music_.position += deltaTime;
    if (music_.fadeIn > 0.0 && music_.fadeElapsed < music_.fadeIn) {
      music_.fadeElapsed += deltaTime;
      music_.volume = static_cast<Scalar>(music_.fadeElapsed / music_.fadeIn);
    } else if (music_.fadeIn > 0.0) {
      music_.volume = Scalar{1};
    }
    if (music_.fadingOut) {
      music_.fadeElapsed += deltaTime;
      const Scalar ratio = music_.fadeOut > 0.0 ? Scalar{1} - static_cast<Scalar>(music_.fadeElapsed / music_.fadeOut) : Scalar{0};
      music_.volume = ratio > Scalar{0} ? ratio : Scalar{0};
      if (music_.fadeElapsed >= music_.fadeOut) {
        music_ = MusicTrack{};
        if (onMusicEnd_) onMusicEnd_("");
      }
    }
    if (music_.playing && !music_.loop && music_.duration > 0.0 && music_.position >= music_.duration) {
      const std::string finished = music_.clipId;
      music_ = MusicTrack{};
      if (onMusicEnd_) onMusicEnd_(finished);
    }
  }
  if (fadingMusic_.fadingOut) {
    fadingMusic_.fadeElapsed += deltaTime;
    if (fadingMusic_.fadeElapsed >= fadingMusic_.fadeOut) fadingMusic_ = MusicTrack{};
  }
}

void AudioSystem::reset() {
  for (const Voice& voice : voices_) audio().stop(voice.instance.voiceId);
  voices_.clear();
  music_ = MusicTrack{};
  fadingMusic_ = MusicTrack{};
  busDefinitions_.clear();
  busOrder_.clear();
  nextVoiceId_ = 1;
}

AudioSystem::Voice* AudioSystem::findVoice(std::uint32_t id) {
  for (Voice& voice : voices_) {
    if (voice.instance.voiceId == id) return &voice;
  }
  return nullptr;
}

const AudioSystem::Voice* AudioSystem::findVoice(std::uint32_t id) const {
  for (const Voice& voice : voices_) {
    if (voice.instance.voiceId == id) return &voice;
  }
  return nullptr;
}

Scalar AudioSystem::effectiveVolume(const Voice& voice) const {
  Scalar volume = voice.instance.volume;
  const AudioBusDefinition* definition = bus(voice.instance.bus);
  if (definition != nullptr) {
    if (definition->muted) volume = Scalar{0};
    volume = volume * definition->volume;
  }
  if (voice.instance.positional) volume = volume * attenuation(voice.instance.position);
  return volume;
}

void AudioSystem::applyVolume(Voice& voice) { audio().setVolume(voice.instance.voiceId, effectiveVolume(voice)); }

void AudioSystem::enforceLimit() {
  if (voices_.empty()) return;
  std::size_t oldest = 0;
  for (std::size_t index = 1; index < voices_.size(); ++index) {
    if (voices_[index].instance.elapsed > voices_[oldest].instance.elapsed) oldest = index;
  }
  audio().stop(voices_[oldest].instance.voiceId);
  voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(oldest));
}

void AudioSystem::finishVoice(std::size_t index) {
  if (index >= voices_.size()) return;
  audio().stop(voices_[index].instance.voiceId);
  if (onEnd_) onEnd_(voices_[index].instance);
  voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(index));
}

}
