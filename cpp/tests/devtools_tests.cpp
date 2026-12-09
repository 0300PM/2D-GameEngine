#include "b2d/devtools/devtools.hpp"

#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

namespace b2d {
namespace {

void check(bool condition, const std::string& message, std::vector<std::string>& failures) {
  if (!condition) failures.push_back(message);
}

}

int runDevToolsTests() {
  std::vector<std::string> failures;

  DevTools tools;
  tools.installDefaults();
  check(tools.materials().size() >= 1, "default material installed", failures);
  check(tools.shaders().size() >= 1, "default shader installed", failures);
  check(tools.scripts().nodeTypes() >= 8, "builtin nodes registered", failures);

  DocEntry entry;
  entry.name = "WaterSystem";
  entry.qualifiedName = "b2d::WaterSystem";
  entry.kind = DocKind::Class;
  entry.summary = "Dynamic 2D water with buoyancy";
  entry.tags = {"world", "water"};
  check(tools.docs().add(entry), "doc entry added", failures);
  check(tools.docs().find("b2d::WaterSystem") != nullptr, "doc entry found", failures);
  check(tools.docs().search("water").size() == 1, "doc search by summary", failures);
  check(tools.docs().search("WaterSystem").front().score > 0, "doc search scores", failures);
  const std::string markdown = tools.docs().renderMarkdown();
  check(markdown.find("b2d::WaterSystem") != std::string::npos, "markdown contains symbol", failures);
  check(!tools.docs().byKind(DocKind::Class).empty(), "doc filter by kind", failures);

  NodeGraph graph("movement");
  NodeTypeDescriptor constantType;
  constantType.type = "math.constant";
  constantType.title = "Constant";
  constantType.ports = {GraphPort{"out", "Value", GraphPortType::Number, false, false}};
  constantType.properties = {{"value", "2"}};
  const std::string constant = graph.addNode(constantType, 0.0f, 0.0f);

  NodeTypeDescriptor addType;
  addType.type = "math.add";
  addType.title = "Add";
  addType.ports = {GraphPort{"a", "A", GraphPortType::Number, true, false},
                   GraphPort{"b", "B", GraphPortType::Number, true, false},
                   GraphPort{"out", "Result", GraphPortType::Number, false, false}};
  const std::string add = graph.addNode(addType, 200.0f, 0.0f);
  check(graph.nodeCount() == 2, "graph node count", failures);
  check(graph.connect(constant, "out", add, "a"), "graph connect", failures);
  check(!graph.connect(constant, "out", add, "a"), "duplicate link rejected", failures);
  check(!graph.connect(add, "out", constant, "out"), "invalid direction rejected", failures);
  check(graph.linkCount() == 1, "graph link count", failures);
  check(graph.topologicalOrder().size() == 2, "topological order", failures);

  const ScriptTrigger trigger{"start", {}};
  const ScriptResult result = tools.scripts().run(graph, trigger);
  check(result.success, "script run succeeds", failures);
  check(result.executed == 2, "script executed both nodes", failures);
  check(graph.cycles().empty(), "no cycles in acyclic graph", failures);

  NodeGraph cyclic("cyclic");
  NodeTypeDescriptor execType;
  execType.type = "event.start";
  execType.ports = {GraphPort{"in", "In", GraphPortType::Execution, true, false},
                    GraphPort{"out", "Out", GraphPortType::Execution, false, false}};
  const std::string first = cyclic.addNode(execType, 0.0f, 0.0f);
  const std::string second = cyclic.addNode(execType, 100.0f, 0.0f);
  check(cyclic.connect(first, "out", second, "in"), "cycle link one", failures);
  check(cyclic.connect(second, "out", first, "in"), "cycle link two", failures);
  check(cyclic.cycles().size() == 1, "cycle detection", failures);

  Material material;
  material.name = "water";
  material.shader = "sprite";
  material.parameters.push_back(MaterialParameter{"opacity", 0.5f, 0.0f, 1.0f, "slider"});
  check(tools.materials().add(material), "material added", failures);
  check(!tools.materials().add(material), "duplicate material rejected", failures);
  check(tools.materials().setParameter("water", "opacity", 2.0f), "material parameter set", failures);
  check(tools.materials().find("water")->findParameter("opacity")->value == 1.0f, "material clamps value", failures);
  check(tools.materials().validate().empty(), "material validation clean", failures);

  const ShaderCompileResult compiled = tools.shaders().compile("sprite");
  check(compiled.success, "default shader compiles", failures);
  check(!compiled.bytecode.empty(), "shader bytecode produced", failures);
  check(tools.shaders().setSource("sprite", true, "float4 main() { return float4(1,1,1,1); "), "shader source set", failures);
  const ShaderCompileResult broken = tools.shaders().compile("sprite");
  check(!broken.success, "broken shader rejected", failures);
  check(!broken.diagnostics.empty(), "broken shader reports diagnostics", failures);

  check(tools.files().add(ProjectFileEntry{"scenes/level1.json", "json", 1200, 10, false, false}), "file added", failures);
  check(tools.files().add(ProjectFileEntry{"scripts/ai.vis", "vis", 800, 11, false, true}), "second file added", failures);
  ProjectFileQuery query;
  query.text = "level";
  check(tools.files().query(query).size() == 1, "file query by text", failures);
  query.text.clear();
  query.dirtyOnly = true;
  check(tools.files().query(query).size() == 1, "file query dirty only", failures);
  check(tools.files().totalBytes() == 2000, "file total bytes", failures);
  check(tools.files().rename("scenes/level1.json", "scenes/level2.json"), "file rename", failures);
  check(tools.files().find("scenes/level2.json") != nullptr, "renamed file found", failures);

  const std::uint64_t firstCommit = tools.versions().commit("initial", {"a.json", "b.json"});
  check(firstCommit == 1, "first commit revision", failures);
  check(tools.versions().commit("second", {"a.json", "b.json", "c.json"}) == 2, "second commit revision", failures);
  check(tools.versions().head() != nullptr, "head commit exists", failures);
  check(tools.versions().diff(1, 2).size() == 1, "diff detects added file", failures);
  check(tools.versions().tag("v1.0", "release"), "tag created", failures);
  check(tools.versions().findTag("v1.0") != nullptr, "tag found", failures);
  check(tools.versions().history().size() == 2, "history size", failures);

  const std::string backupId = tools.backups().capture("scenes/level2.json", 2048);
  check(!backupId.empty(), "backup captured", failures);
  check(tools.backups().restore(backupId), "backup restored", failures);
  check(tools.backups().restoredPath() == "scenes/level2.json", "restored path", failures);
  check(tools.backups().forPath("scenes/level2.json").size() == 1, "backup for path", failures);

  check(tools.tests().add("core", "adds numbers", []() {}), "test added", failures);
  check(tools.tests().add("core", "fails", []() { throw std::runtime_error("boom"); }), "failing test added", failures);
  const TestRunSummary summary = tools.runAllTests();
  check(summary.total == 2, "test run total", failures);
  check(summary.passed == 1 && summary.failed == 1, "test run counts", failures);
  check(summary.durationMs >= 0.0, "test run duration", failures);

  IntegrationSuite suite;
  suite.step("engine starts", []() { return true; });
  suite.step("world loads", []() { return false; });
  const TestRunSummary integration = suite.run();
  check(integration.total == 2 && integration.failed == 1, "integration summary", failures);

  const BenchmarkSample sample = tools.benchmarks().measure("loop", 10, []() {});
  check(sample.iterations == 10, "benchmark iterations", failures);
  check(sample.averageMs >= 0.0, "benchmark average", failures);
  check(!tools.benchmarks().report().empty(), "benchmark report", failures);

  CrashReport report;
  report.summary = "access violation";
  report.stack.push_back(CrashFrame{"main", "engine", 0x1000, 42});
  const std::string crashId = tools.crashes().capture(report);
  check(tools.crashes().find(crashId) != nullptr, "crash captured", failures);
  check(tools.crashes().markHandled(crashId), "crash handled", failures);
  check(!tools.crashes().exportMarkdown(crashId).empty(), "crash markdown", failures);

  check(tools.hotReload().watch("gameplay", "plugins/gameplay.dll"), "hot reload watch", failures);
  check(tools.hotReload().change("gameplay", "", true), "hot reload change", failures);
  check(tools.hotReload().events().size() == 1, "hot reload event recorded", failures);
  check(tools.hotReload().last()->success, "hot reload success flag", failures);

  const SaveValue saved = tools.serialize();
  DevTools restored;
  check(restored.deserialize(saved), "devtools deserialize", failures);
  check(restored.files().size() == tools.files().size(), "devtools files restored", failures);
  check(restored.versions().revision() == tools.versions().revision(), "devtools revisions restored", failures);
  check(restored.crashes().size() == tools.crashes().size(), "devtools crashes restored", failures);

  for (const std::string& failure : failures) {
    std::printf("FAIL %s\n", failure.c_str());
  }
  if (failures.empty()) {
    std::printf("all devtools tests passed\n");
    return 0;
  }
  std::printf("%zu failures\n", failures.size());
  return 1;
}

}

int main() { return b2d::runDevToolsTests(); }
