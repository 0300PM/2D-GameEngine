#include "b2d/devtools/devtools.hpp"

#include <algorithm>
#include <deque>
#include <set>
#include <sstream>

namespace b2d {

namespace {

const char* portTypeName(GraphPortType type) {
  switch (type) {
    case GraphPortType::Execution: return "exec";
    case GraphPortType::Number: return "number";
    case GraphPortType::Boolean: return "boolean";
    case GraphPortType::String: return "string";
    case GraphPortType::Vector: return "vector";
    case GraphPortType::Object: return "object";
    default: return "unknown";
  }
}

GraphPortType portTypeFromName(const std::string& name) {
  if (name == "exec") return GraphPortType::Execution;
  if (name == "boolean") return GraphPortType::Boolean;
  if (name == "string") return GraphPortType::String;
  if (name == "vector") return GraphPortType::Vector;
  if (name == "object") return GraphPortType::Object;
  return GraphPortType::Number;
}

}

const std::string& NodeGraph::addNode(const NodeTypeDescriptor& descriptor, float x, float y) {
  GraphNode node;
  node.id = "node" + std::to_string(nextId_++);
  node.type = descriptor.type;
  node.title = descriptor.title.empty() ? descriptor.type : descriptor.title;
  node.ports = descriptor.ports;
  node.x = x;
  node.y = y;
  for (const auto& [key, value] : descriptor.properties) node.properties[key] = value;
  return addNode(std::move(node));
}

const std::string& NodeGraph::addNode(GraphNode node) {
  if (node.id.empty()) node.id = "node" + std::to_string(nextId_++);
  if (node.title.empty()) node.title = node.type;
  nodes_.push_back(std::move(node));
  return nodes_.back().id;
}

bool NodeGraph::removeNode(const std::string& id) {
  const auto found = std::find_if(nodes_.begin(), nodes_.end(), [&id](const GraphNode& node) { return node.id == id; });
  if (found == nodes_.end()) return false;
  nodes_.erase(found);
  links_.erase(std::remove_if(links_.begin(), links_.end(),
                              [&id](const GraphLink& link) { return link.fromNode == id || link.toNode == id; }),
               links_.end());
  return true;
}

GraphNode* NodeGraph::node(const std::string& id) noexcept {
  for (GraphNode& candidate : nodes_) {
    if (candidate.id == id) return &candidate;
  }
  return nullptr;
}

const GraphNode* NodeGraph::node(const std::string& id) const noexcept {
  for (const GraphNode& candidate : nodes_) {
    if (candidate.id == id) return &candidate;
  }
  return nullptr;
}

bool NodeGraph::moveNode(const std::string& id, float x, float y) {
  GraphNode* found = node(id);
  if (found == nullptr) return false;
  found->x = x;
  found->y = y;
  return true;
}

bool NodeGraph::setProperty(const std::string& id, const std::string& key, const std::string& value) {
  GraphNode* found = node(id);
  if (found == nullptr || key.empty()) return false;
  found->properties[key] = value;
  return true;
}

GraphPort* NodeGraph::findPort(GraphNode& target, const std::string& portId) {
  for (GraphPort& port : target.ports) {
    if (port.id == portId) return &port;
  }
  return nullptr;
}

const GraphPort* NodeGraph::findPort(const GraphNode& target, const std::string& portId) const {
  for (const GraphPort& port : target.ports) {
    if (port.id == portId) return &port;
  }
  return nullptr;
}

bool NodeGraph::connect(const std::string& fromNode, const std::string& fromPort, const std::string& toNode,
                        const std::string& toPort) {
  GraphNode* source = node(fromNode);
  GraphNode* target = node(toNode);
  if (source == nullptr || target == nullptr || fromNode == toNode) return false;
  const GraphPort* output = findPort(*source, fromPort);
  const GraphPort* input = findPort(*target, toPort);
  if (output == nullptr || input == nullptr || output->input || !input->input) return false;
  if (output->type != input->type) return false;
  for (const GraphLink& link : links_) {
    if (link.fromNode == fromNode && link.fromPort == fromPort && link.toNode == toNode && link.toPort == toPort) {
      return false;
    }
  }
  if (!input->multi) (void)disconnect(toNode, toPort);
  links_.push_back(GraphLink{fromNode, fromPort, toNode, toPort});
  return true;
}

bool NodeGraph::disconnect(const std::string& toNode, const std::string& toPort) {
  const auto before = links_.size();
  links_.erase(std::remove_if(links_.begin(), links_.end(),
                              [&toNode, &toPort](const GraphLink& link) {
                                return link.toNode == toNode && link.toPort == toPort;
                              }),
               links_.end());
  return links_.size() != before;
}

bool NodeGraph::isConnected(const std::string& toNode, const std::string& toPort) const {
  for (const GraphLink& link : links_) {
    if (link.toNode == toNode && link.toPort == toPort) return true;
  }
  return false;
}

std::vector<std::string> NodeGraph::cycles() const {
  std::unordered_map<std::string, std::vector<std::string>> edges;
  for (const GraphLink& link : links_) edges[link.fromNode].push_back(link.toNode);
  std::unordered_map<std::string, int> state;
  std::vector<std::string> reported;
  std::function<void(const std::string&)> visit = [&](const std::string& current) {
    state[current] = 1;
    for (const std::string& next : edges[current]) {
      if (state[next] == 1) {
        if (std::find(reported.begin(), reported.end(), next) == reported.end()) reported.push_back(next);
      } else if (state[next] == 0) {
        visit(next);
      }
    }
    state[current] = 2;
  };
  for (const GraphNode& candidate : nodes_) {
    if (state[candidate.id] == 0) visit(candidate.id);
  }
  return reported;
}

std::vector<std::string> NodeGraph::topologicalOrder() const {
  std::unordered_map<std::string, int> indegree;
  std::unordered_map<std::string, std::vector<std::string>> edges;
  for (const GraphNode& candidate : nodes_) indegree[candidate.id] = 0;
  for (const GraphLink& link : links_) {
    edges[link.fromNode].push_back(link.toNode);
    indegree[link.toNode] += 1;
  }
  std::vector<std::string> order;
  order.reserve(nodes_.size());
  std::deque<std::string> ready;
  for (const GraphNode& candidate : nodes_) {
    if (indegree[candidate.id] == 0) ready.push_back(candidate.id);
  }
  while (!ready.empty()) {
    const std::string current = ready.front();
    ready.pop_front();
    order.push_back(current);
    for (const std::string& next : edges[current]) {
      indegree[next] -= 1;
      if (indegree[next] == 0) ready.push_back(next);
    }
  }
  return order;
}

std::vector<std::string> NodeGraph::executionOrder() const {
  std::vector<std::string> order = topologicalOrder();
  std::vector<std::string> execution;
  execution.reserve(order.size());
  for (const std::string& id : order) {
    const GraphNode* found = node(id);
    if (found == nullptr) continue;
    bool hasExecution = false;
    for (const GraphPort& port : found->ports) {
      if (port.type == GraphPortType::Execution) hasExecution = true;
    }
    if (hasExecution && !found->disabled) execution.push_back(id);
  }
  return execution;
}

bool NodeGraph::validate(std::vector<std::string>& problems) const {
  problems.clear();
  if (nodes_.empty()) problems.push_back("graph has no nodes");
  for (const GraphLink& link : links_) {
    if (node(link.fromNode) == nullptr) problems.push_back("link from missing node " + link.fromNode);
    if (node(link.toNode) == nullptr) problems.push_back("link to missing node " + link.toNode);
  }
  for (const std::string& cycle : cycles()) problems.push_back("cycle detected at node " + cycle);
  for (const GraphNode& candidate : nodes_) {
    for (const GraphPort& port : candidate.ports) {
      if (!port.input) continue;
      if (port.type == GraphPortType::Execution) continue;
      if (!isConnected(candidate.id, port.id)) continue;
    }
  }
  return problems.empty();
}

void NodeGraph::setVariable(const std::string& key, SaveValue value) { variables_[key] = std::move(value); }

const SaveValue* NodeGraph::variable(const std::string& key) const {
  const auto found = variables_.find(key);
  return found == variables_.end() ? nullptr : &found->second;
}

SaveValue NodeGraph::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["name"] = SaveValue::makeString(name_);
  root["nextId"] = SaveValue::makeNumber(static_cast<double>(nextId_));
  SaveValue nodes = SaveValue::makeArray();
  for (const GraphNode& candidate : nodes_) {
    SaveValue item = SaveValue::makeObject();
    item["id"] = SaveValue::makeString(candidate.id);
    item["type"] = SaveValue::makeString(candidate.type);
    item["title"] = SaveValue::makeString(candidate.title);
    item["x"] = SaveValue::makeNumber(static_cast<double>(candidate.x));
    item["y"] = SaveValue::makeNumber(static_cast<double>(candidate.y));
    item["disabled"] = SaveValue::makeBool(candidate.disabled);
    SaveValue ports = SaveValue::makeArray();
    for (const GraphPort& port : candidate.ports) {
      SaveValue entry = SaveValue::makeObject();
      entry["id"] = SaveValue::makeString(port.id);
      entry["name"] = SaveValue::makeString(port.name);
      entry["type"] = SaveValue::makeString(portTypeName(port.type));
      entry["input"] = SaveValue::makeBool(port.input);
      entry["multi"] = SaveValue::makeBool(port.multi);
      ports.push(entry);
    }
    item["ports"] = ports;
    SaveValue properties = SaveValue::makeObject();
    for (const auto& [key, value] : candidate.properties) properties[key] = SaveValue::makeString(value);
    item["properties"] = properties;
    nodes.push(item);
  }
  root["nodes"] = nodes;
  SaveValue links = SaveValue::makeArray();
  for (const GraphLink& link : links_) {
    SaveValue item = SaveValue::makeObject();
    item["fromNode"] = SaveValue::makeString(link.fromNode);
    item["fromPort"] = SaveValue::makeString(link.fromPort);
    item["toNode"] = SaveValue::makeString(link.toNode);
    item["toPort"] = SaveValue::makeString(link.toPort);
    links.push(item);
  }
  root["links"] = links;
  SaveValue variables = SaveValue::makeObject();
  for (const auto& [key, value] : variables_) variables[key] = value;
  root["variables"] = variables;
  return root;
}

bool NodeGraph::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  clear();
  name_ = value["name"].asString("graph");
  nextId_ = static_cast<std::uint64_t>(value["nextId"].asNumber(1.0));
  for (const SaveValue& item : value["nodes"].array) {
    GraphNode candidate;
    candidate.id = item["id"].asString();
    candidate.type = item["type"].asString();
    candidate.title = item["title"].asString();
    candidate.x = static_cast<float>(item["x"].asNumber(0.0));
    candidate.y = static_cast<float>(item["y"].asNumber(0.0));
    candidate.disabled = item["disabled"].asBool(false);
    for (const SaveValue& portValue : item["ports"].array) {
      GraphPort port;
      port.id = portValue["id"].asString();
      port.name = portValue["name"].asString();
      port.type = portTypeFromName(portValue["type"].asString("number"));
      port.input = portValue["input"].asBool(true);
      port.multi = portValue["multi"].asBool(false);
      candidate.ports.push_back(std::move(port));
    }
    for (const auto& [key, entry] : item["properties"].object) candidate.properties[key] = entry.asString();
    if (!candidate.id.empty()) nextId_ = std::max(nextId_, std::stoull(candidate.id.substr(4)) + 1);
    nodes_.push_back(std::move(candidate));
  }
  for (const SaveValue& item : value["links"].array) {
    GraphLink link;
    link.fromNode = item["fromNode"].asString();
    link.fromPort = item["fromPort"].asString();
    link.toNode = item["toNode"].asString();
    link.toPort = item["toPort"].asString();
    links_.push_back(std::move(link));
  }
  for (const auto& [key, entry] : value["variables"].object) variables_[key] = entry;
  return true;
}

GraphDefinition NodeGraph::definition() const {
  GraphDefinition result;
  result.name = name_;
  result.nodes = nodes_;
  result.links = links_;
  result.variables = variables_;
  return result;
}

void NodeGraph::clear() {
  nodes_.clear();
  links_.clear();
  variables_.clear();
  nextId_ = 1;
}

void VisualScriptRuntime::registerNode(const std::string& type, ScriptHandler function) {
  if (type.empty() || !function) return;
  functions_[type] = std::move(function);
}

bool VisualScriptRuntime::hasNode(const std::string& type) const { return functions_.find(type) != functions_.end(); }

ScriptDatum VisualScriptRuntime::number(double value) {
  ScriptDatum result;
  result.type = ScriptDatumType::Number;
  result.number = value;
  return result;
}

ScriptDatum VisualScriptRuntime::boolean(bool value) {
  ScriptDatum result;
  result.type = ScriptDatumType::Boolean;
  result.boolean = value;
  return result;
}

ScriptDatum VisualScriptRuntime::string(std::string value) {
  ScriptDatum result;
  result.type = ScriptDatumType::String;
  result.string = std::move(value);
  return result;
}

ScriptDatum VisualScriptRuntime::vector(float x, float y) {
  ScriptDatum result;
  result.type = ScriptDatumType::Vector;
  result.x = x;
  result.y = y;
  return result;
}

ScriptDatum VisualScriptRuntime::input(const GraphNode& node, const std::string& port, const NodeGraph& graph,
                                      const ScriptTrigger& event,
                                      const std::unordered_map<std::string, ScriptDatum>& cache) {
  (void)event;
  for (const GraphLink& link : graph.links()) {
    if (link.toNode != node.id || link.toPort != port) continue;
    const auto found = cache.find(link.fromNode);
    if (found != cache.end()) return found->second;
    const GraphNode* upstream = graph.node(link.fromNode);
    if (upstream == nullptr) continue;
    const auto properties = upstream->properties.find("value");
    if (properties != upstream->properties.end()) {
      if (upstream->type == "logic.constant" || upstream->type == "math.constant") {
        try {
          return number(std::stod(properties->second));
        } catch (...) {
          return string(properties->second);
        }
      }
    }
  }
  return number(0.0);
}

ScriptResult VisualScriptRuntime::run(const NodeGraph& graph, const ScriptTrigger& event) {
  ScriptResult result;
  std::vector<std::string> problems;
  if (!graph.validate(problems)) {
    result.success = false;
    for (const std::string& problem : problems) {
      if (!result.error.empty()) result.error += "; ";
      result.error += problem;
    }
    return result;
  }
  std::unordered_map<std::string, ScriptDatum> cache;
  const std::vector<std::string> order = graph.topologicalOrder();
  for (const std::string& id : order) {
    const GraphNode* node = graph.node(id);
    if (node == nullptr || node->disabled) continue;
    const auto function = functions_.find(node->type);
    if (function == functions_.end()) {
      result.success = false;
      result.error = "unknown node type " + node->type;
      return result;
    }
    std::vector<ScriptDatum> inputs;
    for (const GraphPort& port : node->ports) {
      if (!port.input || port.type == GraphPortType::Execution) continue;
      inputs.push_back(input(*node, port.id, graph, event, cache));
    }
    cache[id] = function->second(inputs, event);
    result.trace.push_back(ScriptTraceEntry{id, node->type, result.trace.size()});
    result.executed += 1;
  }
  result.outputs = cache;
  result.success = true;
  return result;
}

ScriptResult VisualScriptRuntime::run(const VisualScript& script, const std::string& trigger) {
  if (!trigger.empty() && script.trigger != trigger) {
    ScriptResult result;
    result.success = false;
    result.error = "trigger mismatch: expected " + script.trigger + ", got " + trigger;
    return result;
  }
  ScriptTrigger event;
  event.name = script.trigger;
  return run(script.graph, event);
}

}
