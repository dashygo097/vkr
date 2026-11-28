#pragma once

#include "vkr/exec/capability.hh"
#include "vkr/exec/render/passes/graphics.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/scene/geometry/mesh.hh"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace vkr::exec {

struct OverlayPassDesc {
  std::vector<pipe::DescriptorSetLayoutDesc> descriptorLayouts{};
  pipe::GraphicsPipelineDesc pipeline{};

  auto layout(uint32_t setIndex) -> pipe::DescriptorSetLayoutDesc & {
    if (setIndex >= descriptorLayouts.size()) {
      descriptorLayouts.resize(static_cast<size_t>(setIndex) + 1);
    }
    return descriptorLayouts[setIndex];
  }

  auto uniform(uint32_t setIndex, uint32_t binding,
               VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT)
      -> OverlayPassDesc & {
    layout(setIndex).uniform(binding, stages);
    return *this;
  }

  auto texture(uint32_t setIndex, uint32_t binding,
               VkShaderStageFlags stages = VK_SHADER_STAGE_FRAGMENT_BIT)
      -> OverlayPassDesc & {
    layout(setIndex).texture(binding, stages);
    return *this;
  }

  [[nodiscard]] static auto wireframe(pipe::GraphicsPipelineDesc pipelineDesc)
      -> OverlayPassDesc;
};

class OverlayPass final : public GraphicsPass, public RenderTargetCapability {
public:
  explicit OverlayPass(RenderExecutor &executor, const core::Device &device,
                       const core::CommandPool &commandPool, Pass &source);
  ~OverlayPass() override;

  OverlayPass(const OverlayPass &) = delete;
  auto operator=(const OverlayPass &) -> OverlayPass & = delete;

  void create() override;
  void destroy() noexcept override;
  void update(const OverlayPassDesc &desc);
  void record() override;
  [[nodiscard]] auto dependencies() const
      -> std::vector<std::reference_wrapper<const Pass>> override;

  auto mesh(const scene::IMesh &mesh, uint32_t instances = 1) -> OverlayPass &;
  void clearMesh();

  [[nodiscard]] auto target(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget & override;

private:
  const core::CommandPool &command_pool_;
  Pass &source_;
  OverlayPassDesc desc_{};
  std::optional<std::reference_wrapper<const RenderTargetCapability>>
      target_source_{};
  std::optional<std::reference_wrapper<const scene::IMesh>> mesh_{};
  std::unique_ptr<scene::IndexBuffer> line_indices_;
  uint32_t instances_{1};

  void validate(const OverlayPassDesc &desc) const;
  [[nodiscard]] auto validateTargets() const -> VkFormat;
  [[nodiscard]] auto createIndices(const scene::IndexBuffer &triangles) const
      -> std::unique_ptr<scene::IndexBuffer>;
};

} // namespace vkr::exec
