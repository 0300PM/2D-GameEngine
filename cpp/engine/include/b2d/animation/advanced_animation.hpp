#pragma once

#include "b2d/animation/animation_controller.hpp"
#include "b2d/animation/easing.hpp"
#include "b2d/math/vec.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

struct Keyframe {
  double time = 0.0;
  Scalar value = Scalar{0};
  EasingFunction easing = easing::linear;

  [[nodiscard]] static Keyframe make(double at, Scalar value, EasingFunction curve = easing::linear) noexcept {
    return Keyframe{at, value, curve};
  }
};

class AnimationCurve {
 public:
  AnimationCurve() = default;
  explicit AnimationCurve(std::vector<Keyframe> keys);

  void addKey(const Keyframe& key);
  void addKeys(const std::vector<Keyframe>& keys);
  void setKeys(std::vector<Keyframe> keys);
  void clear();
  [[nodiscard]] std::size_t keyCount() const noexcept { return keys_.size(); }
  [[nodiscard]] const std::vector<Keyframe>& keys() const noexcept { return keys_; }
  [[nodiscard]] double duration() const noexcept { return keys_.empty() ? 0.0 : keys_.back().time; }
  [[nodiscard]] bool empty() const noexcept { return keys_.empty(); }
  [[nodiscard]] Scalar sample(double time) const;
  [[nodiscard]] Scalar sampleNormalized(double normalizedTime) const { return sample(normalizedTime * duration()); }

  [[nodiscard]] static AnimationCurve linear(double duration, Scalar from, Scalar to);
  [[nodiscard]] static AnimationCurve ease(double duration, Scalar from, Scalar to, EasingFunction curve);
  [[nodiscard]] static AnimationCurve bounce(double duration, Scalar from, Scalar to);
  [[nodiscard]] static AnimationCurve pulse(double duration, Scalar from, Scalar peak, Scalar to);

 private:
  std::vector<Keyframe> keys_;
};

struct BlendNode {
  std::string clip;
  Scalar weight = Scalar{1};
  std::string mask;
};

struct AnimationBlendState {
  std::string name;
  std::vector<BlendNode> nodes;
  Scalar blendTime = Scalar{0.25f};
  Scalar blendProgress = Scalar{1};
  std::size_t activeIndex = 0;

  [[nodiscard]] Scalar weightOf(const std::string& clip) const;
  [[nodiscard]] bool addNode(const std::string& clip, Scalar weight = Scalar{1});
  [[nodiscard]] bool removeNode(const std::string& clip);
  [[nodiscard]] bool blendTo(const std::string& clip, Scalar time);
  void update(Scalar deltaTime);
};

struct ProceduralWave {
  Scalar amplitude = Scalar{8};
  Scalar frequency = Scalar{2};
  Scalar phase = Scalar{0};
  Scalar offset = Scalar{0};

  [[nodiscard]] Scalar sample(double time) const noexcept;
  [[nodiscard]] static ProceduralWave bob(Scalar amplitude, Scalar frequency, Scalar phase = Scalar{0});
  [[nodiscard]] static ProceduralWave sway(Scalar amplitude, Scalar frequency, Scalar phase = Scalar{0});
};

struct ProceduralAnimation {
  std::string name;
  ProceduralWave offsetX{};
  ProceduralWave offsetY{};
  ProceduralWave rotation{};
  ProceduralWave scaleX{};
  ProceduralWave scaleY{};
  double time = 0.0;
  Scalar speed = Scalar{1};
  bool enabled = true;

  void update(double deltaTime);
  [[nodiscard]] Vec2 offset() const noexcept;
  [[nodiscard]] Scalar angle() const noexcept;
  [[nodiscard]] Vec2 scale() const noexcept;
  [[nodiscard]] static ProceduralAnimation bob(Scalar amplitude, Scalar frequency);
  [[nodiscard]] static ProceduralAnimation sway(Scalar amplitude, Scalar frequency);
  [[nodiscard]] static ProceduralAnimation breathe(Scalar amount, Scalar frequency);
  [[nodiscard]] static ProceduralAnimation shake(Scalar amplitude, Scalar frequency);
};

struct BoneTransform {
  Scalar rotation = Scalar{0};
  Scalar length = Scalar{16};
  Scalar offsetX = Scalar{0};
  Scalar offsetY = Scalar{0};
  Scalar scale = Scalar{1};
};

struct BonePose {
  std::string name;
  BoneTransform transform;
};

struct BoneAnimationFrame {
  double time = 0.0;
  std::vector<BonePose> pose;
};

struct BoneAnimation {
  std::string name;
  std::vector<BoneAnimationFrame> frames;
  bool loop = true;
  double duration = 0.0;

  [[nodiscard]] bool empty() const noexcept { return frames.empty(); }
  [[nodiscard]] std::size_t frameCount() const noexcept { return frames.size(); }
  [[nodiscard]] std::vector<BonePose> sample(double time) const;
  [[nodiscard]] double totalDuration() const;
};

struct Skeleton {
  std::string name;
  std::vector<std::string> bones;
  std::unordered_map<std::string, int> parents;
  std::unordered_map<std::string, BoneTransform> restPose;
  std::vector<std::string> order;

  bool addBone(const std::string& bone, const std::string& parent = "", const BoneTransform& rest = {});
  [[nodiscard]] bool hasBone(const std::string& bone) const;
  [[nodiscard]] int boneCount() const noexcept { return static_cast<int>(bones.size()); }
  [[nodiscard]] int indexOf(const std::string& bone) const;
  [[nodiscard]] const std::string& parentOf(const std::string& bone) const;
  [[nodiscard]] std::vector<std::string> boneOrder() const;
};

struct BoneWorldTransform {
  Vec2 position{};
  Scalar rotation = Scalar{0};
  Scalar length = Scalar{16};
  Scalar scale = Scalar{1};
};

struct SkeletalPose {
  std::unordered_map<std::string, BoneWorldTransform> bones;

  [[nodiscard]] bool has(const std::string& bone) const;
  [[nodiscard]] BoneWorldTransform at(const std::string& bone) const;
  [[nodiscard]] Vec2 tip(const std::string& bone) const;
  [[nodiscard]] std::size_t size() const noexcept { return bones.size(); }
};

class SkeletonAnimator {
 public:
  SkeletonAnimator() = default;
  explicit SkeletonAnimator(Skeleton skeleton) : skeleton_(std::move(skeleton)) {}

  void setSkeleton(const Skeleton& skeleton) { skeleton_ = skeleton; }
  [[nodiscard]] const Skeleton& skeleton() const noexcept { return skeleton_; }
  [[nodiscard]] Skeleton& skeleton() noexcept { return skeleton_; }

  void addAnimation(const BoneAnimation& animation);
  [[nodiscard]] bool hasAnimation(const std::string& name) const;
  [[nodiscard]] const BoneAnimation* animation(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> animationNames() const;
  void removeAnimation(const std::string& name);
  void clearAnimations();

  bool play(const std::string& name, bool restart = false);
  void stop();
  void pause();
  void resume();
  void setTime(double time) noexcept { time_ = time; }
  [[nodiscard]] double time() const noexcept { return time_; }
  void setSpeed(Scalar speed) noexcept { speed_ = speed; }
  [[nodiscard]] Scalar speed() const noexcept { return speed_; }
  [[nodiscard]] bool playing() const noexcept { return playing_ && !paused_; }
  [[nodiscard]] bool paused() const noexcept { return paused_; }
  [[nodiscard]] bool finished() const noexcept { return finished_; }
  [[nodiscard]] const std::string& currentAnimation() const noexcept { return current_; }

  void update(double deltaTime);
  [[nodiscard]] std::vector<BonePose> pose() const;
  [[nodiscard]] SkeletalPose evaluate(const Vec2& rootPosition = {}, Scalar rootRotation = Scalar{0}) const;
  [[nodiscard]] SkeletalPose evaluatePose(const std::vector<BonePose>& custom, const Vec2& rootPosition = {},
                                          Scalar rootRotation = Scalar{0}) const;
  void setEventHandler(std::function<void(const std::string&, double)> handler) { onEvent_ = std::move(handler); }

 private:
  Skeleton skeleton_;
  std::unordered_map<std::string, BoneAnimation> animations_;
  std::string current_;
  double time_ = 0.0;
  Scalar speed_ = Scalar{1};
  bool playing_ = false;
  bool paused_ = false;
  bool finished_ = false;
  std::function<void(const std::string&, double)> onEvent_;
};

struct IkChain {
  std::vector<std::string> bones;
  Vec2 target{};
  int iterations = 8;
  Scalar tolerance = Scalar{0.5f};
  bool enabled = true;
};

class InverseKinematics {
 public:
  [[nodiscard]] static bool solveFABRIK(SkeletalPose& pose, const IkChain& chain, const Vec2& origin);
  [[nodiscard]] static bool solveTwoBone(const Vec2& root, Scalar upperLength, Scalar lowerLength, const Vec2& target, Vec2& joint,
                                         Vec2& end);
  [[nodiscard]] static bool reachable(const Vec2& root, Scalar upperLength, Scalar lowerLength, const Vec2& target);
  [[nodiscard]] static SkeletalPose solve(SkeletalPose pose, const std::vector<IkChain>& chains, const Vec2& origin = {});
};

struct AnimatableProperty {
  std::string target;
  std::string property;
  AnimationCurve curve;
};

class PropertyAnimator {
 public:
  void addTrack(const std::string& target, const std::string& property, const AnimationCurve& curve);
  void removeTrack(const std::string& target, const std::string& property);
  void clear();
  [[nodiscard]] std::size_t trackCount() const noexcept { return tracks_.size(); }
  [[nodiscard]] std::vector<AnimatableProperty> tracksFor(const std::string& target) const;
  void setValueHandler(std::function<void(const std::string& target, const std::string& property, Scalar value)> handler) {
    onValue_ = std::move(handler);
  }
  void play(double duration, bool loop = false);
  void stop();
  void update(double deltaTime);
  [[nodiscard]] double time() const noexcept { return time_; }
  [[nodiscard]] bool playing() const noexcept { return playing_; }
  [[nodiscard]] Scalar value(const std::string& target, const std::string& property) const;

 private:
  std::vector<AnimatableProperty> tracks_;
  std::unordered_map<std::string, Scalar> values_;
  std::function<void(const std::string&, const std::string&, Scalar)> onValue_;
  double time_ = 0.0;
  double duration_ = 0.0;
  bool loop_ = false;
  bool playing_ = false;
};

struct UiAnimation {
  std::string name;
  std::string target;
  std::string property = "opacity";
  AnimationCurve curve;
  double delay = 0.0;
  bool loop = false;
  bool pingPong = false;
  double time = 0.0;
  bool playing = false;
  int direction = 1;

  void play(bool restart = true);
  void stop();
  void update(double deltaTime);
  [[nodiscard]] Scalar value() const;
};

class UiAnimator {
 public:
  void add(const UiAnimation& animation);
  bool play(const std::string& name, bool restart = true);
  void stop(const std::string& name);
  void stopAll();
  void update(double deltaTime);
  [[nodiscard]] bool playing(const std::string& name) const;
  [[nodiscard]] Scalar value(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] std::size_t count() const noexcept { return animations_.size(); }
  void setValueHandler(std::function<void(const std::string& target, const std::string& property, Scalar value)> handler) {
    onValue_ = std::move(handler);
  }

 private:
  std::unordered_map<std::string, UiAnimation> animations_;
  std::function<void(const std::string&, const std::string&, Scalar)> onValue_;
};

struct ShaderAnimation {
  std::string name;
  std::string shader;
  std::string parameter;
  AnimationCurve curve;
  double time = 0.0;
  bool playing = false;
  bool loop = true;

  void play(bool restart = true);
  void stop();
  void update(double deltaTime);
  [[nodiscard]] Scalar value() const;
};

class ShaderAnimator {
 public:
  void add(const ShaderAnimation& animation);
  bool play(const std::string& name, bool restart = true);
  void stop(const std::string& name);
  void stopAll();
  void update(double deltaTime);
  [[nodiscard]] Scalar value(const std::string& name) const;
  [[nodiscard]] bool playing(const std::string& name) const;
  [[nodiscard]] std::size_t count() const noexcept { return animations_.size(); }
  void setValueHandler(std::function<void(const std::string& shader, const std::string& parameter, Scalar value)> handler) {
    onValue_ = std::move(handler);
  }

 private:
  std::unordered_map<std::string, ShaderAnimation> animations_;
  std::function<void(const std::string&, const std::string&, Scalar)> onValue_;
};

struct AnimationBlendSpace {
  std::string name;
  std::vector<std::string> clips;
  std::vector<Vec2> positions;
  Scalar blend = Scalar{0.5f};

  [[nodiscard]] std::vector<std::pair<std::string, Scalar>> weightsAt(const Vec2& point) const;
};

class AdvancedAnimator {
 public:
  AdvancedAnimator() = default;

  void setController(AnimationController* controller) noexcept { controller_ = controller; }
  [[nodiscard]] AnimationController* controller() const noexcept { return controller_; }

  void addBlendState(const AnimationBlendState& state);
  bool setBlendState(const std::string& name);
  [[nodiscard]] const AnimationBlendState* blendState() const;
  [[nodiscard]] bool blendTo(const std::string& clip, Scalar time);

  void addProcedural(const ProceduralAnimation& animation);
  [[nodiscard]] ProceduralAnimation* procedural(const std::string& name);
  void removeProcedural(const std::string& name);
  [[nodiscard]] std::size_t proceduralCount() const noexcept { return procedural_.size(); }

  void setInterruptible(bool value) noexcept { interruptible_ = value; }
  [[nodiscard]] bool interruptible() const noexcept { return interruptible_; }
  bool play(const std::string& clip, bool restart = false, bool force = false);
  void stop();
  void pause();
  void resume();

  void addEvent(const std::string& clip, const std::string& name, int frame);
  [[nodiscard]] std::vector<AnimationEvent> eventsFor(const std::string& clip) const;

  void update(double deltaTime);
  [[nodiscard]] Vec2 offset() const;
  [[nodiscard]] Scalar rotation() const;
  [[nodiscard]] Vec2 scale() const;
  [[nodiscard]] const std::string& currentClip() const;
  [[nodiscard]] bool playing() const;

 private:
  AnimationController* controller_ = nullptr;
  std::unordered_map<std::string, AnimationBlendState> blendStates_;
  std::string activeBlend_;
  std::unordered_map<std::string, ProceduralAnimation> procedural_;
  std::vector<AnimationEvent> pendingEvents_;
  bool interruptible_ = true;
};

}
