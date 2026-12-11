#pragma once

#include "vulkgraph/pipeline/graphics_pipeline.hh"
#include "vulkgraph/pipeline/targets/offscreen.hh"
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace vulkgraph::pipe {
class DescriptorSet;
}

namespace vulkgraph::exec {

class GraphicsPipelineCapability {
public:
  virtual ~GraphicsPipelineCapability() = default;

  [[nodiscard]] virtual auto pipeline() noexcept
      -> std::optional<std::reference_wrapper<pipe::GraphicsPipeline>> = 0;
  [[nodiscard]] virtual auto pipeline() const noexcept -> std::optional<
      std::reference_wrapper<const pipe::GraphicsPipeline>> = 0;
};

class RenderTargetCapability {
public:
  virtual ~RenderTargetCapability() = default;

  [[nodiscard]] virtual auto target(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget & = 0;
  virtual void resize(VkExtent2D) {}
};

class DescriptorSetsCapability {
public:
  virtual ~DescriptorSetsCapability() = default;

  [[nodiscard]] virtual auto descriptorSets(uint32_t frame)
      -> std::vector<pipe::DescriptorSet> & = 0;
};

} // namespace vulkgraph::exec
