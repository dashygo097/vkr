#pragma once

#include "vulkgraph/scene/scene.hh"
#include "vulkgraph/ui/components/ui_component.hh"
#include "vulkgraph/ui/selection.hh"
#include <functional>

namespace vulkgraph::ui {

class MeshEditorPanel final : public UiComponent {
public:
  MeshEditorPanel(const scene::Scene &scene, const Selection &selection,
                  std::function<void(Selection)> onSelect);

private:
  void render() override;

  const scene::Scene &scene_;
  const Selection &selection_;
  std::function<void(Selection)> on_select_;
  ImGuiTextFilter filter_{};
};

} // namespace vulkgraph::ui
