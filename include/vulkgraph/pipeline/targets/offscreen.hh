#pragma once

#include "vulkgraph/core/device.hh"
#include "vulkgraph/pipeline/attachment.hh"

namespace vulkgraph::pipe {

struct OffscreenTargetDesc {
  std::optional<AttachmentDesc> color{};
  std::optional<AttachmentDesc> depthStencil{};
  VkClearColorValue colorClear{{0.0f, 0.0f, 0.0f, 1.0f}};
  VkClearDepthStencilValue depthClear{1.0f, 0};

  [[nodiscard]] auto isValid() const noexcept -> bool;
  [[nodiscard]] auto extent() const noexcept -> VkExtent2D {
    return color ? color->extent
                 : (depthStencil ? depthStencil->extent : VkExtent2D{});
  }

  [[nodiscard]] static auto colorOnly(VkExtent2D extent, VkFormat format)
      -> OffscreenTargetDesc;
  [[nodiscard]] static auto sampledColorOnly(VkExtent2D extent, VkFormat format)
      -> OffscreenTargetDesc;
  [[nodiscard]] static auto sampledColorDepth(VkExtent2D extent, VkFormat color,
                                              VkFormat depth)
      -> OffscreenTargetDesc;
  [[nodiscard]] static auto shadowMap(VkExtent2D extent,
                                      VkFormat format = VK_FORMAT_D32_SFLOAT)
      -> OffscreenTargetDesc;
};

class OffscreenTarget {
public:
  explicit OffscreenTarget(const core::Device &device) : device_(device) {}

  OffscreenTarget(const OffscreenTarget &) = delete;
  auto operator=(const OffscreenTarget &) -> OffscreenTarget & = delete;

  void update(const OffscreenTargetDesc &desc);
  void destroy() noexcept;

  [[nodiscard]] auto desc() const noexcept -> const OffscreenTargetDesc & {
    return desc_;
  }
  [[nodiscard]] auto extent() const noexcept -> VkExtent2D {
    return desc_.extent();
  }
  [[nodiscard]] auto hasColor() const noexcept -> bool {
    return color_ != nullptr;
  }
  [[nodiscard]] auto hasDepthStencil() const noexcept -> bool {
    return depth_stencil_ != nullptr;
  }
  [[nodiscard]] auto color() const -> const Attachment &;
  [[nodiscard]] auto depthStencil() const -> const Attachment &;

private:
  // dependencies
  const core::Device &device_;

  // components
  OffscreenTargetDesc desc_{};
  std::unique_ptr<Attachment> color_;
  std::unique_ptr<Attachment> depth_stencil_;
};

} // namespace vulkgraph::pipe
