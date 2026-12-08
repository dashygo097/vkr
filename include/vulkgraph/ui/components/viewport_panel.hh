#pragma once

#include "vulkgraph/ui/components/ui_component.hh"
#include <vulkan/vulkan.h>

namespace vulkgraph::ui {

class ViewportPanel final : public UiComponent {
public:
  ViewportPanel(VkViewport &viewport, bool &focused, bool &hovered);

  void setTexture(VkDescriptorSet texture) noexcept { texture_ = texture; }
  void flipY(bool flip) noexcept { flip_y_ = flip; }
  void renderFullscreen(VkDescriptorSet texture);

  [[nodiscard]] auto inputItemId() const noexcept -> ImGuiID {
    return input_item_id_;
  }

  void renderWindow() override;

private:
  void render() override;
  [[nodiscard]] auto windowFlags() const noexcept -> ImGuiWindowFlags override;

  VkViewport &viewport_;
  bool &focused_;
  bool &hovered_;
  ImGuiID input_item_id_{0};
  VkDescriptorSet texture_{VK_NULL_HANDLE};
  bool flip_y_{false};
};

} // namespace vulkgraph::ui
