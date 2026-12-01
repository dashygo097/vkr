#pragma once

#include "vkr/core/sync/semaphore.hh"
#include <optional>
#include <vector>

namespace vkr::core {
class Swapchain;
} // namespace vkr::core

namespace vkr::exec {

class Executor;

class Presentation {
public:
  Presentation(Executor &executor, const core::Swapchain &swapchain);
  ~Presentation();

  Presentation(const Presentation &) = delete;
  auto operator=(const Presentation &) -> Presentation & = delete;

  [[nodiscard]] auto acquire(uint64_t timeout = UINT64_MAX) -> VkResult;
  [[nodiscard]] auto present() -> VkResult;
  [[nodiscard]] auto imageIndex() const -> uint32_t;
  [[nodiscard]] auto swapchain() const noexcept -> const core::Swapchain & {
    return swapchain_;
  }

private:
  Executor &executor_;
  const core::Swapchain &swapchain_;
  std::vector<core::Semaphore> image_available_{};
  std::vector<core::Semaphore> render_finished_{};
  std::optional<uint32_t> image_index_{};
  bool presentation_pending_{false};
};

} // namespace vkr::exec
