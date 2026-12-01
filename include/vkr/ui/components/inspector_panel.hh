#pragma once

#include "vkr/core/device.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/graph.hh"
#include "vkr/scene/scene.hh"
#include "vkr/ui/components/ui_component.hh"
#include "vkr/ui/selection.hh"
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace vkr::ui {

class TexturePreview;

class InspectorPanel final : public UiComponent {
public:
  InspectorPanel(const core::Device &device, const scene::Scene &scene,
                 const Selection &selection,
                 std::function<void(Selection)> onSelect);
  ~InspectorPanel() override;

private:
  friend class UI;

  void createPreview(VkFormat colorFormat, uint32_t framesInFlight);
  void destroyPreview() noexcept;
  void bindGraph(const exec::Graph &graph, const exec::Pass &output);
  void unbindGraph() noexcept;
  void prepare(uint32_t frameIndex, VkCommandBuffer commandBuffer);
  void render() override;
  void renderResource();
  void renderSelectedPass();

  const core::Device &device_;
  const scene::Scene &scene_;
  const Selection &selection_;
  std::function<void(Selection)> on_select_;
  std::unique_ptr<TexturePreview> texture_preview_;
  std::optional<std::reference_wrapper<const exec::Graph>> graph_{};
  std::string_view output_name_{};

  // Resolved once per pass selection, not once per UI frame.
  struct PassEntry {
    std::reference_wrapper<const exec::Pass> pass;
    std::optional<
        std::reference_wrapper<const exec::GraphicsPipelineCapability>>
        pipeline;
    std::optional<std::reference_wrapper<const exec::RenderTargetCapability>>
        target;
    bool presents{false};
    std::vector<std::reference_wrapper<const exec::Pass>> dependencies;
  };
  std::optional<PassEntry> inspected_pass_{};
};

} // namespace vkr::ui
