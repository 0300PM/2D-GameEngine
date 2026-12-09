#include "b2d/platform/export.hpp"

#include "b2d/core/serialization.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <system_error>

namespace b2d {

namespace {

[[nodiscard]] bool isIdentifierChar(char value) noexcept {
  const unsigned char character = static_cast<unsigned char>(value);
  return std::isalnum(character) != 0 || value == '.' || value == '_' || value == '-';
}

[[nodiscard]] bool validPackageName(const std::string& value) {
  if (value.size() < 3) return false;
  const std::size_t firstDot = value.find('.');
  if (firstDot == std::string::npos || firstDot == 0 || firstDot + 1 >= value.size()) return false;
  if (value.front() == '.' || value.back() == '.') return false;
  std::size_t segments = 0;
  std::size_t start = 0;
  while (start <= value.size()) {
    const std::size_t dot = value.find('.', start);
    const std::string segment = value.substr(start, dot == std::string::npos ? std::string::npos : dot - start);
    if (segment.empty()) return false;
    if (!std::isalpha(static_cast<unsigned char>(segment.front()))) return false;
    for (char character : segment) {
      if (!isIdentifierChar(character)) return false;
    }
    ++segments;
    if (dot == std::string::npos) break;
    start = dot + 1;
  }
  return segments >= 2;
}

[[nodiscard]] bool validSemanticVersion(const std::string& value) {
  if (value.empty()) return false;
  int dots = 0;
  bool digit = false;
  for (char character : value) {
    if (character == '.') {
      if (!digit) return false;
      ++dots;
      digit = false;
    } else if (std::isdigit(static_cast<unsigned char>(character)) != 0) {
      digit = true;
    } else if (character == '-' || character == '+') {
      if (!digit) return false;
      return true;
    } else {
      return false;
    }
  }
  return digit && dots == 2;
}

[[nodiscard]] std::string quote(const std::string& value) {
  std::string out = "\"";
  for (char character : value) {
    if (character == '"' || character == '\\') out += '\\';
    out += character;
  }
  out += "\"";
  return out;
}

[[nodiscard]] std::string sanitizeFileName(const std::string& value) {
  std::string out;
  out.reserve(value.size());
  for (char character : value) {
    const unsigned char code = static_cast<unsigned char>(character);
    if (std::isalnum(code) != 0) {
      out += character;
    } else if (character == '-' || character == '_' || character == '.') {
      out += character;
    } else if (character == ' ' || character == '/' || character == '\\') {
      out += '-';
    }
  }
  if (out.empty()) out = "game";
  return out;
}

[[nodiscard]] std::string aspectText(const ExportOptions& options) { return AspectRatio::fromResolution(options.resolution).toString(); }

}

PlatformTarget platformOf(ExportTarget target) noexcept {
  switch (target) {
    case ExportTarget::WindowsExe: return PlatformTarget::Windows;
    case ExportTarget::AndroidApk: return PlatformTarget::Android;
    case ExportTarget::LinuxBinary: return PlatformTarget::Linux;
    case ExportTarget::MacOsBundle: return PlatformTarget::MacOs;
    case ExportTarget::IosPackage: return PlatformTarget::Ios;
    case ExportTarget::WebAssembly: return PlatformTarget::WebAssembly;
    default: return PlatformTarget::Windows;
  }
}

std::string defaultOutputName(ExportTarget target, const std::string& title) {
  std::string name = sanitizeFileName(title);
  switch (target) {
    case ExportTarget::WindowsExe: return name + ".exe";
    case ExportTarget::AndroidApk: return name + ".apk";
    case ExportTarget::LinuxBinary: return name;
    case ExportTarget::MacOsBundle: return name + ".app";
    case ExportTarget::IosPackage: return name + ".ipa";
    case ExportTarget::WebAssembly: return name + ".html";
    default: return name;
  }
}

std::string ExportArtifact::fileName() const {
  const std::size_t slash = path.find_last_of("/\\");
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::size_t ExportReport::passedChecks() const {
  return static_cast<std::size_t>(std::count_if(checks.begin(), checks.end(), [](const ExportCheck& check) { return check.passed; }));
}

std::size_t ExportReport::failedChecks() const {
  return static_cast<std::size_t>(std::count_if(checks.begin(), checks.end(), [](const ExportCheck& check) { return !check.passed && check.critical; }));
}

std::vector<std::string> ExportReport::errors() const {
  std::vector<std::string> list;
  for (const auto& check : checks) {
    if (!check.passed && check.critical) list.push_back(check.id + ": " + check.message);
  }
  return list;
}

std::vector<std::string> ExportReport::warnings() const {
  std::vector<std::string> list;
  for (const auto& check : checks) {
    if (!check.passed && !check.critical) list.push_back(check.id + ": " + check.message);
  }
  return list;
}

std::string ExportReport::summary() const {
  std::string text = exportTargetName(target);
  text += " ";
  text += exportStageName(stage);
  text += success ? " ok" : " failed";
  text += " (checks ";
  text += std::to_string(passedChecks());
  text += "/";
  text += std::to_string(checks.size());
  text += ", artifacts ";
  text += std::to_string(artifacts.size());
  text += ", bytes ";
  text += std::to_string(totalBytes);
  text += ")";
  return text;
}

SaveValue ExportReport::serialize() const {
  SaveValue value = SaveValue::makeObject();
  value["target"] = SaveValue::makeString(exportTargetName(target));
  value["stage"] = SaveValue::makeString(exportStageName(stage));
  value["success"] = SaveValue::makeBool(success);
  value["message"] = SaveValue::makeString(message);
  value["output"] = SaveValue::makeString(outputPath);
  value["bytes"] = SaveValue::makeNumber(static_cast<double>(totalBytes));
  SaveValue checkList = SaveValue::makeArray();
  for (const auto& check : checks) {
    SaveValue entry = SaveValue::makeObject();
    entry["id"] = SaveValue::makeString(check.id);
    entry["message"] = SaveValue::makeString(check.message);
    entry["critical"] = SaveValue::makeBool(check.critical);
    entry["passed"] = SaveValue::makeBool(check.passed);
    checkList.push(entry);
  }
  value["checks"] = checkList;
  SaveValue artifactList = SaveValue::makeArray();
  for (const auto& artifact : artifacts) {
    SaveValue entry = SaveValue::makeObject();
    entry["path"] = SaveValue::makeString(artifact.path);
    entry["label"] = SaveValue::makeString(artifact.label);
    entry["kind"] = SaveValue::makeString(artifact.kind);
    entry["bytes"] = SaveValue::makeNumber(static_cast<double>(artifact.bytes));
    entry["required"] = SaveValue::makeBool(artifact.required);
    artifactList.push(entry);
  }
  value["artifacts"] = artifactList;
  SaveValue stepList = SaveValue::makeArray();
  for (const auto& step : steps) stepList.push(SaveValue::makeString(step));
  value["steps"] = stepList;
  return value;
}

std::vector<ExportCheck> ExportValidator::validate(const ExportOptions& options) const {
  std::vector<ExportCheck> checks;
  const PlatformTarget platform = platformOf(options.target);
  checks.push_back({"title", options.metadata.title.empty() ? "game title is required" : "title set to " + options.metadata.title,
                    true, !options.metadata.title.empty()});
  checks.push_back({"package", validPackageName(options.metadata.packageName) ? "package name valid" : "package name must be reverse-DNS",
                    options.target == ExportTarget::AndroidApk || options.target == ExportTarget::IosPackage, validPackageName(options.metadata.packageName)});
  checks.push_back({"version", validSemanticVersion(options.metadata.version) ? "version valid" : "version must be major.minor.patch", true,
                    validSemanticVersion(options.metadata.version)});
  checks.push_back({"resolution", options.resolution.valid() ? "resolution valid" : "resolution must be positive", true, options.resolution.valid()});
  checks.push_back({"orientation", platformIsMobile(platform) ? "orientation policy applied" : "orientation ignored on desktop", false,
                    options.orientation != Orientation::Any || !platformIsMobile(platform)});
  checks.push_back({"source", std::filesystem::exists(options.sourceDirectory) ? "source directory found" : "source directory missing", false,
                    std::filesystem::exists(options.sourceDirectory)});
  checks.push_back({"output", !options.outputDirectory.empty() ? "output directory set" : "output directory required", true,
                    !options.outputDirectory.empty()});
  checks.push_back({"backend", platformRenderBackends(platform).size() > 0 ? "render backend available" : "no render backend", true,
                    platformRenderBackends(platform).size() > 0});
  if (options.target == ExportTarget::AndroidApk) {
    const bool sdk = options.metadata.minSdk >= 21 && options.metadata.targetSdk >= options.metadata.minSdk;
    checks.push_back({"android-sdk", sdk ? "sdk levels consistent" : "minSdk must be <= targetSdk and >= 21", true, sdk});
    const bool signed_ = !options.metadata.keystorePath.empty() || !options.metadata.signingKeyId.empty();
    checks.push_back({"android-signing", signed_ ? "signing key configured" : "unsigned APK (debug only)", false, signed_});
  }
  if (options.target == ExportTarget::WindowsExe) {
    const bool icon = options.metadata.iconPath.empty() || std::filesystem::exists(options.metadata.iconPath);
    checks.push_back({"windows-icon", icon ? "icon resolved" : "icon file missing", false, icon});
  }
  if (options.target == ExportTarget::IosPackage) {
    const bool signing = !options.metadata.signingKeyId.empty();
    checks.push_back({"ios-signing", signing ? "provisioning profile set" : "provisioning profile required", true, signing});
  }
  if (options.target == ExportTarget::MacOsBundle) {
    checks.push_back({"macos-bundle-id", validPackageName(options.metadata.packageName) ? "bundle id valid" : "bundle id invalid", false,
                      validPackageName(options.metadata.packageName)});
  }
  if (options.target == ExportTarget::WebAssembly) {
    checks.push_back({"wasm-threads", "threads disabled unless cross-origin isolated", false, true});
  }
  return checks;
}

std::string PlatformExportManifest::build(const ExportOptions& options) {
  switch (options.target) {
    case ExportTarget::WindowsExe: return buildWindows(options);
    case ExportTarget::AndroidApk: return buildAndroid(options);
    case ExportTarget::LinuxBinary: return buildLinux(options);
    case ExportTarget::MacOsBundle: return buildMacOs(options);
    case ExportTarget::IosPackage: return buildIos(options);
    case ExportTarget::WebAssembly: return buildWeb(options);
    default: return "{}";
  }
}

std::string PlatformExportManifest::buildWindows(const ExportOptions& options) {
  JsonWriter writer;
  writer.beginObject("export");
  writer.writeString("target", exportTargetName(options.target));
  writer.writeString("platform", platformTargetName(PlatformTarget::Windows));
  writer.writeString("executable", defaultOutputName(options.target, options.metadata.title));
  writer.writeString("subsystem", "windows");
  writer.writeBool("console", false);
  writer.writeNumber("width", options.resolution.width);
  writer.writeNumber("height", options.resolution.height);
  writer.writeString("scaleMode", scaleModeName(options.scaleMode));
  writer.writeString("backend", options.renderBackend);
  writer.writeBool("embedAssets", options.embedAssets);
  writer.writeString("resourceScript", "resources.rc");
  writer.endObject();
  return writer.result();
}

std::string PlatformExportManifest::buildAndroid(const ExportOptions& options) {
  JsonWriter writer;
  writer.beginObject("export");
  writer.writeString("target", exportTargetName(options.target));
  writer.writeString("platform", platformTargetName(PlatformTarget::Android));
  writer.writeString("package", options.metadata.packageName);
  writer.writeString("apk", defaultOutputName(options.target, options.metadata.title));
  writer.writeString("orientation", orientationName(options.orientation));
  writer.writeNumber("minSdk", options.metadata.minSdk);
  writer.writeNumber("targetSdk", options.metadata.targetSdk);
  writer.writeString("manifest", "AndroidManifest.xml");
  writer.writeString("gradle", "build.gradle");
  writer.writeString("abi", "arm64-v8a");
  writer.endObject();
  return writer.result();
}

std::string PlatformExportManifest::buildLinux(const ExportOptions& options) {
  JsonWriter writer;
  writer.beginObject("export");
  writer.writeString("target", exportTargetName(options.target));
  writer.writeString("platform", platformTargetName(PlatformTarget::Linux));
  writer.writeString("binary", defaultOutputName(options.target, options.metadata.title));
  writer.writeString("desktopEntry", sanitizeFileName(options.metadata.title) + ".desktop");
  writer.writeString("appStream", "appdata.xml");
  writer.writeString("backend", options.renderBackend);
  writer.endObject();
  return writer.result();
}

std::string PlatformExportManifest::buildMacOs(const ExportOptions& options) {
  JsonWriter writer;
  writer.beginObject("export");
  writer.writeString("target", exportTargetName(options.target));
  writer.writeString("platform", platformTargetName(PlatformTarget::MacOs));
  writer.writeString("bundle", defaultOutputName(options.target, options.metadata.title));
  writer.writeString("identifier", options.metadata.packageName);
  writer.writeString("plist", "Contents/Info.plist");
  writer.writeString("backend", "metal");
  writer.writeBool("notarize", !options.metadata.signingKeyId.empty());
  writer.endObject();
  return writer.result();
}

std::string PlatformExportManifest::buildIos(const ExportOptions& options) {
  JsonWriter writer;
  writer.beginObject("export");
  writer.writeString("target", exportTargetName(options.target));
  writer.writeString("platform", platformTargetName(PlatformTarget::Ios));
  writer.writeString("bundleId", options.metadata.packageName);
  writer.writeString("package", defaultOutputName(options.target, options.metadata.title));
  writer.writeString("orientation", orientationName(options.orientation));
  writer.writeString("profile", options.metadata.signingKeyId);
  writer.endObject();
  return writer.result();
}

std::string PlatformExportManifest::buildWeb(const ExportOptions& options) {
  JsonWriter writer;
  writer.beginObject("export");
  writer.writeString("target", exportTargetName(options.target));
  writer.writeString("platform", platformTargetName(PlatformTarget::WebAssembly));
  writer.writeString("shell", defaultOutputName(options.target, options.metadata.title));
  writer.writeString("module", "b2d.wasm");
  writer.writeString("loader", "b2d.js");
  writer.writeBool("threads", false);
  writer.writeString("backend", "webgpu");
  writer.endObject();
  return writer.result();
}

std::vector<ExportArtifact> PlatformExportManifest::artifacts(const ExportOptions& options) {
  std::vector<ExportArtifact> list;
  const std::string main = defaultOutputName(options.target, options.metadata.title);
  list.push_back({main, "Game package", "binary", 0, true});
  list.push_back({"b2d-export.json", "Export manifest", "manifest", 0, true});
  switch (options.target) {
    case ExportTarget::WindowsExe:
      list.push_back({"resources.rc", "Windows resources", "source", 0, false});
      if (!options.metadata.iconPath.empty()) list.push_back({"game.ico", "Application icon", "asset", 0, false});
      break;
    case ExportTarget::AndroidApk:
      list.push_back({"AndroidManifest.xml", "Android manifest", "source", 0, true});
      list.push_back({"build.gradle", "Gradle build", "source", 0, true});
      break;
    case ExportTarget::LinuxBinary:
      list.push_back({sanitizeFileName(options.metadata.title) + ".desktop", "Desktop entry", "source", 0, false});
      break;
    case ExportTarget::MacOsBundle:
      list.push_back({"Contents/Info.plist", "Bundle plist", "source", 0, true});
      break;
    case ExportTarget::IosPackage:
      list.push_back({"Info.plist", "iOS plist", "source", 0, true});
      break;
    case ExportTarget::WebAssembly:
      list.push_back({"b2d.wasm", "WASM module", "binary", 0, true});
      list.push_back({"b2d.js", "Loader", "source", 0, true});
      break;
    default:
      break;
  }
  if (options.embedAssets) list.push_back({"assets", "Bundled assets", "directory", 0, false});
  return list;
}

std::string PlatformExportManifest::androidGradle(const ExportOptions& options) {
  std::string text;
  text += "android {\n";
  text += "  namespace " + quote(options.metadata.packageName) + "\n";
  text += "  compileSdk " + std::to_string(options.metadata.targetSdk) + "\n";
  text += "  defaultConfig {\n";
  text += "    applicationId " + quote(options.metadata.packageName) + "\n";
  text += "    minSdk " + std::to_string(options.metadata.minSdk) + "\n";
  text += "    targetSdk " + std::to_string(options.metadata.targetSdk) + "\n";
  text += "    versionCode " + std::to_string(std::max(1, std::atoi(options.metadata.buildNumber.c_str()))) + "\n";
  text += "    versionName " + quote(options.metadata.version) + "\n";
  text += "    ndk { abiFilters \"arm64-v8a\" }\n";
  text += "  }\n";
  text += "  buildTypes {\n";
  text += "    release {\n";
  text += "      minifyEnabled " + std::string(options.metadata.obfuscate ? "true" : "false") + "\n";
  text += "      signingConfig " + std::string(options.metadata.keystorePath.empty() ? "null" : "release") + "\n";
  text += "    }\n";
  text += "  }\n";
  text += "}\n";
  return text;
}

std::string PlatformExportManifest::androidManifest(const ExportOptions& options) {
  std::string orientation = "landscape";
  if (options.orientation == Orientation::Portrait || options.orientation == Orientation::PortraitUpsideDown) orientation = "portrait";
  if (options.orientation == Orientation::Any) orientation = "fullSensor";
  std::string text;
  text += "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n";
  text += "<manifest xmlns:android=\"http://schemas.android.com/apk/res/android\" package=\"" + options.metadata.packageName + "\">\n";
  text += "  <uses-feature android:glEsVersion=\"0x00030000\" android:required=\"false\" />\n";
  text += "  <application android:label=\"" + options.metadata.title + "\" android:debuggable=\"false\">\n";
  text += "    <activity android:name=\".MainActivity\" android:screenOrientation=\"" + orientation + "\" android:configChanges=\"orientation|screenSize|keyboardHidden\">\n";
  text += "      <intent-filter>\n";
  text += "        <action android:name=\"android.intent.action.MAIN\" />\n";
  text += "        <category android:name=\"android.intent.category.LAUNCHER\" />\n";
  text += "      </intent-filter>\n";
  text += "    </activity>\n";
  text += "  </application>\n";
  text += "</manifest>\n";
  return text;
}

std::string PlatformExportManifest::webShell(const ExportOptions& options) {
  std::string text;
  text += "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\" />\n";
  text += "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1, viewport-fit=cover\" />\n";
  text += "<title>" + options.metadata.title + "</title>\n";
  text += "<style>html,body{margin:0;height:100%;background:#101820;overflow:hidden}canvas{display:block;width:100%;height:100%}</style>\n";
  text += "</head>\n<body>\n<canvas id=\"b2d-canvas\"></canvas>\n<script type=\"module\" src=\"b2d.js\"></script>\n</body>\n</html>\n";
  return text;
}

std::string PlatformExportManifest::windowsResourceScript(const ExportOptions& options) {
  std::string text;
  text += "1 ICON \"game.ico\"\n";
  text += "1 VERSIONINFO\n";
  text += "FILEVERSION 1,0,0,0\n";
  text += "PRODUCTVERSION 1,0,0,0\n";
  text += "BEGIN\n";
  text += "  BLOCK \"StringFileInfo\"\n";
  text += "  BEGIN\n";
  text += "    BLOCK \"040904b0\"\n";
  text += "    BEGIN\n";
  text += "      VALUE \"FileDescription\", \"" + options.metadata.title + "\"\n";
  text += "      VALUE \"ProductName\", \"" + options.metadata.title + "\"\n";
  text += "      VALUE \"CompanyName\", \"" + options.metadata.company + "\"\n";
  text += "      VALUE \"FileVersion\", \"" + options.metadata.version + "\"\n";
  text += "    END\n";
  text += "  END\n";
  text += "END\n";
  return text;
}

std::string PlatformExportManifest::macOsInfoPlist(const ExportOptions& options) {
  std::string text;
  text += "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
  text += "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n";
  text += "<plist version=\"1.0\">\n<dict>\n";
  text += "  <key>CFBundleName</key><string>" + options.metadata.title + "</string>\n";
  text += "  <key>CFBundleIdentifier</key><string>" + options.metadata.packageName + "</string>\n";
  text += "  <key>CFBundleShortVersionString</key><string>" + options.metadata.version + "</string>\n";
  text += "  <key>CFBundleVersion</key><string>" + options.metadata.buildNumber + "</string>\n";
  text += "  <key>LSMinimumSystemVersion</key><string>12.0</string>\n";
  text += "  <key>NSHighResolutionCapable</key><true/>\n";
  text += "</dict>\n</plist>\n";
  return text;
}

std::string PlatformExportManifest::cmakeToolchain(ExportTarget target) {
  const PlatformTarget platform = platformOf(target);
  std::string text;
  text += "# b2d export toolchain for " + std::string(platformTargetName(platform)) + "\n";
  switch (platform) {
    case PlatformTarget::Windows:
      text += "set(CMAKE_SYSTEM_NAME Windows)\nset(CMAKE_CXX_COMPILER cl)\n";
      break;
    case PlatformTarget::Linux:
      text += "set(CMAKE_SYSTEM_NAME Linux)\nset(CMAKE_CXX_COMPILER clang++)\n";
      break;
    case PlatformTarget::MacOs:
      text += "set(CMAKE_SYSTEM_NAME Darwin)\nset(CMAKE_OSX_DEPLOYMENT_TARGET 12.0)\n";
      break;
    case PlatformTarget::Android:
      text += "set(CMAKE_SYSTEM_NAME Android)\nset(ANDROID_ABI arm64-v8a)\nset(ANDROID_PLATFORM android-26)\n";
      break;
    case PlatformTarget::Ios:
      text += "set(CMAKE_SYSTEM_NAME iOS)\nset(CMAKE_OSX_DEPLOYMENT_TARGET 14.0)\n";
      break;
    case PlatformTarget::WebAssembly:
      text += "set(CMAKE_SYSTEM_NAME Emscripten)\nset(CMAKE_CXX_COMPILER em++)\n";
      break;
    default:
      break;
  }
  return text;
}

ExportReport ExportPipeline::run(const ExportOptions& options) {
  cancelled_ = false;
  ExportReport report;
  report.target = options.target;
  report.stage = ExportStage::Validating;
  last_ = report;
  emit();

  report.checks = validator_.validate(options);
  const bool criticalFailure = std::any_of(report.checks.begin(), report.checks.end(), [](const ExportCheck& check) { return check.critical && !check.passed; });
  if (criticalFailure) {
    report.stage = ExportStage::Failed;
    report.success = false;
    report.message = "validation failed";
    last_ = report;
    history_.push_back(report);
    emit();
    return report;
  }

  const std::filesystem::path outputRoot(options.outputDirectory);
  const std::filesystem::path platformDirectory = outputRoot / exportTargetName(options.target);
  report.steps.push_back("validate");
  report.stage = ExportStage::Compiling;
  last_ = report;
  emit();
  if (cancelled_) {
    report.stage = ExportStage::Cancelled;
    report.message = "cancelled";
    last_ = report;
    history_.push_back(report);
    return report;
  }

  report.steps.push_back("manifest");
  report.steps.push_back("toolchain");
  report.stage = ExportStage::Packaging;
  last_ = report;
  emit();

  if (!dryRun_) {
    std::error_code error;
    std::filesystem::create_directories(platformDirectory, error);
    if (error) {
      report.stage = ExportStage::Failed;
      report.success = false;
      report.message = "cannot create output directory: " + error.message();
      last_ = report;
      history_.push_back(report);
      emit();
      return report;
    }
    if (!writeManifest(options, platformDirectory)) {
      report.stage = ExportStage::Failed;
      report.success = false;
      report.message = "cannot write export manifest";
      last_ = report;
      history_.push_back(report);
      emit();
      return report;
    }
  }

  report.artifacts = PlatformExportManifest::artifacts(options);
  for (auto& artifact : report.artifacts) artifact.path = (platformDirectory / artifact.path).string();
  report.totalBytes = 0;
  for (const auto& artifact : report.artifacts) report.totalBytes += artifact.bytes;
  report.steps.push_back("package");

  const bool needsSigning = !options.metadata.signingKeyId.empty();
  if (needsSigning) {
    report.stage = ExportStage::Signing;
    last_ = report;
    emit();
    report.steps.push_back("sign");
  }

  report.stage = ExportStage::Finished;
  report.success = true;
  report.outputPath = platformDirectory.string();
  report.message = std::string("exported ") + exportTargetName(options.target);
  last_ = report;
  history_.push_back(report);
  emit();
  return report;
}

ExportReport ExportPipeline::dryRunReport(const ExportOptions& options) const {
  ExportReport report;
  report.target = options.target;
  report.checks = validator_.validate(options);
  report.artifacts = PlatformExportManifest::artifacts(options);
  report.totalBytes = 0;
  for (const auto& artifact : report.artifacts) report.totalBytes += artifact.bytes;
  const bool criticalFailure = std::any_of(report.checks.begin(), report.checks.end(), [](const ExportCheck& check) { return check.critical && !check.passed; });
  report.success = !criticalFailure;
  report.stage = criticalFailure ? ExportStage::Failed : ExportStage::Finished;
  report.message = criticalFailure ? "validation failed" : "dry run ok";
  report.outputPath = (std::filesystem::path(options.outputDirectory) / exportTargetName(options.target)).string();
  return report;
}

void ExportPipeline::emit() {
  if (onProgress_) onProgress_(last_);
}

bool ExportPipeline::writeFile(const std::filesystem::path& path, const std::string& content) {
  if (writer_) return writer_(path, content);
  std::error_code error;
  std::filesystem::create_directories(path.parent_path(), error);
  std::ofstream stream(path, std::ios::binary | std::ios::trunc);
  if (!stream.is_open()) return false;
  stream.write(content.data(), static_cast<std::streamsize>(content.size()));
  return stream.good();
}

bool ExportPipeline::writeManifest(const ExportOptions& options, const std::filesystem::path& directory) {
  if (!writeFile(directory / "b2d-export.json", PlatformExportManifest::build(options))) return false;
  switch (options.target) {
    case ExportTarget::WindowsExe:
      return writeFile(directory / "resources.rc", PlatformExportManifest::windowsResourceScript(options));
    case ExportTarget::AndroidApk:
      return writeFile(directory / "AndroidManifest.xml", PlatformExportManifest::androidManifest(options)) &&
             writeFile(directory / "build.gradle", PlatformExportManifest::androidGradle(options));
    case ExportTarget::MacOsBundle:
      return writeFile(directory / "Contents" / "Info.plist", PlatformExportManifest::macOsInfoPlist(options));
    case ExportTarget::WebAssembly:
      return writeFile(directory / defaultOutputName(options.target, options.metadata.title), PlatformExportManifest::webShell(options));
    case ExportTarget::LinuxBinary:
      return writeFile(directory / (sanitizeFileName(options.metadata.title) + ".desktop"),
                       "[Desktop Entry]\nType=Application\nName=" + options.metadata.title + "\nExec=" + defaultOutputName(options.target, options.metadata.title) + "\n");
    case ExportTarget::IosPackage:
      return writeFile(directory / "Info.plist", PlatformExportManifest::macOsInfoPlist(options));
    default:
      return true;
  }
}

}
