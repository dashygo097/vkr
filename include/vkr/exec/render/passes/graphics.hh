#pragma once

#include "vkr/exec/capability.hh"
#include "vkr/exec/pass.hh"
#include "vkr/pipeline/descriptors/pool.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include <memory>

namespace vkr::res {
class UniformBuffer;
} // namespace vkr::res

namespace vkr::scene {
class IMesh;
class IndexBuffer;
} // namespace vkr::scene

namespace vkr::exec {

class RenderExecutor;

class GraphicsPass : public Pass, public GraphicsPipelineCapability {
public:
  void sample(const Pass &source, uint32_t set, uint32_t binding,
              VkImageAspectFlagBits aspect = VK_IMAGE_ASPECT_COLOR_BIT,
              VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT);

  auto uniform(uint32_t setIndex, uint32_t binding, const res::Buffer &buffer)
      -> GraphicsPass &;
  auto uniform(uint32_t setIndex, uint32_t binding,
               const res::BufferSlice &slice) -> GraphicsPass &;
  auto uniform(uint32_t setIndex, uint32_t binding,
               const std::vector<res::UniformBuffer> &buffers)
      -> GraphicsPass &;

  auto texture(uint32_t setIndex, uint32_t binding, const res::Texture &texture,
               const res::Sampler &sampler) -> GraphicsPass &;
  auto storage(uint32_t setIndex, uint32_t binding, const res::Texture &texture)
      -> GraphicsPass &;

  auto texture(uint32_t setIndex, uint32_t binding,
               const res::Texture2D &texture) -> GraphicsPass &;
  auto texture(uint32_t setIndex, uint32_t binding, const res::Cubemap &cubemap)
      -> GraphicsPass &;
  auto texture(uint32_t setIndex, uint32_t binding,
               const pipe::Attachment &attachment) -> GraphicsPass &;

  auto storage(uint32_t setIndex, uint32_t binding, const res::Buffer &buffer)
      -> GraphicsPass &;
  auto storage(uint32_t setIndex, uint32_t binding,
               const res::BufferSlice &slice) -> GraphicsPass &;

  [[nodiscard]] auto dependencies() const
      -> std::vector<std::reference_wrapper<const Pass>> override;
  [[nodiscard]] auto editablePipeline() noexcept
      -> std::optional<std::reference_wrapper<pipe::GraphicsPipeline>> override;
  [[nodiscard]] auto editablePipeline() const noexcept -> std::optional<
      std::reference_wrapper<const pipe::GraphicsPipeline>> override;

protected:
  explicit GraphicsPass(RenderExecutor &executor, const core::Device &device);

  void configureDescriptors(size_t setCount);
  void createGraphics(pipe::GraphicsPipelineDesc pipeline,
                      std::vector<pipe::DescriptorSetLayoutDesc> layouts);
  [[nodiscard]] virtual auto historyTarget(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget &;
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

  RenderExecutor &executor_;
  const core::Device &device_;

private:
  pipe::DescriptorPool descriptor_pool_;
  struct Input {
    std::reference_wrapper<const Pass> source;
    uint32_t set;
    uint32_t binding;
    VkImageAspectFlagBits aspect;
    VkShaderStageFlags stages;
  };

  std::vector<std::unique_ptr<pipe::DescriptorSetLayout>> descriptor_layouts_;
  std::vector<Input> inputs_;
  void resizeSets(size_t count);

  std::vector<std::vector<pipe::DescriptorSet>> descriptor_sets_;

protected:
  std::unique_ptr<pipe::GraphicsPipeline> pipeline_;
};

} // namespace vkr::exec
