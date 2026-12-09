#pragma once

#include "b2d/core/save_system.hpp"
#include "b2d/math/vec.hpp"
#include "b2d/platform/platform.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace b2d {

enum class ExportTarget : std::uint8_t { WindowsExe = 0, AndroidApk = 1, LinuxBinary = 2, MacOsBundle = 3, IosPackage = 4, WebAssembly = 5, Count = 6 };

enum class ExportStage : std::uint8_t { Pending = 0, Validating = 1, Compiling = 2, Packaging = 3, Signing = 4, Finished = 5, Failed = 6, Cancelled = 7 };

[[nodiscard]] constexpr const char* exportTargetName(ExportTarget target) noexcept {
  switch (target) {
    case ExportTarget::WindowsExe: return "windows-exe";
    case ExportTarget::AndroidApk: return "android-apk";
    case ExportTarget::LinuxBinary: return "linux-binary";
    case ExportTarget::MacOsBundle: return "macos-bundle";
    case ExportTarget::IosPackage: return "ios-package";
    case ExportTarget::WebAssembly: return "webassembly";
    default: return "unknown";
  }
}

[[nodiscard]] constexpr const char* exportStageName(ExportStage stage) noexcept {
  switch (stage) {
    case ExportStage::Pending: return "pending";
    case ExportStage::Validating: return "validating";
    case ExportStage::Compiling: return "compiling";
    case ExportStage::Packaging: return "packaging";
    case ExportStage::Signing: return "signing";
    case ExportStage::Finished: return "finished";
    case ExportStage::Failed: return "failed";
    case ExportStage::Cancelled: return "cancelled";
    default: return "unknown";
  }
}

[[nodiscard]] PlatformTarget platformOf(ExportTarget target) noexcept;
[[nodiscard]] std::string defaultOutputName(ExportTarget target, const std::string& title);

struct ExportMetadata {
  std::string title = "Untitled Game";
  std::string packageName = "com.example.game";
  std::string version = "1.0.0";
  std::string company = "Example Studio";
  std::string description;
  std::string iconPath;
  std::string license = "Proprietary";
  std::string buildNumber = "1";
  int minSdk = 26;
  int targetSdk = 34;
  std::string keystorePath;
  std::string keystoreAlias;
  std::string signingKeyId;
  bool obfuscate = false;
  bool stripSymbols = true;
  bool bundleAssets = true;
  bool debugSymbols = false;
};

struct ExportArtifact {
  std::string path;
  std::string label;
  std::string kind;
  std::size_t bytes = 0;
  bool required = true;

  [[nodiscard]] std::string fileName() const;
};

struct ExportOptions {
  ExportTarget target = ExportTarget::WindowsExe;
  ExportMetadata metadata{};
  std::string sourceDirectory = ".";
  std::string outputDirectory = "export";
  Resolution resolution{1280, 720, 60};
  ScaleMode scaleMode = ScaleMode::Fit;
  Orientation orientation = Orientation::Landscape;
  std::string renderBackend = "software";
  bool fullscreen = false;
  bool embedAssets = true;
  bool includeEditor = false;
  bool compress = true;
  int compressionLevel = 6;
};

struct ExportCheck {
  std::string id;
  std::string message;
  bool critical = true;
  bool passed = false;

  [[nodiscard]] std::string toString() const { return (passed ? "[ok] " : (critical ? "[error] " : "[warn] ")) + id + ": " + message; }
};

struct ExportReport {
  ExportTarget target = ExportTarget::WindowsExe;
  ExportStage stage = ExportStage::Pending;
  bool success = false;
  std::string message;
  std::string outputPath;
  std::vector<ExportCheck> checks;
  std::vector<ExportArtifact> artifacts;
  std::vector<std::string> steps;
  std::size_t totalBytes = 0;

  [[nodiscard]] std::size_t passedChecks() const;
  [[nodiscard]] std::size_t failedChecks() const;
  [[nodiscard]] std::vector<std::string> errors() const;
  [[nodiscard]] std::vector<std::string> warnings() const;
  [[nodiscard]] std::string summary() const;
  [[nodiscard]] SaveValue serialize() const;
};

class ExportValidator {
 public:
  [[nodiscard]] std::vector<ExportCheck> validate(const ExportOptions& options) const;
};

class PlatformExportManifest {
 public:
  [[nodiscard]] static std::string build(const ExportOptions& options);
  [[nodiscard]] static std::string buildWindows(const ExportOptions& options);
  [[nodiscard]] static std::string buildAndroid(const ExportOptions& options);
  [[nodiscard]] static std::string buildLinux(const ExportOptions& options);
  [[nodiscard]] static std::string buildMacOs(const ExportOptions& options);
  [[nodiscard]] static std::string buildIos(const ExportOptions& options);
  [[nodiscard]] static std::string buildWeb(const ExportOptions& options);
  [[nodiscard]] static std::vector<ExportArtifact> artifacts(const ExportOptions& options);
  [[nodiscard]] static std::string androidGradle(const ExportOptions& options);
  [[nodiscard]] static std::string androidManifest(const ExportOptions& options);
  [[nodiscard]] static std::string webShell(const ExportOptions& options);
  [[nodiscard]] static std::string windowsResourceScript(const ExportOptions& options);
  [[nodiscard]] static std::string macOsInfoPlist(const ExportOptions& options);
  [[nodiscard]] static std::string cmakeToolchain(ExportTarget target);
};

class ExportPipeline {
 public:
  using ProgressHandler = std::function<void(const ExportReport&)>;

  ExportPipeline() = default;

  void setProgressHandler(ProgressHandler handler) { onProgress_ = std::move(handler); }
  void setFileWriter(std::function<bool(const std::filesystem::path&, const std::string&)> writer) { writer_ = std::move(writer); }
  void setDryRun(bool dryRun) noexcept { dryRun_ = dryRun; }
  [[nodiscard]] bool dryRun() const noexcept { return dryRun_; }

  void setValidator(ExportValidator validator) { validator_ = std::move(validator); }
  [[nodiscard]] const ExportValidator& validator() const noexcept { return validator_; }

  [[nodiscard]] ExportReport run(const ExportOptions& options);
  [[nodiscard]] ExportReport dryRunReport(const ExportOptions& options) const;
  [[nodiscard]] const ExportReport& lastReport() const noexcept { return last_; }
  [[nodiscard]] const std::vector<ExportReport>& history() const noexcept { return history_; }
  void clearHistory() { history_.clear(); }

  void cancel() noexcept { cancelled_ = true; }
  [[nodiscard]] bool cancelled() const noexcept { return cancelled_; }

 private:
  void emit();
  [[nodiscard]] bool writeFile(const std::filesystem::path& path, const std::string& content);
  [[nodiscard]] bool writeManifest(const ExportOptions& options, const std::filesystem::path& directory);

  ExportValidator validator_{};
  ExportReport last_{};
  std::vector<ExportReport> history_;
  ProgressHandler onProgress_;
  std::function<bool(const std::filesystem::path&, const std::string&)> writer_;
  bool dryRun_ = false;
  bool cancelled_ = false;
};

}
