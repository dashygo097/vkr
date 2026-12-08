#pragma once

#include "vulkgraph/scene/camera.hh"
#include "vulkgraph/ui/components/ui_component.hh"
#include <vulkan/vulkan.h>

namespace vulkgraph::ui {

class CameraPanel final : public UiComponent {
public:
  CameraPanel(scene::Camera &camera, const VkViewport &viewport,
              const bool &viewportFocused, const bool &viewportHovered);

private:
  void render() override;

  scene::Camera &camera_;
  const VkViewport &viewport_;
  const bool &viewport_focused_;
  const bool &viewport_hovered_;
};

} // namespace vulkgraph::ui
