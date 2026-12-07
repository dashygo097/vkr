#include "vkr/exec/presentation.hh"
#include "vkr/core/swapchain.hh"
#include "vkr/exec/executor.hh"
#include "vkr/logger.hh"

namespace vkr::exec {

Presentation::Presentation(Executor &executor, const core::Swapchain &swapchain)
    : executor_(executor), swapchain_(swapchain) {
  const auto &device = executor_.device_;
  if (!(executor_.queueFlags() & VK_QUEUE_GRAPHICS_BIT) ||
      !device.supportsPresent() || swapchain_.imageCount() == 0) {
    VKR_EXEC_ERROR("Presentation requires a graphics queue and a swapchain");
  }

  image_available_.reserve(executor_.framesInFlight());
  for (uint32_t i = 0; i < executor_.framesInFlight(); ++i) {
    image_available_.emplace_back(device);
  }
  render_finished_.reserve(swapchain_.imageCount());
  for (size_t i = 0; i < swapchain_.imageCount(); ++i) {
    render_finished_.emplace_back(device);
  }
}

Presentation::~Presentation() {
  if (presentation_pending_) {
    executor_.waitForPendingSubmissions();
    vkQueueWaitIdle(executor_.device_.presentQueue());
  }
}

auto Presentation::acquire(uint64_t timeout) -> VkResult {
  if (image_index_) {
    VKR_EXEC_ERROR("Present the acquired image before acquiring another one");
  }
  executor_.waitForFrame();
  uint32_t index = 0;
  const auto result = vkAcquireNextImageKHR(
      executor_.device_.device(), swapchain_.swapchain(), timeout,
      image_available_.at(executor_.frameSlot()).semaphore(), VK_NULL_HANDLE,
      &index);
  if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR) {
    image_index_ = index;
    executor_.beginRecording();
  }
  return result;
}

auto Presentation::present() -> VkResult {
  const auto index = imageIndex();
  const auto available = image_available_.at(executor_.frameSlot()).semaphore();
  const auto finished = render_finished_.at(index).semaphore();
  const VkPipelineStageFlags waitStages =
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo synchronization{};
  synchronization.waitSemaphoreCount = 1;
  synchronization.pWaitSemaphores = &available;
  synchronization.pWaitDstStageMask = &waitStages;
  synchronization.signalSemaphoreCount = 1;
  synchronization.pSignalSemaphores = &finished;
  executor_.submit(synchronization);
  image_index_.reset();

  const auto swapchain = swapchain_.swapchain();
  VkPresentInfoKHR info{};
  info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  info.waitSemaphoreCount = 1;
  info.pWaitSemaphores = &finished;
  info.swapchainCount = 1;
  info.pSwapchains = &swapchain;
  info.pImageIndices = &index;
  presentation_pending_ = true;
  return vkQueuePresentKHR(executor_.device_.presentQueue(), &info);
}

auto Presentation::imageIndex() const -> uint32_t {
  if (!image_index_) {
    VKR_EXEC_ERROR("Presentation has no acquired image");
  }
  return *image_index_;
}

} // namespace vkr::exec
