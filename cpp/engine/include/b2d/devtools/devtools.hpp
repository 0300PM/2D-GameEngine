#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "b2d/core/save_system.hpp"

namespace b2d {

enum class DocKind : std::uint8_t { Class = 0, Function = 1, Enum = 2, Concept = 3, Module = 4, Count = 5 };

struct DocParameter {
  std::string name;
  std::string type;
  std::string description;
  bool optional = false;
  std::string defaultValue;
};

struct DocEntry {
  std::string name;
  std::string qualifiedName;
  DocKind kind = DocKind::Function;
  std::string summary;
  std::string returns;
  std::string since;
  std::vector<std::string> tags;
  std::vector<DocParameter> parameters;
  std::vector<std::string> related;
};

struct DocSearchResult {
  std::string qualifiedName;
  DocKind kind = DocKind::Function;
  std::string summary;
  int score = 0;
};

class ApiDocumentation {
 public:
  [[nodiscard]] bool add(DocEntry entry);
  [[nodiscard]] bool remove(const std::string& qualifiedName);
  [[nodiscard]] const DocEntry* find(const std::string& qualifiedName) const;
  [[nodiscard]] std::vector<DocEntry> all() const;
  [[nodiscard]] std::vector<DocEntry> byKind(DocKind kind) const;
  [[nodiscard]] std::vector<DocEntry> byTag(const std::string& tag) const;
  [[nodiscard]] std::vector<DocSearchResult> search(const std::string& query, std::size_t limit = 20) const;
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
  [[nodiscard]] std::size_t undocumented() const noexcept { return undocumented_; }
  void markUndocumented(std::size_t count) noexcept { undocumented_ = count; }

  [[nodiscard]] std::string renderMarkdown() const;
  [[nodiscard]] std::string renderMarkdown(DocKind kind) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

  [[nodiscard]] static const char* kindName(DocKind kind) noexcept;
  [[nodiscard]] static DocKind kindFromName(const std::string& name) noexcept;

 private:
  std::map<std::string, DocEntry> entries_;
  std::size_t undocumented_ = 0;
};

enum class GraphPortType : std::uint8_t { Execution = 0, Number = 1, Boolean = 2, String = 3, Vector = 4, Object = 5, Count = 6 };

struct GraphPort {
  std::string id;
  std::string name;
  GraphPortType type = GraphPortType::Execution;
  bool input = true;
  bool multi = false;
};

struct GraphNode {
  std::string id;
  std::string type;
  std::string title;
  std::vector<GraphPort> ports;
  std::unordered_map<std::string, std::string> properties;
  float x = 0.0f;
  float y = 0.0f;
  bool disabled = false;
};

struct GraphLink {
  std::string fromNode;
  std::string fromPort;
  std::string toNode;
  std::string toPort;
};

struct GraphDefinition {
  std::string name;
  std::vector<GraphNode> nodes;
  std::vector<GraphLink> links;
  std::unordered_map<std::string, SaveValue> variables;
};

struct NodeTypeDescriptor {
  std::string type;
  std::string title;
  std::string category;
  std::vector<GraphPort> ports;
  std::vector<std::pair<std::string, std::string>> properties;
};

class NodeGraph {
 public:
  NodeGraph() = default;
  explicit NodeGraph(std::string name) : name_(std::move(name)) {}

  [[nodiscard]] const std::string& name() const noexcept { return name_; }
  void setName(std::string name) { name_ = std::move(name); }

  [[nodiscard]] const std::string& addNode(const NodeTypeDescriptor& descriptor, float x, float y);
  [[nodiscard]] const std::string& addNode(GraphNode node);
  [[nodiscard]] bool removeNode(const std::string& id);
  [[nodiscard]] GraphNode* node(const std::string& id) noexcept;
  [[nodiscard]] const GraphNode* node(const std::string& id) const noexcept;
  [[nodiscard]] bool moveNode(const std::string& id, float x, float y);
  [[nodiscard]] bool setProperty(const std::string& id, const std::string& key, const std::string& value);

  [[nodiscard]] bool connect(const std::string& fromNode, const std::string& fromPort, const std::string& toNode,
                             const std::string& toPort);
  [[nodiscard]] bool disconnect(const std::string& toNode, const std::string& toPort);
  [[nodiscard]] bool isConnected(const std::string& toNode, const std::string& toPort) const;

  [[nodiscard]] const std::vector<GraphNode>& nodes() const noexcept { return nodes_; }
  [[nodiscard]] const std::vector<GraphLink>& links() const noexcept { return links_; }
  [[nodiscard]] std::vector<std::string> executionOrder() const;
  [[nodiscard]] std::vector<std::string> cycles() const;
  [[nodiscard]] bool validate(std::vector<std::string>& problems) const;
  [[nodiscard]] std::vector<std::string> topologicalOrder() const;

  void setVariable(const std::string& key, SaveValue value);
  [[nodiscard]] const SaveValue* variable(const std::string& key) const;

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  [[nodiscard]] GraphDefinition definition() const;
  void clear();

  [[nodiscard]] std::size_t nodeCount() const noexcept { return nodes_.size(); }
  [[nodiscard]] std::size_t linkCount() const noexcept { return links_.size(); }

 private:
  [[nodiscard]] GraphPort* findPort(GraphNode& node, const std::string& portId);
  [[nodiscard]] const GraphPort* findPort(const GraphNode& node, const std::string& portId) const;

  std::string name_ = "graph";
  std::vector<GraphNode> nodes_;
  std::vector<GraphLink> links_;
  std::unordered_map<std::string, SaveValue> variables_;
  std::uint64_t nextId_ = 1;
};

struct ScriptVar {
  std::string name;
  GraphPortType type = GraphPortType::Number;
  SaveValue value;
};

struct VisualScript {
  std::string name;
  std::string trigger;
  NodeGraph graph;
  std::vector<ScriptVar> variables;
};

enum class ScriptDatumType : std::uint8_t { Number = 0, Boolean = 1, String = 2, Vector = 3, Object = 4, Count = 5 };

struct ScriptDatum {
  ScriptDatumType type = ScriptDatumType::Number;
  double number = 0.0;
  bool boolean = false;
  std::string string;
  float x = 0.0f;
  float y = 0.0f;
  std::uint64_t object = 0;
};

struct ScriptTrigger {
  std::string name;
  std::vector<ScriptDatum> arguments;
};

struct ScriptTraceEntry {
  std::string node;
  std::string type;
  std::size_t step = 0;
};

struct ScriptResult {
  bool success = false;
  std::string error;
  std::vector<ScriptTraceEntry> trace;
  std::unordered_map<std::string, ScriptDatum> outputs;
  std::size_t executed = 0;
};

using ScriptHandler = std::function<ScriptDatum(const std::vector<ScriptDatum>&, const ScriptTrigger&)>;

class VisualScriptRuntime {
 public:
  void registerNode(const std::string& type, ScriptHandler function);
  [[nodiscard]] bool hasNode(const std::string& type) const;
  [[nodiscard]] std::size_t nodeTypes() const noexcept { return functions_.size(); }

  [[nodiscard]] ScriptResult run(const NodeGraph& graph, const ScriptTrigger& event);
  [[nodiscard]] ScriptResult run(const VisualScript& script, const std::string& trigger);

  [[nodiscard]] static ScriptDatum number(double value);
  [[nodiscard]] static ScriptDatum boolean(bool value);
  [[nodiscard]] static ScriptDatum string(std::string value);
  [[nodiscard]] static ScriptDatum vector(float x, float y);

 private:
  [[nodiscard]] ScriptDatum input(const GraphNode& node, const std::string& port, const NodeGraph& graph,
                                  const ScriptTrigger& event, const std::unordered_map<std::string, ScriptDatum>& cache);

  std::unordered_map<std::string, ScriptHandler> functions_;
};

struct MaterialParameter {
  std::string name;
  float value = 0.0f;
  float minimum = 0.0f;
  float maximum = 1.0f;
  std::string display = "slider";
};

struct Material {
  std::string name;
  std::string shader = "sprite";
  std::string blendMode = "alpha";
  bool twoSided = false;
  std::vector<MaterialParameter> parameters;
  std::unordered_map<std::string, std::string> keywords;

  [[nodiscard]] MaterialParameter* findParameter(const std::string& parameterName);
  [[nodiscard]] const MaterialParameter* findParameter(const std::string& parameterName) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
};

class MaterialLibrary {
 public:
  [[nodiscard]] bool add(Material material);
  [[nodiscard]] bool remove(const std::string& name);
  [[nodiscard]] Material* find(const std::string& name);
  [[nodiscard]] const Material* find(const std::string& name) const;
  [[nodiscard]] std::vector<Material> all() const;
  [[nodiscard]] std::size_t size() const noexcept { return materials_.size(); }
  [[nodiscard]] bool setParameter(const std::string& material, const std::string& parameter, float value);
  [[nodiscard]] std::vector<std::string> validate() const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

 private:
  std::vector<Material> materials_;
};

struct ShaderStage {
  std::string source;
  std::string entry = "main";
  std::string profile = "ps_5_0";
};

struct ShaderDefinition {
  std::string name;
  ShaderStage vertex;
  ShaderStage fragment;
  std::vector<std::string> uniforms;
  std::unordered_map<std::string, std::string> defines;
};

struct ShaderDiagnostic {
  int line = 0;
  int column = 0;
  std::string severity;
  std::string message;
};

struct ShaderCompileResult {
  bool success = false;
  std::vector<ShaderDiagnostic> diagnostics;
  std::string bytecode;
  std::size_t instructions = 0;
};

class ShaderEditor {
 public:
  [[nodiscard]] bool setShader(ShaderDefinition program);
  [[nodiscard]] const ShaderDefinition* shader(const std::string& name) const;
  [[nodiscard]] ShaderDefinition* shader(const std::string& name);
  [[nodiscard]] bool remove(const std::string& name);
  [[nodiscard]] std::vector<std::string> names() const;
  [[nodiscard]] std::size_t size() const noexcept { return shaders_.size(); }

  [[nodiscard]] bool setSource(const std::string& name, bool fragment, const std::string& source);
  [[nodiscard]] ShaderCompileResult compile(const std::string& name);
  [[nodiscard]] ShaderCompileResult validate(const ShaderDefinition& program) const;
  [[nodiscard]] std::vector<ShaderDiagnostic> lint(const std::string& name) const;

  void clear() { shaders_.clear(); }

  [[nodiscard]] static std::string defaultSpriteShader();
  [[nodiscard]] static std::string defaultFragmentShader();

 private:
  std::unordered_map<std::string, ShaderDefinition> shaders_;
};

struct ProjectFileEntry {
  std::string path;
  std::string kind;
  std::size_t bytes = 0;
  std::uint64_t modified = 0;
  bool folder = false;
  bool dirty = false;
};

struct ProjectFileQuery {
  std::string text;
  std::string kind;
  std::string folder;
  bool dirtyOnly = false;
};

class ProjectFileManager {
 public:
  [[nodiscard]] bool add(ProjectFileEntry entry);
  [[nodiscard]] bool remove(const std::string& path);
  [[nodiscard]] bool rename(const std::string& from, const std::string& to);
  [[nodiscard]] const ProjectFileEntry* find(const std::string& path) const;
  [[nodiscard]] std::vector<ProjectFileEntry> all() const;
  [[nodiscard]] std::vector<ProjectFileEntry> query(const ProjectFileQuery& request) const;
  [[nodiscard]] std::vector<std::string> folders() const;
  [[nodiscard]] std::vector<std::string> kinds() const;
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
  [[nodiscard]] std::size_t totalBytes() const;
  [[nodiscard]] std::vector<ProjectFileEntry> dirty() const;
  [[nodiscard]] bool markDirty(const std::string& path, bool dirty = true);
  [[nodiscard]] bool markSaved(const std::string& path);
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

 private:
  std::map<std::string, ProjectFileEntry> entries_;
};

struct VersionTag {
  std::string name;
  std::uint64_t revision = 0;
  std::string message;
  std::uint64_t created = 0;
};

struct VersionCommit {
  std::uint64_t revision = 0;
  std::string message;
  std::string author = "editor";
  std::uint64_t created = 0;
  std::vector<std::string> files;
  std::size_t bytes = 0;
  std::string parent;
};

struct VersionDiffEntry {
  std::string path;
  std::string change;
  std::size_t added = 0;
  std::size_t removed = 0;
};

class ProjectVersionControl {
 public:
  [[nodiscard]] std::uint64_t commit(const std::string& message, const std::vector<std::string>& files,
                                     const std::string& author = "editor");
  [[nodiscard]] bool checkout(std::uint64_t revision);
  [[nodiscard]] bool tag(const std::string& name, const std::string& message = {});
  [[nodiscard]] bool removeTag(const std::string& name);
  [[nodiscard]] const VersionTag* findTag(const std::string& name) const;
  [[nodiscard]] std::vector<VersionTag> tags() const;
  [[nodiscard]] std::vector<VersionCommit> history(std::size_t limit = 0) const;
  [[nodiscard]] const VersionCommit* head() const;
  [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }
  [[nodiscard]] std::vector<VersionDiffEntry> diff(std::uint64_t from, std::uint64_t to) const;
  [[nodiscard]] bool revert(std::uint64_t revision);
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

  void setClock(std::function<std::uint64_t()> clock) { clock_ = std::move(clock); }

 private:
  [[nodiscard]] std::uint64_t now() const;
  [[nodiscard]] std::vector<std::string> filesAt(std::uint64_t revision) const;

  std::vector<VersionCommit> commits_;
  std::vector<VersionTag> tags_;
  std::uint64_t revision_ = 0;
  std::uint64_t checkoutRevision_ = 0;
  std::function<std::uint64_t()> clock_;
};

struct BackupEntry {
  std::string id;
  std::string path;
  std::size_t bytes = 0;
  std::uint64_t created = 0;
  bool automatic = true;
};

struct BackupSettings {
  bool enabled = true;
  int intervalSeconds = 300;
  std::size_t maxEntries = 50;
  std::size_t maxBytes = 512u * 1024u * 1024u;
  bool onSave = true;
};

class BackupManager {
 public:
  explicit BackupManager(BackupSettings settings = {}) : settings_(settings) {}
  void setSettings(const BackupSettings& settings) { settings_ = settings; }
  [[nodiscard]] const BackupSettings& settings() const noexcept { return settings_; }

  [[nodiscard]] const std::string& capture(const std::string& path, std::size_t bytes, bool automatic = true);
  [[nodiscard]] bool restore(const std::string& id);
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] std::vector<BackupEntry> all() const;
  [[nodiscard]] std::vector<BackupEntry> forPath(const std::string& path) const;
  [[nodiscard]] const BackupEntry* latest(const std::string& path) const;
  [[nodiscard]] std::size_t size() const noexcept { return entries_.size(); }
  [[nodiscard]] std::size_t totalBytes() const;
  [[nodiscard]] std::size_t prune();
  [[nodiscard]] bool due(std::uint64_t now) const;
  void markCaptured(std::uint64_t now) { lastCapture_ = now; }
  [[nodiscard]] std::uint64_t lastCapture() const noexcept { return lastCapture_; }
  [[nodiscard]] std::string restoredPath() const { return restoredPath_; }
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

 private:
  BackupSettings settings_{};
  std::vector<BackupEntry> entries_;
  std::uint64_t nextId_ = 1;
  std::uint64_t lastCapture_ = 0;
  std::string restoredPath_;
};

struct TestCaseResult {
  std::string name;
  std::string suite;
  bool passed = false;
  double durationMs = 0.0;
  std::string message;
};

struct TestRunSummary {
  std::size_t total = 0;
  std::size_t passed = 0;
  std::size_t failed = 0;
  std::size_t skipped = 0;
  double durationMs = 0.0;
  std::vector<TestCaseResult> cases;
};

class TestRunner {
 public:
  using TestBody = std::function<void()>;

  [[nodiscard]] bool add(const std::string& suite, const std::string& name, TestBody body);
  [[nodiscard]] bool remove(const std::string& name);
  [[nodiscard]] std::vector<std::string> tests() const;
  [[nodiscard]] std::size_t size() const noexcept { return tests_.size(); }
  [[nodiscard]] TestRunSummary run(const std::string& filter = {});
  [[nodiscard]] TestRunSummary runSuite(const std::string& suite);
  void setFailureHook(std::function<void(const std::string&)> hook) { failureHook_ = std::move(hook); }
  void clear();

 private:
  struct Entry {
    std::string suite;
    std::string name;
    TestBody body;
  };
  std::vector<Entry> tests_;
  std::function<void(const std::string&)> failureHook_;
};

struct IntegrationStep {
  std::string name;
  std::function<bool()> action;
};

class IntegrationSuite {
 public:
  [[nodiscard]] const std::string& name() const noexcept { return name_; }
  void setName(std::string name) { name_ = std::move(name); }
  void step(std::string name, std::function<bool()> action);
  [[nodiscard]] TestRunSummary run();
  [[nodiscard]] std::size_t size() const noexcept { return steps_.size(); }
  void clear() { steps_.clear(); }

 private:
  std::string name_ = "integration";
  std::vector<IntegrationStep> steps_;
};

struct BenchmarkSample {
  std::string name;
  std::size_t iterations = 0;
  double totalMs = 0.0;
  double averageMs = 0.0;
  double minMs = 0.0;
  double maxMs = 0.0;
  double opsPerSecond = 0.0;
};

class BenchmarkSystem {
 public:
  [[nodiscard]] BenchmarkSample measure(const std::string& name, std::size_t iterations,
                                        const std::function<void()>& body);
  [[nodiscard]] BenchmarkSample measure(const std::string& name, std::size_t iterations, std::size_t warmup,
                                        const std::function<void()>& body);
  [[nodiscard]] const BenchmarkSample* find(const std::string& name) const;
  [[nodiscard]] std::vector<BenchmarkSample> all() const;
  [[nodiscard]] std::string report() const;
  [[nodiscard]] std::size_t size() const noexcept { return samples_.size(); }
  void clear() { samples_.clear(); }

 private:
  std::vector<BenchmarkSample> samples_;
};

enum class CrashSeverity : std::uint8_t { Warning = 0, Error = 1, Fatal = 2, Count = 3 };

struct CrashFrame {
  std::string function;
  std::string module;
  std::uint64_t address = 0;
  int line = 0;
};

struct CrashReport {
  std::string id;
  std::string summary;
  std::string description;
  CrashSeverity severity = CrashSeverity::Fatal;
  std::uint64_t created = 0;
  std::string buildVersion;
  std::string platform;
  std::vector<CrashFrame> stack;
  std::unordered_map<std::string, std::string> context;
  std::string minidumpPath;
  bool handled = false;
};

class CrashReporter {
 public:
  explicit CrashReporter(std::size_t capacity = 64) : capacity_(capacity) {}
  void setCapacity(std::size_t capacity) { capacity_ = capacity; prune(); }
  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }

  [[nodiscard]] const std::string& capture(CrashReport report);
  [[nodiscard]] const CrashReport* find(const std::string& id) const;
  [[nodiscard]] std::vector<CrashReport> all() const;
  [[nodiscard]] std::size_t size() const noexcept { return reports_.size(); }
  [[nodiscard]] bool markHandled(const std::string& id);
  [[nodiscard]] bool remove(const std::string& id);
  [[nodiscard]] std::string exportMarkdown(const std::string& id) const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

  void setSink(std::function<void(const CrashReport&)> sink) { sink_ = std::move(sink); }
  void setClock(std::function<std::uint64_t()> clock) { clock_ = std::move(clock); }

 private:
  void prune();

  std::vector<CrashReport> reports_;
  std::size_t capacity_ = 64;
  std::uint64_t nextId_ = 1;
  std::function<void(const CrashReport&)> sink_;
  std::function<std::uint64_t()> clock_;
};

struct HotReloadSettings {
  bool enabled = true;
  bool recompileOnChange = true;
  bool preserveState = true;
  int debounceMs = 250;
};

struct HotReloadEvent {
  std::string plugin;
  std::string path;
  std::string stage;
  bool success = false;
  std::string message;
  std::uint64_t sequence = 0;
};

class HotReloader {
 public:
  explicit HotReloader(HotReloadSettings settings = {}) : settings_(settings) {}
  void setSettings(const HotReloadSettings& settings) { settings_ = settings; }
  [[nodiscard]] const HotReloadSettings& settings() const noexcept { return settings_; }

  [[nodiscard]] bool watch(const std::string& plugin, const std::string& path);
  [[nodiscard]] bool unwatch(const std::string& plugin);
  [[nodiscard]] std::vector<std::string> watched() const;
  [[nodiscard]] bool change(const std::string& plugin, const std::string& path, bool compileOk);
  [[nodiscard]] std::vector<HotReloadEvent> events(std::size_t limit = 0) const;
  [[nodiscard]] std::size_t size() const noexcept { return events_.size(); }
  [[nodiscard]] const HotReloadEvent* last() const;
  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

 private:
  HotReloadSettings settings_{};
  std::map<std::string, std::string> watched_;
  std::vector<HotReloadEvent> events_;
  std::uint64_t sequence_ = 0;
};

struct ApiSurface {
  std::vector<DocEntry> entries;
  std::vector<std::string> warnings;
  std::size_t types = 0;
  std::size_t functions = 0;
  std::size_t enums = 0;
};

class ApiDocGenerator {
 public:
  [[nodiscard]] static ApiSurface parseHeader(const std::string& source, const std::string& module);
  [[nodiscard]] static std::vector<std::string> parseHeaders(const std::vector<std::string>& sources,
                                                             const std::string& module);
  [[nodiscard]] static std::string markdownIndex(const ApiDocumentation& docs);
};

struct DevToolsSettings {
  bool enableHotReload = true;
  bool captureCrashes = true;
  bool benchmarkOnStart = false;
  bool strictApiDocs = false;
};

class DevTools {
 public:
  explicit DevTools(DevToolsSettings settings = {});

  [[nodiscard]] ApiDocumentation& docs() noexcept { return docs_; }
  [[nodiscard]] const ApiDocumentation& docs() const noexcept { return docs_; }
  [[nodiscard]] VisualScriptRuntime& scripts() noexcept { return scripts_; }
  [[nodiscard]] const VisualScriptRuntime& scripts() const noexcept { return scripts_; }
  [[nodiscard]] MaterialLibrary& materials() noexcept { return materials_; }
  [[nodiscard]] const MaterialLibrary& materials() const noexcept { return materials_; }
  [[nodiscard]] ShaderEditor& shaders() noexcept { return shaders_; }
  [[nodiscard]] const ShaderEditor& shaders() const noexcept { return shaders_; }
  [[nodiscard]] ProjectFileManager& files() noexcept { return files_; }
  [[nodiscard]] const ProjectFileManager& files() const noexcept { return files_; }
  [[nodiscard]] ProjectVersionControl& versions() noexcept { return versions_; }
  [[nodiscard]] const ProjectVersionControl& versions() const noexcept { return versions_; }
  [[nodiscard]] BackupManager& backups() noexcept { return backups_; }
  [[nodiscard]] const BackupManager& backups() const noexcept { return backups_; }
  [[nodiscard]] TestRunner& tests() noexcept { return tests_; }
  [[nodiscard]] const TestRunner& tests() const noexcept { return tests_; }
  [[nodiscard]] BenchmarkSystem& benchmarks() noexcept { return benchmarks_; }
  [[nodiscard]] const BenchmarkSystem& benchmarks() const noexcept { return benchmarks_; }
  [[nodiscard]] CrashReporter& crashes() noexcept { return crashes_; }
  [[nodiscard]] const CrashReporter& crashes() const noexcept { return crashes_; }
  [[nodiscard]] HotReloader& hotReload() noexcept { return hotReload_; }
  [[nodiscard]] const HotReloader& hotReload() const noexcept { return hotReload_; }

  [[nodiscard]] const DevToolsSettings& settings() const noexcept { return settings_; }
  void setSettings(const DevToolsSettings& settings);

  void registerBuiltinNodes();
  void installDefaults();
  [[nodiscard]] TestRunSummary runAllTests();

  [[nodiscard]] SaveValue serialize() const;
  [[nodiscard]] bool deserialize(const SaveValue& value);
  void clear();

 private:
  DevToolsSettings settings_{};
  ApiDocumentation docs_;
  VisualScriptRuntime scripts_;
  MaterialLibrary materials_;
  ShaderEditor shaders_;
  ProjectFileManager files_;
  ProjectVersionControl versions_;
  BackupManager backups_;
  TestRunner tests_;
  BenchmarkSystem benchmarks_;
  CrashReporter crashes_;
  HotReloader hotReload_;
};

}
