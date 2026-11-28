#pragma once

#include "vkr/core/command/pool.hh"
#include "vkr/core/device.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/render/passes/graphics.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace vkr::exec {

struct FullscreenPassDesc {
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
               VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT)
      -> FullscreenPassDesc & {
    layout(setIndex).uniform(binding, stages);
    return *this;
  }

  auto texture(uint32_t setIndex, uint32_t binding,
               VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT)
      -> FullscreenPassDesc & {
    layout(setIndex).texture(binding, stages);
    return *this;
  }

  auto clearColor(float r, float g, float b, float a) -> FullscreenPassDesc & {
    colorClear = {{r, g, b, a}};
    return *this;
  }

  auto clearDepth(float depthValue = 1.0f, uint32_t stencil = 0)
      -> FullscreenPassDesc & {
    depthClear = {depthValue, stencil};
    return *this;
  }

  [[nodiscard]] static auto offscreen(uint32_t width, uint32_t height,
                                      VkFormat format) -> FullscreenPassDesc {
    FullscreenPassDesc desc{};
    desc.target = pipe::OffscreenTargetDesc::colorOnly({width, height}, format);
    desc.pipeline = pipe::GraphicsPipelineDesc::fullscreen("fullscreen");
    return desc;
  }

  [[nodiscard]] static auto offscreen(VkExtent2D extent2D, VkFormat format)
      -> FullscreenPassDesc {
    return FullscreenPassDesc::offscreen(extent2D.width, extent2D.height,
                                         format);
  }

  [[nodiscard]] static auto sampledOffscreen(uint32_t width, uint32_t height,
                                             VkFormat format)
      -> FullscreenPassDesc {
    FullscreenPassDesc desc{};
    desc.target =
        pipe::OffscreenTargetDesc::sampledColorOnly({width, height}, format);
    desc.pipeline = pipe::GraphicsPipelineDesc::fullscreen("fullscreen");
    return desc;
  }

  [[nodiscard]] static auto sampledOffscreen(VkExtent2D extent2D,
                                             VkFormat format)
      -> FullscreenPassDesc {
    return FullscreenPassDesc::sampledOffscreen(extent2D.width, extent2D.height,
                                                format);
  }

  [[nodiscard]] static auto postProcess(std::string pipelineName,
                                        uint32_t width, uint32_t height,
                                        VkFormat format) -> FullscreenPassDesc {
    FullscreenPassDesc desc{};
    desc.target =
        pipe::OffscreenTargetDesc::sampledColorOnly({width, height}, format);
    desc.pipeline =
        pipe::GraphicsPipelineDesc::fullscreen(std::move(pipelineName));
    desc.clearColor(0.0F, 0.0F, 0.0F, 1.0F);
    return desc;
  }

  [[nodiscard]] static auto postProcess(std::string pipelineName,
                                        VkExtent2D extent2D, VkFormat format)
      -> FullscreenPassDesc {
    return FullscreenPassDesc::postProcess(pipelineName, extent2D.width,
                                           extent2D.height, format);
  }
};

class FullscreenPass : public GraphicsPass, public RenderTargetCapability {
public:
  explicit FullscreenPass(RenderExecutor &executor, const core::Device &device);
  ~FullscreenPass() override;

  FullscreenPass(const FullscreenPass &) = delete;
  auto operator=(const FullscreenPass &) -> FullscreenPass & = delete;

  void create() override;
  void destroy() noexcept override;
  void update(const FullscreenPassDesc &desc);
  void record() override;

  [[nodiscard]] auto target(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget & override;

private:
  // dependencies

  // components
  FullscreenPassDesc desc_{};
  std::unique_ptr<pipe::OffscreenTarget> target_{};

  // helpers
  void validate(const FullscreenPassDesc &desc) const;
};

} // namespace vkr::exec
