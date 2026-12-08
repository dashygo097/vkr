#include "vulkgraph/pipeline/targets/swapchain.hh"
#include "vulkgraph/logger.hh"

namespace vulkgraph::pipe {

void SwapchainTarget::update(const SwapchainTargetDesc &desc) {
  const auto &images = swapchain_.images();
  if (images.empty()) {
    VULKGRAPH_PIPE_ERROR("SwapchainTarget requires a created swapchain");
  }

  std::vector<std::unique_ptr<res::ImageView>> views;
  views.reserve(images.size());
  for (const auto image : images) {
    auto view = std::make_unique<res::ImageView>(device_);
    view->update(res::ImageViewDesc::color2D(image, format()));
    views.push_back(std::move(view));
  }

  std::unique_ptr<Attachment> depthStencil;
  if (desc.depthStencil) {
    auto attachment = *desc.depthStencil;
    attachment.extent = extent();
    if ((attachment.usage & VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) == 0) {
      VULKGRAPH_PIPE_ERROR(
          "SwapchainTarget requires a depth/stencil format and usage");
    }
    depthStencil = std::make_unique<Attachment>(device_);
    depthStencil->update(attachment);
  }
  desc_ = desc;
  views_ = std::move(views);
  depth_stencil_ = std::move(depthStencil);
  view_swapchain_ = swapchain_.swapchain();
}

void SwapchainTarget::destroy() noexcept {
  depth_stencil_.reset();
  views_.clear();
  view_swapchain_ = VK_NULL_HANDLE;
}

auto SwapchainTarget::imageView(size_t index) const -> VkImageView {
  if (view_swapchain_ == VK_NULL_HANDLE ||
      view_swapchain_ != swapchain_.swapchain()) {
    VULKGRAPH_PIPE_ERROR(
        "SwapchainTarget views must be created for the current swapchain");
  }
  return views_.at(index)->imageView();
}

auto SwapchainTarget::colorInfo(size_t index) const
    -> VkRenderingAttachmentInfo {
  VkRenderingAttachmentInfo info{};
  info.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  info.imageView = imageView(index);
  info.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  info.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
  info.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  info.clearValue.color = desc_.colorClear;
  return info;
}

auto SwapchainTarget::depthStencil() const -> const Attachment & {
  if (!depth_stencil_) {
    VULKGRAPH_PIPE_ERROR("SwapchainTarget has no depth/stencil attachment");
  }
  return *depth_stencil_;
}

} // namespace vulkgraph::pipe
