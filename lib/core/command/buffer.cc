#include "vkr/core/command/buffer.hh"
#include "vkr/core/command/pool.hh"
#include "vkr/logger.hh"
#include <utility>

namespace vkr::core {

CommandBuffer::CommandBuffer(const Device &device,
                             const CommandPool &commandPool) noexcept
    : device_(device), command_pool_(commandPool) {}

CommandBuffer::~CommandBuffer() { destroy(); }

CommandBuffer::CommandBuffer(CommandBuffer &&other) noexcept
    : device_(other.device_), command_pool_(other.command_pool_),
      vk_command_buffer_(
          std::exchange(other.vk_command_buffer_, VK_NULL_HANDLE)),
      completion_(std::move(other.completion_)),
      pending_(std::exchange(other.pending_, false)) {}

void CommandBuffer::begin(VkCommandBufferUsageFlags flags) {
  if (!valid() || pending_) {
    VKR_CORE_ERROR("Cannot begin an invalid or pending command buffer");
  }
  VkCommandBufferBeginInfo info{};
  info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  info.flags = flags;
  const auto result = vkBeginCommandBuffer(vk_command_buffer_, &info);
  if (result != VK_SUCCESS) {
    VKR_CORE_ERROR("Failed to begin command buffer. VkResult: {}",
                   static_cast<int>(result));
  }
}

void CommandBuffer::end() {
  if (!valid()) {
    VKR_CORE_ERROR("Cannot end an invalid command buffer");
  }
  const auto result = vkEndCommandBuffer(vk_command_buffer_);
  if (result != VK_SUCCESS) {
    VKR_CORE_ERROR("Failed to end command buffer. VkResult: {}",
                   static_cast<int>(result));
  }
}

void CommandBuffer::submit(const VkSubmitInfo &synchronization) {
  if (!valid() || pending_) {
    VKR_CORE_ERROR("Cannot submit an invalid or pending command buffer");
  }
  if (synchronization.commandBufferCount != 0 ||
      (synchronization.waitSemaphoreCount != 0 &&
       (!synchronization.pWaitSemaphores ||
        !synchronization.pWaitDstStageMask)) ||
      (synchronization.signalSemaphoreCount != 0 &&
       !synchronization.pSignalSemaphores)) {
    VKR_CORE_ERROR("Invalid command buffer submission synchronization");
  }

  if (completion_) {
    completion_->reset();
  } else {
    completion_.emplace(device_);
  }

  auto info = synchronization;
  info.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  info.commandBufferCount = 1;
  info.pCommandBuffers = &vk_command_buffer_;
  const auto result =
      vkQueueSubmit(command_pool_.queue(), 1, &info, completion_->fence());
  if (result != VK_SUCCESS) {
    VKR_CORE_ERROR("Failed to submit command buffer. VkResult: {}",
                   static_cast<int>(result));
  }
  pending_ = true;
}

void CommandBuffer::submitAndWait() {
  submit();
  if (const auto result = wait(); result != VK_SUCCESS) {
    VKR_CORE_ERROR("Failed to wait for command buffer. VkResult: {}",
                   static_cast<int>(result));
  }
}

auto CommandBuffer::wait() noexcept -> VkResult {
  if (!pending_) {
    return VK_SUCCESS;
  }
  const auto fence = completion_->fence();
  const auto result =
      vkWaitForFences(device_.device(), 1, &fence, VK_TRUE, UINT64_MAX);
  if (result == VK_SUCCESS) {
    pending_ = false;
  }
  return result;
}

void CommandBuffer::reset(VkCommandBufferResetFlags flags) {
  if (!valid()) {
    VKR_CORE_ERROR("Cannot reset an invalid command buffer");
  }
  if ((command_pool_.flags_ &
       VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT) == 0) {
    VKR_CORE_ERROR(
        "Command buffer reset requires a pool supporting individual resets");
  }
  if (const auto result = wait(); result != VK_SUCCESS) {
    VKR_CORE_ERROR(
        "Failed to wait before resetting command buffer. VkResult: {}",
        static_cast<int>(result));
  }
  const auto result = vkResetCommandBuffer(vk_command_buffer_, flags);
  if (result != VK_SUCCESS) {
    VKR_CORE_ERROR("Failed to reset command buffer. VkResult: {}",
                   static_cast<int>(result));
  }
}

void CommandBuffer::destroy() noexcept {
  if (valid()) {
    (void)wait();
    pending_ = false;
    vkFreeCommandBuffers(device_.device(), command_pool_.commandPool(), 1,
                         &vk_command_buffer_);
    vk_command_buffer_ = VK_NULL_HANDLE;
  }
  completion_.reset();
}

} // namespace vkr::core
