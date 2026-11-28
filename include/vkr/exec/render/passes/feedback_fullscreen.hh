#pragma once

#include "vkr/exec/render/passes/graphics.hh"
#include "vkr/pipeline/targets/frame_history.hh"
#include <optional>
#include <string>
#include <utility>

namespace vkr::exec {

struct FeedbackFullscreenPassDesc {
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
      -> FeedbackFullscreenPassDesc & {
    layout(setIndex).uniform(binding, stages);
    return *this;
  }

  auto texture(uint32_t setIndex, uint32_t binding,
               VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT)
      -> FeedbackFullscreenPassDesc & {
    layout(setIndex).texture(binding, stages);
    return *this;
  }

  auto clearColor(float r, float g, float b, float a)
      -> FeedbackFullscreenPassDesc & {
    colorClear = {{r, g, b, a}};
    return *this;
  }

  auto clearDepth(float depthValue = 1.0f, uint32_t stencil = 0)
      -> FeedbackFullscreenPassDesc & {
    depthClear = {depthValue, stencil};
    return *this;
  }

  [[nodiscard]] static auto feedback(std::string pipelineName, uint32_t width,
                                     uint32_t height, VkFormat format)
      -> FeedbackFullscreenPassDesc {
    FeedbackFullscreenPassDesc desc{};
    desc.target =
        pipe::OffscreenTargetDesc::sampledColorOnly({width, height}, format);
    desc.pipeline =
        pipe::GraphicsPipelineDesc::fullscreen(std::move(pipelineName));
    desc.clearColor(0.0F, 0.0F, 0.0F, 1.0F);
    return desc;
  }

  [[nodiscard]] static auto feedback(std::string pipelineName,
                                     VkExtent2D extent2D, VkFormat format)
      -> FeedbackFullscreenPassDesc {
    return FeedbackFullscreenPassDesc::feedback(pipelineName, extent2D.width,
                                                extent2D.height, format);
  }
};

class FeedbackFullscreenPass final : public GraphicsPass,
                                     public RenderTargetCapability {
public:
  explicit FeedbackFullscreenPass(RenderExecutor &executor,
                                  const core::Device &device);
  ~FeedbackFullscreenPass() override;

  FeedbackFullscreenPass(const FeedbackFullscreenPass &) = delete;
  auto operator=(const FeedbackFullscreenPass &)
      -> FeedbackFullscreenPass & = delete;

  void create() override;
  void destroy() noexcept override;
  void update(const FeedbackFullscreenPassDesc &desc);
  void record() override;

  // Declares a sampled descriptor binding for this pass's previous output.
  void history(uint32_t set, uint32_t binding,
               VkImageAspectFlagBits aspect = VK_IMAGE_ASPECT_COLOR_BIT,
               VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT);

  [[nodiscard]] auto target() const -> const pipe::OffscreenTarget &;
  [[nodiscard]] auto target(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget & override;

  [[nodiscard]] auto historyTarget() const -> const pipe::OffscreenTarget &;
  [[nodiscard]] auto historyTarget(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget & override;

private:
  // dependencies

  // components
  FeedbackFullscreenPassDesc desc_{};
  std::unique_ptr<pipe::FrameHistoryTarget> target_{};
  bool history_initialized_{false};

  // helpers
  void validate(const FeedbackFullscreenPassDesc &desc) const;
  void copyHistory();
};

} // namespace vkr::exec
