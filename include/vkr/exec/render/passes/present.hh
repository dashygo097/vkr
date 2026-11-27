#pragma once

#include "vkr/exec/capability.hh"
#include "vkr/exec/pass.hh"
#include "vkr/exec/render/framebuffers.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/descriptors/pool.hh"
#include "vkr/pipeline/descriptors/set.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/render_pass.hh"
#include "vkr/pipeline/targets/swapchain.hh"

namespace vkr::exec {

class RenderExecutor;

class PresentPass final : public Pass, public PresentCapability {
public:
  explicit PresentPass(RenderExecutor &executor, const core::Device &device,
                       const core::Swapchain &swapchain, const Pass &source);

  void create() override;
  void destroy() noexcept override;
  void record() override;
  void present() override;
  [[nodiscard]] auto dependencies() const
      -> std::vector<std::reference_wrapper<const Pass>> override;

private:
  // dependencies
  RenderExecutor &executor_;
  const core::Device &device_;
  const Pass &source_;

  // components
  pipe::SwapchainTarget target_;
  pipe::RenderPass render_pass_;
  Framebuffers framebuffers_;
  pipe::DescriptorSetLayout descriptor_layout_;
  pipe::DescriptorPool descriptor_pool_;
  std::vector<pipe::DescriptorSet> descriptor_sets_{};
  pipe::GraphicsPipeline pipeline_;
};

} // namespace vkr::exec
