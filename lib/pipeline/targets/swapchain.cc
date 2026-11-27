#include "vkr/pipeline/targets/swapchain.hh"
#include "vkr/logger.hh"

namespace vkr::pipe {

SwapchainTarget::SwapchainTarget(const core::Device &device,
                                 const core::Swapchain &swapchain)
    : device_(device), swapchain_(swapchain) {}

SwapchainTarget::~SwapchainTarget() { destory(); }

void SwapchainTarget::create() {
  destory();

  const auto &images = swapchain_.images();
  if (images.empty()) {
    VKR_RES_ERROR("SwapchainTarget has no swapchain images");
  }

  color_image_views_.reserve(images.size());
  for (auto image : images) {
    auto imageView = std::make_unique<res::ImageView>(device_);
    imageView->update(res::ImageViewDesc::color2D(image, swapchain_.format()));
    color_image_views_.push_back(std::move(imageView));
  }

  if (desc_.depth) {
    DepthAttachmentDesc depthDesc = *desc_.depth;
    depthDesc.width = swapchain_.width();
    depthDesc.height = swapchain_.height();

    if (depthDesc.format == VK_FORMAT_UNDEFINED) {
      VKR_RES_ERROR("SwapchainTarget depth attachment has undefined format");
    }

    depth_ = std::make_unique<DepthAttachment>(device_);
    depth_->update(depthDesc);
  }

  VKR_RES_INFO("SwapchainTarget created: extent={}x{}, images={}, depth={}",
               swapchain_.width(), swapchain_.height(), imageCount(),
               depth_ ? "yes" : "no");
}

void SwapchainTarget::destory() {
  depth_.reset();
  color_image_views_.clear();
}

void SwapchainTarget::update(const SwapchainTargetDesc &desc) {
  desc_ = desc;
  create();
}

auto SwapchainTarget::imageViews() const -> std::vector<VkImageView> {
  std::vector<VkImageView> views{};
  views.reserve(color_image_views_.size());

  for (const auto &imageView : color_image_views_) {
    views.push_back(imageView->imageView());
  }

  return views;
}

auto SwapchainTarget::attachmentViews(size_t imageIndex) const
    -> std::vector<VkImageView> {
  std::vector<VkImageView> views{};
  views.reserve(depth_ ? 2 : 1);

  views.push_back(imageView(imageIndex));

  if (depth_) {
    views.push_back(depth_->imageView());
  }

  return views;
}

auto SwapchainTarget::attachmentViews() const
    -> std::vector<std::vector<VkImageView>> {
  std::vector<std::vector<VkImageView>> views{};
  views.reserve(imageCount());

  for (size_t i = 0; i < imageCount(); ++i) {
    views.push_back(attachmentViews(i));
  }

  return views;
}

} // namespace vkr::pipe
