#include "vkr/exec/render/passes/graphics.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/resource/buffers/uniform_buffer.hh"
#include "vkr/scene/geometry/mesh.hh"
#include <algorithm>

namespace vkr::exec {

GraphicsPass::GraphicsPass(RenderExecutor &executor, const core::Device &device)
    : executor_(executor), device_(device), descriptor_pool_(device),
      descriptor_sets_(executor.framesInFlight()) {}

auto GraphicsPass::uniform(uint32_t setIndex, uint32_t binding,
                           const res::Buffer &buffer) -> GraphicsPass & {
  return uniform(setIndex, binding, buffer.slice(0, buffer.size()));
}

auto GraphicsPass::uniform(uint32_t setIndex, uint32_t binding,
                           const res::BufferSlice &slice) -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).uniform(binding, slice);
  }
  return *this;
}

auto GraphicsPass::uniform(uint32_t setIndex, uint32_t binding,
                           const std::vector<res::UniformBuffer> &buffers)
    -> GraphicsPass & {
  if (buffers.size() < descriptor_sets_.size()) {
    VKR_EXEC_ERROR("Pass '{}' requires a uniform buffer for every frame",
                   name());
  }
  for (uint32_t frame = 0; frame < descriptor_sets_.size(); ++frame) {
    descriptor_sets_[frame].at(setIndex).uniform(binding, buffers[frame]);
  }
  return *this;
}

auto GraphicsPass::texture(uint32_t setIndex, uint32_t binding,
                           const res::Texture &texture,
                           const res::Sampler &sampler) -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).texture(binding, texture, sampler);
  }
  return *this;
}

auto GraphicsPass::storage(uint32_t setIndex, uint32_t binding,
                           const res::Texture &texture) -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).storage(binding, texture);
  }
  return *this;
}

auto GraphicsPass::texture(uint32_t setIndex, uint32_t binding,
                           const res::Texture2D &texture) -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).texture(binding, texture);
  }
  return *this;
}

auto GraphicsPass::texture(uint32_t setIndex, uint32_t binding,
                           const res::Cubemap &cubemap) -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).texture(binding, cubemap);
  }
  return *this;
}

auto GraphicsPass::texture(uint32_t setIndex, uint32_t binding,
                           const pipe::Attachment &attachment)
    -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).texture(binding, attachment);
  }
  return *this;
}

auto GraphicsPass::storage(uint32_t setIndex, uint32_t binding,
                           const res::Buffer &buffer) -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).storage(binding, buffer);
  }
  return *this;
}

auto GraphicsPass::storage(uint32_t setIndex, uint32_t binding,
                           const res::BufferSlice &slice) -> GraphicsPass & {
  for (auto &frame : descriptor_sets_) {
    frame.at(setIndex).storage(binding, slice);
  }
  return *this;
}

void GraphicsPass::resizeSets(size_t count) {
  if (count > device_.properties().limits.maxBoundDescriptorSets) {
    VKR_EXEC_ERROR("Pass '{}' exceeds maxBoundDescriptorSets", name());
  }
  descriptor_layouts_.reserve(count);
  for (auto &sets : descriptor_sets_) {
    sets.reserve(count);
  }
  while (descriptor_layouts_.size() > count) {
    for (auto &sets : descriptor_sets_) {
      sets.pop_back();
    }
    descriptor_layouts_.pop_back();
  }
  while (descriptor_layouts_.size() < count) {
    descriptor_layouts_.push_back(
        std::make_unique<pipe::DescriptorSetLayout>(device_));
    for (auto &sets : descriptor_sets_) {
      sets.emplace_back(device_, descriptor_pool_, *descriptor_layouts_.back());
    }
  }
}

void GraphicsPass::configureDescriptors(size_t setCount) {
  size_t count = std::max<size_t>(1, setCount);
  for (const auto &input : inputs_) {
    count = std::max(count, static_cast<size_t>(input.set) + 1);
  }
  resizeSets(count);
}

void GraphicsPass::sample(const Pass &source, uint32_t set, uint32_t binding,
                          VkImageAspectFlagBits aspect,
                          VkShaderStageFlags stages) {
  ensureConfigurable();
  if (pipeline_) {
    VKR_EXEC_ERROR("Pass '{}' must be destroyed before changing its inputs",
                   name());
  }
  if (!source.capability<RenderTargetCapability>() ||
      (aspect != VK_IMAGE_ASPECT_COLOR_BIT &&
       aspect != VK_IMAGE_ASPECT_DEPTH_BIT) ||
      stages == 0) {
    VKR_EXEC_ERROR("Pass '{}' requires a render target and a color or depth "
                   "input with shader stages",
                   name());
  }
  resizeSets(
      std::max(descriptor_layouts_.size(), static_cast<size_t>(set) + 1));
  inputs_.push_back({source, set, binding, aspect, stages});
}

auto GraphicsPass::dependencies() const
    -> std::vector<std::reference_wrapper<const Pass>> {
  std::vector<std::reference_wrapper<const Pass>> dependencies;
  dependencies.reserve(inputs_.size());
  for (const auto &input : inputs_) {
    if (&input.source.get() != this) {
      dependencies.push_back(input.source);
    }
  }
  return dependencies;
}

auto GraphicsPass::editablePipeline() noexcept
    -> std::optional<std::reference_wrapper<pipe::GraphicsPipeline>> {
  if (pipeline_) {
    return *pipeline_;
  }
  return std::nullopt;
}

auto GraphicsPass::editablePipeline() const noexcept
    -> std::optional<std::reference_wrapper<const pipe::GraphicsPipeline>> {
  if (pipeline_) {
    return *pipeline_;
  }
  return std::nullopt;
}

auto GraphicsPass::historyTarget(uint32_t) const
    -> const pipe::OffscreenTarget & {
  VKR_EXEC_ERROR("Pass '{}' has no previous-frame target", name());
}

void GraphicsPass::createGraphics(
    pipe::GraphicsPipelineDesc pipeline,
    std::vector<pipe::DescriptorSetLayoutDesc> layouts) {
  for (const auto &input : inputs_) {
    if (input.set >= layouts.size()) {
      layouts.resize(static_cast<size_t>(input.set) + 1);
    }
    layouts[input.set].texture(input.binding, input.stages);
  }
  const bool useOwnedLayouts = pipeline.layout.setLayouts.empty();
  if (!layouts.empty()) {
    for (const auto &layout : layouts) {
      if (!layout.isValid()) {
        VKR_EXEC_ERROR("Pass '{}' requires unique descriptor bindings with "
                       "nonzero counts and stages",
                       name());
      }
      for (const auto &binding : layout.bindings) {
        const auto &entry = binding.layout;
        if (entry.descriptorCount != 1 ||
            (entry.descriptorType != VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER &&
             entry.descriptorType != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER &&
             entry.descriptorType != VK_DESCRIPTOR_TYPE_STORAGE_IMAGE &&
             entry.descriptorType !=
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)) {
          VKR_EXEC_ERROR("Pass '{}' has an unsupported descriptor binding {}",
                         name(), entry.binding);
        }
      }
    }
    descriptor_pool_.update(
        pipe::DescriptorPoolDesc::sets(layouts, executor_.framesInFlight()));
    for (size_t set = 0; set < layouts.size(); ++set) {
      auto &layout = *descriptor_layouts_[set];
      layout.update(layouts[set]);
      if (useOwnedLayouts) {
        pipeline.layout.setLayouts.push_back(layout.layout());
      }
      for (auto &sets : descriptor_sets_) {
        sets[set].create();
      }
    }
    for (const auto &input : inputs_) {
      const bool previousFrame = &input.source.get() == this;
      const auto source =
          input.source.get().capability<RenderTargetCapability>();
      for (uint32_t frame = 0; frame < descriptor_sets_.size(); ++frame) {
        const auto &target =
            previousFrame ? historyTarget(frame) : source->get().target(frame);
        const auto &attachment = input.aspect == VK_IMAGE_ASPECT_COLOR_BIT
                                     ? target.color()
                                     : target.depthStencil();
        if ((attachment.aspects() & input.aspect) == 0) {
          VKR_EXEC_ERROR("Pass '{}' source '{}' lacks the sampled image aspect",
                         name(), input.source.get().name());
        }
        descriptor_sets_[frame][input.set].texture(input.binding, attachment);
      }
    }
  }
  pipeline_ = std::make_unique<pipe::GraphicsPipeline>(device_);
  pipeline_->update(pipeline);
}

void GraphicsPass::destroyGraphics() noexcept {
  pipeline_.reset();
  for (auto &sets : descriptor_sets_) {
    for (auto &set : sets) {
      set.destroy();
    }
  }
  for (auto &layout : descriptor_layouts_) {
    layout->destroy();
  }
  descriptor_pool_.destroy();
}

void GraphicsPass::bindPipeline() {
  if (descriptor_pool_.valid()) {
    executor_.bindPipeline(*pipeline_,
                           descriptor_sets_.at(executor_.frameIndex()));
  } else {
    executor_.bindPipeline(*pipeline_);
  }
}

auto GraphicsPass::validateMesh(
    const scene::IMesh &mesh, const pipe::VertexInputDesc &input,
    uint32_t instances,
    std::optional<std::reference_wrapper<const scene::IndexBuffer>>
        overrideIndices) const -> const scene::IndexBuffer & {
  const auto indices = overrideIndices ? overrideIndices : mesh.indexBuffer();
  if (!indices || indices->get().buffer() == VK_NULL_HANDLE ||
      indices->get().indices().empty() || instances == 0) {
    VKR_EXEC_ERROR(
        "Pass '{}' requires initialized mesh indices and at least one instance",
        name());
  }
  for (const auto &binding : input.bindings) {
    const auto stream = mesh.stream(binding.binding);
    const size_t count =
        binding.inputRate == VK_VERTEX_INPUT_RATE_INSTANCE
            ? instances
            : static_cast<size_t>(indices->get().maxIndex()) + 1;
    if (!stream || stream->get().buffer() == VK_NULL_HANDLE ||
        stream->get().stride() != binding.stride ||
        stream->get().vertexCount() < count) {
      VKR_EXEC_ERROR("Pass '{}' mesh binding {} is unavailable or incompatible",
                     name(), binding.binding);
    }
  }
  return indices->get();
}

void GraphicsPass::drawMesh(
    const scene::IMesh &mesh, uint32_t instances,
    std::optional<std::reference_wrapper<const scene::IndexBuffer>>
        overrideIndices) {
  const auto &input = pipeline_->desc().vertexInput;
  const auto &indices = validateMesh(mesh, input, instances, overrideIndices);
  for (const auto &binding : input.bindings) {
    executor_.bindVertexBuffer(binding.binding,
                               mesh.stream(binding.binding)->get());
  }
  executor_.drawIndexed(indices, instances);
}

} // namespace vkr::exec
