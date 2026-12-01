#include "vkr/exec/executor.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/compute_pipeline.hh"
#include "vkr/pipeline/descriptors/set.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/pipeline/targets/swapchain.hh"
#include "vkr/resource/buffer.hh"
#include "vkr/scene/geometry/index_buffer.hh"
#include "vkr/scene/geometry/vertex_buffer.hh"
#include <algorithm>
#include <limits>

namespace vkr::exec {

Executor::Executor(const core::Device &device,
                   const core::CommandPool &commandPool,
                   uint32_t framesInFlight)
    : device_(device), command_pool_(commandPool) {
  if (framesInFlight == 0 || command_pool_.queue() == VK_NULL_HANDLE) {
    VKR_EXEC_ERROR("Executor requires a command pool and at least one frame");
  }

  command_buffers_ = commandPool.allocate(framesInFlight);
  pipelines_.resize(framesInFlight);
  rendering_end_barriers_.reserve(2);
}

Executor::~Executor() = default;

void Executor::waitForPendingSubmissions() noexcept {
  for (auto &commands : command_buffers_) {
    (void)commands.wait();
  }
}

void Executor::waitForFrame() {
  if (recording_) {
    VKR_EXEC_ERROR("Cannot reuse an executor frame while recording");
  }
  const auto result = command_buffers_[frame_index_].wait();
  if (result != VK_SUCCESS) {
    VKR_EXEC_ERROR("Failed to wait for executor frame. VkResult: {}",
                   static_cast<int>(result));
  }
}

void Executor::begin() {
  if (recording_) {
    VKR_EXEC_ERROR("Cannot begin an executor frame while recording");
  }
  auto &commands = command_buffers_[frame_index_];
  commands.reset();
  pipelines_[frame_index_].clear();
  commands.begin(VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
  recording_ = true;
  if (profiler_) {
    profiler_->get().beginFrame(commandBuffer());
  }
}

void Executor::submit(const VkSubmitInfo &synchronization) {
  ensureRecording("submit");
  if (rendering_active_) {
    VKR_EXEC_ERROR("End dynamic rendering before submitting commands");
  }
  if (profiler_) {
    profiler_->get().endFrame(commandBuffer());
  }

  auto &commands = command_buffers_[frame_index_];
  commands.end();
  recording_ = false;
  commands.submit(synchronization);
  frame_index_ = (frame_index_ + 1) % framesInFlight();
}

void Executor::submitAndWait() {
  const auto index = frame_index_;
  submit();
  command_buffers_[index].reset();
  pipelines_[index].clear();
}

void Executor::wait() {
  if (recording_) {
    VKR_EXEC_ERROR("Cannot wait on the executor while recording");
  }
  for (size_t index = 0; index < command_buffers_.size(); ++index) {
    command_buffers_[index].reset();
    pipelines_[index].clear();
  }
}

void Executor::setProfiler(Profiler &profiler) noexcept {
  profiler_ = profiler;
}

void Executor::clearProfiler() noexcept { profiler_.reset(); }

auto Executor::commandBuffer() const -> VkCommandBuffer {
  ensureRecording("commandBuffer");
  return command_buffers_[frame_index_].buffer();
}

auto Executor::framesInFlight() const noexcept -> uint32_t {
  return static_cast<uint32_t>(command_buffers_.size());
}

auto Executor::queueFlags() const noexcept -> VkQueueFlags {
  return device_.queueFamilies()[command_pool_.queueFamily()].queueFlags;
}

void Executor::transitionImage(VkImage image, VkImageSubresourceRange range,
                               VkImageLayout oldLayout,
                               VkImageLayout newLayout) {
  VkImageMemoryBarrier barrier{};
  barrier.image = image;
  barrier.subresourceRange = range;
  barrier.oldLayout = oldLayout;
  barrier.newLayout = newLayout;
  transitionImage(barrier, oldLayout);
}

void Executor::transitionImage(VkImageMemoryBarrier barrier,
                               VkImageLayout previousLayout) {
  ensureRecording("transitionImage");
  if (rendering_active_) {
    VKR_EXEC_ERROR("Image layout transitions require ending rendering");
  }
  const auto imageAccess = [this](VkImageLayout layout)
      -> std::pair<VkPipelineStageFlags, VkAccessFlags> {
    const VkPipelineStageFlags depthStages =
        VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT |
        VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    VkPipelineStageFlags shaders = 0;
    if (queueFlags() & VK_QUEUE_GRAPHICS_BIT) {
      shaders |= VK_PIPELINE_STAGE_ALL_GRAPHICS_BIT;
    }
    if (queueFlags() & VK_QUEUE_COMPUTE_BIT) {
      shaders |= VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
    }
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
  };
  auto [sourceStages, sourceAccess] = imageAccess(previousLayout);
  const auto [destinationStages, destinationAccess] =
      imageAccess(barrier.newLayout);
  if (previousLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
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

void Executor::beginRendering(const VkRenderingInfo &info) {
  ensureRecording("beginRendering");
  if (!(queueFlags() & VK_QUEUE_GRAPHICS_BIT) || rendering_active_ ||
      info.renderArea.extent.width == 0 || info.renderArea.extent.height == 0) {
    VKR_EXEC_ERROR("Cannot begin rendering inside a rendering scope or with an "
                   "empty render area");
  }
  device_.cmdBeginRendering()(commandBuffer(), &info);
  rendering_active_ = true;
}

void Executor::beginRendering(const pipe::OffscreenTarget &target,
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

void Executor::beginRendering(const pipe::SwapchainTarget &target,
                              uint32_t imageIndex, VkClearColorValue colorClear,
                              VkClearDepthStencilValue depthClear) {
  const auto image = target.image(imageIndex);
  std::optional<std::reference_wrapper<const pipe::Attachment>> depthStencil;
  if (target.hasDepthStencil()) {
    depthStencil = std::cref(target.depthStencil());
  }
  beginTargetRendering(target.extent(), image, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                       target.colorInfo(imageIndex, colorClear), depthStencil,
                       depthClear);
}

void Executor::beginTargetRendering(
    VkExtent2D extent, VkImage colorImage, VkImageLayout colorOutputLayout,
    const VkRenderingAttachmentInfo &color,
    const std::optional<std::reference_wrapper<const pipe::Attachment>> &depth,
    VkClearDepthStencilValue depthClear, VkImageAspectFlags requestedAspects) {
  ensureRecording("beginRendering");
  if (!(queueFlags() & VK_QUEUE_GRAPHICS_BIT) || rendering_active_ ||
      extent.width == 0 || extent.height == 0 ||
      (colorImage == VK_NULL_HANDLE && !depth)) {
    VKR_EXEC_ERROR("Cannot begin rendering without a drawable target or inside "
                   "a rendering scope");
  }

  const bool discard = color.loadOp == VK_ATTACHMENT_LOAD_OP_CLEAR ||
                       color.loadOp == VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  const auto prepare = [&](VkImage image, VkImageAspectFlags aspects,
                           VkImageLayout attachmentLayout,
                           VkImageLayout outputLayout) -> void {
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

void Executor::endRendering() {
  ensureRecording("endRendering");
  if (!rendering_active_) {
    VKR_EXEC_ERROR("Executor::endRendering called outside a rendering scope");
  }
  device_.cmdEndRendering()(commandBuffer());
  rendering_active_ = false;
  for (const auto &barrier : rendering_end_barriers_) {
    transitionImage(barrier, barrier.oldLayout);
  }
  rendering_end_barriers_.clear();
}

void Executor::barrier(VkPipelineStageFlags sourceStage,
                       VkAccessFlags sourceAccess,
                       VkPipelineStageFlags destinationStage,
                       VkAccessFlags destinationAccess) {
  ensureRecording("barrier");
  if (rendering_active_) {
    VKR_EXEC_ERROR("Executor::barrier requires ending rendering");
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

void Executor::barrier(const res::BufferSlice &slice,
                       VkPipelineStageFlags sourceStage,
                       VkAccessFlags sourceAccess,
                       VkPipelineStageFlags destinationStage,
                       VkAccessFlags destinationAccess) {
  ensureRecording("barrier");
  if (rendering_active_) {
    VKR_EXEC_ERROR("Executor::barrier requires ending rendering");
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

void Executor::bindPipeline(VkPipelineBindPoint point, VkPipeline pipeline,
                            VkPipelineLayout layout,
                            std::shared_ptr<const void> version) {
  const auto commands = commandBuffer();
  const bool compute = point == VK_PIPELINE_BIND_POINT_COMPUTE;
  if ((queueFlags() &
       (compute ? VK_QUEUE_COMPUTE_BIT : VK_QUEUE_GRAPHICS_BIT)) == 0) {
    VKR_EXEC_ERROR("Pipeline bind point is unsupported by the executor queue");
  }
  if (pipeline == VK_NULL_HANDLE || layout == VK_NULL_HANDLE || !version) {
    VKR_EXEC_ERROR("Cannot bind an invalid pipeline");
  }

  auto &pipelines = pipelines_[frame_index_];
  if (std::find(pipelines.begin(), pipelines.end(), version) ==
      pipelines.end()) {
    pipelines.push_back(std::move(version));
  }
  vkCmdBindPipeline(commands, point, pipeline);
}

void Executor::bindDescriptorSets(VkPipelineBindPoint point,
                                  VkPipelineLayout layout, uint32_t firstSet,
                                  pipe::DescriptorSet &set) {
  set.update();
  const auto descriptor = set.set();
  vkCmdBindDescriptorSets(commandBuffer(), point, layout, firstSet, 1,
                          &descriptor, 0, nullptr);
}

void Executor::bindDescriptorSets(VkPipelineBindPoint point,
                                  VkPipelineLayout layout,
                                  std::vector<pipe::DescriptorSet> &sets) {
  if (sets.empty()) {
    return;
  }
  bound_descriptors_.clear();
  for (auto &set : sets) {
    set.update();
    bound_descriptors_.push_back(set.set());
  }
  vkCmdBindDescriptorSets(commandBuffer(), point, layout, 0,
                          static_cast<uint32_t>(bound_descriptors_.size()),
                          bound_descriptors_.data(), 0, nullptr);
}

void Executor::bindPipeline(const pipe::GraphicsPipeline &pipeline) {
  bindPipeline(VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline(),
               pipeline.layout(), pipeline.version());
}

void Executor::bindPipeline(const pipe::GraphicsPipeline &pipeline,
                            pipe::DescriptorSet &set, uint32_t setIndex) {
  if (setIndex >= pipeline.desc().layout.setLayouts.size()) {
    VKR_EXEC_ERROR("Descriptor set index {} is not declared in the pipeline",
                   setIndex);
  }
  bindPipeline(pipeline);
  bindDescriptorSets(VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.layout(),
                     setIndex, set);
}

void Executor::bindPipeline(const pipe::GraphicsPipeline &pipeline,
                            std::vector<pipe::DescriptorSet> &sets) {
  if (sets.size() > pipeline.desc().layout.setLayouts.size()) {
    VKR_EXEC_ERROR("Descriptor set count exceeds the pipeline layout");
  }
  bindPipeline(pipeline);
  bindDescriptorSets(VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.layout(), sets);
}

void Executor::bindPipeline(const pipe::ComputePipeline &pipeline) {
  bindPipeline(VK_PIPELINE_BIND_POINT_COMPUTE, pipeline.pipeline(),
               pipeline.layout(), pipeline.version());
}

void Executor::bindPipeline(const pipe::ComputePipeline &pipeline,
                            pipe::DescriptorSet &set, uint32_t setIndex) {
  if (setIndex >= pipeline.desc().layout.setLayouts.size()) {
    VKR_EXEC_ERROR("Descriptor set index {} is not declared in the pipeline",
                   setIndex);
  }
  bindPipeline(pipeline);
  bindDescriptorSets(VK_PIPELINE_BIND_POINT_COMPUTE, pipeline.layout(),
                     setIndex, set);
}

void Executor::bindPipeline(const pipe::ComputePipeline &pipeline,
                            std::vector<pipe::DescriptorSet> &sets) {
  if (sets.size() > pipeline.desc().layout.setLayouts.size()) {
    VKR_EXEC_ERROR("Descriptor set count exceeds the pipeline layout");
  }
  bindPipeline(pipeline);
  bindDescriptorSets(VK_PIPELINE_BIND_POINT_COMPUTE, pipeline.layout(), sets);
}

void Executor::dispatch(uint32_t groupCountX, uint32_t groupCountY,
                        uint32_t groupCountZ) {
  const auto commands = commandBuffer();
  if ((queueFlags() & VK_QUEUE_COMPUTE_BIT) == 0 || rendering_active_) {
    VKR_EXEC_ERROR(
        "Dispatch requires compute support outside dynamic rendering");
  }
  const auto &limits = device_.properties().limits;
  if (groupCountX == 0 || groupCountX > limits.maxComputeWorkGroupCount[0] ||
      groupCountY == 0 || groupCountY > limits.maxComputeWorkGroupCount[1] ||
      groupCountZ == 0 || groupCountZ > limits.maxComputeWorkGroupCount[2]) {
    VKR_EXEC_ERROR("Invalid dispatch size: {}x{}x{}", groupCountX, groupCountY,
                   groupCountZ);
  }
  vkCmdDispatch(commands, groupCountX, groupCountY, groupCountZ);
}

void Executor::setViewportAndScissor(VkExtent2D extent) {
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

void Executor::bindVertexBuffer(uint32_t binding,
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

void Executor::drawIndexed(const scene::IndexBuffer &indexBuffer,
                           uint32_t instanceCount, uint32_t firstInstance) {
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

void Executor::drawFullscreenTriangle() {
  ensureRecording("drawFullscreenTriangle");
  vkCmdDraw(commandBuffer(), 3, 1, 0, 0);
}

void Executor::beginProfileScope(std::string_view name) {
  ensureRecording("beginProfileScope");
  if (profiler_) {
    profiler_->get().beginScope(commandBuffer(), name);
  }
}

void Executor::endProfileScope() {
  ensureRecording("endProfileScope");
  if (profiler_) {
    profiler_->get().endScope(commandBuffer());
  }
}

void Executor::ensureRecording(std::string_view op) const {
  if (!recording_) {
    VKR_EXEC_ERROR("Executor::{} requires an active command buffer", op);
  }
}

} // namespace vkr::exec
