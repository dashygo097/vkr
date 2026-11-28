#pragma once

#include "vkr/exec/capability.hh"
#include "vkr/exec/pass.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/descriptors/pool.hh"
#include "vkr/pipeline/descriptors/set.hh"
#include "vkr/pipeline/targets/swapchain.hh"
#include <vector>

namespace vkr::ui {
class UI;
}

namespace vkr::exec {

class RenderGraph;
class RenderExecutor;

class UiPass final : public Pass, public PresentCapability {
public:
  explicit UiPass(RenderExecutor &executor, const core::Device &device,
                  const core::Swapchain &swapchain, RenderGraph &graph,
                  ui::UI &ui);
  ~UiPass() override;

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
  RenderGraph &graph_;
  ui::UI &ui_;

  // components
  pipe::SwapchainTarget target_;
  pipe::DescriptorSetLayout viewport_layout_;
  pipe::DescriptorPool descriptor_pool_;
  std::vector<pipe::DescriptorSet> viewport_sets_{};
  bool created_{false};
};

} // namespace vkr::exec
