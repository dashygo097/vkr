#pragma once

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

class Executor;
class Presentation;

class UiPass final : public Pass {
public:
  explicit UiPass(Executor &executor, const Presentation &presentation,
                  const core::Device &device, const Pass &source, ui::UI &ui);
  ~UiPass() override;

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
  ui::UI &ui_;

  // components
  pipe::SwapchainTarget target_;
  pipe::DescriptorSetLayout viewport_layout_;
  pipe::DescriptorPool descriptor_pool_;
  std::vector<pipe::DescriptorSet> viewport_sets_{};
  bool created_{false};
};

} // namespace vkr::exec
