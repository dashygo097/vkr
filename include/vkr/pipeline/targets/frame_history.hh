#pragma once

#include "vkr/pipeline/targets/offscreen.hh"
#include <vector>

namespace vkr::pipe {

struct FrameHistoryTargetDesc {
  OffscreenTargetDesc target{};
  uint32_t frameCount{0};
};

class FrameHistoryTarget {
public:
  explicit FrameHistoryTarget(const core::Device &device) : device_(device) {}

  FrameHistoryTarget(const FrameHistoryTarget &) = delete;
  auto operator=(const FrameHistoryTarget &) -> FrameHistoryTarget & = delete;

  void update(const FrameHistoryTargetDesc &desc);
  void destroy() noexcept;

  [[nodiscard]] auto desc() const noexcept -> const FrameHistoryTargetDesc & {
    return desc_;
  }
  [[nodiscard]] auto current(uint32_t frameSlot) const
      -> const OffscreenTarget &;
  [[nodiscard]] auto previous(uint32_t frameSlot) const
      -> const OffscreenTarget &;

private:
  // dependencies
  const core::Device &device_;

  // components
  FrameHistoryTargetDesc desc_{};
  std::vector<std::unique_ptr<OffscreenTarget>> targets_;
};

} // namespace vkr::pipe
