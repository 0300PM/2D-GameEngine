#include "b2d/core/game_pipeline.hpp"

#include <algorithm>
#include <chrono>

namespace b2d {

namespace {

using Clock = std::chrono::steady_clock;

[[nodiscard]] Scalar elapsedSeconds(const Clock::time_point& from) noexcept {
  return std::chrono::duration<Scalar>(Clock::now() - from).count();
}

}

const char* pipelineStageName(PipelineStage stage) noexcept {
  switch (stage) {
    case PipelineStage::Resources: return "resources";
    case PipelineStage::Input: return "input";
    case PipelineStage::Scripts: return "scripts";
    case PipelineStage::Physics: return "physics";
    case PipelineStage::Navigation: return "navigation";
    case PipelineStage::Animation: return "animation";
    case PipelineStage::Lighting: return "lighting";
    case PipelineStage::Audio: return "audio";
    case PipelineStage::Ui: return "ui";
    case PipelineStage::Render: return "render";
    default: return "unknown";
  }
}

Scalar PipelineTimings::stage(PipelineStage stage) const noexcept {
  switch (stage) {
    case PipelineStage::Resources: return resources;
    case PipelineStage::Input: return input;
    case PipelineStage::Scripts: return scripts;
    case PipelineStage::Physics: return physics;
    case PipelineStage::Navigation: return navigation;
    case PipelineStage::Animation: return animation;
    case PipelineStage::Lighting: return lighting;
    case PipelineStage::Audio: return audio;
    case PipelineStage::Ui: return ui;
    case PipelineStage::Render: return render;
    default: return Scalar{0};
  }
}

void FrameTimer::reset() noexcept {
  average_ = Scalar{1.0f / 60.0f};
  worst_ = Scalar{0};
  samples_ = 0;
}

void FrameTimer::tick(Scalar deltaTime) noexcept {
  if (deltaTime <= Scalar{0}) return;
  const Scalar smoothing = Scalar{0.1f};
  average_ = samples_ == 0 ? deltaTime : lerp(average_, deltaTime, smoothing);
  worst_ = maxOf(worst_, deltaTime);
  ++samples_;
}

Scalar FrameTimer::averageFps() const noexcept {
  return average_ <= epsilon ? Scalar{0} : Scalar{1} / average_;
}

Scalar FrameTimer::smoothed(Scalar deltaTime) const noexcept {
  return samples_ == 0 ? deltaTime : lerp(average_, deltaTime, Scalar{0.2f});
}

GamePipeline::GamePipeline() : stageEnabled_(static_cast<std::size_t>(PipelineStage::Count), true) {
  registerDefaultScriptApi();
  camera_.setViewportSize(config_.resolution);
  ui_.setResolution(config_.resolution);
  layers_ = LayerStack::createDefault();
}

GamePipeline::~GamePipeline() = default;

void GamePipeline::registerDefaultScriptApi() {
  ScriptApi& api = scripts_.api();
  if (api.has("entityPosition")) return;
  api.bind("engineResolution", [this](ScriptContext&, const ScriptArgs&) {
    return ScriptValue::of(static_cast<double>(config_.resolution.x));
  }, "number engineResolution()");
  api.bind("engineTime", [this](ScriptContext&, const ScriptArgs&) {
    return ScriptValue::of(static_cast<double>(totalTime_));
  }, "number engineTime()");
  api.bind("entityPosition", [this](ScriptContext& context, const ScriptArgs&) {
    const ScriptValue entity = context.global("entity");
    Scene* scene = scenes_.active();
    if (scene == nullptr || entity.isNil()) return ScriptValue::nil();
    const GameObject object = scene->find(entity.asText());
    if (!object.valid()) return ScriptValue::nil();
    return ScriptValue::of(object.position());
  }, "vec2 entityPosition(string entity)");
}

void GamePipeline::setResolution(const Vec2& resolution) {
  config_.resolution = Vec2{maxOf(resolution.x, Scalar{1}), maxOf(resolution.y, Scalar{1})};
  camera_.setViewportSize(config_.resolution);
  ui_.setResolution(config_.resolution);
}

void GamePipeline::setTimeScale(Scalar scale) noexcept {
  timeScale_ = clamp(scale, Scalar{0}, Scalar{8});
}

void GamePipeline::setMaximumSubSteps(int steps) noexcept {
  config_.maxFixedStepsPerFrame = steps < 1 ? 1 : steps;
}

void GamePipeline::setStageEnabled(PipelineStage stage, bool enabled) noexcept {
  const auto index = static_cast<std::size_t>(stage);
  if (index < stageEnabled_.size()) stageEnabled_[index] = enabled;
}

bool GamePipeline::stageEnabled(PipelineStage stage) const noexcept {
  const auto index = static_cast<std::size_t>(stage);
  return index < stageEnabled_.size() && stageEnabled_[index];
}

void GamePipeline::beginFrame(Scalar deltaTime) {
  const Clock::time_point start = Clock::now();
  Scalar frameDelta = deltaTime;
  if (config_.clampDeltaTime) frameDelta = clamp(frameDelta, Scalar{0}, config_.maximumDeltaTime);
  timer_.tick(frameDelta);

  context_.frame += 1;
  context_.deltaTime = paused_ ? Scalar{0} : frameDelta * timeScale_;
  context_.fixedDeltaTime = config_.fixedStep;
  context_.fixedSteps = 0;
  context_.phase = FramePhase::Update;
  context_.paused = paused_;
  context_.timeScale = timeScale_;

  if (stageEnabled(PipelineStage::Resources) && config_.runHotReload) {
    stats_.reloads += resources_.pollChanges();
  }
  if (callbacks_.onBeginFrame) callbacks_.onBeginFrame(context_);
  timings_.resources = elapsedSeconds(start);
}

void GamePipeline::fixedUpdate(Scalar fixedDelta) {
  const Clock::time_point start = Clock::now();
  context_.phase = FramePhase::Fixed;
  context_.fixedDeltaTime = fixedDelta;
  context_.fixedSteps += 1;
  stats_.fixedSteps += 1;

  if (config_.runPhysics && stageEnabled(PipelineStage::Physics)) {
    syncSceneToPhysics();
    physics_.step(fixedDelta);
    syncPhysicsToScene();
  }
  const Scalar physicsTime = elapsedSeconds(start);

  const Clock::time_point scriptStart = Clock::now();
  if (config_.runScripts && stageEnabled(PipelineStage::Scripts)) scripts_.fixedUpdate(fixedDelta);
  if (config_.runScripts && stageEnabled(PipelineStage::Scripts)) scripts_.emit(ScriptEvent::OnFixedUpdate);
  timings_.scripts += elapsedSeconds(scriptStart);

  if (callbacks_.onFixedUpdate) callbacks_.onFixedUpdate(context_);
  timings_.physics += physicsTime;
}

void GamePipeline::update(Scalar deltaTime) {
  const Clock::time_point start = Clock::now();
  context_.phase = FramePhase::Update;
  context_.deltaTime = deltaTime;
  totalTime_ += deltaTime;

  if (stageEnabled(PipelineStage::Input)) {
    input_.update(static_cast<double>(deltaTime));
    ui_.processInput(input_.pointerScreen(), input_.clicked(), input_.clicked(), input_.clicked());
  }
  timings_.input = elapsedSeconds(start);

  const Clock::time_point navStart = Clock::now();
  timings_.navigation = elapsedSeconds(navStart);

  const Clock::time_point scriptStart = Clock::now();
  if (config_.runScripts && stageEnabled(PipelineStage::Scripts)) {
    scripts_.update(deltaTime);
    scripts_.emit(ScriptEvent::OnUpdate);
  }
  timings_.scripts += elapsedSeconds(scriptStart);

  const Clock::time_point animationStart = Clock::now();
  if (stageEnabled(PipelineStage::Animation)) {
    animation_.update(deltaTime);
    advancedAnimation_.update(deltaTime);
  }
  timings_.animation = elapsedSeconds(animationStart);

  const Clock::time_point audioStart = Clock::now();
  if (config_.runAudio && stageEnabled(PipelineStage::Audio)) audio_.update(deltaTime);
  timings_.audio = elapsedSeconds(audioStart);

  const Clock::time_point uiStart = Clock::now();
  if (config_.runUi && stageEnabled(PipelineStage::Ui)) ui_.update(deltaTime);
  timings_.ui = elapsedSeconds(uiStart);

  if (Scene* scene = scenes_.active(); scene != nullptr) scene->update(deltaTime);
  scenes_.update(deltaTime);

  if (config_.runParticles) particles_.update(deltaTime);

  if (callbacks_.onUpdate) callbacks_.onUpdate(context_);
}

void GamePipeline::draw() {
  const Clock::time_point start = Clock::now();
  context_.phase = FramePhase::Draw;
  drawList_.clear();

  if (config_.runLighting && stageEnabled(PipelineStage::Lighting)) {
    lighting_.update(static_cast<double>(context_.deltaTime));
    lighting_.submit(drawList_, camera_.visibleBounds());
  }
  timings_.lighting = elapsedSeconds(start);

  const Clock::time_point renderStart = Clock::now();
  if (config_.runParticles) particles_.draw(drawList_);
  if (config_.runUi && stageEnabled(PipelineStage::Ui)) ui_.draw(drawList_);
  if (callbacks_.onDraw) callbacks_.onDraw(context_);

  drawList_.cull(camera_.visibleBounds());
  drawList_.sortByLayer();
  stats_.submittedCommands += drawList_.size();
  stats_.drawCalls += drawList_.size();
  timings_.render = elapsedSeconds(renderStart);
}

void GamePipeline::endFrame() {
  context_.phase = FramePhase::Present;
  if (callbacks_.onEndFrame) callbacks_.onEndFrame(context_);
  stats_.frames += 1;
  timings_.total = timings_.resources + timings_.input + timings_.scripts + timings_.physics + timings_.navigation +
                   timings_.animation + timings_.lighting + timings_.audio + timings_.ui + timings_.render;
  context_.phase = FramePhase::Idle;
  refreshStats();
}

void GamePipeline::frame(Scalar deltaTime) {
  beginFrame(deltaTime);
  accumulator_ += context_.deltaTime;
  int steps = 0;
  while (accumulator_ >= config_.fixedStep && steps < config_.maxFixedStepsPerFrame) {
    fixedUpdate(config_.fixedStep);
    accumulator_ -= config_.fixedStep;
    ++steps;
  }
  if (steps == config_.maxFixedStepsPerFrame) accumulator_ = Scalar{0};
  update(context_.deltaTime);
  draw();
  endFrame();
}

void GamePipeline::syncSceneToPhysics() {
  Scene* scene = scenes_.active();
  if (scene == nullptr) return;
  for (auto& [entity, bodyId] : bodyBindings_) {
    PhysicsBody* body = physics_.body(bodyId);
    if (body == nullptr) continue;
    GameObject object = scene->find(entity);
    if (!object.valid()) continue;
    body->setPosition(object.position());
    body->setRotation(object.rotation());
  }
}

void GamePipeline::syncPhysicsToScene() {
  Scene* scene = scenes_.active();
  if (scene == nullptr) return;
  for (auto& [entity, bodyId] : bodyBindings_) {
    const PhysicsBody* body = physics_.body(bodyId);
    if (body == nullptr) continue;
    GameObject object = scene->find(entity);
    if (!object.valid()) continue;
    object.setPosition(body->position());
    object.setRotation(body->rotation());
  }
}

bool GamePipeline::bindBody(const std::string& entity, std::uint32_t bodyId) {
  if (bodyId == 0u || physics_.body(bodyId) == nullptr) return false;
  bodyBindings_[entity] = bodyId;
  return true;
}

bool GamePipeline::unbindBody(const std::string& entity) {
  return bodyBindings_.erase(entity) > 0;
}

std::uint32_t GamePipeline::bodyFor(const std::string& entity) const {
  const auto found = bodyBindings_.find(entity);
  return found == bodyBindings_.end() ? 0u : found->second;
}

void GamePipeline::refreshStats() {
  const ResourceStats resourceStats = resources_.stats();
  const ScriptStats scriptStats = scripts_.stats();
  stats_.entities = scenes_.active() != nullptr ? scenes_.active()->count() : 0;
  stats_.textures = textures_.count();
  stats_.particles = particles_.aliveCount();
  stats_.lights = lighting_.lightCount();
  stats_.scripts = scriptStats.instances;
  stats_.widgets = ui_.widgetCount();
  stats_.assetBytes = resourceStats.memoryBytes;
  stats_.averageFrameTime = timer_.averageFrameTime();
  stats_.averageFps = timer_.averageFps();
  stats_.culledCommands = drawList_.size() >= drawList_.visibleCount() ? drawList_.size() - drawList_.visibleCount() : 0;
}

void GamePipeline::reset() {
  context_ = FrameContext{};
  timings_ = PipelineTimings{};
  stats_ = PipelineStats{};
  timer_.reset();
  totalTime_ = Scalar{0};
  accumulator_ = Scalar{0};
  drawList_.clear();
  physics_.clear();
  particles_.clearParticles();
  lighting_.clearLights();
  for (const std::uint32_t id : scripts_.scriptIds()) (void)scripts_.removeScript(id);
  bodyBindings_.clear();
}

}
