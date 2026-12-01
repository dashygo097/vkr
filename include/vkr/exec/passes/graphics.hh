#pragma once

#include "vkr/exec/capability.hh"
#include "vkr/exec/passes/pipeline.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include <memory>

namespace vkr::scene {
class IMesh;
class IndexBuffer;
} // namespace vkr::scene

namespace vkr::exec {

class Executor;

class GraphicsPass : public PipelinePass, public GraphicsPipelineCapability {
public:
  [[nodiscard]] auto editablePipeline() noexcept
      -> std::optional<std::reference_wrapper<pipe::GraphicsPipeline>> override;
  [[nodiscard]] auto editablePipeline() const noexcept -> std::optional<
      std::reference_wrapper<const pipe::GraphicsPipeline>> override;

protected:
  [[nodiscard]] auto requiredQueueFlags() const noexcept
      -> VkQueueFlags override {
    return VK_QUEUE_GRAPHICS_BIT;
  }

  explicit GraphicsPass(Executor &executor, const core::Device &device);

  void createGraphics(pipe::GraphicsPipelineDesc pipeline,
                      std::vector<pipe::DescriptorSetLayoutDesc> layouts);
  void destroyGraphics() noexcept;
  void bindPipeline();
  [[nodiscard]] auto
  validateMesh(const scene::IMesh &mesh, const pipe::VertexInputDesc &input,
               uint32_t instances,
               std::optional<std::reference_wrapper<const scene::IndexBuffer>>
                   indices = {}) const -> const scene::IndexBuffer &;
  void drawMesh(const scene::IMesh &mesh, uint32_t instances,
                std::optional<std::reference_wrapper<const scene::IndexBuffer>>
                    indices = {});

  std::unique_ptr<pipe::GraphicsPipeline> pipeline_;
};

} // namespace vkr::exec
