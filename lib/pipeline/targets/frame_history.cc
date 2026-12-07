#include "vkr/pipeline/targets/frame_history.hh"
#include "vkr/logger.hh"
#include <algorithm>

namespace vkr::pipe {

void FrameHistoryTarget::update(const FrameHistoryTargetDesc &desc) {
  if (desc.frameCount == 0 || !desc.target.isValid()) {
    VKR_PIPE_ERROR("FrameHistoryTarget requires a valid target and at least "
                   "one frame slot");
  }

  auto targetDesc = desc.target;
  if (desc.frameCount == 1) {
    constexpr auto transfer =
        VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (targetDesc.color) {
      targetDesc.color->usage |= transfer;
    }
    if (targetDesc.depthStencil && targetDesc.depthStencil->outputStoreOp() ==
                                       VK_ATTACHMENT_STORE_OP_STORE) {
      targetDesc.depthStencil->usage |= transfer;
    }
  }

  const auto count = std::max(2U, desc.frameCount);
  std::vector<std::unique_ptr<OffscreenTarget>> targets;
  targets.reserve(count);
  for (uint32_t index = 0; index < count; ++index) {
    auto target = std::make_unique<OffscreenTarget>(device_);
    target->update(targetDesc);
    targets.push_back(std::move(target));
  }
  desc_ = desc;
  targets_ = std::move(targets);
}

void FrameHistoryTarget::destroy() noexcept { targets_.clear(); }

auto FrameHistoryTarget::current(uint32_t frameSlot) const
    -> const OffscreenTarget & {
  if (frameSlot >= desc_.frameCount || targets_.empty()) {
    VKR_PIPE_ERROR("FrameHistoryTarget frame slot {} is unavailable",
                   frameSlot);
  }
  return *targets_[frameSlot];
}

auto FrameHistoryTarget::previous(uint32_t frameSlot) const
    -> const OffscreenTarget & {
  if (frameSlot >= desc_.frameCount || targets_.empty()) {
    VKR_PIPE_ERROR("FrameHistoryTarget frame slot {} is unavailable",
                   frameSlot);
  }
  return frameSlot == 0 ? *targets_.back() : *targets_[frameSlot - 1];
}

} // namespace vkr::pipe
