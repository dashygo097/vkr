#pragma once

#include "vulkgraph/core/instance.hh"

namespace vulkgraph::core {

class Window;

class Surface {
public:
  explicit Surface(const Instance &instance, const Window &window);
  ~Surface();

  Surface(const Surface &) = delete;
  auto operator=(const Surface &) -> Surface & = delete;

  [[nodiscard]] auto surface() const noexcept -> VkSurfaceKHR {
    return surface_;
  }

private:
  // dependencies
  const Instance &instance_;

  // components
  VkSurfaceKHR surface_{VK_NULL_HANDLE};
};
} // namespace vulkgraph::core
