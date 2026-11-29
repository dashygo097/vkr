#include "vkr/exec/render/executor.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/pipeline/targets/swapchain.hh"
#include "vkr/resource/buffer.hh"
#include <algorithm>
#include <array>
#include <limits>

namespace vkr::exec {

RenderExecutor::RenderExecutor(const core::Device &device,
                               const core::Swapchain &swapchain,
                               const core::CommandPool &commandPool,
                               uint32_t framesInFlight)
    : device_(device), swapchain_(swapchain), command_pool_(commandPool) {
  if (command_pool_.queueRole() != core::CommandQueueRole::Graphics) {
    VKR_EXEC_ERROR("RenderExecutor requires a graphics command pool");
  }

  if (swapchain_.imageCount() == 0) {
    VKR_EXEC_ERROR("RenderExecutor requires an initialized swapchain");
  }

  command_buffers_ = command_pool_.allocate(framesInFlight);
  rendering_end_barriers_.reserve(2);
  image_available_.reserve(framesInFlight);
  in_flight_.reserve(framesInFlight);
  render_finished_.reserve(swapchain_.imageCount());
  pipelines_.resize(framesInFlight);
  pending_frames_.resize(framesInFlight, false);

  for (uint32_t i = 0; i < framesInFlight; ++i) {
    image_available_.emplace_back(device_);
    in_flight_.emplace_back(device_, true);
  }

  for (size_t i = 0; i < swapchain_.imageCount(); ++i) {
    render_finished_.emplace_back(device_);
  }
}

RenderExecutor::~RenderExecutor() {
  for (size_t frame = 0; frame < pending_frames_.size(); ++frame) {
    if (pending_frames_[frame]) {
      const auto fence = in_flight_[frame].fence();
      vkWaitForFences(device_.device(), 1, &fence, VK_TRUE, UINT64_MAX);
    }
  }
  // Presentation can still be waiting on render_finished_ after graphics ends.
  if (presentation_pending_) {
    vkQueueWaitIdle(device_.presentQueue());
  }
}

void RenderExecutor::wait() {
  ensureFrameInactive("wait");
  for (size_t frame = 0; frame < pending_frames_.size(); ++frame) {
    if (pending_frames_[frame]) {
      in_flight_[frame].wait();
      pending_frames_[frame] = false;
    }
    command_buffers_[frame].reset();
    pipelines_[frame].clear();
  }
}

auto RenderExecutor::beginFrame(uint64_t acquireTimeout) -> bool {
  ensureFrameInactive("beginFrame");

  if (pending_frames_.at(current_frame_)) {
    in_flight_.at(current_frame_).wait();
    pending_frames_[current_frame_] = false;
  }

  auto &commands = command_buffers_.at(current_frame_);
  commands.reset();
  pipelines_.at(current_frame_).clear();

  uint32_t imageIndex = 0;
  if (!acquireNextImage(imageIndex, acquireTimeout)) {
    return false;
  }

  commands.begin();

  image_index_ = imageIndex;
  frame_index_ = current_frame_;

  frame_active_ = true;
  frame_submitted_ = false;
  frame_presented_ = false;

  if (profiler_) {
    profiler_->get().beginFrame(commandBuffer());
  }

  return true;
}

void RenderExecutor::submitFrame() {
  ensureFrameActive("submitFrame");

  if (frame_submitted_) {
    VKR_EXEC_ERROR("RenderExecutor::submitFrame called twice for one frame");
  }

  if (rendering_active_) {
    VKR_EXEC_ERROR(
        "RenderExecutor::submitFrame called inside a rendering scope");
  }

  if (profiler_) {
    profiler_->get().endFrame(commandBuffer());
  }

  command_buffers_.at(frame_index_).end();

  submitCommandBuffer();
  frame_submitted_ = true;
}

void RenderExecutor::presentFrame() {
  ensureFrameActive("presentFrame");

  if (!frame_submitted_) {
    VKR_EXEC_ERROR("RenderExecutor::presentFrame called before submitFrame");
  }

  if (frame_presented_) {
    VKR_EXEC_ERROR("RenderExecutor::presentFrame called twice for one frame");
  }

  present(image_index_);
  frame_presented_ = true;
}

void RenderExecutor::setProfiler(Profiler &profiler) noexcept {
  profiler_ = profiler;
}

void RenderExecutor::clearProfiler() noexcept { profiler_.reset(); }

void RenderExecutor::endFrame() {
  ensureFrameActive("endFrame");

  if (!frame_submitted_) {
    VKR_EXEC_ERROR("RenderExecutor::endFrame called before submitFrame");
  }

  current_frame_ = (current_frame_ + 1) % framesInFlight();

  image_index_ = 0;
  frame_index_ = 0;
  frame_active_ = false;
  frame_submitted_ = false;
  frame_presented_ = false;
}

auto RenderExecutor::framesInFlight() const noexcept -> uint32_t {
  return static_cast<uint32_t>(command_buffers_.size());
}

auto RenderExecutor::imageAccess(VkImageLayout layout) const noexcept
    -> std::pair<VkPipelineStageFlags, VkAccessFlags> {
  const VkPipelineStageFlags depthStages =
      VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
      VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
  const auto compute =
      (device_.queueFamilies()[device_.graphicsFamily()].queueFlags &
       VK_QUEUE_COMPUTE_BIT) != 0
          ? VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT
          : 0;
  const auto shaders = static_cast<VkPipelineStageFlags>(
      VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT | compute);
  switch (layout) {
  case VK_IMAGE_LAYOUT_UNDEFINED:
    return {VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, 0};
  case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
    return {VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            VK_ACCESS_COLOR_ATTACHMENT_READ_BIT |
                VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
  case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
    return {depthStages, VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                             VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT};
  case VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL:
    return {shaders | depthStages,
            VK_ACCESS_SHADER_READ_BIT |
                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT};
  case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
    return {shaders, VK_ACCESS_SHADER_READ_BIT};
  case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
    return {VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT};
  case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
    return {VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT};
  case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
    return {VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0};
  default:
    return {VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT};
  }
}

void RenderExecutor::transitionImage(VkImage image,
                                     VkImageSubresourceRange range,
                                     VkImageLayout oldLayout,
                                     VkImageLayout newLayout) {
  VkImageMemoryBarrier barrier{};
  barrier.image = image;
  barrier.subresourceRange = range;
  barrier.oldLayout = oldLayout;
  barrier.newLayout = newLayout;
  transitionImage(barrier, oldLayout);
}

void RenderExecutor::transitionImage(VkImageMemoryBarrier barrier,
                                     VkImageLayout previousLayout) {
  ensureRecording("transitionImage");
  if (rendering_active_) {
    VKR_EXEC_ERROR("Image layout transitions require ending rendering");
  }
  auto [sourceStages, sourceAccess] = imageAccess(previousLayout);
  const auto [destinationStages, destinationAccess] =
      imageAccess(barrier.newLayout);
  if (barrier.image == swapchain_.images().at(imageIndex()) &&
      (barrier.oldLayout == VK_IMAGE_LAYOUT_UNDEFINED ||
       barrier.oldLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR)) {
    sourceStages = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    sourceAccess = 0;
  } else if (previousLayout != VK_IMAGE_LAYOUT_UNDEFINED &&
             (barrier.newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL ||
              barrier.newLayout ==
                  VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL)) {
    sourceStages |= destinationStages;
    sourceAccess |= destinationAccess;
  }
  barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
  barrier.srcAccessMask = sourceAccess;
  barrier.dstAccessMask = destinationAccess;
  barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  vkCmdPipelineBarrier(commandBuffer(), sourceStages, destinationStages, 0, 0,
                       nullptr, 0, nullptr, 1, &barrier);
}

void RenderExecutor::beginRendering(const VkRenderingInfo &info) {
  ensureRecording("beginRendering");
  if (rendering_active_ || info.renderArea.extent.width == 0 ||
      info.renderArea.extent.height == 0) {
    VKR_EXEC_ERROR("Cannot begin rendering inside a rendering scope or with an "
                   "empty render area");
  }
  device_.cmdBeginRendering()(commandBuffer(), &info);
  rendering_active_ = true;
}

void RenderExecutor::beginRendering(const pipe::OffscreenTarget &target,
                                    VkClearColorValue colorClear,
                                    VkClearDepthStencilValue depthClear,
                                    VkAttachmentLoadOp loadOp,
                                    VkImageAspectFlags aspects) {
  VkRenderingAttachmentInfo color{};
  color.loadOp = loadOp;
  VkImage image = VK_NULL_HANDLE;
  auto outputLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  if (target.hasColor() && (aspects & VK_IMAGE_ASPECT_COLOR_BIT) != 0) {
    const auto &attachment = target.color();
    color = attachment.renderingInfo(loadOp, {.color = colorClear});
    image = attachment.image();
    outputLayout = attachment.outputLayout();
  }
  std::optional<std::reference_wrapper<const pipe::Attachment>> depthStencil;
  if (target.hasDepthStencil() &&
      (target.depthStencil().aspects() & aspects) != 0) {
    depthStencil = std::cref(target.depthStencil());
  }
  beginTargetRendering(target.extent(), image, outputLayout, color,
                       depthStencil, depthClear, aspects);
}

void RenderExecutor::beginRendering(const pipe::SwapchainTarget &target,
                                    VkClearColorValue colorClear,
                                    VkClearDepthStencilValue depthClear) {
  const auto image = target.image(imageIndex());
  if (image != swapchain_.images().at(imageIndex())) {
    VKR_EXEC_ERROR(
        "SwapchainTarget must reference the executor's acquired image");
  }
  std::optional<std::reference_wrapper<const pipe::Attachment>> depthStencil;
  if (target.hasDepthStencil()) {
    depthStencil = std::cref(target.depthStencil());
  }
  beginTargetRendering(target.extent(), image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                       target.colorInfo(imageIndex(), colorClear), depthStencil,
                       depthClear);
}

void RenderExecutor::beginTargetRendering(
    VkExtent2D extent, VkImage colorImage, VkImageLayout colorOutputLayout,
    const VkRenderingAttachmentInfo &color,
    const std::optional<std::reference_wrapper<const pipe::Attachment>> &depth,
    VkClearDepthStencilValue depthClear, VkImageAspectFlags requestedAspects) {
  ensureRecording("beginRendering");
  if (rendering_active_ || extent.width == 0 || extent.height == 0 ||
      (colorImage == VK_NULL_HANDLE && !depth)) {
    VKR_EXEC_ERROR("Cannot begin rendering without a drawable target or inside "
                   "a rendering scope");
  }

  const bool discard = color.loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR ||
                       color.loadOp == VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  const auto prepare = [&](VkImage image, VkImageAspectFlags aspects,
                           VkImageLayout attachmentLayout,
                           VkImageLayout outputLayout) {
    VkImageMemoryBarrier barrier{};
    barrier.image = image;
    barrier.subresourceRange = {aspects, 0, 1, 0, 1};
    barrier.oldLayout = discard ? VK_IMAGE_LAYOUT_UNDEFINED : outputLayout;
    barrier.newLayout = attachmentLayout;
    transitionImage(barrier, outputLayout);
    if (outputLayout != attachmentLayout) {
      barrier.oldLayout = attachmentLayout;
      barrier.newLayout = outputLayout;
      rendering_end_barriers_.push_back(barrier);
    }
  };

  VkRenderingInfo info{};
  info.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  info.renderArea.extent = extent;
  info.layerCount = 1;
  if (colorImage != VK_NULL_HANDLE) {
    prepare(colorImage, VK_IMAGE_ASPECT_COLOR_BIT, color.imageLayout,
            colorOutputLayout);
    info.colorAttachmentCount = 1;
    info.pColorAttachments = &color;
  }
  VkRenderingAttachmentInfo depthStencil{};
  if (depth) {
    const auto &attachment = depth->get();
    const auto aspects = attachment.aspects();
    depthStencil =
        attachment.renderingInfo(color.loadOp, {.depthStencil = depthClear});
    prepare(attachment.image(), aspects, depthStencil.imageLayout,
            attachment.outputLayout());
    if ((aspects & requestedAspects & VK_IMAGE_ASPECT_DEPTH_BIT) != 0) {
      info.pDepthAttachment = &depthStencil;
    }
    if ((aspects & requestedAspects & VK_IMAGE_ASPECT_STENCIL_BIT) != 0) {
      info.pStencilAttachment = &depthStencil;
    }
  }
  beginRendering(info);
}

void RenderExecutor::endRendering() {
  ensureRecording("endRendering");
  if (!rendering_active_) {
    VKR_EXEC_ERROR(
        "RenderExecutor::endRendering called outside a rendering scope");
  }
  device_.cmdEndRendering()(commandBuffer());
  rendering_active_ = false;
  for (const auto &barrier : rendering_end_barriers_) {
    transitionImage(barrier, barrier.oldLayout);
  }
  rendering_end_barriers_.clear();
}

void RenderExecutor::barrier(VkPipelineStageFlags sourceStage,
                             VkAccessFlags sourceAccess,
                             VkPipelineStageFlags destinationStage,
                             VkAccessFlags destinationAccess) {
  ensureRecording("barrier");
  if (rendering_active_) {
    VKR_EXEC_ERROR("RenderExecutor::barrier requires ending rendering");
  }
  if (sourceStage == 0 || destinationStage == 0) {
    VKR_EXEC_ERROR("Barrier requires nonzero pipeline stages");
  }
  VkMemoryBarrier barrier{};
  barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
  barrier.srcAccessMask = sourceAccess;
  barrier.dstAccessMask = destinationAccess;
  vkCmdPipelineBarrier(commandBuffer(), sourceStage, destinationStage, 0, 1,
                       &barrier, 0, nullptr, 0, nullptr);
}

void RenderExecutor::barrier(const res::Buffer &buffer,
                             VkPipelineStageFlags sourceStage,
                             VkAccessFlags sourceAccess,
                             VkPipelineStageFlags destinationStage,
                             VkAccessFlags destinationAccess) {
  barrier(buffer.slice(0, buffer.size()), sourceStage, sourceAccess,
          destinationStage, destinationAccess);
}

void RenderExecutor::barrier(const res::BufferSlice &slice,
                             VkPipelineStageFlags sourceStage,
                             VkAccessFlags sourceAccess,
                             VkPipelineStageFlags destinationStage,
                             VkAccessFlags destinationAccess) {
  ensureRecording("barrier");
  if (rendering_active_) {
    VKR_EXEC_ERROR("RenderExecutor::barrier requires ending rendering");
  }
  if (!slice.valid() || sourceStage == 0 || destinationStage == 0) {
    VKR_EXEC_ERROR("Buffer barrier requires a valid range and nonzero stages");
  }
  VkBufferMemoryBarrier barrier{};
  barrier.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
  barrier.srcAccessMask = sourceAccess;
  barrier.dstAccessMask = destinationAccess;
  barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.buffer = slice.buffer();
  barrier.offset = slice.offset();
  barrier.size = slice.size();
  vkCmdPipelineBarrier(commandBuffer(), sourceStage, destinationStage, 0, 0,
                       nullptr, 1, &barrier, 0, nullptr);
}

void RenderExecutor::bindPipeline(const pipe::GraphicsPipeline &pipeline) {
  ensureRecording("bindPipeline");

  if (pipeline.pipeline() == VK_NULL_HANDLE) {
    VKR_EXEC_ERROR("bindPipeline received null VkPipeline");
  }

  if (pipeline.layout() == VK_NULL_HANDLE) {
    VKR_EXEC_ERROR("bindPipeline received null VkPipelineLayout");
  }

  auto &versions = pipelines_.at(frame_index_);
  const auto retained =
      std::find_if(versions.begin(), versions.end(),
                   [&pipeline](const auto &version) -> bool {
                     return version->pipeline() == pipeline.pipeline();
                   });
  if (retained == versions.end()) {
    versions.push_back(pipeline.version());
  }
  vkCmdBindPipeline(commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS,
                    pipeline.pipeline());
}

void RenderExecutor::bindPipeline(const pipe::GraphicsPipeline &pipeline,
                                  pipe::DescriptorSet &set, uint32_t setIndex) {
  if (setIndex >= pipeline.desc().layout.setLayouts.size()) {
    VKR_EXEC_ERROR("Descriptor set index {} is not declared in the pipeline",
                   setIndex);
  }
  bindPipeline(pipeline);
  set.update();
  const auto descriptorSet = set.set();
  vkCmdBindDescriptorSets(commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS,
                          pipeline.layout(), setIndex, 1, &descriptorSet, 0,
                          nullptr);
}

void RenderExecutor::bindPipeline(const pipe::GraphicsPipeline &pipeline,
                                  std::vector<pipe::DescriptorSet> &sets) {
  bindPipeline(pipeline);
  if (sets.size() > pipeline.desc().layout.setLayouts.size()) {
    VKR_EXEC_ERROR("Descriptor set count exceeds the pipeline layout");
  }
  bound_descriptors_.clear();
  for (auto &set : sets) {
    set.update();
    bound_descriptors_.push_back(set.set());
  }
  if (!bound_descriptors_.empty()) {
    vkCmdBindDescriptorSets(commandBuffer(), VK_PIPELINE_BIND_POINT_GRAPHICS,
                            pipeline.layout(), 0,
                            static_cast<uint32_t>(bound_descriptors_.size()),
                            bound_descriptors_.data(), 0, nullptr);
  }
}

void RenderExecutor::setViewportAndScissor(VkExtent2D extent) {
  ensureRecording("setViewportAndScissor");

  VkViewport viewport{};
  viewport.x = 0.0f;
  viewport.y = 0.0f;
  viewport.width = static_cast<float>(extent.width);
  viewport.height = static_cast<float>(extent.height);
  viewport.minDepth = 0.0f;
  viewport.maxDepth = 1.0f;

  vkCmdSetViewport(commandBuffer(), 0, 1, &viewport);

  VkRect2D scissor{};
  scissor.offset = {0, 0};
  scissor.extent = extent;

  vkCmdSetScissor(commandBuffer(), 0, 1, &scissor);
}

void RenderExecutor::bindVertexBuffer(uint32_t binding,
                                      const scene::IVertexBuffer &buffer,
                                      VkDeviceSize offset) {
  ensureRecording("bindVertexBuffer");
  if (binding >= device_.properties().limits.maxVertexInputBindings ||
      buffer.buffer() == VK_NULL_HANDLE || buffer.vertexCount() == 0 ||
      buffer.stride() == 0 ||
      offset / buffer.stride() >= buffer.vertexCount()) {
    VKR_EXEC_ERROR("Invalid vertex buffer binding {} or offset {}", binding,
                   offset);
  }
  const auto handle = buffer.buffer();
  vkCmdBindVertexBuffers(commandBuffer(), binding, 1, &handle, &offset);
}

void RenderExecutor::drawIndexed(const scene::IndexBuffer &indexBuffer,
                                 uint32_t instanceCount,
                                 uint32_t firstInstance) {
  ensureRecording("drawIndexed");

  if (instanceCount == 0 || indexBuffer.indices().empty()) {
    return;
  }

  if (indexBuffer.buffer() == VK_NULL_HANDLE ||
      indexBuffer.indices().size() > std::numeric_limits<uint32_t>::max()) {
    VKR_EXEC_ERROR("Invalid index buffer or index count");
  }
  vkCmdBindIndexBuffer(commandBuffer(), indexBuffer.buffer(), 0,
                       VK_INDEX_TYPE_UINT16);
  vkCmdDrawIndexed(commandBuffer(),
                   static_cast<uint32_t>(indexBuffer.indices().size()),
                   instanceCount, 0, 0, firstInstance);
}

void RenderExecutor::drawFullscreenTriangle() {
  ensureRecording("drawFullscreenTriangle");
  vkCmdDraw(commandBuffer(), 3, 1, 0, 0);
}

void RenderExecutor::beginProfileScope(std::string_view name) {
  ensureRecording("beginProfileScope");
  if (profiler_) {
    profiler_->get().beginScope(commandBuffer(), name);
  }
}

void RenderExecutor::endProfileScope() {
  ensureRecording("endProfileScope");
  if (profiler_) {
    profiler_->get().endScope(commandBuffer());
  }
}

void RenderExecutor::ensureFrameActive(std::string_view op) const {
  if (!frame_active_) {
    VKR_EXEC_ERROR("RenderExecutor::{} called without an active frame", op);
  }
}

void RenderExecutor::ensureFrameInactive(std::string_view op) const {
  if (frame_active_) {
    VKR_EXEC_ERROR("RenderExecutor::{} called while a frame is already active",
                   op);
  }
}

void RenderExecutor::ensureRecording(std::string_view op) const {
  ensureFrameActive(op);
  if (frame_submitted_) {
    VKR_EXEC_ERROR("RenderExecutor::{} called after submission", op);
  }
}

auto RenderExecutor::acquireNextImage(uint32_t &imageIndex, uint64_t timeout)
    -> bool {
  VkResult result =
      vkAcquireNextImageKHR(device_.device(), swapchain_.swapchain(), timeout,
                            image_available_.at(current_frame_).semaphore(),
                            VK_NULL_HANDLE, &imageIndex);

  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    swapchain_out_of_date_ = true;
    return false;
  }

  if (result == VK_ERROR_SURFACE_LOST_KHR) {
    surface_lost_ = true;
    return false;
  }
  if (result == VK_NOT_READY || result == VK_TIMEOUT) {
    return false;
  }

  if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
    VKR_EXEC_ERROR("failed to acquire swap chain image");
  }

  return true;
}

void RenderExecutor::submitCommandBuffer() {
  const auto commandBuffer = command_buffers_[frame_index_].buffer();
  VkSubmitInfo submitInfo{};
  submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;

  std::array<VkSemaphore, 1> waitSemaphores = {
      image_available_.at(frame_index_).semaphore()};

  std::array<VkPipelineStageFlags, 1> waitStages = {
      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

  submitInfo.waitSemaphoreCount = waitSemaphores.size();
  submitInfo.pWaitSemaphores = waitSemaphores.data();
  submitInfo.pWaitDstStageMask = waitStages.data();
  submitInfo.commandBufferCount = 1;
  submitInfo.pCommandBuffers = &commandBuffer;

  std::array<VkSemaphore, 1> signalSemaphores = {
      render_finished_.at(image_index_).semaphore()};

  submitInfo.signalSemaphoreCount = signalSemaphores.size();
  submitInfo.pSignalSemaphores = signalSemaphores.data();

  in_flight_.at(frame_index_).reset();
  if (vkQueueSubmit(command_pool_.queue(), 1, &submitInfo,
                    in_flight_.at(frame_index_).fence()) != VK_SUCCESS) {
    VKR_EXEC_ERROR("failed to submit draw command buffer");
  }
  pending_frames_[frame_index_] = true;
}

void RenderExecutor::present(uint32_t imageIndex) {
  VkPresentInfoKHR presentInfo{};
  presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;

  std::array<VkSemaphore, 1> signalSemaphores = {
      render_finished_.at(imageIndex).semaphore()};

  presentInfo.waitSemaphoreCount = signalSemaphores.size();
  presentInfo.pWaitSemaphores = signalSemaphores.data();

  std::array<VkSwapchainKHR, 1> swapchains = {swapchain_.swapchain()};
  presentInfo.swapchainCount = swapchains.size();
  presentInfo.pSwapchains = swapchains.data();
  presentInfo.pImageIndices = &imageIndex;

  presentation_pending_ = true;
  VkResult result = vkQueuePresentKHR(device_.presentQueue(), &presentInfo);

  if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR) {
    swapchain_out_of_date_ = true;
    return;
  }
  if (result == VK_ERROR_SURFACE_LOST_KHR) {
    surface_lost_ = true;
    return;
  }

  if (result != VK_SUCCESS) {
    VKR_EXEC_ERROR("failed to present swap chain image");
  }
}

} // namespace vkr::exec
