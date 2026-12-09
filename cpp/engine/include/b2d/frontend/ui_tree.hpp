#pragma once

#include "b2d/frontend/document.hpp"
#include "b2d/frontend/layout.hpp"
#include "b2d/frontend/ui_renderer.hpp"
#include "b2d/input/input.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class UiEventType : std::uint8_t { Click = 0, PointerEnter = 1, PointerLeave = 2, PointerDown = 3, PointerUp = 4, Change = 5, Submit = 6 };

struct UiEvent {
  UiEventType type = UiEventType::Click;
  LayoutNode* target = nullptr;
  Vec2 position{};
  std::string value;
};

class FrontendRuntime {
 public:
  FrontendRuntime() = default;
  FrontendRuntime(const FrontendRuntime&) = delete;
  FrontendRuntime& operator=(const FrontendRuntime&) = delete;

  [[nodiscard]] bool load(const std::string& markup);
  [[nodiscard]] bool loadFile(const std::string& path);
  void clear();
  void reset();

  void setViewport(const Vec2& viewport);
  [[nodiscard]] Vec2 viewport() const noexcept { return viewport_; }
  void setScale(Scalar scale) noexcept { scale_ = scale; }
  [[nodiscard]] Scalar scale() const noexcept { return scale_; }
  void setOrigin(const Vec2& origin) noexcept { origin_ = origin; }
  [[nodiscard]] const Vec2& origin() const noexcept { return origin_; }

  void rebuild();
  void update(const InputManager& input, Scalar deltaTime);
  void render(DrawList& list);

  [[nodiscard]] GameDocument& document() noexcept { return document_; }
  [[nodiscard]] const GameDocument& document() const noexcept { return document_; }
  [[nodiscard]] LayoutEngine& layout() noexcept { return layout_; }
  [[nodiscard]] const LayoutEngine& layout() const noexcept { return layout_; }
  [[nodiscard]] UiRenderer& renderer() noexcept { return renderer_; }
  [[nodiscard]] UiRenderOptions& options() noexcept { return renderer_.options(); }

  [[nodiscard]] LayoutNode* hovered() const noexcept { return hovered_; }
  [[nodiscard]] LayoutNode* focused() const noexcept { return focused_; }
  [[nodiscard]] LayoutNode* pressed() const noexcept { return pressed_; }
  [[nodiscard]] bool visible() const noexcept { return visible_; }
  void setVisible(bool visible) noexcept { visible_ = visible; }

  void on(const std::string& selector, UiEventType type, std::function<void(const UiEvent&)> handler);
  void onAny(UiEventType type, std::function<void(const UiEvent&)> handler);
  void setClass(LayoutNode* node, const std::string& name, bool enabled);
  void toggleClass(LayoutNode* node, const std::string& name);
  [[nodiscard]] bool hasClass(const LayoutNode* node, const std::string& name) const;

  [[nodiscard]] LayoutNode* find(const std::string& selector) const;
  [[nodiscard]] std::vector<LayoutNode*> findAll(const std::string& selector) const;
  [[nodiscard]] LayoutNode* hitTest(const Vec2& point) const;
  [[nodiscard]] std::string textOf(const LayoutNode* node) const;
  void setText(const std::string& selector, const std::string& text);
  void setAttribute(const std::string& selector, const std::string& name, const std::string& value);

  void addClickListener(const std::string& selector, std::function<void()> handler);
  void addHoverHandler(const std::string& selector, std::function<void(bool)> handler);

  [[nodiscard]] const DocumentDiagnostics& diagnostics() const noexcept { return document_.diagnostics(); }
  [[nodiscard]] std::size_t nodeCount() const noexcept { return layout_.flat().size(); }
  [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }
  [[nodiscard]] std::uint64_t structureRevision() const noexcept { return structureRevision_; }
  void captureBase();
  [[nodiscard]] const std::unordered_map<Node*, std::vector<std::string>>& baseClasses() const noexcept { return base_; }

  void setDebug(bool enabled) noexcept;
  [[nodiscard]] bool debug() const noexcept { return debug_; }

 private:
  [[nodiscard]] Vec2 toLocal(const Vec2& screen) const;
  void collectClasses(const Node* node);
  void dispatch(LayoutNode* node, UiEventType type, const Vec2& position);
  void handleInput(const InputManager& input);
  [[nodiscard]] LayoutNode* eventTarget(LayoutNode* node) const;

  struct Listener {
    std::string selector;
    UiEventType type = UiEventType::Click;
    std::function<void(const UiEvent&)> handler;
  };

  GameDocument document_;
  LayoutEngine layout_;
  UiRenderer renderer_;
  std::vector<Listener> listeners_;
  std::vector<std::function<void(const UiEvent&)>> anyListeners_[7];
  LayoutNode* hovered_ = nullptr;
  LayoutNode* focused_ = nullptr;
  LayoutNode* pressed_ = nullptr;
  Vec2 viewport_{1280, 720};
  Vec2 origin_{};
  Vec2 pointer_{};
  Scalar scale_ = Scalar{1};
  Scalar elapsed_ = Scalar{0};
  std::uint64_t revision_ = 0;
  std::uint64_t structureRevision_ = 0;
  std::unordered_map<Node*, std::vector<std::string>> base_;
  bool visible_ = true;
  bool debug_ = false;
};

}
