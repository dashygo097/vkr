#include "vulkgraph/pipeline/targets/offscreen.hh"
#include "vulkgraph/logger.hh"

namespace vulkgraph::pipe {

auto OffscreenTargetDesc::isValid() const noexcept -> bool {
  if ((!color && !depthStencil) ||
      (color && (!color->isValid() ||
                 (color->usage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) == 0)) ||
      (depthStencil && (!depthStencil->isValid() ||
                        (depthStencil->usage &
                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT) == 0))) {
    return false;
  }
  return !color || !depthStencil ||
         (color->extent.width == depthStencil->extent.width &&
          color->extent.height == depthStencil->extent.height);
}

auto OffscreenTargetDesc::colorOnly(VkExtent2D extent, VkFormat format)
    -> OffscreenTargetDesc {
  return {.color = AttachmentDesc::color(extent, format)};
}

auto OffscreenTargetDesc::sampledColorOnly(VkExtent2D extent, VkFormat format)
    -> OffscreenTargetDesc {
  return {.color = AttachmentDesc::color(extent, format).sampled()};
}

auto OffscreenTargetDesc::sampledColorDepth(VkExtent2D extent, VkFormat color,
                                            VkFormat depth)
    -> OffscreenTargetDesc {
  return {.color = AttachmentDesc::color(extent, color).sampled(),
          .depthStencil = AttachmentDesc::depthStencil(extent, depth)};
}

auto OffscreenTargetDesc::shadowMap(VkExtent2D extent, VkFormat format)
    -> OffscreenTargetDesc {
  return {.depthStencil =
              AttachmentDesc::depthStencil(extent, format).sampled()};
}

void OffscreenTarget::update(const OffscreenTargetDesc &desc) {
  if (!desc.isValid()) {
    VULKGRAPH_PIPE_ERROR(
        "OffscreenTarget requires valid attachments with matching extents");
  }

  std::unique_ptr<Attachment> color;
  std::unique_ptr<Attachment> depthStencil;
  if (desc.color) {
    color = std::make_unique<Attachment>(device_);
    color->update(*desc.color);
  }
  if (desc.depthStencil) {
    depthStencil = std::make_unique<Attachment>(device_);
    depthStencil->update(*desc.depthStencil);
  }
  desc_ = desc;
  color_ = std::move(color);
  depth_stencil_ = std::move(depthStencil);
}

void OffscreenTarget::destroy() noexcept {
  depth_stencil_.reset();
  color_.reset();
}

auto OffscreenTarget::color() const -> const Attachment & {
  if (!color_) {
    VULKGRAPH_PIPE_ERROR("OffscreenTarget has no color attachment");
  }
  return *color_;
}

auto OffscreenTarget::depthStencil() const -> const Attachment & {
  if (!depth_stencil_) {
    VULKGRAPH_PIPE_ERROR("OffscreenTarget has no depth/stencil attachment");
  }
  return *depth_stencil_;
}

} // namespace vulkgraph::pipe
