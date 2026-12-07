#include "vkr/exec/passes/graphics.hh"
#include "vkr/exec/executor.hh"
#include "vkr/logger.hh"
#include "vkr/scene/geometry/mesh.hh"

namespace vkr::exec {

GraphicsPass::GraphicsPass(Executor &executor, const core::Device &device)
    : PipelinePass(executor, device, VK_SHADER_STAGE_FRAGMENT_BIT) {}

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

void GraphicsPass::createGraphics(
    pipe::GraphicsPipelineDesc pipeline,
    std::vector<pipe::DescriptorSetLayoutDesc> layouts) {
  createDescriptors(std::move(layouts), pipeline.layout.setLayouts);
  pipeline_ = std::make_unique<pipe::GraphicsPipeline>(device_);
  pipeline_->update(pipeline);
}

void GraphicsPass::destroyGraphics() noexcept {
  pipeline_.reset();
  destroyDescriptors();
}

void GraphicsPass::bindPipeline() {
  executor_.bindPipeline(*pipeline_);
  uint32_t setIndex = 0;
  for (auto &set : descriptorSets()) {
    executor_.bindDescriptorSet(*pipeline_, setIndex++, set);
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
