#include "vkr/exec/passes/feedback_fullscreen.hh"
#include "vkr/exec/executor.hh"
#include "vkr/logger.hh"

namespace vkr::exec {

FeedbackFullscreenPass::FeedbackFullscreenPass(Executor &executor,
                                               const core::Device &device)
    : GraphicsPass(executor, device) {}

FeedbackFullscreenPass::~FeedbackFullscreenPass() { destroy(); }

void FeedbackFullscreenPass::create() {
  validate(desc_);
  destroy();

  target_ = std::make_unique<pipe::FrameHistoryTarget>(device_);
  target_->update({desc_.target, executor_.framesInFlight()});

  auto pipeline = desc_.pipeline;
  pipeline.rendering(target_->desc().target);
  createGraphics(std::move(pipeline), desc_.descriptorLayouts);
}

void FeedbackFullscreenPass::destroy() noexcept {
  destroyGraphics();
  target_.reset();
  history_initialized_ = false;
}

void FeedbackFullscreenPass::update(const FeedbackFullscreenPassDesc &desc) {
  ensureConfigurable();
  if (target_ || pipeline_) {
    VKR_EXEC_ERROR(
        "FeedbackFullscreenPass '{}' must be destroyed before updating its "
        "configuration",
        name());
  }
  validate(desc);
  configureDescriptors(desc.descriptorLayouts.size());
  desc_ = desc;
}

void FeedbackFullscreenPass::record() {
  if (!target_) {
    VKR_EXEC_ERROR("FeedbackFullscreenPass '{}' recorded before create",
                   name());
  }

  const uint32_t frameIndex = executor_.frameIndex();
  const auto &writeTarget = target_->current(frameIndex);

  executor_.beginProfileScope(name());
  if (!history_initialized_) {
    executor_.beginRendering(target_->previous(frameIndex), desc_.colorClear,
                             desc_.depthClear);
    executor_.endRendering();
    history_initialized_ = true;
  } else if (executor_.framesInFlight() == 1) {
    copyHistory();
  }
  executor_.beginRendering(writeTarget, desc_.colorClear, desc_.depthClear);
  executor_.setViewportAndScissor(writeTarget.extent());

  if (pipeline_ && pipeline_->valid()) {
    bindPipeline();
    executor_.drawFullscreenTriangle();
  }

  executor_.endRendering();
  executor_.endProfileScope();
}

auto FeedbackFullscreenPass::history(uint32_t set, uint32_t binding,
                                     VkImageAspectFlagBits aspect,
                                     VkShaderStageFlags stages)
    -> FeedbackFullscreenPass & {
  sample(*this, set, binding, aspect, stages);
  return *this;
}

auto FeedbackFullscreenPass::target() const -> const pipe::OffscreenTarget & {
  return target(executor_.frameIndex());
}

auto FeedbackFullscreenPass::target(uint32_t frameIndex) const
    -> const pipe::OffscreenTarget & {
  if (!target_) {
    VKR_EXEC_ERROR("FeedbackFullscreenPass '{}' target requested before "
                   "create",
                   name());
  }

  return target_->current(frameIndex);
}

auto FeedbackFullscreenPass::historyTarget() const
    -> const pipe::OffscreenTarget & {
  return historyTarget(executor_.frameIndex());
}

auto FeedbackFullscreenPass::historyTarget(uint32_t frameIndex) const
    -> const pipe::OffscreenTarget & {
  if (!target_) {
    VKR_EXEC_ERROR("FeedbackFullscreenPass '{}' history target requested "
                   "before create",
                   name());
  }

  return target_->previous(frameIndex);
}

void FeedbackFullscreenPass::copyHistory() {
  // Capture the previous output after downstream passes have finished with it.
  // The output view stays fixed for descriptors when there is one frame slot.
  const auto &output = target_->current(0);
  const auto &history = target_->previous(0);
  const auto copy = [&](VkImage source, VkImage destination,
                        VkImageAspectFlags aspects, VkImageLayout layout) {
    const VkImageSubresourceRange range{aspects, 0, 1, 0, 1};
    executor_.transitionImage(source, range, layout,
                              VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    executor_.transitionImage(destination, range, layout,
                              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    for (const auto aspect :
         {VK_IMAGE_ASPECT_COLOR_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
          VK_IMAGE_ASPECT_STENCIL_BIT}) {
      if ((aspects & aspect) == 0) {
        continue;
      }
      VkImageCopy region{};
      region.srcSubresource = {static_cast<VkImageAspectFlags>(aspect), 0, 0,
                               1};
      region.dstSubresource = region.srcSubresource;
      region.extent = {output.extent().width, output.extent().height, 1};
      vkCmdCopyImage(executor_.commandBuffer(), source,
                     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination,
                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    }
    executor_.transitionImage(source, range,
                              VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, layout);
    executor_.transitionImage(destination, range,
                              VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, layout);
  };
  if (output.hasColor()) {
    copy(output.color().image(), history.color().image(),
         VK_IMAGE_ASPECT_COLOR_BIT, output.color().outputLayout());
  }
  if (output.hasDepthStencil() &&
      output.depthStencil().desc().outputStoreOp() ==
          VK_ATTACHMENT_STORE_OP_STORE) {
    copy(output.depthStencil().image(), history.depthStencil().image(),
         output.depthStencil().aspects(), output.depthStencil().outputLayout());
  }
}

void FeedbackFullscreenPass::validate(
    const FeedbackFullscreenPassDesc &desc) const {
  if (!desc.target.isValid()) {
    VKR_EXEC_ERROR(
        "FeedbackFullscreenPass '{}' has an invalid target descriptor", name());
  }
  if (!desc.pipeline.isValid()) {
    VKR_EXEC_ERROR(
        "FeedbackFullscreenPass '{}' has an invalid pipeline descriptor",
        name());
  }
}

} // namespace vkr::exec
