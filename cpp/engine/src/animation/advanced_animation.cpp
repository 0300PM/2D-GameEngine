#include "b2d/animation/advanced_animation.hpp"

#include <algorithm>
#include <cmath>

namespace b2d {

AnimationCurve::AnimationCurve(std::vector<Keyframe> keys) : keys_(std::move(keys)) {
  std::sort(keys_.begin(), keys_.end(), [](const Keyframe& left, const Keyframe& right) { return left.time < right.time; });
}

void AnimationCurve::addKey(const Keyframe& key) {
  keys_.push_back(key);
  std::sort(keys_.begin(), keys_.end(), [](const Keyframe& left, const Keyframe& right) { return left.time < right.time; });
}

void AnimationCurve::addKeys(const std::vector<Keyframe>& keys) {
  for (const Keyframe& key : keys) keys_.push_back(key);
  std::sort(keys_.begin(), keys_.end(), [](const Keyframe& left, const Keyframe& right) { return left.time < right.time; });
}

void AnimationCurve::setKeys(std::vector<Keyframe> keys) {
  keys_ = std::move(keys);
  std::sort(keys_.begin(), keys_.end(), [](const Keyframe& left, const Keyframe& right) { return left.time < right.time; });
}

void AnimationCurve::clear() { keys_.clear(); }

Scalar AnimationCurve::sample(double time) const {
  if (keys_.empty()) return Scalar{0};
  if (keys_.size() == 1) return keys_.front().value;
  if (time <= keys_.front().time) return keys_.front().value;
  if (time >= keys_.back().time) return keys_.back().value;
  std::size_t index = 0;
  while (index + 1 < keys_.size() && keys_[index + 1].time <= time) ++index;
  const Keyframe& from = keys_[index];
  const Keyframe& to = keys_[index + 1];
  const double span = to.time - from.time;
  if (span <= 0.0) return to.value;
  const Scalar normalized = static_cast<Scalar>((time - from.time) / span);
  const Scalar eased = from.easing != nullptr ? from.easing(normalized) : normalized;
  return from.value + (to.value - from.value) * eased;
}

AnimationCurve AnimationCurve::linear(double duration, Scalar from, Scalar to) {
  return AnimationCurve({Keyframe::make(0.0, from, easing::linear), Keyframe::make(duration, to, easing::linear)});
}

AnimationCurve AnimationCurve::ease(double duration, Scalar from, Scalar to, EasingFunction curve) {
  return AnimationCurve({Keyframe::make(0.0, from, curve), Keyframe::make(duration, to, curve)});
}

AnimationCurve AnimationCurve::bounce(double duration, Scalar from, Scalar to) {
  const double quarter = duration * 0.25;
  const Scalar peak = from + (to - from) * Scalar{1.2f};
  return AnimationCurve({Keyframe::make(0.0, from, easing::quadOut), Keyframe::make(quarter, peak, easing::quadOut),
                         Keyframe::make(duration, to, easing::quadIn)});
}

AnimationCurve AnimationCurve::pulse(double duration, Scalar from, Scalar peak, Scalar to) {
  return AnimationCurve({Keyframe::make(0.0, from, easing::quadOut), Keyframe::make(duration * 0.5, peak, easing::quadInOut),
                         Keyframe::make(duration, to, easing::linear)});
}

Scalar AnimationBlendState::weightOf(const std::string& clip) const {
  for (const BlendNode& node : nodes) {
    if (node.clip == clip) return node.weight;
  }
  return Scalar{0};
}

bool AnimationBlendState::addNode(const std::string& clip, Scalar weight) {
  if (clip.empty()) return false;
  for (BlendNode& node : nodes) {
    if (node.clip == clip) {
      node.weight = weight;
      return true;
    }
  }
  BlendNode node;
  node.clip = clip;
  node.weight = weight;
  nodes.push_back(node);
  return true;
}

bool AnimationBlendState::removeNode(const std::string& clip) {
  const auto found = std::find_if(nodes.begin(), nodes.end(), [&clip](const BlendNode& node) { return node.clip == clip; });
  if (found == nodes.end()) return false;
  nodes.erase(found);
  if (activeIndex >= nodes.size()) activeIndex = nodes.empty() ? 0 : nodes.size() - 1;
  return true;
}

bool AnimationBlendState::blendTo(const std::string& clip, Scalar time) {
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    if (nodes[index].clip != clip) continue;
    activeIndex = index;
    blendTime = time;
    blendProgress = time <= Scalar{0} ? Scalar{1} : Scalar{0};
    return true;
  }
  return false;
}

void AnimationBlendState::update(Scalar deltaTime) {
  if (nodes.empty()) return;
  if (blendProgress < Scalar{1}) {
    blendProgress = blendTime <= Scalar{0} ? Scalar{1} : blendProgress + deltaTime / blendTime;
    if (blendProgress > Scalar{1}) blendProgress = Scalar{1};
  }
  const Scalar count = static_cast<Scalar>(nodes.size());
  for (std::size_t index = 0; index < nodes.size(); ++index) {
    if (index == activeIndex) {
      nodes[index].weight = blendProgress;
    } else {
      const Scalar share = (Scalar{1} - blendProgress) / (count > Scalar{1} ? count - Scalar{1} : Scalar{1});
      nodes[index].weight = share;
    }
  }
  Scalar total = Scalar{0};
  for (const BlendNode& node : nodes) total += node.weight;
  if (total > Scalar{0}) {
    for (BlendNode& node : nodes) node.weight = node.weight / total;
  }
}

Scalar ProceduralWave::sample(double time) const noexcept {
  if (frequency == Scalar{0}) return offset;
  return offset + amplitude * static_cast<Scalar>(std::sin(time * static_cast<double>(frequency) * 6.283185307179586 + static_cast<double>(phase)));
}

ProceduralWave ProceduralWave::bob(Scalar amplitude, Scalar frequency, Scalar phase) {
  ProceduralWave wave;
  wave.amplitude = amplitude;
  wave.frequency = frequency;
  wave.phase = phase;
  return wave;
}

ProceduralWave ProceduralWave::sway(Scalar amplitude, Scalar frequency, Scalar phase) {
  ProceduralWave wave;
  wave.amplitude = amplitude;
  wave.frequency = frequency;
  wave.phase = phase + Scalar{1.5707963f};
  return wave;
}

void ProceduralAnimation::update(double deltaTime) {
  if (!enabled) return;
  time += deltaTime * static_cast<double>(speed);
}

Vec2 ProceduralAnimation::offset() const noexcept { return Vec2{offsetX.sample(time), offsetY.sample(time)}; }

Scalar ProceduralAnimation::angle() const noexcept { return rotation.sample(time); }

Vec2 ProceduralAnimation::scale() const noexcept {
  const Scalar base = scaleX.amplitude == Scalar{0} && scaleY.amplitude == Scalar{0} ? Scalar{1} : Scalar{1};
  return Vec2{base + scaleX.sample(time), base + scaleY.sample(time)};
}

ProceduralAnimation ProceduralAnimation::bob(Scalar amplitude, Scalar frequency) {
  ProceduralAnimation animation;
  animation.name = "bob";
  animation.offsetY = ProceduralWave::bob(amplitude, frequency);
  return animation;
}

ProceduralAnimation ProceduralAnimation::sway(Scalar amplitude, Scalar frequency) {
  ProceduralAnimation animation;
  animation.name = "sway";
  animation.rotation = ProceduralWave::sway(amplitude, frequency);
  return animation;
}

ProceduralAnimation ProceduralAnimation::breathe(Scalar amount, Scalar frequency) {
  ProceduralAnimation animation;
  animation.name = "breathe";
  animation.scaleX = ProceduralWave::bob(amount, frequency);
  animation.scaleY = ProceduralWave::bob(amount * Scalar{0.6f}, frequency);
  return animation;
}

ProceduralAnimation ProceduralAnimation::shake(Scalar amplitude, Scalar frequency) {
  ProceduralAnimation animation;
  animation.name = "shake";
  animation.offsetX = ProceduralWave::bob(amplitude, frequency);
  animation.offsetY = ProceduralWave::bob(amplitude * Scalar{0.75f}, frequency * Scalar{1.37f}, Scalar{1.1f});
  return animation;
}

std::vector<BonePose> BoneAnimation::sample(double time) const {
  if (frames.empty()) return {};
  if (frames.size() == 1 || time <= frames.front().time) return frames.front().pose;
  const double last = totalDuration();
  double local = time;
  if (loop && last > 0.0) {
    local = std::fmod(time, last);
    if (local < 0.0) local += last;
  } else if (local >= last) {
    return frames.back().pose;
  }
  std::size_t index = 0;
  while (index + 1 < frames.size() && frames[index + 1].time <= local) ++index;
  const BoneAnimationFrame& from = frames[index];
  const BoneAnimationFrame& to = frames[std::min(index + 1, frames.size() - 1)];
  const double span = to.time - from.time;
  if (span <= 0.0) return from.pose;
  const Scalar t = static_cast<Scalar>((local - from.time) / span);
  std::vector<BonePose> result = from.pose;
  for (BonePose& pose : result) {
    const auto found = std::find_if(to.pose.begin(), to.pose.end(), [&pose](const BonePose& other) { return other.name == pose.name; });
    if (found == to.pose.end()) continue;
    pose.transform.rotation = pose.transform.rotation + (found->transform.rotation - pose.transform.rotation) * t;
    pose.transform.offsetX = pose.transform.offsetX + (found->transform.offsetX - pose.transform.offsetX) * t;
    pose.transform.offsetY = pose.transform.offsetY + (found->transform.offsetY - pose.transform.offsetY) * t;
    pose.transform.scale = pose.transform.scale + (found->transform.scale - pose.transform.scale) * t;
  }
  return result;
}

double BoneAnimation::totalDuration() const {
  if (duration > 0.0) return duration;
  if (frames.empty()) return 0.0;
  return frames.back().time;
}

bool Skeleton::addBone(const std::string& bone, const std::string& parent, const BoneTransform& rest) {
  if (bone.empty()) return false;
  if (parents.find(bone) != parents.end()) return false;
  bones.push_back(bone);
  parents[bone] = parent.empty() ? -1 : indexOf(parent);
  restPose[bone] = rest;
  order.clear();
  return true;
}

bool Skeleton::hasBone(const std::string& bone) const { return parents.find(bone) != parents.end(); }

int Skeleton::indexOf(const std::string& bone) const {
  const auto found = std::find(bones.begin(), bones.end(), bone);
  return found == bones.end() ? -1 : static_cast<int>(found - bones.begin());
}

const std::string& Skeleton::parentOf(const std::string& bone) const {
  static const std::string empty;
  const auto found = parents.find(bone);
  if (found == parents.end() || found->second < 0) return empty;
  const int index = found->second;
  if (index < 0 || index >= static_cast<int>(bones.size())) return empty;
  return bones[static_cast<std::size_t>(index)];
}

std::vector<std::string> Skeleton::boneOrder() const {
  std::vector<std::string> result;
  std::vector<bool> visited(bones.size(), false);
  bool progress = true;
  while (progress) {
    progress = false;
    for (std::size_t index = 0; index < bones.size(); ++index) {
      if (visited[index]) continue;
      const auto found = parents.find(bones[index]);
      const int parent = found == parents.end() ? -1 : found->second;
      if (parent >= 0 && parent < static_cast<int>(bones.size()) && !visited[static_cast<std::size_t>(parent)]) continue;
      visited[index] = true;
      result.push_back(bones[index]);
      progress = true;
    }
  }
  for (std::size_t index = 0; index < bones.size(); ++index) {
    if (!visited[index]) result.push_back(bones[index]);
  }
  return result;
}

bool SkeletalPose::has(const std::string& bone) const { return bones.find(bone) != bones.end(); }

BoneWorldTransform SkeletalPose::at(const std::string& bone) const {
  const auto found = bones.find(bone);
  return found == bones.end() ? BoneWorldTransform{} : found->second;
}

Vec2 SkeletalPose::tip(const std::string& bone) const {
  const BoneWorldTransform transform = at(bone);
  return Vec2{transform.position.x + std::cos(transform.rotation) * transform.length * transform.scale,
              transform.position.y + std::sin(transform.rotation) * transform.length * transform.scale};
}

void SkeletonAnimator::addAnimation(const BoneAnimation& animation) {
  if (animation.name.empty()) return;
  animations_[animation.name] = animation;
}

bool SkeletonAnimator::hasAnimation(const std::string& name) const { return animations_.find(name) != animations_.end(); }

const BoneAnimation* SkeletonAnimator::animation(const std::string& name) const {
  const auto found = animations_.find(name);
  return found == animations_.end() ? nullptr : &found->second;
}

std::vector<std::string> SkeletonAnimator::animationNames() const {
  std::vector<std::string> names;
  names.reserve(animations_.size());
  for (const auto& entry : animations_) names.push_back(entry.first);
  std::sort(names.begin(), names.end());
  return names;
}

void SkeletonAnimator::removeAnimation(const std::string& name) {
  animations_.erase(name);
  if (current_ == name) stop();
}

void SkeletonAnimator::clearAnimations() {
  animations_.clear();
  stop();
}

bool SkeletonAnimator::play(const std::string& name, bool restart) {
  if (animations_.find(name) == animations_.end()) return false;
  if (current_ == name && !restart) {
    playing_ = true;
    paused_ = false;
    finished_ = false;
    return true;
  }
  current_ = name;
  time_ = 0.0;
  playing_ = true;
  paused_ = false;
  finished_ = false;
  return true;
}

void SkeletonAnimator::stop() {
  playing_ = false;
  paused_ = false;
  finished_ = true;
  time_ = 0.0;
}

void SkeletonAnimator::pause() {
  if (playing_) paused_ = true;
}

void SkeletonAnimator::resume() { paused_ = false; }

void SkeletonAnimator::update(double deltaTime) {
  if (!playing_ || paused_) return;
  const BoneAnimation* clip = animation(current_);
  if (clip == nullptr) return;
  time_ += deltaTime * static_cast<double>(speed_);
  const double total = clip->totalDuration();
  if (total <= 0.0) {
    finished_ = true;
    playing_ = false;
    return;
  }
  if (time_ >= total) {
    if (clip->loop) {
      time_ = std::fmod(time_, total);
      if (onEvent_) onEvent_(current_, time_);
    } else {
      time_ = total;
      finished_ = true;
      playing_ = false;
    }
  }
}

std::vector<BonePose> SkeletonAnimator::pose() const {
  const BoneAnimation* clip = animation(current_);
  if (clip == nullptr) return {};
  return clip->sample(time_);
}

SkeletalPose SkeletonAnimator::evaluate(const Vec2& rootPosition, Scalar rootRotation) const { return evaluatePose(pose(), rootPosition, rootRotation); }

SkeletalPose SkeletonAnimator::evaluatePose(const std::vector<BonePose>& custom, const Vec2& rootPosition, Scalar rootRotation) const {
  SkeletalPose result;
  std::unordered_map<std::string, BoneTransform> local;
  for (const auto& entry : skeleton_.restPose) local[entry.first] = entry.second;
  for (const BonePose& bone : custom) local[bone.name] = bone.transform;

  for (const std::string& bone : skeleton_.boneOrder()) {
    const BoneTransform transform = local.find(bone) != local.end() ? local[bone] : BoneTransform{};
    const std::string parent = skeleton_.parentOf(bone);
    BoneWorldTransform world;
    if (parent.empty()) {
      world.position = Vec2{rootPosition.x + transform.offsetX, rootPosition.y + transform.offsetY};
      world.rotation = rootRotation + transform.rotation;
    } else {
      const auto found = result.bones.find(parent);
      if (found == result.bones.end()) continue;
      const BoneWorldTransform& parentWorld = found->second;
      const Vec2 direction{std::cos(parentWorld.rotation), std::sin(parentWorld.rotation)};
      world.position = Vec2{parentWorld.position.x + direction.x * parentWorld.length * parentWorld.scale + transform.offsetX,
                            parentWorld.position.y + direction.y * parentWorld.length * parentWorld.scale + transform.offsetY};
      world.rotation = parentWorld.rotation + transform.rotation;
      world.scale = parentWorld.scale * transform.scale;
    }
    world.length = transform.length;
    if (parent.empty()) world.scale = transform.scale;
    result.bones[bone] = world;
  }
  return result;
}

bool InverseKinematics::solveFABRIK(SkeletalPose& pose, const IkChain& chain, const Vec2& origin) {
  if (chain.bones.empty()) return false;
  std::vector<Vec2> points;
  points.reserve(chain.bones.size() + 1);
  points.push_back(origin);
  for (const std::string& bone : chain.bones) {
    if (!pose.has(bone)) return false;
    points.push_back(pose.tip(bone));
  }
  std::vector<Scalar> lengths;
  lengths.reserve(chain.bones.size());
  for (std::size_t index = 0; index + 1 < points.size(); ++index) lengths.push_back((points[index + 1] - points[index]).length());
  Scalar total = Scalar{0};
  for (Scalar length : lengths) total += length;
  if (total <= Scalar{0}) return false;

  const Scalar reach = (chain.target - origin).length();
  if (reach > total) {
    const Vec2 direction = reach > Scalar{0} ? (chain.target - origin) * (Scalar{1} / reach) : Vec2::right();
    points[0] = origin;
    for (std::size_t index = 1; index < points.size(); ++index) points[index] = points[index - 1] + direction * lengths[index - 1];
  } else {
    for (int iteration = 0; iteration < (chain.iterations > 0 ? chain.iterations : 8); ++iteration) {
      points.back() = chain.target;
      for (std::size_t index = points.size() - 1; index > 0; --index) {
        const Vec2 direction = points[index - 1] - points[index];
        const Scalar length = direction.length();
        const Vec2 unit = length > Scalar{0} ? direction * (Scalar{1} / length) : Vec2::right();
        points[index - 1] = points[index] + unit * lengths[index - 1];
      }
      points.front() = origin;
      for (std::size_t index = 1; index < points.size(); ++index) {
        const Vec2 direction = points[index] - points[index - 1];
        const Scalar length = direction.length();
        const Vec2 unit = length > Scalar{0} ? direction * (Scalar{1} / length) : Vec2::right();
        points[index] = points[index - 1] + unit * lengths[index - 1];
      }
      if ((points.back() - chain.target).length() <= chain.tolerance) break;
    }
  }

  for (std::size_t index = 0; index < chain.bones.size(); ++index) {
    const std::string& bone = chain.bones[index];
    BoneWorldTransform transform = pose.at(bone);
    const Vec2 segment = points[index + 1] - points[index];
    transform.position = points[index];
    if (segment.lengthSquared() > Scalar{0}) transform.rotation = std::atan2(segment.y, segment.x);
    transform.length = lengths[index];
    pose.bones[bone] = transform;
  }
  return true;
}

bool InverseKinematics::solveTwoBone(const Vec2& root, Scalar upperLength, Scalar lowerLength, const Vec2& target, Vec2& joint, Vec2& end) {
  const Vec2 toTarget = target - root;
  const Scalar distance = toTarget.length();
  if (upperLength <= Scalar{0} || lowerLength <= Scalar{0}) return false;
  const Scalar clamped = distance < Scalar{0.0001f} ? Scalar{0.0001f} : distance;
  if (clamped > upperLength + lowerLength) {
    const Vec2 direction = toTarget * (Scalar{1} / clamped);
    joint = root + direction * upperLength;
    end = joint + direction * lowerLength;
    return false;
  }
  const Scalar cosAngle = (upperLength * upperLength + clamped * clamped - lowerLength * lowerLength) / (Scalar{2} * upperLength * clamped);
  const Scalar angle = std::acos(cosAngle > Scalar{1} ? Scalar{1} : (cosAngle < Scalar{-1} ? Scalar{-1} : cosAngle));
  const Scalar baseAngle = std::atan2(toTarget.y, toTarget.x);
  joint = Vec2{root.x + std::cos(baseAngle - angle) * upperLength, root.y + std::sin(baseAngle - angle) * upperLength};
  const Vec2 toEnd = target - joint;
  const Scalar endLength = toEnd.length();
  end = endLength > Scalar{0} ? joint + toEnd * (lowerLength / endLength) : joint;
  return true;
}

bool InverseKinematics::reachable(const Vec2& root, Scalar upperLength, Scalar lowerLength, const Vec2& target) {
  const Scalar distance = (target - root).length();
  return distance <= upperLength + lowerLength && distance >= std::abs(upperLength - lowerLength);
}

SkeletalPose InverseKinematics::solve(SkeletalPose pose, const std::vector<IkChain>& chains, const Vec2& origin) {
  for (const IkChain& chain : chains) {
    if (!chain.enabled) continue;
    (void)solveFABRIK(pose, chain, origin);
  }
  return pose;
}

void PropertyAnimator::addTrack(const std::string& target, const std::string& property, const AnimationCurve& curve) {
  for (AnimatableProperty& track : tracks_) {
    if (track.target == target && track.property == property) {
      track.curve = curve;
      return;
    }
  }
  AnimatableProperty track;
  track.target = target;
  track.property = property;
  track.curve = curve;
  tracks_.push_back(track);
}

void PropertyAnimator::removeTrack(const std::string& target, const std::string& property) {
  tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(),
                               [&target, &property](const AnimatableProperty& track) {
                                 return track.target == target && track.property == property;
                               }),
                tracks_.end());
}

void PropertyAnimator::clear() {
  tracks_.clear();
  values_.clear();
}

std::vector<AnimatableProperty> PropertyAnimator::tracksFor(const std::string& target) const {
  std::vector<AnimatableProperty> result;
  for (const AnimatableProperty& track : tracks_) {
    if (track.target == target) result.push_back(track);
  }
  return result;
}

void PropertyAnimator::play(double duration, bool loop) {
  duration_ = duration;
  loop_ = loop;
  playing_ = true;
  time_ = 0.0;
}

void PropertyAnimator::stop() {
  playing_ = false;
  time_ = 0.0;
}

void PropertyAnimator::update(double deltaTime) {
  if (!playing_) return;
  time_ += deltaTime;
  if (duration_ > 0.0 && time_ >= duration_) {
    if (loop_) {
      time_ = std::fmod(time_, duration_);
    } else {
      time_ = duration_;
      playing_ = false;
    }
  }
  for (const AnimatableProperty& track : tracks_) {
    const Scalar sampled = track.curve.sample(time_);
    values_[track.target + "." + track.property] = sampled;
    if (onValue_) onValue_(track.target, track.property, sampled);
  }
}

Scalar PropertyAnimator::value(const std::string& target, const std::string& property) const {
  const auto found = values_.find(target + "." + property);
  return found == values_.end() ? Scalar{0} : found->second;
}

void UiAnimation::play(bool restart) {
  playing = true;
  if (restart) {
    time = 0.0;
    direction = 1;
  }
}

void UiAnimation::stop() {
  playing = false;
  time = 0.0;
}

void UiAnimation::update(double deltaTime) {
  if (!playing) return;
  if (delay > 0.0) {
    delay -= deltaTime;
    if (delay > 0.0) return;
    delay = 0.0;
  }
  const double total = curve.duration();
  if (total <= 0.0) return;
  time += deltaTime * static_cast<double>(direction);
  if (time >= total) {
    if (pingPong) {
      time = total;
      direction = -1;
    } else if (loop) {
      time = std::fmod(time, total);
    } else {
      time = total;
      playing = false;
    }
  } else if (time <= 0.0 && direction < 0) {
    if (loop) {
      time = total;
    } else {
      time = 0.0;
      playing = false;
    }
  }
}

Scalar UiAnimation::value() const { return curve.sample(time); }

void UiAnimator::add(const UiAnimation& animation) {
  if (animation.name.empty()) return;
  animations_[animation.name] = animation;
}

bool UiAnimator::play(const std::string& name, bool restart) {
  const auto found = animations_.find(name);
  if (found == animations_.end()) return false;
  found->second.play(restart);
  return true;
}

void UiAnimator::stop(const std::string& name) {
  const auto found = animations_.find(name);
  if (found != animations_.end()) found->second.stop();
}

void UiAnimator::stopAll() {
  for (auto& entry : animations_) entry.second.stop();
}

void UiAnimator::update(double deltaTime) {
  for (auto& entry : animations_) {
    if (!entry.second.playing) continue;
    entry.second.update(deltaTime);
    if (onValue_) onValue_(entry.second.target, entry.second.property, entry.second.value());
  }
}

bool UiAnimator::playing(const std::string& name) const {
  const auto found = animations_.find(name);
  return found != animations_.end() && found->second.playing;
}

Scalar UiAnimator::value(const std::string& name) const {
  const auto found = animations_.find(name);
  return found == animations_.end() ? Scalar{0} : found->second.value();
}

std::vector<std::string> UiAnimator::names() const {
  std::vector<std::string> result;
  result.reserve(animations_.size());
  for (const auto& entry : animations_) result.push_back(entry.first);
  std::sort(result.begin(), result.end());
  return result;
}

void ShaderAnimation::play(bool restart) {
  playing = true;
  if (restart) time = 0.0;
}

void ShaderAnimation::stop() {
  playing = false;
  time = 0.0;
}

void ShaderAnimation::update(double deltaTime) {
  if (!playing) return;
  const double total = curve.duration();
  if (total <= 0.0) return;
  time += deltaTime;
  if (time >= total) {
    if (loop) {
      time = std::fmod(time, total);
    } else {
      time = total;
      playing = false;
    }
  }
}

Scalar ShaderAnimation::value() const { return curve.sample(time); }

void ShaderAnimator::add(const ShaderAnimation& animation) {
  if (animation.name.empty()) return;
  animations_[animation.name] = animation;
}

bool ShaderAnimator::play(const std::string& name, bool restart) {
  const auto found = animations_.find(name);
  if (found == animations_.end()) return false;
  found->second.play(restart);
  return true;
}

void ShaderAnimator::stop(const std::string& name) {
  const auto found = animations_.find(name);
  if (found != animations_.end()) found->second.stop();
}

void ShaderAnimator::stopAll() {
  for (auto& entry : animations_) entry.second.stop();
}

void ShaderAnimator::update(double deltaTime) {
  for (auto& entry : animations_) {
    if (!entry.second.playing) continue;
    entry.second.update(deltaTime);
    if (onValue_) onValue_(entry.second.shader, entry.second.parameter, entry.second.value());
  }
}

Scalar ShaderAnimator::value(const std::string& name) const {
  const auto found = animations_.find(name);
  return found == animations_.end() ? Scalar{0} : found->second.value();
}

bool ShaderAnimator::playing(const std::string& name) const {
  const auto found = animations_.find(name);
  return found != animations_.end() && found->second.playing;
}

std::vector<std::pair<std::string, Scalar>> AnimationBlendSpace::weightsAt(const Vec2& point) const {
  std::vector<std::pair<std::string, Scalar>> result;
  if (clips.empty() || positions.size() != clips.size()) return result;
  std::vector<Scalar> distances;
  distances.reserve(positions.size());
  Scalar total = Scalar{0};
  for (const Vec2& position : positions) {
    const Scalar distance = (point - position).length();
    const Scalar weight = Scalar{1} / (distance + Scalar{0.001f});
    distances.push_back(weight);
    total += weight;
  }
  if (total <= Scalar{0}) {
    for (const std::string& clip : clips) result.emplace_back(clip, Scalar{0});
    return result;
  }
  for (std::size_t index = 0; index < clips.size(); ++index) result.emplace_back(clips[index], distances[index] / total);
  return result;
}

void AdvancedAnimator::addBlendState(const AnimationBlendState& state) {
  if (state.name.empty()) return;
  blendStates_[state.name] = state;
}

bool AdvancedAnimator::setBlendState(const std::string& name) {
  if (blendStates_.find(name) == blendStates_.end()) return false;
  activeBlend_ = name;
  return true;
}

const AnimationBlendState* AdvancedAnimator::blendState() const {
  const auto found = blendStates_.find(activeBlend_);
  return found == blendStates_.end() ? nullptr : &found->second;
}

bool AdvancedAnimator::blendTo(const std::string& clip, Scalar time) {
  const auto found = blendStates_.find(activeBlend_);
  if (found == blendStates_.end()) return false;
  return found->second.blendTo(clip, time);
}

void AdvancedAnimator::addProcedural(const ProceduralAnimation& animation) {
  if (animation.name.empty()) return;
  procedural_[animation.name] = animation;
}

ProceduralAnimation* AdvancedAnimator::procedural(const std::string& name) {
  const auto found = procedural_.find(name);
  return found == procedural_.end() ? nullptr : &found->second;
}

void AdvancedAnimator::removeProcedural(const std::string& name) { procedural_.erase(name); }

bool AdvancedAnimator::play(const std::string& clip, bool restart, bool force) {
  if (controller_ == nullptr) return false;
  if (!interruptible_ && !force && controller_->playing()) return false;
  return controller_->play(clip, restart);
}

void AdvancedAnimator::stop() {
  if (controller_ != nullptr) controller_->stop();
}

void AdvancedAnimator::pause() {
  if (controller_ != nullptr) controller_->pause();
}

void AdvancedAnimator::resume() {
  if (controller_ != nullptr) controller_->resume();
}

void AdvancedAnimator::addEvent(const std::string& clip, const std::string& name, int frame) {
  AnimationEvent event;
  event.clip = clip;
  event.name = name;
  event.frame = frame;
  pendingEvents_.push_back(event);
  if (controller_ != nullptr) controller_->addEvent(clip, name, frame);
}

std::vector<AnimationEvent> AdvancedAnimator::eventsFor(const std::string& clip) const {
  if (controller_ != nullptr) return controller_->eventsFor(clip);
  std::vector<AnimationEvent> result;
  for (const AnimationEvent& event : pendingEvents_) {
    if (event.clip == clip) result.push_back(event);
  }
  return result;
}

void AdvancedAnimator::update(double deltaTime) {
  for (auto& entry : procedural_) entry.second.update(deltaTime);
  if (controller_ != nullptr) controller_->update(deltaTime);
  const auto found = blendStates_.find(activeBlend_);
  if (found != blendStates_.end()) found->second.update(static_cast<Scalar>(deltaTime));
}

Vec2 AdvancedAnimator::offset() const {
  Vec2 total{};
  for (const auto& entry : procedural_) total = total + entry.second.offset();
  return total;
}

Scalar AdvancedAnimator::rotation() const {
  Scalar total = Scalar{0};
  for (const auto& entry : procedural_) total += entry.second.angle();
  return total;
}

Vec2 AdvancedAnimator::scale() const {
  Vec2 total{Scalar{1}, Scalar{1}};
  for (const auto& entry : procedural_) {
    const Vec2 value = entry.second.scale();
    total.x *= value.x;
    total.y *= value.y;
  }
  return total;
}

const std::string& AdvancedAnimator::currentClip() const {
  static const std::string empty;
  return controller_ == nullptr ? empty : controller_->currentClip();
}

bool AdvancedAnimator::playing() const { return controller_ != nullptr && controller_->playing(); }

}
