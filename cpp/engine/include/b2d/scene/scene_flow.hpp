#pragma once

#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/scene/scene_manager.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace b2d {

class DrawList;
class InputManager;

enum class SceneLoadState : std::uint8_t { Idle = 0, Loading = 1, Ready = 2, Failed = 3 };

struct SceneDefinition {
  std::string name;
  std::string path;
  std::string displayName;
  std::string loadingText = "Loading";
  Color background = Color::rgb(0x0b1016);
  Color loadingBar = Color::rgb(0x4da3ff);
  Scalar minimumLoadTime = Scalar{0.35f};
  bool persistent = false;
};

struct PersistentObject {
  std::string id;
  std::string value;
  std::string originScene;
};

class SceneFlow {
 public:
  using Loader = std::function<bool(const SceneDefinition&)>;
  using EnterHandler = std::function<void(const std::string&)>;
  using ExitHandler = std::function<void(const std::string&)>;

  SceneFlow() = default;
  SceneFlow(const SceneFlow&) = delete;
  SceneFlow& operator=(const SceneFlow&) = delete;

  void setManager(SceneManager* manager) noexcept { manager_ = manager; }
  [[nodiscard]] SceneManager* manager() const noexcept { return manager_; }

  void setLoader(Loader loader) { loader_ = std::move(loader); }
  void onEnter(EnterHandler handler) { onEnter_ = std::move(handler); }
  void onExit(ExitHandler handler) { onExit_ = std::move(handler); }

  bool registerScene(const SceneDefinition& definition);
  bool unregisterScene(const std::string& name);
  [[nodiscard]] bool hasScene(const std::string& name) const;
  [[nodiscard]] const SceneDefinition* definition(const std::string& name) const;
  [[nodiscard]] std::vector<std::string> sceneNames() const;
  [[nodiscard]] std::size_t sceneCount() const noexcept { return definitions_.size(); }

  bool load(const std::string& name);
  [[nodiscard]] bool loaded(const std::string& name) const;
  bool unload(const std::string& name);
  void unloadAll();

  bool goTo(const std::string& name, const TransitionOptions& options = {});
  bool nextLevel(const TransitionOptions& options = {});
  bool previousLevel(const TransitionOptions& options = {});
  [[nodiscard]] bool changing() const noexcept { return loadState_ == SceneLoadState::Loading; }
  [[nodiscard]] SceneLoadState loadState() const noexcept { return loadState_; }
  [[nodiscard]] Scalar loadProgress() const noexcept { return loadProgress_; }
  [[nodiscard]] const std::string& pendingScene() const noexcept { return pendingScene_; }
  [[nodiscard]] const std::string& activeScene() const noexcept { return activeScene_; }

  void setLevelOrder(const std::vector<std::string>& order);
  [[nodiscard]] const std::vector<std::string>& levelOrder() const noexcept { return levelOrder_; }
  [[nodiscard]] int levelIndex(const std::string& name) const;

  void markPersistent(const std::string& id);
  void unmarkPersistent(const std::string& id);
  void storePersistent(const std::string& id, const std::string& value);
  [[nodiscard]] const std::string* persistent(const std::string& id) const;
  [[nodiscard]] std::size_t persistentCount() const noexcept { return persistent_.size(); }
  void carryOver(const std::string& id, const std::string& value);
  void clearPersistent();

  void setLoadingScreenEnabled(bool enabled) noexcept { loadingScreen_ = enabled; }
  [[nodiscard]] bool loadingScreenEnabled() const noexcept { return loadingScreen_; }
  void setLoadingMinimumTime(Scalar seconds) noexcept { minimumLoadTime_ = seconds; }

  void update(Scalar deltaTime);
  void render(DrawList& list, const Rect& viewport);
  [[nodiscard]] bool loadingVisible() const noexcept { return loadState_ == SceneLoadState::Loading && loadingScreen_; }

  void reset();

 private:
  void beginLoad(const std::string& name);
  void completeLoad();
  void drawLoading(DrawList& list, const Rect& viewport) const;

  SceneManager* manager_ = nullptr;
  Loader loader_;
  EnterHandler onEnter_;
  ExitHandler onExit_;
  std::unordered_map<std::string, SceneDefinition> definitions_;
  std::vector<std::string> order_;
  std::unordered_set<std::string> loaded_;
  std::unordered_set<std::string> persistentIds_;
  std::unordered_map<std::string, PersistentObject> persistent_;
  std::vector<std::string> levelOrder_;
  std::string activeScene_;
  std::string pendingScene_;
  TransitionOptions transition_{};
  SceneLoadState loadState_ = SceneLoadState::Idle;
  Scalar loadProgress_ = Scalar{0};
  Scalar loadTimer_ = Scalar{0};
  Scalar minimumLoadTime_ = Scalar{0.35f};
  bool loadingScreen_ = true;
  bool loaderFinished_ = false;
};

}
