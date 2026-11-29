#pragma once

#include "vkr/core/command/buffer.hh"
#include "vkr/core/command/pool.hh"
#include "vkr/core/device.hh"
#include "vkr/core/swapchain.hh"
#include "vkr/core/sync/fence.hh"
#include "vkr/core/sync/semaphore.hh"
#include "vkr/exec/profiler.hh"
#include "vkr/pipeline/descriptors/set.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/scene/geometry/index_buffer.hh"
#include "vkr/scene/geometry/vertex_buffer.hh"
#include <functional>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace vkr::pipe {
class Attachment;
class OffscreenTarget;
class SwapchainTarget;
} // namespace vkr::pipe

namespace vkr::res {
class Buffer;
class BufferSlice;
} // namespace vkr::res

namespace vkr::exec {

class RenderExecutor {
public:
  explicit RenderExecutor(const core::Device &device,
                          const core::Swapchain &swapchain,
                          const core::CommandPool &commandPool,
                          uint32_t framesInFlight);
  ~RenderExecutor();

  RenderExecutor(const RenderExecutor &) = delete;
  auto operator=(const RenderExecutor &) -> RenderExecutor & = delete;

  auto beginFrame(uint64_t acquireTimeout = UINT64_MAX) -> bool;
  void submitFrame();
  void presentFrame();
  void endFrame();
  void wait();
  void setProfiler(Profiler &profiler) noexcept;
  void clearProfiler() noexcept;

  [[nodiscard]] auto swapchainOutOfDate() const noexcept -> bool {
    return swapchain_out_of_date_;
  }

  [[nodiscard]] auto surfaceLost() const noexcept -> bool {
    return surface_lost_;
  }

  [[nodiscard]] auto consumeSwapchainOutOfDate() noexcept -> bool {
    const bool outOfDate = swapchain_out_of_date_;
    swapchain_out_of_date_ = false;
    return outOfDate;
  }

  [[nodiscard]] auto commandBuffer() const -> VkCommandBuffer {
    ensureRecording("commandBuffer");
    return command_buffers_[frame_index_].buffer();
  }

  [[nodiscard]] auto frameIndex() const noexcept -> uint32_t {
    return frame_index_;
  }

  [[nodiscard]] auto imageIndex() const noexcept -> uint32_t {
    return image_index_;
  }

  [[nodiscard]] auto currentFrameIndex() const noexcept -> uint32_t {
    return current_frame_;
  }

  [[nodiscard]] auto framesInFlight() const noexcept -> uint32_t;

  void beginRendering(const VkRenderingInfo &info);
  void beginRendering(const pipe::OffscreenTarget &target,
                      VkClearColorValue color = {{0.0f, 0.0f, 0.0f, 1.0f}},
                      VkClearDepthStencilValue depthStencil = {1.0f, 0},
                      VkAttachmentLoadOp loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                      VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT |
                                                   VK_IMAGE_ASPECT_DEPTH_BIT |
                                                   VK_IMAGE_ASPECT_STENCIL_BIT);
  void beginRendering(const pipe::SwapchainTarget &target,
                      VkClearColorValue color = {{0.0f, 0.0f, 0.0f, 1.0f}},
                      VkClearDepthStencilValue depthStencil = {1.0f, 0});
  void endRendering();

  void transitionImage(VkImage image, VkImageSubresourceRange range,
                       VkImageLayout oldLayout, VkImageLayout newLayout);

  void barrier(VkPipelineStageFlags sourceStage, VkAccessFlags sourceAccess,
               VkPipelineStageFlags destinationStage,
               VkAccessFlags destinationAccess);
  void barrier(const res::Buffer &buffer, VkPipelineStageFlags sourceStage,
               VkAccessFlags sourceAccess,
               VkPipelineStageFlags destinationStage,
               VkAccessFlags destinationAccess);
  void barrier(const res::BufferSlice &slice, VkPipelineStageFlags sourceStage,
               VkAccessFlags sourceAccess,
               VkPipelineStageFlags destinationStage,
               VkAccessFlags destinationAccess);

  void bindPipeline(const pipe::GraphicsPipeline &pipeline);
  void bindPipeline(const pipe::GraphicsPipeline &pipeline,
                    pipe::DescriptorSet &set, uint32_t setIndex);
  void bindPipeline(const pipe::GraphicsPipeline &pipeline,
                    std::vector<pipe::DescriptorSet> &sets);
  void setViewportAndScissor(VkExtent2D extent);

  void bindVertexBuffer(uint32_t binding, const scene::IVertexBuffer &buffer,
                        VkDeviceSize offset = 0);
  void drawIndexed(const scene::IndexBuffer &indexBuffer,
                   uint32_t instanceCount = 1, uint32_t firstInstance = 0);
  void drawFullscreenTriangle();
  void beginProfileScope(std::string_view name);
  void endProfileScope();

private:
  // dependencies
  const core::Device &device_;
  const core::Swapchain &swapchain_;
  const core::CommandPool &command_pool_;
  std::optional<std::reference_wrapper<Profiler>> profiler_{};

  // components
  std::vector<core::Semaphore> image_available_{};
  std::vector<core::Semaphore> render_finished_{};
  std::vector<core::Fence> in_flight_{};
  std::vector<
      std::vector<std::shared_ptr<const pipe::GraphicsPipeline::Version>>>
      pipelines_{};
  std::vector<core::CommandBuffer> command_buffers_;
  std::vector<bool> pending_frames_{};

  // state
  uint32_t current_frame_{0};
  uint32_t image_index_{0};
  uint32_t frame_index_{0};
  std::vector<VkDescriptorSet> bound_descriptors_{};
  bool frame_active_{false};
  bool frame_submitted_{false};
  bool frame_presented_{false};
  bool swapchain_out_of_date_{false};
  bool surface_lost_{false};
  bool rendering_active_{false};
  std::vector<VkImageMemoryBarrier> rendering_end_barriers_{};
  bool presentation_pending_{false};

  // helpers
  void ensureFrameActive(std::string_view op) const;
  void ensureFrameInactive(std::string_view op) const;
  void ensureRecording(std::string_view op) const;

  [[nodiscard]] auto imageAccess(VkImageLayout layout) const noexcept
      -> std::pair<VkPipelineStageFlags, VkAccessFlags>;
  void transitionImage(VkImageMemoryBarrier barrier,
                       VkImageLayout previousLayout);
  void beginTargetRendering(
      VkExtent2D extent, VkImage colorImage, VkImageLayout colorOutputLayout,
      const VkRenderingAttachmentInfo &color,
      const std::optional<std::reference_wrapper<const pipe::Attachment>>
          &depth,
      VkClearDepthStencilValue depthClear,
      VkImageAspectFlags aspects = VK_IMAGE_ASPECT_DEPTH_BIT |
                                   VK_IMAGE_ASPECT_STENCIL_BIT);

  auto acquireNextImage(uint32_t &imageIndex, uint64_t timeout) -> bool;
  void submitCommandBuffer();
  void present(uint32_t imageIndex);
};

} // namespace vkr::exec
