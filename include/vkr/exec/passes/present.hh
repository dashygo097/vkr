#pragma once

#include "vkr/exec/pass.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/descriptors/pool.hh"
#include "vkr/pipeline/descriptors/set.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/targets/swapchain.hh"

namespace vkr::exec {

class Executor;
class Presentation;

class PresentPass final : public Pass {
public:
  explicit PresentPass(Executor &executor, const Presentation &presentation,
                       const core::Device &device, const Pass &source);

private:
  [[nodiscard]] auto requiredQueueFlags() const noexcept
      -> VkQueueFlags override {
    return VK_QUEUE_GRAPHICS_BIT;
  }

  void create() override;
  void destroy() noexcept override;
  void record() override;
  [[nodiscard]] auto dependencies() const
      -> std::vector<std::reference_wrapper<const Pass>> override;

  // dependencies
  Executor &executor_;
  const Presentation &presentation_;
  const core::Device &device_;
  const Pass &source_;

  // components
  pipe::SwapchainTarget target_;
  pipe::DescriptorSetLayout descriptor_layout_;
  pipe::DescriptorPool descriptor_pool_;
  std::vector<pipe::DescriptorSet> descriptor_sets_{};
  pipe::GraphicsPipeline pipeline_;
};

} // namespace vkr::exec
