#pragma once

#include "vkr/core/command/buffer.hh"
#include "vkr/core/command/pool.hh"
#include "vkr/core/device.hh"
#include "vkr/exec/profiler.hh"
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace vkr::pipe {
class Attachment;
class ComputePipeline;
class DescriptorSet;
class GraphicsPipeline;
class OffscreenTarget;
class SwapchainTarget;
} // namespace vkr::pipe

namespace vkr::res {
class BufferSlice;
} // namespace vkr::res

namespace vkr::scene {
class IndexBuffer;
class IVertexBuffer;
} // namespace vkr::scene

namespace vkr::exec {

class Executor {
public:
  explicit Executor(const core::Device &device,
                    const core::CommandPool &commandPool,
                    uint32_t framesInFlight = 1);
  ~Executor();

  Executor(const Executor &) = delete;
  auto operator=(const Executor &) -> Executor & = delete;

  void begin();
  // The executor supplies the command buffer and completion fence.
  void submit(const VkSubmitInfo &synchronization = {});
  void submitAndWait();
  void wait();
  void setProfiler(Profiler &profiler) noexcept;
  void clearProfiler() noexcept;

  [[nodiscard]] auto commandBuffer() const -> VkCommandBuffer;
  [[nodiscard]] auto frameIndex() const noexcept -> uint32_t {
    return frame_index_;
  }
  [[nodiscard]] auto framesInFlight() const noexcept -> uint32_t;
  [[nodiscard]] auto queueFlags() const noexcept -> VkQueueFlags;

  void beginRendering(const VkRenderingInfo &info);
  void beginRendering(const pipe::OffscreenTarget &target,
                      VkClearColorValue color = {{0.0f, 0.0f, 0.0f, 1.0f}},
                      VkClearDepthStencilValue depthStencil = {1.0f, 0},
                      VkAttachmentLoadOp loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
                      VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT |
                                                   VK_IMAGE_ASPECT_DEPTH_BIT |
                                                   VK_IMAGE_ASPECT_STENCIL_BIT);
  void beginRendering(const pipe::SwapchainTarget &target, uint32_t imageIndex,
                      VkClearColorValue color = {{0.0f, 0.0f, 0.0f, 1.0f}},
                      VkClearDepthStencilValue depthStencil = {1.0f, 0});
  void endRendering();

  void transitionImage(VkImage image, VkImageSubresourceRange range,
                       VkImageLayout oldLayout, VkImageLayout newLayout);

  void barrier(VkPipelineStageFlags sourceStage, VkAccessFlags sourceAccess,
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
  void bindPipeline(const pipe::ComputePipeline &pipeline);
  void bindPipeline(const pipe::ComputePipeline &pipeline,
                    pipe::DescriptorSet &set, uint32_t setIndex);
  void bindPipeline(const pipe::ComputePipeline &pipeline,
                    std::vector<pipe::DescriptorSet> &sets);
  void dispatch(uint32_t groupCountX, uint32_t groupCountY,
                uint32_t groupCountZ);

  void setViewportAndScissor(VkExtent2D extent);

  void bindVertexBuffer(uint32_t binding, const scene::IVertexBuffer &buffer,
                        VkDeviceSize offset = 0);
  void drawIndexed(const scene::IndexBuffer &indexBuffer,
                   uint32_t instanceCount = 1, uint32_t firstInstance = 0);
  void drawFullscreenTriangle();
  void beginProfileScope(std::string_view name);
  void endProfileScope();

private:
  friend class Graph;
  friend class Presentation;

  const core::Device &device_;
  const core::CommandPool &command_pool_;
  std::optional<std::reference_wrapper<Profiler>> profiler_{};
  std::vector<std::vector<std::shared_ptr<const void>>> pipelines_{};
  std::vector<core::CommandBuffer> command_buffers_{};
  std::vector<VkDescriptorSet> bound_descriptors_{};
  std::vector<VkImageMemoryBarrier> rendering_end_barriers_{};

  uint32_t frame_index_{0};
  bool recording_{false};
  bool rendering_active_{false};

  void waitForFrame();
  void waitForPendingSubmissions() noexcept;
  void ensureRecording(std::string_view op) const;
  void bindPipeline(VkPipelineBindPoint point, VkPipeline pipeline,
                    VkPipelineLayout layout,
                    std::shared_ptr<const void> version);
  void bindDescriptorSets(VkPipelineBindPoint point, VkPipelineLayout layout,
                          uint32_t firstSet, pipe::DescriptorSet &set);
  void bindDescriptorSets(VkPipelineBindPoint point, VkPipelineLayout layout,
                          std::vector<pipe::DescriptorSet> &sets);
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
};

} // namespace vkr::exec
