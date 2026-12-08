#pragma once

#include "vulkgraph/core/command/pool.hh"
#include "vulkgraph/core/device.hh"
#include "vulkgraph/resource/buffer.hh"
#include <vector>

namespace vulkgraph::scene {

class IndexBuffer {
public:
  explicit IndexBuffer(const core::Device &device,
                       const core::CommandPool &commandPool);
  ~IndexBuffer() = default;

  IndexBuffer(const IndexBuffer &) = delete;
  auto operator=(const IndexBuffer &) -> IndexBuffer & = delete;

  IndexBuffer(IndexBuffer &&other) noexcept = delete;
  auto operator=(IndexBuffer &&other) noexcept -> IndexBuffer & = delete;

  void create();
  void destroy();
  void update(const std::vector<uint16_t> &indices);

  [[nodiscard]] auto indices() const noexcept -> const std::vector<uint16_t> & {
    return indices_;
  }
  [[nodiscard]] auto maxIndex() const noexcept -> uint16_t {
    return max_index_;
  }
  [[nodiscard]] auto buffer() const noexcept -> VkBuffer {
    return target_.buffer();
  }
  [[nodiscard]] auto bufferMemory() const noexcept -> VkDeviceMemory {
    return target_.memory();
  }

private:
  // components
  const core::Device &device_;
  const core::CommandPool &command_pool_;

  // dependencies
  std::vector<uint16_t> indices_{};
  uint16_t max_index_{0};
  res::Buffer target_;
};
} // namespace vulkgraph::scene
