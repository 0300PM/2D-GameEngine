#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/math/vec.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace b2d {

enum class PlatformTarget : std::uint8_t {
  Windows = 0,
  Linux = 1,
  MacOs = 2,
  Android = 3,
  Ios = 4,
  WebAssembly = 5,
  Count = 6
};

enum class WindowMode : std::uint8_t { Windowed = 0, Fullscreen = 1, Borderless = 2 };

enum class ScaleMode : std::uint8_t { Fit = 0, Fill = 1, Fixed = 2, Expand = 3, Integer = 4 };

enum class Orientation : std::uint8_t { Any = 0, Landscape = 1, Portrait = 2, LandscapeLeft = 3, LandscapeRight = 4, PortraitUpsideDown = 5 };

enum class RenderBackendKind : std::uint8_t { Software = 0, OpenGl = 1, Metal = 2, Vulkan = 3, WebGpu = 4, Count = 5 };

enum class PlatformFeature : std::uint8_t {
  Filesystem = 0,
  Window = 1,
  Audio = 2,
  Gamepad = 3,
  Touch = 4,
  Keyboard = 5,
  Mouse = 6,
  Threads = 7,
  DynamicLibraries = 8,
  NativeExecutable = 9,
  PackageInstall = 10,
  GpuCompute = 11,
  Count = 12
};

[[nodiscard]] constexpr const char* platformTargetName(PlatformTarget target) noexcept {
  switch (target) {
    case PlatformTarget::Windows: return "windows";
    case PlatformTarget::Linux: return "linux";
    case PlatformTarget::MacOs: return "macos";
    case PlatformTarget::Android: return "android";
    case PlatformTarget::Ios: return "ios";
    case PlatformTarget::WebAssembly: return "webassembly";
    default: return "unknown";
  }
}

[[nodiscard]] constexpr const char* platformDisplayName(PlatformTarget target) noexcept {
  switch (target) {
    case PlatformTarget::Windows: return "Windows";
    case PlatformTarget::Linux: return "Linux";
    case PlatformTarget::MacOs: return "macOS";
    case PlatformTarget::Android: return "Android";
    case PlatformTarget::Ios: return "iOS";
    case PlatformTarget::WebAssembly: return "WebAssembly";
    default: return "Unknown";
  }
}

[[nodiscard]] constexpr const char* windowModeName(WindowMode mode) noexcept {
  switch (mode) {
    case WindowMode::Windowed: return "windowed";
    case WindowMode::Fullscreen: return "fullscreen";
    case WindowMode::Borderless: return "borderless";
    default: return "unknown";
  }
}

[[nodiscard]] constexpr const char* scaleModeName(ScaleMode mode) noexcept {
  switch (mode) {
    case ScaleMode::Fit: return "fit";
    case ScaleMode::Fill: return "fill";
    case ScaleMode::Fixed: return "fixed";
    case ScaleMode::Expand: return "expand";
    case ScaleMode::Integer: return "integer";
    default: return "unknown";
  }
}

[[nodiscard]] constexpr const char* orientationName(Orientation value) noexcept {
  switch (value) {
    case Orientation::Any: return "any";
    case Orientation::Landscape: return "landscape";
    case Orientation::Portrait: return "portrait";
    case Orientation::LandscapeLeft: return "landscape-left";
    case Orientation::LandscapeRight: return "landscape-right";
    case Orientation::PortraitUpsideDown: return "portrait-upside-down";
    default: return "unknown";
  }
}

[[nodiscard]] constexpr const char* renderBackendName(RenderBackendKind backend) noexcept {
  switch (backend) {
    case RenderBackendKind::Software: return "software";
    case RenderBackendKind::OpenGl: return "opengl";
    case RenderBackendKind::Metal: return "metal";
    case RenderBackendKind::Vulkan: return "vulkan";
    case RenderBackendKind::WebGpu: return "webgpu";
    default: return "unknown";
  }
}

[[nodiscard]] constexpr const char* platformFeatureName(PlatformFeature feature) noexcept {
  switch (feature) {
    case PlatformFeature::Filesystem: return "filesystem";
    case PlatformFeature::Window: return "window";
    case PlatformFeature::Audio: return "audio";
    case PlatformFeature::Gamepad: return "gamepad";
    case PlatformFeature::Touch: return "touch";
    case PlatformFeature::Keyboard: return "keyboard";
    case PlatformFeature::Mouse: return "mouse";
    case PlatformFeature::Threads: return "threads";
    case PlatformFeature::DynamicLibraries: return "dynamic-libraries";
    case PlatformFeature::NativeExecutable: return "native-executable";
    case PlatformFeature::PackageInstall: return "package-install";
    case PlatformFeature::GpuCompute: return "gpu-compute";
    default: return "unknown";
  }
}

[[nodiscard]] constexpr bool platformIsMobile(PlatformTarget target) noexcept {
  return target == PlatformTarget::Android || target == PlatformTarget::Ios;
}

[[nodiscard]] constexpr bool platformIsDesktop(PlatformTarget target) noexcept {
  return target == PlatformTarget::Windows || target == PlatformTarget::Linux || target == PlatformTarget::MacOs;
}

[[nodiscard]] constexpr bool platformIsWeb(PlatformTarget target) noexcept { return target == PlatformTarget::WebAssembly; }

[[nodiscard]] constexpr char platformPathSeparator(PlatformTarget target) noexcept {
  return target == PlatformTarget::Windows ? '\\' : '/';
}

[[nodiscard]] constexpr const char* platformExecutableSuffix(PlatformTarget target) noexcept {
  return target == PlatformTarget::Windows ? ".exe" : "";
}

[[nodiscard]] constexpr const char* platformPackageExtension(PlatformTarget target) noexcept {
  switch (target) {
    case PlatformTarget::Windows: return ".zip";
    case PlatformTarget::Linux: return ".tar.gz";
    case PlatformTarget::MacOs: return ".app";
    case PlatformTarget::Android: return ".apk";
    case PlatformTarget::Ios: return ".ipa";
    case PlatformTarget::WebAssembly: return ".html";
    default: return "";
  }
}

[[nodiscard]] bool platformSupports(PlatformTarget target, PlatformFeature feature) noexcept;
[[nodiscard]] PlatformTarget hostPlatformTarget() noexcept;
[[nodiscard]] std::string hostPlatformDescription();
[[nodiscard]] std::vector<RenderBackendKind> platformRenderBackends(PlatformTarget target);
[[nodiscard]] Orientation platformDefaultOrientation(PlatformTarget target) noexcept;

struct Resolution {
  int width = 1280;
  int height = 720;
  int refreshRate = 60;

  [[nodiscard]] constexpr bool valid() const noexcept { return width > 0 && height > 0; }
  [[nodiscard]] constexpr int pixels() const noexcept { return valid() ? width * height : 0; }
  [[nodiscard]] Scalar aspect() const noexcept { return height > 0 ? static_cast<Scalar>(width) / static_cast<Scalar>(height) : Scalar{0}; }
  [[nodiscard]] std::string toString() const;

  [[nodiscard]] static Resolution parse(const std::string& text);
  [[nodiscard]] static std::vector<Resolution> commonPresets();
  [[nodiscard]] static std::vector<Resolution> devicePresets(PlatformTarget target);
};

struct AspectRatio {
  int width = 16;
  int height = 9;

  [[nodiscard]] constexpr Scalar value() const noexcept { return height > 0 ? static_cast<Scalar>(width) / static_cast<Scalar>(height) : Scalar{0}; }
  [[nodiscard]] std::string toString() const;
  [[nodiscard]] static AspectRatio fromResolution(const Resolution& resolution);
  [[nodiscard]] static AspectRatio fromValue(Scalar value, int tolerance = 1000);
  [[nodiscard]] static std::vector<AspectRatio> common();
  [[nodiscard]] bool matches(const Resolution& resolution, Scalar tolerance = Scalar{0.01f}) const;
  [[nodiscard]] Resolution fit(const Resolution& available) const;
  [[nodiscard]] Resolution cover(const Resolution& available) const;
};

struct DisplayInfo {
  std::string name;
  Resolution resolution{};
  Resolution workArea{};
  Scalar scaleFactor = Scalar{1};
  int refreshRate = 60;
  bool primary = false;
  bool hdr = false;
  Orientation orientation = Orientation::Landscape;
};

struct ViewportTransform {
  Rect rect{};
  Scalar scale = Scalar{1};
  Scalar inverseScale = Scalar{1};
  Vec2 offset{};
  int letterboxLeft = 0;
  int letterboxRight = 0;
  int letterboxTop = 0;
  int letterboxBottom = 0;

  [[nodiscard]] Vec2 screenToLogical(const Vec2& screen) const;
  [[nodiscard]] Vec2 logicalToScreen(const Vec2& logical) const;
  [[nodiscard]] bool contains(const Vec2& screen) const;
  [[nodiscard]] int barPixels() const noexcept { return letterboxLeft + letterboxRight + letterboxTop + letterboxBottom; }
  [[nodiscard]] bool hasBars() const noexcept { return barPixels() > 0; }
};

struct SafeAreaInsets {
  Scalar left = Scalar{0};
  Scalar top = Scalar{0};
  Scalar right = Scalar{0};
  Scalar bottom = Scalar{0};

  [[nodiscard]] Rect apply(const Rect& rect) const;
};

struct ResolutionPolicy {
  Resolution designResolution{1280, 720};
  ScaleMode scaleMode = ScaleMode::Fit;
  AspectRatio targetAspect{16, 9};
  bool allowUpscale = true;
  bool allowDownscale = true;
  Scalar minScale = Scalar{0.25f};
  Scalar maxScale = Scalar{4};
  bool pixelPerfect = false;
  bool clampToAspect = true;
  bool respectSafeArea = false;
  int minWidth = 320;
  int minHeight = 240;
  int maxWidth = 7680;
  int maxHeight = 4320;
};

class ResolutionManager {
 public:
  ResolutionManager() = default;

  void setPolicy(const ResolutionPolicy& policy);
  [[nodiscard]] const ResolutionPolicy& policy() const noexcept { return policy_; }

  void setNativeResolution(const Resolution& resolution);
  [[nodiscard]] const Resolution& nativeResolution() const noexcept { return native_; }
  [[nodiscard]] Resolution logicalResolution() const;
  [[nodiscard]] ViewportTransform transform() const;
  [[nodiscard]] ViewportTransform transformFor(const Rect& area) const;

  void setScaleMode(ScaleMode mode);
  [[nodiscard]] ScaleMode scaleMode() const noexcept { return policy_.scaleMode; }
  void setDesignResolution(const Resolution& resolution);
  [[nodiscard]] Resolution designResolution() const noexcept { return policy_.designResolution; }
  void setTargetAspect(const AspectRatio& ratio);
  [[nodiscard]] AspectRatio targetAspect() const noexcept { return policy_.targetAspect; }

  [[nodiscard]] Scalar scaleFactor() const;
  [[nodiscard]] bool letterboxed() const;
  [[nodiscard]] Rect playArea() const;
  [[nodiscard]] SafeAreaInsets safeArea() const;
  void setSafeArea(const SafeAreaInsets& insets);

  [[nodiscard]] Vec2 screenToLogical(const Vec2& screen) const;
  [[nodiscard]] Vec2 logicalToScreen(const Vec2& logical) const;
  [[nodiscard]] Rect screenToLogical(const Rect& screen) const;
  [[nodiscard]] bool isInside(const Vec2& screen) const;
  [[nodiscard]] Orientation orientation() const;
  [[nodiscard]] bool isPortrait() const;

  [[nodiscard]] std::vector<Resolution> availableResolutions(PlatformTarget target) const;
  [[nodiscard]] Resolution closestSupported(const Resolution& wanted, PlatformTarget target) const;
  [[nodiscard]] bool applyResolution(const Resolution& wanted, PlatformTarget target);
  [[nodiscard]] bool setWindowMode(WindowMode mode, PlatformTarget target);
  [[nodiscard]] WindowMode windowMode() const noexcept { return windowMode_; }

  void addDisplay(const DisplayInfo& display);
  void clearDisplays();
  [[nodiscard]] const std::vector<DisplayInfo>& displays() const noexcept { return displays_; }
  [[nodiscard]] const DisplayInfo* primaryDisplay() const;
  [[nodiscard]] const DisplayInfo* displayFor(const Vec2& point) const;
  [[nodiscard]] bool moveToDisplay(std::size_t index);
  [[nodiscard]] std::size_t activeDisplay() const noexcept { return activeDisplay_; }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  [[nodiscard]] Resolution clampResolution(const Resolution& resolution) const;

  ResolutionPolicy policy_{};
  Resolution native_{1280, 720, 60};
  SafeAreaInsets safeArea_{};
  WindowMode windowMode_ = WindowMode::Windowed;
  std::vector<DisplayInfo> displays_;
  std::size_t activeDisplay_ = 0;
};

struct OrientationPolicy {
  Orientation supported = Orientation::Any;
  bool allowAutoRotate = true;
  bool lockOnStartup = false;

  [[nodiscard]] bool accepts(Orientation value) const;
  [[nodiscard]] Orientation resolve(Orientation requested) const;
};

class PlatformServices {
 public:
  PlatformServices() = default;
  explicit PlatformServices(PlatformTarget target) : target_(target) {}

  void setTarget(PlatformTarget target);
  [[nodiscard]] PlatformTarget target() const noexcept { return target_; }
  [[nodiscard]] bool supports(PlatformFeature feature) const noexcept { return platformSupports(target_, feature); }

  void setOrientationPolicy(const OrientationPolicy& policy) { orientation_ = policy; }
  [[nodiscard]] const OrientationPolicy& orientationPolicy() const noexcept { return orientation_; }
  [[nodiscard]] Orientation resolveOrientation(Orientation requested) const { return orientation_.resolve(requested); }

  [[nodiscard]] ResolutionManager& resolution() noexcept { return resolution_; }
  [[nodiscard]] const ResolutionManager& resolution() const noexcept { return resolution_; }

  [[nodiscard]] std::string dataDirectory() const;
  [[nodiscard]] std::string cacheDirectory() const;
  [[nodiscard]] std::string documentsDirectory() const;
  [[nodiscard]] std::string executableDirectory() const;
  [[nodiscard]] std::string joinPath(const std::string& base, const std::string& leaf) const;

  [[nodiscard]] std::string locale() const;
  [[nodiscard]] std::string timeZone() const;
  [[nodiscard]] std::string deviceName() const;
  [[nodiscard]] std::string operatingSystemVersion() const;
  [[nodiscard]] std::uint64_t totalMemory() const;
  [[nodiscard]] int processorCount() const;

  void setFrameBudget(Scalar seconds) { frameBudget_ = seconds > Scalar{0} ? seconds : frameBudget_; }
  [[nodiscard]] Scalar frameBudget() const noexcept { return frameBudget_; }
  [[nodiscard]] int suggestedTargetFps() const;

  void setLowMemory(bool low) noexcept { lowMemory_ = low; }
  [[nodiscard]] bool lowMemory() const noexcept { return lowMemory_; }
  void setBatteryLevel(Scalar level);
  [[nodiscard]] Scalar batteryLevel() const noexcept { return batteryLevel_; }
  [[nodiscard]] bool onBattery() const noexcept { return batteryLevel_ < Scalar{1}; }

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);

 private:
  PlatformTarget target_ = PlatformTarget::Windows;
  OrientationPolicy orientation_{};
  ResolutionManager resolution_{};
  Scalar frameBudget_ = Scalar{1.0f / 60.0f};
  Scalar batteryLevel_ = Scalar{1};
  bool lowMemory_ = false;
};

struct DeviceProfile {
  std::string id;
  std::string label;
  PlatformTarget target = PlatformTarget::Windows;
  Resolution resolution{};
  Scalar pixelDensity = Scalar{1};
  Orientation orientation = Orientation::Landscape;
  std::string gpuTier = "mid";
  int memoryMegabytes = 2048;
  bool touch = false;

  [[nodiscard]] Resolution physicalResolution() const;
  [[nodiscard]] bool matches(const Resolution& other) const;
  [[nodiscard]] static std::vector<DeviceProfile> presets(PlatformTarget target);
  [[nodiscard]] static std::vector<DeviceProfile> all();
};

class CompatibilityMatrix {
 public:
  CompatibilityMatrix();

  void addProfile(const DeviceProfile& profile);
  [[nodiscard]] const std::vector<DeviceProfile>& profiles() const noexcept { return profiles_; }
  [[nodiscard]] std::size_t size() const noexcept { return profiles_.size(); }

  void setPolicy(const ResolutionPolicy& policy);
  [[nodiscard]] const ResolutionPolicy& policy() const noexcept { return policy_; }

  [[nodiscard]] bool evaluate(const DeviceProfile& profile, ResolutionManager& manager) const;
  [[nodiscard]] std::size_t evaluateAll(ResolutionManager& manager) const;
  [[nodiscard]] std::vector<std::string> failures() const { return failures_; }
  [[nodiscard]] std::vector<std::string> warnings() const { return warnings_; }
  [[nodiscard]] SaveValue report() const;

 private:
  std::vector<DeviceProfile> profiles_;
  ResolutionPolicy policy_{};
  mutable std::vector<std::string> failures_;
  mutable std::vector<std::string> warnings_;
};

}
