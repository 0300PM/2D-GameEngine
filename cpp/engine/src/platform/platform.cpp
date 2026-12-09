#include "b2d/platform/platform.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <thread>

#if defined(_WIN32)
#include <windows.h>
#elif defined(__APPLE__)
#include <unistd.h>
#include <sys/sysctl.h>
#elif defined(__linux__) || defined(__ANDROID__)
#include <unistd.h>
#endif

namespace b2d {

namespace {

constexpr std::array<Resolution, 12> commonResolutions{{
    {640, 360, 60}, {854, 480, 60}, {960, 540, 60}, {1024, 768, 60}, {1280, 720, 60}, {1366, 768, 60},
    {1600, 900, 60}, {1920, 1080, 60}, {2560, 1440, 60}, {3440, 1440, 60}, {3840, 2160, 60}, {7680, 4320, 60},
}};

constexpr std::array<AspectRatio, 7> commonAspects{{
    {4, 3}, {3, 2}, {16, 10}, {16, 9}, {21, 9}, {9, 16}, {39, 18},
}};

[[nodiscard]] int greatestCommonDivisor(int a, int b) noexcept {
  a = a < 0 ? -a : a;
  b = b < 0 ? -b : b;
  while (b != 0) {
    const int remainder = a % b;
    a = b;
    b = remainder;
  }
  return a == 0 ? 1 : a;
}

[[nodiscard]] bool nearlyEqual(Scalar a, Scalar b, Scalar tolerance) noexcept { return std::fabs(a - b) <= tolerance; }

[[nodiscard]] Scalar clampScale(Scalar value, const ResolutionPolicy& policy) noexcept {
  const Scalar low = policy.allowDownscale ? maxOf(policy.minScale, Scalar{0.01f}) : maxOf(Scalar{1}, policy.minScale);
  const Scalar high = policy.allowUpscale ? maxOf(policy.maxScale, low) : minOf(Scalar{1}, policy.maxScale);
  const Scalar floor = minOf(low, high);
  const Scalar ceiling = maxOf(low, high);
  return minOf(maxOf(value, floor), ceiling);
}

}

bool platformSupports(PlatformTarget target, PlatformFeature feature) noexcept {
  switch (feature) {
    case PlatformFeature::Filesystem:
    case PlatformFeature::Audio:
    case PlatformFeature::Keyboard:
    case PlatformFeature::Threads:
      return true;
    case PlatformFeature::Window:
      return !platformIsWeb(target);
    case PlatformFeature::Gamepad:
      return true;
    case PlatformFeature::Touch:
      return platformIsMobile(target) || platformIsWeb(target);
    case PlatformFeature::Mouse:
      return !platformIsMobile(target);
    case PlatformFeature::DynamicLibraries:
      return platformIsDesktop(target);
    case PlatformFeature::NativeExecutable:
      return platformIsDesktop(target);
    case PlatformFeature::PackageInstall:
      return platformIsMobile(target) || target == PlatformTarget::Windows || target == PlatformTarget::Linux;
    case PlatformFeature::GpuCompute:
      return target != PlatformTarget::Ios;
    default:
      return false;
  }
}

PlatformTarget hostPlatformTarget() noexcept {
#if defined(_WIN32)
  return PlatformTarget::Windows;
#elif defined(__EMSCRIPTEN__)
  return PlatformTarget::WebAssembly;
#elif defined(__ANDROID__)
  return PlatformTarget::Android;
#elif defined(__APPLE__) && defined(TARGET_OS_IPHONE)
  return PlatformTarget::Ios;
#elif defined(__APPLE__)
  return PlatformTarget::MacOs;
#elif defined(__linux__)
  return PlatformTarget::Linux;
#else
  return PlatformTarget::Windows;
#endif
}

std::string hostPlatformDescription() {
  std::string description = platformDisplayName(hostPlatformTarget());
  description += " ";
#if defined(_WIN32)
  description += "x86_64";
#elif defined(__EMSCRIPTEN__)
  description += "wasm32";
#elif defined(__aarch64__) || defined(__arm64__)
  description += "arm64";
#else
  description += "x86_64";
#endif
  description += " / C++20";
  return description;
}

std::vector<RenderBackendKind> platformRenderBackends(PlatformTarget target) {
  switch (target) {
    case PlatformTarget::Windows: return {RenderBackendKind::Software, RenderBackendKind::OpenGl, RenderBackendKind::Vulkan};
    case PlatformTarget::Linux: return {RenderBackendKind::Software, RenderBackendKind::OpenGl, RenderBackendKind::Vulkan};
    case PlatformTarget::MacOs: return {RenderBackendKind::Software, RenderBackendKind::Metal};
    case PlatformTarget::Android: return {RenderBackendKind::Software, RenderBackendKind::OpenGl, RenderBackendKind::Vulkan};
    case PlatformTarget::Ios: return {RenderBackendKind::Software, RenderBackendKind::Metal};
    case PlatformTarget::WebAssembly: return {RenderBackendKind::Software, RenderBackendKind::WebGpu};
    default: return {RenderBackendKind::Software};
  }
}

Orientation platformDefaultOrientation(PlatformTarget target) noexcept {
  return platformIsMobile(target) ? Orientation::Landscape : Orientation::Any;
}

std::string Resolution::toString() const {
  std::string text = std::to_string(width);
  text += "x";
  text += std::to_string(height);
  if (refreshRate > 0) {
    text += "@";
    text += std::to_string(refreshRate);
  }
  return text;
}

Resolution Resolution::parse(const std::string& text) {
  Resolution result{};
  const std::size_t x = text.find('x');
  if (x == std::string::npos) return result;
  const std::size_t at = text.find('@');
  const std::string widthText = text.substr(0, x);
  const std::string heightText = at == std::string::npos ? text.substr(x + 1) : text.substr(x + 1, at - x - 1);
  const int width = std::atoi(widthText.c_str());
  const int height = std::atoi(heightText.c_str());
  if (width <= 0 || height <= 0) return result;
  result.width = width;
  result.height = height;
  if (at != std::string::npos) {
    const int refresh = std::atoi(text.substr(at + 1).c_str());
    if (refresh > 0) result.refreshRate = refresh;
  }
  return result;
}

std::vector<Resolution> Resolution::commonPresets() { return {commonResolutions.begin(), commonResolutions.end()}; }

std::vector<Resolution> Resolution::devicePresets(PlatformTarget target) {
  switch (target) {
    case PlatformTarget::Android:
      return {{720, 1280, 60}, {1080, 1920, 60}, {1080, 2400, 90}, {1440, 2560, 120}, {1440, 3120, 120}, {2560, 1600, 120}};
    case PlatformTarget::Ios:
      return {{750, 1334, 60}, {1170, 2532, 60}, {1179, 2556, 120}, {1290, 2796, 120}, {2048, 2732, 120}};
    case PlatformTarget::WebAssembly:
      return {{800, 600, 60}, {1280, 720, 60}, {1600, 900, 60}, {1920, 1080, 60}};
    default:
      return commonPresets();
  }
}

std::string AspectRatio::toString() const {
  std::string text = std::to_string(width);
  text += ":";
  text += std::to_string(height);
  return text;
}

AspectRatio AspectRatio::fromResolution(const Resolution& resolution) {
  AspectRatio ratio{};
  if (!resolution.valid()) return ratio;
  const int divisor = greatestCommonDivisor(resolution.width, resolution.height);
  ratio.width = resolution.width / divisor;
  ratio.height = resolution.height / divisor;
  return ratio;
}

AspectRatio AspectRatio::fromValue(Scalar value, int tolerance) {
  AspectRatio best{16, 9};
  Scalar bestDelta = -Scalar{1};
  for (const auto& candidate : common()) {
    const Scalar delta = std::fabs(candidate.value() - value);
    if (bestDelta < Scalar{0} || delta < bestDelta) {
      bestDelta = delta;
      best = candidate;
    }
  }
  const AspectRatio square{1, 1};
  const Scalar squareDelta = std::fabs(square.value() - value);
  if (bestDelta < Scalar{0} || squareDelta < bestDelta) {
    bestDelta = squareDelta;
    best = square;
  }
  if (tolerance > 0 && bestDelta > static_cast<Scalar>(tolerance) / Scalar{1000}) {
    const int scaled = static_cast<int>(std::lround(static_cast<double>(value) * 1000.0));
    best = AspectRatio{scaled, 1000};
    const int divisor = greatestCommonDivisor(best.width, best.height);
    best.width /= divisor;
    best.height /= divisor;
  }
  return best;
}

std::vector<AspectRatio> AspectRatio::common() {
  std::vector<AspectRatio> ratios{};
  ratios.reserve(commonAspects.size());
  for (const auto& ratio : commonAspects) {
    if (ratio.width > 0 && ratio.height > 0) ratios.push_back(ratio);
  }
  return ratios;
}

bool AspectRatio::matches(const Resolution& resolution, Scalar tolerance) const {
  if (!resolution.valid() || height <= 0) return false;
  return nearlyEqual(resolution.aspect(), value(), tolerance);
}

Resolution AspectRatio::fit(const Resolution& available) const {
  Resolution result{};
  if (!available.valid() || width <= 0 || height <= 0) return result;
  const Scalar target = value();
  const Scalar actual = available.aspect();
  if (actual > target) {
    result.height = available.height;
    result.width = maxOf(1, static_cast<int>(std::lround(static_cast<double>(available.height) * static_cast<double>(target))));
  } else {
    result.width = available.width;
    result.height = maxOf(1, static_cast<int>(std::lround(static_cast<double>(available.width) / static_cast<double>(target))));
  }
  result.refreshRate = available.refreshRate;
  return result;
}

Resolution AspectRatio::cover(const Resolution& available) const {
  Resolution result{};
  if (!available.valid() || width <= 0 || height <= 0) return result;
  const Scalar target = value();
  const Scalar actual = available.aspect();
  if (actual > target) {
    result.width = available.width;
    result.height = maxOf(1, static_cast<int>(std::lround(static_cast<double>(available.width) / static_cast<double>(target))));
  } else {
    result.height = available.height;
    result.width = maxOf(1, static_cast<int>(std::lround(static_cast<double>(available.height) * static_cast<double>(target))));
  }
  result.refreshRate = available.refreshRate;
  return result;
}

Vec2 ViewportTransform::screenToLogical(const Vec2& screen) const {
  if (scale <= Scalar{0}) return Vec2{};
  return Vec2{(screen.x - offset.x) / scale, (screen.y - offset.y) / scale};
}

Vec2 ViewportTransform::logicalToScreen(const Vec2& logical) const { return Vec2{logical.x * scale + offset.x, logical.y * scale + offset.y}; }

bool ViewportTransform::contains(const Vec2& screen) const {
  return screen.x >= rect.x && screen.y >= rect.y && screen.x < rect.right() && screen.y < rect.bottom();
}

Rect SafeAreaInsets::apply(const Rect& rect) const {
  const Scalar width = maxOf(Scalar{0}, rect.width - left - right);
  const Scalar height = maxOf(Scalar{0}, rect.height - top - bottom);
  return Rect{rect.x + left, rect.y + top, width, height};
}

void ResolutionManager::setPolicy(const ResolutionPolicy& policy) {
  policy_ = policy;
  if (!policy_.designResolution.valid()) policy_.designResolution = Resolution{1280, 720};
  if (policy_.minWidth < 1) policy_.minWidth = 1;
  if (policy_.minHeight < 1) policy_.minHeight = 1;
  if (policy_.maxWidth < policy_.minWidth) policy_.maxWidth = policy_.minWidth;
  if (policy_.maxHeight < policy_.minHeight) policy_.maxHeight = policy_.minHeight;
}

void ResolutionManager::setNativeResolution(const Resolution& resolution) { native_ = clampResolution(resolution); }

Resolution ResolutionManager::logicalResolution() const {
  const Resolution design = policy_.designResolution;
  if (policy_.scaleMode == ScaleMode::Expand) {
    const Scalar scale = scaleFactor();
    if (scale <= Scalar{0}) return design;
    return Resolution{maxOf(1, static_cast<int>(std::lround(static_cast<double>(native_.width) / static_cast<double>(scale)))),
                      maxOf(1, static_cast<int>(std::lround(static_cast<double>(native_.height) / static_cast<double>(scale)))),
                      native_.refreshRate};
  }
  if (policy_.scaleMode == ScaleMode::Fixed) return design;
  return design;
}

ViewportTransform ResolutionManager::transform() const { return transformFor(Rect{0, 0, static_cast<Scalar>(native_.width), static_cast<Scalar>(native_.height)}); }

ViewportTransform ResolutionManager::transformFor(const Rect& area) const {
  ViewportTransform result{};
  const Resolution logical = logicalResolution();
  if (area.width <= Scalar{0} || area.height <= Scalar{0} || !logical.valid()) return result;

  const Scalar logicalWidth = static_cast<Scalar>(logical.width);
  const Scalar logicalHeight = static_cast<Scalar>(logical.height);
  Scalar scale = Scalar{1};

  switch (policy_.scaleMode) {
    case ScaleMode::Fit:
    case ScaleMode::Integer: {
      scale = minOf(area.width / logicalWidth, area.height / logicalHeight);
      if (policy_.scaleMode == ScaleMode::Integer || policy_.pixelPerfect) {
        const Scalar floored = static_cast<Scalar>(std::floor(static_cast<double>(scale)));
        scale = floored >= Scalar{1} ? floored : scale;
      }
      break;
    }
    case ScaleMode::Fill: {
      scale = maxOf(area.width / logicalWidth, area.height / logicalHeight);
      break;
    }
    case ScaleMode::Fixed: {
      scale = Scalar{1};
      break;
    }
    case ScaleMode::Expand: {
      scale = clampScale(area.width / logicalWidth, policy_);
      break;
    }
    default:
      break;
  }

  if (policy_.scaleMode != ScaleMode::Fixed) scale = clampScale(scale, policy_);
  if (scale <= Scalar{0}) scale = Scalar{1};

  const Scalar viewWidth = policy_.scaleMode == ScaleMode::Fill ? area.width : logicalWidth * scale;
  const Scalar viewHeight = policy_.scaleMode == ScaleMode::Fill ? area.height : logicalHeight * scale;
  const Scalar clampedWidth = minOf(viewWidth, area.width);
  const Scalar clampedHeight = minOf(viewHeight, area.height);
  const Scalar x = area.x + (area.width - clampedWidth) * Scalar{0.5f};
  const Scalar y = area.y + (area.height - clampedHeight) * Scalar{0.5f};

  result.rect = Rect{x, y, clampedWidth, clampedHeight};
  result.scale = scale;
  result.inverseScale = scale > Scalar{0} ? Scalar{1} / scale : Scalar{1};
  result.offset = Vec2{x, y};
  result.letterboxLeft = static_cast<int>(std::lround(static_cast<double>(x - area.x)));
  result.letterboxTop = static_cast<int>(std::lround(static_cast<double>(y - area.y)));
  result.letterboxRight = static_cast<int>(std::lround(static_cast<double>(area.right() - (x + clampedWidth))));
  result.letterboxBottom = static_cast<int>(std::lround(static_cast<double>(area.bottom() - (y + clampedHeight))));
  return result;
}

void ResolutionManager::setScaleMode(ScaleMode mode) { policy_.scaleMode = mode; }

void ResolutionManager::setDesignResolution(const Resolution& resolution) {
  if (resolution.valid()) policy_.designResolution = resolution;
}

void ResolutionManager::setTargetAspect(const AspectRatio& ratio) {
  if (ratio.width > 0 && ratio.height > 0) policy_.targetAspect = ratio;
}

Scalar ResolutionManager::scaleFactor() const { return transform().scale; }

bool ResolutionManager::letterboxed() const {
  const ViewportTransform view = transform();
  return view.hasBars() || view.rect.width < static_cast<Scalar>(native_.width) || view.rect.height < static_cast<Scalar>(native_.height);
}

Rect ResolutionManager::playArea() const { return transform().rect; }

SafeAreaInsets ResolutionManager::safeArea() const { return safeArea_; }

void ResolutionManager::setSafeArea(const SafeAreaInsets& insets) {
  safeArea_ = insets;
  safeArea_.left = maxOf(Scalar{0}, insets.left);
  safeArea_.top = maxOf(Scalar{0}, insets.top);
  safeArea_.right = maxOf(Scalar{0}, insets.right);
  safeArea_.bottom = maxOf(Scalar{0}, insets.bottom);
}

Vec2 ResolutionManager::screenToLogical(const Vec2& screen) const { return transform().screenToLogical(screen); }

Vec2 ResolutionManager::logicalToScreen(const Vec2& logical) const { return transform().logicalToScreen(logical); }

Rect ResolutionManager::screenToLogical(const Rect& screen) const {
  const ViewportTransform view = transform();
  const Vec2 topLeft = view.screenToLogical(Vec2{screen.x, screen.y});
  return Rect{topLeft.x, topLeft.y, screen.width * view.inverseScale, screen.height * view.inverseScale};
}

bool ResolutionManager::isInside(const Vec2& screen) const { return transform().contains(screen); }

Orientation ResolutionManager::orientation() const {
  if (!native_.valid()) return Orientation::Landscape;
  return native_.width >= native_.height ? Orientation::Landscape : Orientation::Portrait;
}

bool ResolutionManager::isPortrait() const { return native_.valid() && native_.height > native_.width; }

std::vector<Resolution> ResolutionManager::availableResolutions(PlatformTarget target) const {
  std::vector<Resolution> list = Resolution::devicePresets(target);
  if (target == PlatformTarget::WebAssembly) {
    for (const auto& preset : Resolution::commonPresets()) list.push_back(preset);
  }
  if (!list.empty()) {
    std::sort(list.begin(), list.end(), [](const Resolution& a, const Resolution& b) { return a.pixels() < b.pixels(); });
    list.erase(std::unique(list.begin(), list.end(), [](const Resolution& a, const Resolution& b) {
                 return a.width == b.width && a.height == b.height && a.refreshRate == b.refreshRate;
               }),
               list.end());
  }
  return list;
}

Resolution ResolutionManager::closestSupported(const Resolution& wanted, PlatformTarget target) const {
  if (!wanted.valid()) return policy_.designResolution;
  const std::vector<Resolution> list = availableResolutions(target);
  if (list.empty()) return clampResolution(wanted);
  const Resolution* best = &list.front();
  std::int64_t bestDelta = -1;
  for (const auto& candidate : list) {
    const std::int64_t delta = std::llabs(static_cast<std::int64_t>(candidate.width) * candidate.height - static_cast<std::int64_t>(wanted.width) * wanted.height);
    if (bestDelta < 0 || delta < bestDelta) {
      bestDelta = delta;
      best = &candidate;
    }
  }
  Resolution result = *best;
  if (wanted.refreshRate > 0 && result.refreshRate <= 0) result.refreshRate = wanted.refreshRate;
  return clampResolution(result);
}

bool ResolutionManager::applyResolution(const Resolution& wanted, PlatformTarget target) {
  if (!wanted.valid()) return false;
  if (windowMode_ == WindowMode::Fullscreen) {
    const Resolution fullscreen = target == PlatformTarget::WebAssembly ? wanted : clampResolution(wanted);
    setNativeResolution(fullscreen);
    return true;
  }
  const Resolution supported = closestSupported(wanted, target);
  if (!supported.valid()) return false;
  setNativeResolution(supported);
  return true;
}

bool ResolutionManager::setWindowMode(WindowMode mode, PlatformTarget target) {
  windowMode_ = mode;
  if (mode == WindowMode::Fullscreen && platformIsMobile(target)) windowMode_ = WindowMode::Fullscreen;
  return true;
}

void ResolutionManager::addDisplay(const DisplayInfo& display) {
  for (auto& existing : displays_) {
    if (existing.name == display.name) {
      existing = display;
      return;
    }
  }
  displays_.push_back(display);
}

void ResolutionManager::clearDisplays() { displays_.clear(); }

const DisplayInfo* ResolutionManager::primaryDisplay() const {
  for (const auto& display : displays_) {
    if (display.primary) return &display;
  }
  return displays_.empty() ? nullptr : &displays_.front();
}

const DisplayInfo* ResolutionManager::displayFor(const Vec2& point) const {
  for (const auto& display : displays_) {
    if (point.x >= Scalar{0} && point.y >= Scalar{0} && point.x < static_cast<Scalar>(display.resolution.width) &&
        point.y < static_cast<Scalar>(display.resolution.height)) {
      return &display;
    }
  }
  return primaryDisplay();
}

bool ResolutionManager::moveToDisplay(std::size_t index) {
  if (index >= displays_.size()) return false;
  activeDisplay_ = index;
  setNativeResolution(displays_[index].resolution);
  return true;
}

SaveValue ResolutionManager::serialize() const {
  SaveValue value = SaveValue::makeObject();
  SaveValue design = SaveValue::makeObject();
  design["width"] = SaveValue::makeNumber(policy_.designResolution.width);
  design["height"] = SaveValue::makeNumber(policy_.designResolution.height);
  value["design"] = design;
  SaveValue native = SaveValue::makeObject();
  native["width"] = SaveValue::makeNumber(native_.width);
  native["height"] = SaveValue::makeNumber(native_.height);
  native["refresh"] = SaveValue::makeNumber(native_.refreshRate);
  value["native"] = native;
  value["scaleMode"] = SaveValue::makeString(scaleModeName(policy_.scaleMode));
  value["windowMode"] = SaveValue::makeString(windowModeName(windowMode_));
  value["pixelPerfect"] = SaveValue::makeBool(policy_.pixelPerfect);
  value["allowUpscale"] = SaveValue::makeBool(policy_.allowUpscale);
  value["allowDownscale"] = SaveValue::makeBool(policy_.allowDownscale);
  value["minScale"] = SaveValue::makeNumber(static_cast<double>(policy_.minScale));
  value["maxScale"] = SaveValue::makeNumber(static_cast<double>(policy_.maxScale));
  value["aspect"] = SaveValue::makeString(policy_.targetAspect.toString());
  SaveValue safe = SaveValue::makeObject();
  safe["left"] = SaveValue::makeNumber(static_cast<double>(safeArea_.left));
  safe["top"] = SaveValue::makeNumber(static_cast<double>(safeArea_.top));
  safe["right"] = SaveValue::makeNumber(static_cast<double>(safeArea_.right));
  safe["bottom"] = SaveValue::makeNumber(static_cast<double>(safeArea_.bottom));
  value["safeArea"] = safe;
  return value;
}

bool ResolutionManager::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  ResolutionPolicy policy = policy_;
  if (value.has("design")) {
    const SaveValue& design = value["design"];
    policy.designResolution.width = static_cast<int>(design["width"].asNumber(policy.designResolution.width));
    policy.designResolution.height = static_cast<int>(design["height"].asNumber(policy.designResolution.height));
  }
  if (value.has("native")) {
    const SaveValue& native = value["native"];
    Resolution resolution{};
    resolution.width = static_cast<int>(native["width"].asNumber(native_.width));
    resolution.height = static_cast<int>(native["height"].asNumber(native_.height));
    resolution.refreshRate = static_cast<int>(native["refresh"].asNumber(native_.refreshRate));
    native_ = clampResolution(resolution);
  }
  const std::string scaleMode = value["scaleMode"].asString(scaleModeName(policy.scaleMode));
  for (ScaleMode mode : {ScaleMode::Fit, ScaleMode::Fill, ScaleMode::Fixed, ScaleMode::Expand, ScaleMode::Integer}) {
    if (scaleMode == scaleModeName(mode)) policy.scaleMode = mode;
  }
  const std::string windowMode = value["windowMode"].asString(windowModeName(windowMode_));
  for (WindowMode mode : {WindowMode::Windowed, WindowMode::Fullscreen, WindowMode::Borderless}) {
    if (windowMode == windowModeName(mode)) windowMode_ = mode;
  }
  policy.pixelPerfect = value["pixelPerfect"].asBool(policy.pixelPerfect);
  policy.allowUpscale = value["allowUpscale"].asBool(policy.allowUpscale);
  policy.allowDownscale = value["allowDownscale"].asBool(policy.allowDownscale);
  policy.minScale = static_cast<Scalar>(value["minScale"].asNumber(static_cast<double>(policy.minScale)));
  policy.maxScale = static_cast<Scalar>(value["maxScale"].asNumber(static_cast<double>(policy.maxScale)));
  if (value.has("safeArea")) {
    const SaveValue& safe = value["safeArea"];
    SafeAreaInsets insets{};
    insets.left = static_cast<Scalar>(safe["left"].asNumber(0.0));
    insets.top = static_cast<Scalar>(safe["top"].asNumber(0.0));
    insets.right = static_cast<Scalar>(safe["right"].asNumber(0.0));
    insets.bottom = static_cast<Scalar>(safe["bottom"].asNumber(0.0));
    setSafeArea(insets);
  }
  setPolicy(policy);
  return true;
}

Resolution ResolutionManager::clampResolution(const Resolution& resolution) const {
  Resolution result = resolution;
  if (!result.valid()) result = policy_.designResolution;
  result.width = minOf(maxOf(result.width, policy_.minWidth), policy_.maxWidth);
  result.height = minOf(maxOf(result.height, policy_.minHeight), policy_.maxHeight);
  if (result.refreshRate <= 0) result.refreshRate = 60;
  return result;
}

bool OrientationPolicy::accepts(Orientation value) const {
  if (supported == Orientation::Any) return true;
  if (supported == value) return true;
  const bool landscapeGroup = (supported == Orientation::Landscape || supported == Orientation::LandscapeLeft || supported == Orientation::LandscapeRight);
  const bool valueLandscape = (value == Orientation::Landscape || value == Orientation::LandscapeLeft || value == Orientation::LandscapeRight);
  if (landscapeGroup && valueLandscape) return allowAutoRotate;
  const bool portraitGroup = (supported == Orientation::Portrait || supported == Orientation::PortraitUpsideDown);
  const bool valuePortrait = (value == Orientation::Portrait || value == Orientation::PortraitUpsideDown);
  return portraitGroup && valuePortrait && allowAutoRotate;
}

Orientation OrientationPolicy::resolve(Orientation requested) const {
  if (accepts(requested)) return requested;
  if (supported == Orientation::Any) return requested;
  return supported;
}

void PlatformServices::setTarget(PlatformTarget target) {
  target_ = target;
  orientation_.supported = platformDefaultOrientation(target);
  orientation_.allowAutoRotate = platformIsMobile(target);
  orientation_.lockOnStartup = platformIsMobile(target);
  frameBudget_ = platformIsMobile(target) ? Scalar{1.0f / 30.0f} : Scalar{1.0f / 60.0f};
  ResolutionPolicy policy = resolution_.policy();
  policy.allowUpscale = !platformIsMobile(target);
  policy.pixelPerfect = platformIsWeb(target);
  policy.maxWidth = platformIsMobile(target) ? 3840 : policy.maxWidth;
  resolution_.setPolicy(policy);
}

std::string PlatformServices::dataDirectory() const {
  switch (target_) {
    case PlatformTarget::Windows: return "AppData/Roaming/B2D";
    case PlatformTarget::Linux: return ".local/share/b2d";
    case PlatformTarget::MacOs: return "Library/Application Support/B2D";
    case PlatformTarget::Android: return "/data/data/b2d/files";
    case PlatformTarget::Ios: return "Documents/B2D";
    case PlatformTarget::WebAssembly: return "/idbfs/b2d";
    default: return "b2d";
  }
}

std::string PlatformServices::cacheDirectory() const {
  switch (target_) {
    case PlatformTarget::Windows: return "AppData/Local/B2D/cache";
    case PlatformTarget::Linux: return ".cache/b2d";
    case PlatformTarget::MacOs: return "Library/Caches/B2D";
    case PlatformTarget::Android: return "/data/data/b2d/cache";
    case PlatformTarget::Ios: return "Library/Caches/B2D";
    case PlatformTarget::WebAssembly: return "/idbfs/b2d-cache";
    default: return "b2d-cache";
  }
}

std::string PlatformServices::documentsDirectory() const {
  switch (target_) {
    case PlatformTarget::Windows: return "Documents";
    case PlatformTarget::Linux: return "Documents";
    case PlatformTarget::MacOs: return "Documents";
    case PlatformTarget::Android: return "/storage/emulated/0/Documents";
    case PlatformTarget::Ios: return "Documents";
    case PlatformTarget::WebAssembly: return "/downloads";
    default: return ".";
  }
}

std::string PlatformServices::executableDirectory() const {
  if (platformIsWeb(target_) || platformIsMobile(target_)) return ".";
  return ".";
}

std::string PlatformServices::joinPath(const std::string& base, const std::string& leaf) const {
  if (base.empty()) return leaf;
  if (leaf.empty()) return base;
  const char separator = platformPathSeparator(target_);
  const char last = base.back();
  if (last == '/' || last == '\\') return base + leaf;
  return base + separator + leaf;
}

std::string PlatformServices::locale() const {
#if defined(_WIN32)
  return "en-US";
#else
  return "en-US";
#endif
}

std::string PlatformServices::timeZone() const { return "UTC"; }

std::string PlatformServices::deviceName() const {
  switch (target_) {
    case PlatformTarget::Windows: return "Windows PC";
    case PlatformTarget::Linux: return "Linux Host";
    case PlatformTarget::MacOs: return "Mac";
    case PlatformTarget::Android: return "Android Device";
    case PlatformTarget::Ios: return "iPhone";
    case PlatformTarget::WebAssembly: return "Browser";
    default: return "Device";
  }
}

std::string PlatformServices::operatingSystemVersion() const {
  switch (target_) {
    case PlatformTarget::Windows: return "Windows 10+";
    case PlatformTarget::Linux: return "Linux";
    case PlatformTarget::MacOs: return "macOS 12+";
    case PlatformTarget::Android: return "Android 8+";
    case PlatformTarget::Ios: return "iOS 14+";
    case PlatformTarget::WebAssembly: return "Browser (WASM)";
    default: return "unknown";
  }
}

std::uint64_t PlatformServices::totalMemory() const {
#if defined(_WIN32)
  MEMORYSTATUSEX status{};
  status.dwLength = sizeof(status);
  if (GlobalMemoryStatusEx(&status) != 0) return static_cast<std::uint64_t>(status.ullTotalPhys);
  return 0;
#elif defined(__APPLE__)
  std::uint64_t memory = 0;
  std::size_t size = sizeof(memory);
  if (sysctlbyname("hw.memsize", &memory, &size, nullptr, 0) == 0) return memory;
  return 0;
#elif defined(_SC_PHYS_PAGES) && defined(_SC_PAGE_SIZE)
  const long pages = sysconf(_SC_PHYS_PAGES);
  const long pageSize = sysconf(_SC_PAGE_SIZE);
  if (pages > 0 && pageSize > 0) return static_cast<std::uint64_t>(pages) * static_cast<std::uint64_t>(pageSize);
  return 0;
#else
  return 0;
#endif
}

int PlatformServices::processorCount() const {
  const unsigned int count = std::thread::hardware_concurrency();
  return count == 0 ? 1 : static_cast<int>(count);
}

int PlatformServices::suggestedTargetFps() const {
  const Scalar budget = frameBudget_ > Scalar{0} ? frameBudget_ : Scalar{1.0f / 60.0f};
  const int fps = static_cast<int>(std::lround(1.0 / static_cast<double>(budget)));
  return minOf(maxOf(fps, 15), 360);
}

void PlatformServices::setBatteryLevel(Scalar level) { batteryLevel_ = minOf(maxOf(level, Scalar{0}), Scalar{1}); }

SaveValue PlatformServices::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["target"] = SaveValue::makeString(platformTargetName(target_));
  value["orientation"] = SaveValue::makeString(orientationName(orientation_.supported));
  value["autoRotate"] = SaveValue::makeBool(orientation_.allowAutoRotate);
  value["frameBudget"] = SaveValue::makeNumber(static_cast<double>(frameBudget_));
  value["battery"] = SaveValue::makeNumber(static_cast<double>(batteryLevel_));
  value["lowMemory"] = SaveValue::makeBool(lowMemory_);
  value["resolution"] = resolution_.serialize();
  return value;
}

bool PlatformServices::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  const std::string target = value["target"].asString(platformTargetName(target_));
  for (PlatformTarget candidate : {PlatformTarget::Windows, PlatformTarget::Linux, PlatformTarget::MacOs, PlatformTarget::Android, PlatformTarget::Ios,
                                   PlatformTarget::WebAssembly}) {
    if (target == platformTargetName(candidate)) target_ = candidate;
  }
  const std::string orientation = value["orientation"].asString(orientationName(orientation_.supported));
  for (Orientation candidate : {Orientation::Any, Orientation::Landscape, Orientation::Portrait, Orientation::LandscapeLeft, Orientation::LandscapeRight,
                                Orientation::PortraitUpsideDown}) {
    if (orientation == orientationName(candidate)) orientation_.supported = candidate;
  }
  orientation_.allowAutoRotate = value["autoRotate"].asBool(orientation_.allowAutoRotate);
  frameBudget_ = static_cast<Scalar>(value["frameBudget"].asNumber(static_cast<double>(frameBudget_)));
  setBatteryLevel(static_cast<Scalar>(value["battery"].asNumber(static_cast<double>(batteryLevel_))));
  lowMemory_ = value["lowMemory"].asBool(lowMemory_);
  if (value.has("resolution")) return resolution_.deserialize(value["resolution"]);
  return true;
}

Resolution DeviceProfile::physicalResolution() const {
  if (pixelDensity <= Scalar{0}) return resolution;
  return Resolution{static_cast<int>(std::lround(static_cast<double>(resolution.width) * static_cast<double>(pixelDensity))),
                    static_cast<int>(std::lround(static_cast<double>(resolution.height) * static_cast<double>(pixelDensity))), resolution.refreshRate};
}

bool DeviceProfile::matches(const Resolution& other) const { return resolution.width == other.width && resolution.height == other.height; }

std::vector<DeviceProfile> DeviceProfile::presets(PlatformTarget target) {
  std::vector<DeviceProfile> profiles{};
  switch (target) {
    case PlatformTarget::Windows:
      profiles.push_back({"windows-desktop", "Desktop 1080p", PlatformTarget::Windows, {1920, 1080, 60}, Scalar{1}, Orientation::Landscape, "high", 16384, false});
      profiles.push_back({"windows-laptop", "Laptop 1366x768", PlatformTarget::Windows, {1366, 768, 60}, Scalar{1}, Orientation::Landscape, "mid", 8192, false});
      break;
    case PlatformTarget::Linux:
      profiles.push_back({"linux-desktop", "Linux 1080p", PlatformTarget::Linux, {1920, 1080, 60}, Scalar{1}, Orientation::Landscape, "high", 16384, false});
      break;
    case PlatformTarget::MacOs:
      profiles.push_back({"macos-retina", "MacBook Retina", PlatformTarget::MacOs, {1440, 900, 60}, Scalar{2}, Orientation::Landscape, "high", 16384, false});
      break;
    case PlatformTarget::Android:
      profiles.push_back({"android-mid", "Android 1080p", PlatformTarget::Android, {1080, 1920, 60}, Scalar{1}, Orientation::Portrait, "mid", 4096, true});
      profiles.push_back({"android-high", "Android 1440p", PlatformTarget::Android, {1440, 3120, 120}, Scalar{1}, Orientation::Portrait, "high", 8192, true});
      break;
    case PlatformTarget::Ios:
      profiles.push_back({"ios-phone", "iPhone 15", PlatformTarget::Ios, {1179, 2556, 60}, Scalar{1}, Orientation::Portrait, "high", 6144, true});
      profiles.push_back({"ios-tablet", "iPad Pro", PlatformTarget::Ios, {2048, 2732, 120}, Scalar{1}, Orientation::Landscape, "high", 8192, true});
      break;
    case PlatformTarget::WebAssembly:
      profiles.push_back({"web-canvas", "Browser canvas", PlatformTarget::WebAssembly, {1280, 720, 60}, Scalar{1}, Orientation::Landscape, "mid", 2048, true});
      break;
    default:
      break;
  }
  return profiles;
}

std::vector<DeviceProfile> DeviceProfile::all() {
  std::vector<DeviceProfile> profiles{};
  for (PlatformTarget target : {PlatformTarget::Windows, PlatformTarget::Linux, PlatformTarget::MacOs, PlatformTarget::Android, PlatformTarget::Ios,
                                PlatformTarget::WebAssembly}) {
    const std::vector<DeviceProfile> presets = DeviceProfile::presets(target);
    profiles.insert(profiles.end(), presets.begin(), presets.end());
  }
  return profiles;
}

CompatibilityMatrix::CompatibilityMatrix() {
  for (const auto& profile : DeviceProfile::all()) profiles_.push_back(profile);
}

void CompatibilityMatrix::addProfile(const DeviceProfile& profile) { profiles_.push_back(profile); }

void CompatibilityMatrix::setPolicy(const ResolutionPolicy& policy) { policy_ = policy; }

bool CompatibilityMatrix::evaluate(const DeviceProfile& profile, ResolutionManager& manager) const {
  failures_.clear();
  warnings_.clear();
  const Resolution physical = profile.physicalResolution();
  if (!physical.valid()) {
    failures_.push_back(profile.id + ": invalid resolution");
    return false;
  }
  ResolutionPolicy policy = policy_;
  policy.designResolution = policy_.designResolution.valid() ? policy_.designResolution : Resolution{1280, 720};
  manager.setPolicy(policy);
  manager.setNativeResolution(physical);
  const ViewportTransform view = manager.transform();
  bool ok = true;
  if (view.scale <= Scalar{0} || !std::isfinite(static_cast<double>(view.scale))) {
    failures_.push_back(profile.id + ": non-positive scale");
    ok = false;
  }
  if (view.rect.width <= Scalar{0} || view.rect.height <= Scalar{0}) {
    failures_.push_back(profile.id + ": empty viewport");
    ok = false;
  }
  if (policy.clampToAspect && policy.scaleMode == ScaleMode::Fit && !policy.targetAspect.matches(physical, Scalar{0.02f})) {
    warnings_.push_back(profile.id + ": letterboxing for aspect " + AspectRatio::fromResolution(physical).toString());
  }
  if (platformIsMobile(profile.target) && !policy.respectSafeArea) {
    warnings_.push_back(profile.id + ": safe area disabled on mobile");
  }
  const Vec2 center = manager.logicalToScreen(Vec2{static_cast<Scalar>(policy.designResolution.width) * Scalar{0.5f},
                                                   static_cast<Scalar>(policy.designResolution.height) * Scalar{0.5f}});
  const Vec2 roundTrip = manager.screenToLogical(center);
  const Scalar expectedX = static_cast<Scalar>(policy.designResolution.width) * Scalar{0.5f};
  const Scalar expectedY = static_cast<Scalar>(policy.designResolution.height) * Scalar{0.5f};
  if (std::fabs(static_cast<double>(roundTrip.x - expectedX)) > 0.5 || std::fabs(static_cast<double>(roundTrip.y - expectedY)) > 0.5) {
    failures_.push_back(profile.id + ": screen/logical round-trip drift");
    ok = false;
  }
  return ok;
}

std::size_t CompatibilityMatrix::evaluateAll(ResolutionManager& manager) const {
  std::size_t passed = 0;
  std::vector<std::string> allFailures;
  std::vector<std::string> allWarnings;
  for (const auto& profile : profiles_) {
    if (evaluate(profile, manager)) {
      ++passed;
    } else {
      for (const auto& failure : failures_) allFailures.push_back(failure);
    }
    for (const auto& warning : warnings_) allWarnings.push_back(warning);
  }
  failures_ = std::move(allFailures);
  warnings_ = std::move(allWarnings);
  return passed;
}

SaveValue CompatibilityMatrix::report() const {
  SaveValue value = SaveValue::makeObject();
  value["profiles"] = SaveValue::makeNumber(static_cast<double>(profiles_.size()));
  SaveValue failures = SaveValue::makeArray();
  for (const auto& failure : failures_) failures.push(SaveValue::makeString(failure));
  value["failures"] = failures;
  SaveValue warnings = SaveValue::makeArray();
  for (const auto& warning : warnings_) warnings.push(SaveValue::makeString(warning));
  value["warnings"] = warnings;
  return value;
}

}
