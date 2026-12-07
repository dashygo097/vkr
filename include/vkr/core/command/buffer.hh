#pragma once

#include "vkr/core/sync/fence.hh"
#include <optional>

namespace vkr::core {

class CommandPool;

class CommandBuffer {
public:
  explicit CommandBuffer(const Device &device,
                         const CommandPool &commandPool) noexcept;
  ~CommandBuffer();

  CommandBuffer(const CommandBuffer &) = delete;
  auto operator=(const CommandBuffer &) -> CommandBuffer & = delete;

  CommandBuffer(CommandBuffer &&other) noexcept;
  auto operator=(CommandBuffer &&) -> CommandBuffer & = delete;

  void begin(VkCommandBufferUsageFlags flags = 0);
  void end();

  void submit(const VkSubmitInfo &synchronization = {});
  [[nodiscard]] auto wait() noexcept -> VkResult;
  void submitAndWait();

  void reset(VkCommandBufferResetFlags flags = 0);
  void destroy() noexcept;

  [[nodiscard]] auto buffer() const noexcept -> VkCommandBuffer {
    return vk_command_buffer_;
  }

  [[nodiscard]] auto valid() const noexcept -> bool {
    return vk_command_buffer_ != VK_NULL_HANDLE;
  }

private:
  friend class CommandPool;

  // dependencies
  const Device &device_;
  const CommandPool &command_pool_;

  // components
  VkCommandBuffer vk_command_buffer_{VK_NULL_HANDLE};
  std::optional<Fence> completion_{};
  bool pending_{false};
};

} // namespace vkr::core
