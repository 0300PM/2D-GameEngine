#pragma once

#include "b2d/frontend/game_ui.hpp"
#include "b2d/frontend/ui_tree.hpp"
#include "b2d/input/input_system.hpp"
#include "b2d/math/color.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/render/renderer.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace b2d {

enum class UiAnchorPreset : std::uint8_t {
  TopLeft = 0,
  TopCenter = 1,
  TopRight = 2,
  MiddleLeft = 3,
  Center = 4,
  MiddleRight = 5,
  BottomLeft = 6,
  BottomCenter = 7,
  BottomRight = 8,
  StretchHorizontal = 9,
  StretchVertical = 10,
  Stretch = 11
};

struct UiAnchor {
  Vec2 minimum{};
  Vec2 maximum{};
  Vec2 offsetMin{};
  Vec2 offsetMax{};
  Vec2 pivot{};

  [[nodiscard]] static UiAnchor preset(UiAnchorPreset value);
  [[nodiscard]] static UiAnchor absolute(Scalar x, Scalar y, Scalar width, Scalar height);
  [[nodiscard]] Rect resolve(const Rect& parent) const;
};

struct UiScaleSettings {
  Vec2 referenceResolution{1920, 1080};
  bool matchWidth = true;
  bool matchHeight = true;
  Scalar minimumScale = Scalar{0.5f};
  Scalar maximumScale = Scalar{3};
  bool integerScale = false;

  [[nodiscard]] Scalar factor(const Vec2& resolution) const;
  [[nodiscard]] Rect virtualViewport(const Vec2& resolution) const;
};

struct UiTheme {
  std::string name;
  Color panel{0.08f, 0.11f, 0.15f, 0.92f};
  Color panelBorder{0.24f, 0.32f, 0.42f, 1.0f};
  Color button{0.16f, 0.21f, 0.28f, 1.0f};
  Color buttonHover{0.22f, 0.30f, 0.40f, 1.0f};
  Color buttonPressed{0.11f, 0.15f, 0.21f, 1.0f};
  Color buttonDisabled{0.12f, 0.13f, 0.15f, 1.0f};
  Color text{0.92f, 0.95f, 1.0f, 1.0f};
  Color textMuted{0.60f, 0.66f, 0.75f, 1.0f};
  Color accent{0.30f, 0.64f, 1.0f, 1.0f};
  Color health{0.86f, 0.25f, 0.28f, 1.0f};
  Color mana{0.28f, 0.52f, 0.94f, 1.0f};
  Color stamina{0.42f, 0.80f, 0.36f, 1.0f};
  Color overlay{0.0f, 0.0f, 0.0f, 0.55f};
  Scalar cornerRadius = Scalar{6};
  Scalar padding = Scalar{12};
  Scalar spacing = Scalar{8};
  std::string fontId = "default";
  Scalar fontSize = Scalar{18};

  [[nodiscard]] static UiTheme dark();
  [[nodiscard]] static UiTheme light();
  [[nodiscard]] static UiTheme neon();
};

enum class UiWidgetKind : std::uint8_t { Panel = 0, Label = 1, Button = 2, Image = 3, Bar = 4, Toggle = 5, Slider = 6, Custom = 7 };

enum class UiLayoutMode : std::uint8_t { Absolute = 0, Vertical = 1, Horizontal = 2, Grid = 3 };

struct UiWidgetStyle {
  Color background = Color::transparent();
  Color foreground = Color::white();
  Color border = Color::transparent();
  Scalar borderWidth = Scalar{0};
  Scalar cornerRadius = Scalar{-1};
  Scalar padding = Scalar{-1};
  Scalar fontSize = Scalar{0};
  bool drawBackground = true;
};

struct UiBarState {
  Scalar value = Scalar{1};
  Scalar maximum = Scalar{1};
  Scalar smoothing = Scalar{8};
  Scalar displayed = Scalar{1};
  Color fill = Color::rgb(0xdc4046);
  Color background = Color{0.0f, 0.0f, 0.0f, 0.55f};
  bool vertical = false;
  bool showLabel = false;
  std::string label;

  [[nodiscard]] Scalar normalized() const;
  void setValue(Scalar newValue);
  void setMaximum(Scalar newMaximum);
  void update(Scalar deltaTime);
};

struct UiWidget {
  std::string id;
  std::string parent;
  std::vector<std::string> children;
  UiWidgetKind kind = UiWidgetKind::Panel;
  UiAnchor anchor{};
  Rect rect{};
  Rect absolute{};
  UiWidgetStyle style{};
  UiLayoutMode layout = UiLayoutMode::Absolute;
  Scalar layoutSpacing = Scalar{8};
  Scalar layoutPadding = Scalar{0};
  Vec2 layoutCell{};
  std::string text;
  std::string imageId;
  std::string textureId;
  UiBarState bar{};
  bool visible = true;
  bool enabled = true;
  bool interactable = true;
  bool hovered = false;
  bool pressed = false;
  bool focused = false;
  bool toggled = false;
  Scalar opacity = Scalar{1};
  Scalar scale = Scalar{1};
  int layer = 0;
  int zIndex = 0;
  std::string tooltip;
  std::unordered_map<std::string, std::string> data;
};

class UiDocument {
 public:
  UiDocument() = default;

  void setTheme(const UiTheme& theme) { theme_ = theme; }
  [[nodiscard]] const UiTheme& theme() const noexcept { return theme_; }
  [[nodiscard]] UiTheme& theme() noexcept { return theme_; }

  void setScaleSettings(const UiScaleSettings& settings) { scale_ = settings; }
  [[nodiscard]] const UiScaleSettings& scaleSettings() const noexcept { return scale_; }
  void setResolution(const Vec2& resolution);
  [[nodiscard]] Vec2 resolution() const noexcept { return resolution_; }
  [[nodiscard]] Scalar uiScale() const noexcept { return uiScale_; }

  std::string add(const UiWidget& widget);
  std::string addPanel(const std::string& id, const std::string& parent, const UiAnchor& anchor);
  std::string addLabel(const std::string& id, const std::string& parent, const std::string& text, const UiAnchor& anchor);
  std::string addButton(const std::string& id, const std::string& parent, const std::string& text, const UiAnchor& anchor);
  std::string addImage(const std::string& id, const std::string& parent, const std::string& textureId, const UiAnchor& anchor);
  std::string addBar(const std::string& id, const std::string& parent, const UiAnchor& anchor);
  bool remove(const std::string& id);
  void clear();

  [[nodiscard]] bool has(const std::string& id) const;
  [[nodiscard]] UiWidget* widget(const std::string& id);
  [[nodiscard]] const UiWidget* widget(const std::string& id) const;
  [[nodiscard]] std::vector<std::string> ids() const;
  [[nodiscard]] std::size_t count() const noexcept { return widgets_.size(); }
  [[nodiscard]] const std::string& root() const noexcept { return root_; }
  void setRoot(const std::string& id);

  void setVisible(const std::string& id, bool visible);
  [[nodiscard]] bool visible(const std::string& id) const;
  void setEnabled(const std::string& id, bool enabled);
  [[nodiscard]] bool enabled(const std::string& id) const;
  void setText(const std::string& id, const std::string& text);
  [[nodiscard]] std::string text(const std::string& id) const;
  void setBarValue(const std::string& id, Scalar value);
  [[nodiscard]] Scalar barValue(const std::string& id) const;
  void setOpacity(const std::string& id, Scalar opacity);
  void setAnchor(const std::string& id, const UiAnchor& anchor);
  void setLayer(const std::string& id, int layer);

  void layout();
  void update(Scalar deltaTime);
  void draw(DrawList& list) const;
  [[nodiscard]] Rect absoluteRect(const std::string& id) const;
  [[nodiscard]] std::string hitTest(const Vec2& point) const;

  void onButton(std::function<void(const std::string&)> handler) { onButton_ = std::move(handler); }
  void onHover(std::function<void(const std::string&)> handler) { onHover_ = std::move(handler); }
  void onFocus(std::function<void(const std::string&)> handler) { onFocus_ = std::move(handler); }
  void onValueChange(std::function<void(const std::string&, Scalar)> handler) { onValueChange_ = std::move(handler); }

  bool handlePointer(const Vec2& position, bool down, bool pressed, bool released);
  bool handleKey(KeyCode key);
  [[nodiscard]] const std::string& hovered() const noexcept { return hovered_; }
  [[nodiscard]] const std::string& focused() const noexcept { return focused_; }
  [[nodiscard]] std::size_t drawCalls() const noexcept { return drawCalls_; }
  [[nodiscard]] std::size_t visibleCount() const;

 private:
  void layoutWidget(UiWidget& widget, const Rect& parent, bool parentVisible);
  void drawWidget(DrawList& list, const UiWidget& widget) const;
  void collectDrawOrder(const std::string& id, std::vector<const UiWidget*>& order) const;
  [[nodiscard]] Color resolveBackground(const UiWidget& widget) const;
  [[nodiscard]] Scalar resolveRadius(const UiWidget& widget) const;
  [[nodiscard]] Scalar resolvePadding(const UiWidget& widget) const;
  [[nodiscard]] Scalar resolveFontSize(const UiWidget& widget) const;

  UiTheme theme_ = UiTheme::dark();
  UiScaleSettings scale_{};
  Vec2 resolution_{1920, 1080};
  Scalar uiScale_ = Scalar{1};
  std::unordered_map<std::string, UiWidget> widgets_;
  std::vector<std::string> order_;
  bool rootEnsured_ = false;
  std::string root_ = "root";
  std::string hovered_;
  std::string pressed_;
  std::string focused_;
  std::string lastHovered_;
  std::function<void(const std::string&)> onButton_;
  std::function<void(const std::string&)> onHover_;
  std::function<void(const std::string&)> onFocus_;
  std::function<void(const std::string&, Scalar)> onValueChange_;
  mutable std::size_t drawCalls_ = 0;
};

struct HudEntry {
  std::string id;
  std::string label;
  Scalar value = Scalar{1};
  Scalar maximum = Scalar{1};
  Color color = Color::rgb(0xdc4046);
};

class Hud {
 public:
  Hud() = default;
  explicit Hud(UiDocument* document) : document_(document) {}

  void setDocument(UiDocument* document) { document_ = document; }
  [[nodiscard]] UiDocument* document() const noexcept { return document_; }

  void build(const UiTheme& theme);
  void addStat(const std::string& id, const std::string& label, const Color& color);
  void setStat(const std::string& id, Scalar value, Scalar maximum);
  [[nodiscard]] Scalar stat(const std::string& id) const;
  void setHealth(Scalar value, Scalar maximum);
  [[nodiscard]] Scalar health() const;
  void setMana(Scalar value, Scalar maximum);
  [[nodiscard]] Scalar mana() const;
  void setStamina(Scalar value, Scalar maximum);
  [[nodiscard]] Scalar stamina() const;
  void setText(const std::string& id, const std::string& text);
  void setVisible(bool visible);
  [[nodiscard]] bool visible() const;
  void update(Scalar deltaTime);
  void draw(DrawList& list) const;
  [[nodiscard]] std::size_t statCount() const noexcept { return entries_.size(); }

 private:
  UiDocument* document_ = nullptr;
  std::vector<HudEntry> entries_;
  std::string rootId_ = "hud";
};

enum class MenuAction : std::uint8_t { None = 0, Resume = 1, Restart = 2, Settings = 3, Quit = 4, Custom = 5 };

struct MenuItem {
  std::string id;
  std::string label;
  MenuAction action = MenuAction::Custom;
  bool enabled = true;
  std::string hint;
};

class GameMenu {
 public:
  GameMenu() = default;
  explicit GameMenu(UiDocument* document) : document_(document) {}

  void setDocument(UiDocument* document) { document_ = document; }
  [[nodiscard]] UiDocument* document() const noexcept { return document_; }

  void build(const std::string& title, const std::vector<MenuItem>& items, const UiTheme& theme);
  void open();
  void close();
  void toggle();
  [[nodiscard]] bool isOpen() const noexcept { return open_; }
  void select(int index);
  void selectNext();
  void selectPrevious();
  [[nodiscard]] int selection() const noexcept { return selection_; }
  [[nodiscard]] const std::vector<MenuItem>& items() const noexcept { return items_; }
  void setEnabled(const std::string& id, bool enabled);
  [[nodiscard]] MenuAction activate();
  void handleInput(const InputSystem& input);
  void draw(DrawList& list) const;
  void onAction(std::function<void(MenuAction, const std::string&)> handler) { onAction_ = std::move(handler); }
  void setConfirmKey(KeyCode key) noexcept { confirmKey_ = key; }

 private:
  void refreshSelection();

  UiDocument* document_ = nullptr;
  std::vector<MenuItem> items_;
  std::string title_;
  bool open_ = false;
  int selection_ = 0;
  KeyCode confirmKey_ = KeyCode::Enter;
  std::function<void(MenuAction, const std::string&)> onAction_;
};

class UiSystem {
 public:
  UiSystem() = default;

  void setDocument(UiDocument* document) noexcept { document_ = document; }
  [[nodiscard]] UiDocument* document() const noexcept { return document_; }
  void setHud(Hud* hud) noexcept { hud_ = hud; }
  [[nodiscard]] Hud* hud() const noexcept { return hud_; }
  void setMenu(GameMenu* menu) noexcept { menu_ = menu; }
  [[nodiscard]] GameMenu* menu() const noexcept { return menu_; }

  void setInput(const InputSystem* input) noexcept { input_ = input; }
  void setResolution(const Vec2& resolution);
  void setTheme(const UiTheme& theme);

  void update(Scalar deltaTime);
  void draw(DrawList& list) const;
  bool processInput(const Vec2& pointer, bool down, bool pressed, bool released);
  [[nodiscard]] std::size_t drawCalls() const noexcept { return document_ != nullptr ? document_->drawCalls() : 0; }
  [[nodiscard]] std::size_t widgetCount() const noexcept { return document_ != nullptr ? document_->count() : 0; }

 private:
  UiDocument* document_ = nullptr;
  Hud* hud_ = nullptr;
  GameMenu* menu_ = nullptr;
  const InputSystem* input_ = nullptr;
};

}
