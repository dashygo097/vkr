#include "vkr/exec/passes/pipeline.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/executor.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/resource/buffers/uniform_buffer.hh"
#include <algorithm>

namespace vkr::exec {

struct SampledAttachment {
  std::reference_wrapper<const Pass> source;
  uint32_t set;
  uint32_t binding;
  VkImageAspectFlagBits aspect;
  VkShaderStageFlags stages;
};

PipelinePass::PipelinePass(Executor &executor, const core::Device &device,
                           VkShaderStageFlagBits defaultSampleStage)
    : executor_(executor), device_(device),
      default_sample_stage_(defaultSampleStage), descriptor_pool_(device),
      descriptor_sets_(executor.framesInFlight()) {}

PipelinePass::~PipelinePass() = default;

template <typename Bind>
auto PipelinePass::bindResource(uint32_t setIndex, uint32_t binding, Bind bind)
    -> PipelinePass & {
  if (setIndex >= descriptor_layouts_.size()) {
    VKR_EXEC_ERROR(
        "Pass '{}', set {}, binding {}: descriptor set is not declared", name(),
        setIndex, binding);
  }
  if (!descriptors_created_) {
    descriptor_layouts_[setIndex]->label(
        fmt::format("Pass '{}', set {}", name(), setIndex));
  }
  for (size_t frame = 0; frame < descriptor_sets_.size(); ++frame) {
    bind(descriptor_sets_[frame][setIndex], frame);
  }
  return *this;
}

auto PipelinePass::uniform(uint32_t setIndex, uint32_t binding,
                           const res::Buffer &buffer) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &buffer](pipe::DescriptorSet &set, size_t) -> void {
        set.uniform(binding, buffer);
      });
}

auto PipelinePass::uniform(uint32_t setIndex, uint32_t binding,
                           const res::BufferSlice &slice) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &slice](pipe::DescriptorSet &set, size_t) -> void {
        set.uniform(binding, slice);
      });
}

auto PipelinePass::uniform(uint32_t setIndex, uint32_t binding,
                           const std::vector<res::UniformBuffer> &buffers)
    -> PipelinePass & {
  if (buffers.size() < descriptor_sets_.size()) {
    VKR_EXEC_ERROR("Pass '{}', set {}, binding {}: expected a uniform buffer "
                   "for each of {} frames, got {}",
                   name(), setIndex, binding, descriptor_sets_.size(),
                   buffers.size());
  }
  return bindResource(
      setIndex, binding,
      [binding, &buffers](pipe::DescriptorSet &set, size_t frame) -> void {
        set.uniform(binding, buffers[frame]);
      });
}

auto PipelinePass::texture(uint32_t setIndex, uint32_t binding,
                           const res::Texture &texture,
                           const res::Sampler &sampler) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &texture, &sampler](pipe::DescriptorSet &set, size_t) -> void {
        set.texture(binding, texture, sampler);
      });
}

auto PipelinePass::storageImage(uint32_t setIndex, uint32_t binding,
                                const res::Texture &texture) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &texture](pipe::DescriptorSet &set, size_t) -> void {
        set.storageImage(binding, texture);
      });
}

auto PipelinePass::texture(uint32_t setIndex, uint32_t binding,
                           const res::Texture2D &texture) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &texture](pipe::DescriptorSet &set, size_t) -> void {
        set.texture(binding, texture);
      });
}

auto PipelinePass::texture(uint32_t setIndex, uint32_t binding,
                           const res::Cubemap &cubemap) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &cubemap](pipe::DescriptorSet &set, size_t) -> void {
        set.texture(binding, cubemap);
      });
}

auto PipelinePass::texture(uint32_t setIndex, uint32_t binding,
                           const pipe::Attachment &attachment)
    -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &attachment](pipe::DescriptorSet &set, size_t) -> void {
        set.texture(binding, attachment);
      });
}

auto PipelinePass::storage(uint32_t setIndex, uint32_t binding,
                           const res::Buffer &buffer) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &buffer](pipe::DescriptorSet &set, size_t) -> void {
        set.storage(binding, buffer);
      });
}

auto PipelinePass::storage(uint32_t setIndex, uint32_t binding,
                           const res::BufferSlice &slice) -> PipelinePass & {
  return bindResource(
      setIndex, binding,
      [binding, &slice](pipe::DescriptorSet &set, size_t) -> void {
        set.storage(binding, slice);
      });
}

void PipelinePass::resizeSets(size_t count) {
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

void PipelinePass::configureDescriptors(size_t setCount) {
  size_t count = setCount;
  for (const auto &input : inputs_) {
    count = std::max(count, static_cast<size_t>(input.set) + 1);
  }
  resizeSets(count);
}

auto PipelinePass::sample(const Pass &source, uint32_t set, uint32_t binding,
                          VkImageAspectFlagBits aspect,
                          VkShaderStageFlags stages) -> PipelinePass & {
  ensureConfigurable();
  if (descriptors_created_) {
    VKR_EXEC_ERROR("Pass '{}' must be destroyed before changing its inputs",
                   name());
  }
  if (!source.capability<RenderTargetCapability>() ||
      (aspect != VK_IMAGE_ASPECT_COLOR_BIT &&
       aspect != VK_IMAGE_ASPECT_DEPTH_BIT)) {
    VKR_EXEC_ERROR("Pass '{}', set {}, binding {}: source '{}' must provide "
                   "a color or depth attachment for sampling",
                   name(), set, binding, source.name());
  }
  if (std::any_of(inputs_.begin(), inputs_.end(),
                  [set, binding](const SampledAttachment &input) -> bool {
                    return input.set == set && input.binding == binding;
                  })) {
    VKR_EXEC_ERROR(
        "Pass '{}' already samples an attachment at set {}, binding {}", name(),
        set, binding);
  }
  resizeSets(
      std::max(descriptor_layouts_.size(), static_cast<size_t>(set) + 1));
  inputs_.push_back({source, set, binding, aspect, stages});
  return *this;
}

auto PipelinePass::dependencies() const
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

auto PipelinePass::historyTarget(uint32_t) const
    -> const pipe::OffscreenTarget & {
  VKR_EXEC_ERROR("Pass '{}' has no previous-frame target", name());
}

void PipelinePass::createDescriptors(
    std::vector<pipe::DescriptorSetLayoutDesc> layouts,
    std::vector<VkDescriptorSetLayout> &pipelineLayouts) {
  for (const auto &input : inputs_) {
    if (input.set >= layouts.size()) {
      layouts.resize(static_cast<size_t>(input.set) + 1);
    }
    auto &layout = layouts[input.set];
    const auto declaration =
        std::find_if(layout.bindings.begin(), layout.bindings.end(),
                     [&input](const pipe::DescriptorBinding &entry) -> bool {
                       return entry.layout.binding == input.binding;
                     });
    if (declaration == layout.bindings.end()) {
      layout.texture(input.binding,
                     input.stages == 0 ? default_sample_stage_ : input.stages);
    } else {
      const auto &binding = declaration->layout;
      if (binding.descriptorType != VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER ||
          binding.descriptorCount != 1 ||
          (binding.stageFlags & input.stages) != input.stages) {
        VKR_EXEC_ERROR("Pass '{}', set {}, binding {}: sampling an attachment "
                       "requires one combined image sampler visible to the "
                       "sampling stages. Declared {}",
                       name(), input.set, input.binding,
                       declaration->toString());
      }
    }
  }
  configureDescriptors(layouts.size());
  const bool useOwnedLayouts = pipelineLayouts.empty();
  if (!useOwnedLayouts && pipelineLayouts.size() < layouts.size()) {
    VKR_EXEC_ERROR(
        "Pass '{}' has more descriptor sets than its pipeline layout", name());
  }
  if (!layouts.empty()) {
    for (size_t set = 0; set < layouts.size(); ++set) {
      const auto &layout = layouts[set];
      if (!layout.isValid()) {
        VKR_EXEC_ERROR("Pass '{}', set {}: descriptor bindings require unique "
                       "indices and nonzero counts and stages",
                       name(), set);
      }
      for (const auto &binding : layout.bindings) {
        const auto &entry = binding.layout;
        if (entry.descriptorCount != 1 ||
            (entry.descriptorType != VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER &&
             entry.descriptorType != VK_DESCRIPTOR_TYPE_STORAGE_BUFFER &&
             entry.descriptorType != VK_DESCRIPTOR_TYPE_STORAGE_IMAGE &&
             entry.descriptorType !=
                 VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER)) {
          VKR_EXEC_ERROR("Pass '{}', set {}: unsupported descriptor {}", name(),
                         set, binding.toString());
        }
      }
    }
    descriptor_pool_.update(
        pipe::DescriptorPoolDesc::sets(layouts, executor_.framesInFlight()));
    for (size_t set = 0; set < layouts.size(); ++set) {
      auto &layout = *descriptor_layouts_[set];
      layout.label(fmt::format("Pass '{}', set {}", name(), set));
      layout.update(layouts[set]);
      for (auto &sets : descriptor_sets_) {
        sets[set].create();
      }
      if (useOwnedLayouts) {
        pipelineLayouts.push_back(layout.layout());
      }
    }
    for (const auto &input : inputs_) {
      const bool previousFrame = &input.source.get() == this;
      const auto source =
          input.source.get().capability<RenderTargetCapability>();
      bindResource(
          input.set, input.binding,
          [&](pipe::DescriptorSet &set, size_t frame) -> void {
            const auto &target = previousFrame ? historyTarget(frame)
                                               : source->get().target(frame);
            const auto &attachment = input.aspect == VK_IMAGE_ASPECT_COLOR_BIT
                                         ? target.color()
                                         : target.depthStencil();
            if ((attachment.aspects() & input.aspect) == 0) {
              VKR_EXEC_ERROR("Pass '{}', set {}, binding {}: source '{}' lacks "
                             "the sampled image aspect",
                             name(), input.set, input.binding,
                             input.source.get().name());
            }
            set.texture(input.binding, attachment);
          });
    }
  }
  descriptors_created_ = true;
}

void PipelinePass::destroyDescriptors() noexcept {
  descriptors_created_ = false;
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

auto PipelinePass::descriptorSets() -> std::vector<pipe::DescriptorSet> & {
  return descriptor_sets_.at(executor_.frameIndex());
}

} // namespace vkr::exec
