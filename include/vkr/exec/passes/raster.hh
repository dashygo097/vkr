#pragma once

#include "vkr/core/device.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/passes/graphics.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/scene/geometry/mesh.hh"
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace vkr::exec {

struct RasterPassDesc {
  pipe::OffscreenTargetDesc target{};
  std::vector<pipe::DescriptorSetLayoutDesc> descriptorLayouts{};
  VkClearColorValue colorClear{{0.0f, 0.0f, 0.0f, 1.0f}};
  VkClearDepthStencilValue depthClear{1.0f, 0};
  pipe::GraphicsPipelineDesc pipeline{};

  auto layout(uint32_t setIndex) -> pipe::DescriptorSetLayoutDesc & {
    if (setIndex >= descriptorLayouts.size()) {
      descriptorLayouts.resize(static_cast<size_t>(setIndex) + 1);
    }
    return descriptorLayouts[setIndex];
  }

  auto uniform(uint32_t setIndex, uint32_t binding,
               VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT)
      -> RasterPassDesc & {
    layout(setIndex).uniform(binding, stages);
    return *this;
  }

  auto texture(uint32_t setIndex, uint32_t binding,
               VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT)
      -> RasterPassDesc & {
    layout(setIndex).texture(binding, stages);
    return *this;
  }

  auto clearColor(float r, float g, float b, float a) -> RasterPassDesc & {
    colorClear = {{r, g, b, a}};
    return *this;
  }

  auto clearDepth(float depthValue = 1.0f, uint32_t stencil = 0)
      -> RasterPassDesc & {
    depthClear = {depthValue, stencil};
    return *this;
  }

  [[nodiscard]] static auto offscreen(std::string pipelineName,
                                      VkExtent2D extent, VkFormat colorFormat,
                                      pipe::VertexInputDesc vertexInput)
      -> RasterPassDesc {
    RasterPassDesc desc{};
    desc.target =
        pipe::OffscreenTargetDesc::sampledColorOnly(extent, colorFormat);
    desc.pipeline = pipe::GraphicsPipelineDesc::mesh(std::move(pipelineName),
                                                     std::move(vertexInput));
    desc.pipeline.disableDepth();
    return desc;
  }

  [[nodiscard]] static auto offscreen(std::string pipelineName, uint32_t width,
                                      uint32_t height, VkFormat colorFormat,
                                      VkFormat depthFormat,
                                      pipe::VertexInputDesc vertexInputDesc)
      -> RasterPassDesc {
    RasterPassDesc desc{};
    desc.target = pipe::OffscreenTargetDesc::sampledColorDepth(
        {width, height}, colorFormat, depthFormat);
    desc.pipeline = pipe::GraphicsPipelineDesc::mesh(
        std::move(pipelineName), std::move(vertexInputDesc));
    return desc;
  }

  [[nodiscard]] static auto
  offscreen(std::string pipelineName, VkExtent2D extent2D, VkFormat colorFormat,
            VkFormat depthFormat, pipe::VertexInputDesc vertexInputDesc)
      -> RasterPassDesc {
    return RasterPassDesc::offscreen(pipelineName, extent2D.width,
                                     extent2D.height, colorFormat, depthFormat,
                                     vertexInputDesc);
  }

  [[nodiscard]] static auto
  shadowMap(std::string pipelineName, uint32_t width, uint32_t height,
            VkFormat depthFormat, pipe::VertexInputDesc vertexInputDesc,
            float depthBiasConstant = 1.25F, float depthBiasSlope = 1.75F,
            VkCullModeFlags shadowCullMode = VK_CULL_MODE_BACK_BIT,
            VkCompareOp compareOp = VK_COMPARE_OP_LESS) -> RasterPassDesc {
    RasterPassDesc desc{};
    desc.target =
        pipe::OffscreenTargetDesc::shadowMap({width, height}, depthFormat);
    desc.pipeline = pipe::GraphicsPipelineDesc::shadowMap(
        std::move(pipelineName), std::move(vertexInputDesc), depthBiasConstant,
        depthBiasSlope, shadowCullMode, compareOp);
    desc.clearDepth();
    return desc;
  }

  [[nodiscard]] static auto
  shadowMap(std::string pipelineName, VkExtent2D extent2D, VkFormat depthFormat,
            pipe::VertexInputDesc vertexInputDesc,
            float depthBiasConstant = 1.25F, float depthBiasSlope = 1.75F,
            VkCullModeFlags shadowCullMode = VK_CULL_MODE_BACK_BIT,
            VkCompareOp compareOp = VK_COMPARE_OP_LESS) -> RasterPassDesc {
    return RasterPassDesc::shadowMap(pipelineName, extent2D.width,
                                     extent2D.height, depthFormat,
                                     vertexInputDesc, depthBiasConstant,
                                     depthBiasSlope, shadowCullMode, compareOp);
  }
};

class RasterPass final : public GraphicsPass, public RenderTargetCapability {
public:
  explicit RasterPass(Executor &executor, const core::Device &device);
  ~RasterPass() override;

  RasterPass(const RasterPass &) = delete;
  auto operator=(const RasterPass &) -> RasterPass & = delete;

  void update(const RasterPassDesc &desc);
  auto mesh(const scene::IMesh &mesh, uint32_t instanceCount = 1)
      -> RasterPass &;

  [[nodiscard]] auto target(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget & override;

private:
  void create() override;
  void destroy() noexcept override;
  void record() override;

  RasterPassDesc desc_{};
  std::unique_ptr<pipe::OffscreenTarget> target_{};
  std::vector<std::pair<std::reference_wrapper<const scene::IMesh>, uint32_t>>
      meshes_{};

  // helpers
  void validate(const RasterPassDesc &desc) const;
};

} // namespace vkr::exec
