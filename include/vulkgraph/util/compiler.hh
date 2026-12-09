#pragma once

#include <cstdint>
#include <shaderc/shaderc.hpp>
#include <string>
#include <utility>
#include <vector>

namespace vulkgraph::util {

struct GlslCompileDesc {
  shaderc_shader_kind stage{shaderc_glsl_vertex_shader};

  std::string path{};
  std::string source{};
  std::string label{"shader"};
  std::string entryPoint{"main"};

  shaderc_optimization_level optimization{
      shaderc_optimization_level_performance};
  bool generateDebugInfo{false};
  bool warningsAsErrors{false};

  uint32_t targetEnvVersion{shaderc_env_version_vulkan_1_0};
  std::vector<std::pair<std::string, std::string>> macros{};

  [[nodiscard]] static auto glslFile(shaderc_shader_kind stage,
                                     const std::string &path)
      -> GlslCompileDesc {
    GlslCompileDesc desc{};
    desc.stage = stage;
    desc.path = path;
    desc.label = path;
    return desc;
  }

  [[nodiscard]] static auto glslSource(shaderc_shader_kind stage,
                                       const std::string &source,
                                       const std::string &label = "shader")
      -> GlslCompileDesc {
    GlslCompileDesc desc{};
    desc.stage = stage;
    desc.source = source;
    desc.label = label;
    return desc;
  }

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return (!path.empty() || !source.empty()) && !entryPoint.empty();
  }
};

struct ShaderCompileResult {
  bool success{false};
  std::vector<uint32_t> spv{};
  std::string error{};

  [[nodiscard]] explicit operator bool() const noexcept { return success; }
};

enum class SlangShaderStage {
  Vertex,
  Fragment,
  Compute,
};

struct SlangCompileDesc {
  SlangShaderStage stage{SlangShaderStage::Compute};

  std::string path{};
  std::string source{};
  std::string label{"shader"};
  std::string moduleName{"shader"};
  std::string entryPoint{"main"};

  std::vector<std::string> searchPaths{};
  std::vector<std::pair<std::string, std::string>> macros{};

  bool generateDebugInfo{false};
  bool warningsAsErrors{false};
  bool skipSpirvValidation{false};

  [[nodiscard]] static auto computeFile(const std::string &path)
      -> SlangCompileDesc {
    SlangCompileDesc desc{};
    desc.stage = SlangShaderStage::Compute;
    desc.path = path;
    desc.label = path;
    return desc;
  }

  [[nodiscard]] static auto computeSource(const std::string &source,
                                          const std::string &label = "compute")
      -> SlangCompileDesc {
    SlangCompileDesc desc{};
    desc.stage = SlangShaderStage::Compute;
    desc.source = source;
    desc.label = label;
    return desc;
  }

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return (!path.empty() || !source.empty()) && !entryPoint.empty() &&
           !moduleName.empty();
  }
};

class ShaderCompiler {
public:
  ShaderCompiler() = delete;

  [[nodiscard]] static auto compileGlsl(const GlslCompileDesc &desc)
      -> ShaderCompileResult;
  [[nodiscard]] static auto compileSlang(const SlangCompileDesc &desc)
      -> ShaderCompileResult;

private:
  [[nodiscard]] static auto loadSource(const GlslCompileDesc &desc)
      -> std::string;
};

} // namespace vulkgraph::util
