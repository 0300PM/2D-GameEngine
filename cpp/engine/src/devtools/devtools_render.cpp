#include "b2d/devtools/devtools.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>

namespace b2d {

namespace {

std::vector<std::string> splitLines(const std::string& source) {
  std::vector<std::string> lines;
  std::string current;
  for (const char character : source) {
    if (character == '\n') {
      lines.push_back(current);
      current.clear();
    } else if (character != '\r') {
      current.push_back(character);
    }
  }
  if (!current.empty()) lines.push_back(current);
  return lines;
}

bool balanced(const std::string& line, char open, char close) {
  int depth = 0;
  for (const char character : line) {
    if (character == open) depth += 1;
    if (character == close) depth -= 1;
    if (depth < 0) return false;
  }
  return depth == 0;
}

bool isIdentifierChar(char character) {
  return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '_';
}

}

MaterialParameter* Material::findParameter(const std::string& parameterName) {
  for (MaterialParameter& parameter : parameters) {
    if (parameter.name == parameterName) return &parameter;
  }
  return nullptr;
}

const MaterialParameter* Material::findParameter(const std::string& parameterName) const {
  for (const MaterialParameter& parameter : parameters) {
    if (parameter.name == parameterName) return &parameter;
  }
  return nullptr;
}

SaveValue Material::serialize() const {
  SaveValue root = SaveValue::makeObject();
  root["name"] = SaveValue::makeString(name);
  root["shader"] = SaveValue::makeString(shader);
  root["blendMode"] = SaveValue::makeString(blendMode);
  root["twoSided"] = SaveValue::makeBool(twoSided);
  SaveValue list = SaveValue::makeArray();
  for (const MaterialParameter& parameter : parameters) {
    SaveValue item = SaveValue::makeObject();
    item["name"] = SaveValue::makeString(parameter.name);
    item["value"] = SaveValue::makeNumber(static_cast<double>(parameter.value));
    item["min"] = SaveValue::makeNumber(static_cast<double>(parameter.minimum));
    item["max"] = SaveValue::makeNumber(static_cast<double>(parameter.maximum));
    item["display"] = SaveValue::makeString(parameter.display);
    list.push(item);
  }
  root["parameters"] = list;
  SaveValue keywordData = SaveValue::makeObject();
  for (const auto& [key, value] : keywords) keywordData[key] = SaveValue::makeString(value);
  root["keywords"] = keywordData;
  return root;
}

bool Material::deserialize(const SaveValue& value) {
  if (!value.isObject()) return false;
  name = value["name"].asString();
  shader = value["shader"].asString("sprite");
  blendMode = value["blendMode"].asString("alpha");
  twoSided = value["twoSided"].asBool(false);
  parameters.clear();
  for (const SaveValue& item : value["parameters"].array) {
    MaterialParameter parameter;
    parameter.name = item["name"].asString();
    parameter.value = static_cast<float>(item["value"].asNumber(0.0));
    parameter.minimum = static_cast<float>(item["min"].asNumber(0.0));
    parameter.maximum = static_cast<float>(item["max"].asNumber(1.0));
    parameter.display = item["display"].asString("slider");
    parameters.push_back(std::move(parameter));
  }
  keywords.clear();
  for (const auto& [key, entry] : value["keywords"].object) keywords[key] = entry.asString();
  return !name.empty();
}

bool MaterialLibrary::add(Material material) {
  if (material.name.empty()) return false;
  if (find(material.name) != nullptr) return false;
  materials_.push_back(std::move(material));
  return true;
}

bool MaterialLibrary::remove(const std::string& name) {
  const auto before = materials_.size();
  materials_.erase(std::remove_if(materials_.begin(), materials_.end(),
                                  [&name](const Material& material) { return material.name == name; }),
                   materials_.end());
  return materials_.size() != before;
}

Material* MaterialLibrary::find(const std::string& name) {
  for (Material& material : materials_) {
    if (material.name == name) return &material;
  }
  return nullptr;
}

const Material* MaterialLibrary::find(const std::string& name) const {
  for (const Material& material : materials_) {
    if (material.name == name) return &material;
  }
  return nullptr;
}

std::vector<Material> MaterialLibrary::all() const { return materials_; }

bool MaterialLibrary::setParameter(const std::string& material, const std::string& parameter, float value) {
  Material* found = find(material);
  if (found == nullptr) return false;
  MaterialParameter* target = found->findParameter(parameter);
  if (target == nullptr) return false;
  target->value = std::clamp(value, target->minimum, target->maximum);
  return true;
}

std::vector<std::string> MaterialLibrary::validate() const {
  std::vector<std::string> problems;
  std::set<std::string> seen;
  for (const Material& material : materials_) {
    if (!seen.insert(material.name).second) problems.push_back("duplicate material " + material.name);
    if (material.shader.empty()) problems.push_back("material " + material.name + " has no shader");
    for (const MaterialParameter& parameter : material.parameters) {
      if (parameter.name.empty()) problems.push_back("material " + material.name + " has unnamed parameter");
      if (parameter.minimum > parameter.maximum) problems.push_back("material " + material.name + " parameter " + parameter.name + " has inverted range");
    }
  }
  return problems;
}

SaveValue MaterialLibrary::serialize() const {
  SaveValue root = SaveValue::makeArray();
  for (const Material& material : materials_) root.push(material.serialize());
  return root;
}

bool MaterialLibrary::deserialize(const SaveValue& value) {
  if (!value.isArray()) return false;
  clear();
  for (const SaveValue& item : value.array) {
    Material material;
    if (material.deserialize(item)) materials_.push_back(std::move(material));
  }
  return true;
}

void MaterialLibrary::clear() { materials_.clear(); }

bool ShaderEditor::setShader(ShaderDefinition program) {
  if (program.name.empty()) return false;
  shaders_[program.name] = std::move(program);
  return true;
}

const ShaderDefinition* ShaderEditor::shader(const std::string& name) const {
  const auto found = shaders_.find(name);
  return found == shaders_.end() ? nullptr : &found->second;
}

ShaderDefinition* ShaderEditor::shader(const std::string& name) {
  const auto found = shaders_.find(name);
  return found == shaders_.end() ? nullptr : &found->second;
}

bool ShaderEditor::remove(const std::string& name) { return shaders_.erase(name) > 0; }

std::vector<std::string> ShaderEditor::names() const {
  std::vector<std::string> result;
  result.reserve(shaders_.size());
  for (const auto& [key, program] : shaders_) {
    (void)program;
    result.push_back(key);
  }
  return result;
}

bool ShaderEditor::setSource(const std::string& name, bool fragment, const std::string& source) {
  ShaderDefinition* found = shader(name);
  if (found == nullptr) return false;
  if (fragment) {
    found->fragment.source = source;
  } else {
    found->vertex.source = source;
  }
  return true;
}

std::vector<ShaderDiagnostic> ShaderEditor::lint(const std::string& name) const {
  std::vector<ShaderDiagnostic> diagnostics;
  const ShaderDefinition* found = shader(name);
  if (found == nullptr) {
    diagnostics.push_back(ShaderDiagnostic{0, 0, "error", "shader not found: " + name});
    return diagnostics;
  }
  return validate(*found).diagnostics;
}

ShaderCompileResult ShaderEditor::validate(const ShaderDefinition& program) const {
  ShaderCompileResult result;
  result.success = true;
  const std::vector<std::pair<bool, const ShaderStage*>> stages = {{true, &program.fragment}, {false, &program.vertex}};
  for (const auto& [fragment, stage] : stages) {
    const std::string label = fragment ? "fragment" : "vertex";
    if (stage->source.empty()) {
      result.success = false;
      result.diagnostics.push_back(ShaderDiagnostic{0, 0, "error", label + " stage is empty"});
      continue;
    }
    const std::vector<std::string> lines = splitLines(stage->source);
    bool hasEntry = false;
    int braceDepth = 0;
    int parenDepth = 0;
    for (std::size_t index = 0; index < lines.size(); ++index) {
      const int lineNumber = static_cast<int>(index) + 1;
      const std::string& line = lines[index];
      const std::size_t comment = line.find("//");
      const std::string code = comment == std::string::npos ? line : line.substr(0, comment);
      if (code.find("main") != std::string::npos && code.find('(') != std::string::npos) hasEntry = true;
      if (code.find("return") != std::string::npos && code.find(';') == std::string::npos) {
        result.success = false;
        result.diagnostics.push_back(ShaderDiagnostic{lineNumber, 0, "error", "missing semicolon after return"});
      }
      for (std::size_t position = 0; position < code.size(); ++position) {
        const char character = code[position];
        if (character == '{') braceDepth += 1;
        if (character == '}') braceDepth -= 1;
        if (character == '(') parenDepth += 1;
        if (character == ')') parenDepth -= 1;
        if (braceDepth < 0) {
          result.success = false;
          result.diagnostics.push_back(ShaderDiagnostic{lineNumber, static_cast<int>(position), "error", "unexpected closing brace in " + label + " stage"});
          braceDepth = 0;
        }
        if (parenDepth < 0) {
          result.success = false;
          result.diagnostics.push_back(ShaderDiagnostic{lineNumber, static_cast<int>(position), "error", "unexpected closing parenthesis in " + label + " stage"});
          parenDepth = 0;
        }
      }
    }
    if (braceDepth != 0) {
      result.success = false;
      result.diagnostics.push_back(ShaderDiagnostic{static_cast<int>(lines.size()), 0, "error", "unbalanced braces in " + label + " stage"});
    }
    if (parenDepth != 0) {
      result.success = false;
      result.diagnostics.push_back(ShaderDiagnostic{static_cast<int>(lines.size()), 0, "error", "unbalanced parentheses in " + label + " stage"});
    }
    if (!hasEntry) {
      result.success = false;
      result.diagnostics.push_back(ShaderDiagnostic{0, 0, "error", label + " stage has no entry point"});
    }
  }
  std::set<std::string> seen;
  for (const std::string& uniform : program.uniforms) {
    if (!seen.insert(uniform).second) {
      result.diagnostics.push_back(ShaderDiagnostic{0, 0, "warning", "duplicate uniform " + uniform});
    }
  }
  result.instructions = program.fragment.source.size() + program.vertex.source.size();
  return result;
}

ShaderCompileResult ShaderEditor::compile(const std::string& name) {
  ShaderCompileResult result;
  const ShaderDefinition* found = shader(name);
  if (found == nullptr) {
    result.success = false;
    result.diagnostics.push_back(ShaderDiagnostic{0, 0, "error", "shader not found: " + name});
    return result;
  }
  result = validate(*found);
  if (result.success) {
    std::ostringstream bytecode;
    bytecode << "B2DSH1|" << found->fragment.entry << '|' << result.instructions;
    result.bytecode = bytecode.str();
  }
  return result;
}

std::string ShaderEditor::defaultSpriteShader() {
  return "cbuffer Transform : register(b0) { float4x4 model; float4x4 projection; };\n"
         "struct VSInput { float2 position : POSITION; float2 uv : TEXCOORD0; float4 color : COLOR; };\n"
         "struct VSOutput { float4 position : SV_POSITION; float2 uv : TEXCOORD0; float4 color : COLOR; };\n"
         "VSOutput main(VSInput input) {\n"
         "  VSOutput output;\n"
         "  output.position = mul(projection, mul(model, float4(input.position, 0.0, 1.0)));\n"
         "  output.uv = input.uv;\n"
         "  output.color = input.color;\n"
         "  return output;\n"
         "}\n";
}

std::string ShaderEditor::defaultFragmentShader() {
  return "Texture2D sprite : register(t0);\n"
         "SamplerState spriteSampler : register(s0);\n"
         "cbuffer Tint : register(b1) { float4 tint; };\n"
         "struct PSInput { float4 position : SV_POSITION; float2 uv : TEXCOORD0; float4 color : COLOR; };\n"
         "float4 main(PSInput input) : SV_TARGET {\n"
         "  float4 sampled = sprite.Sample(spriteSampler, input.uv);\n"
         "  return sampled * input.color * tint;\n"
         "}\n";
}

}
