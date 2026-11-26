#pragma once

#include "vkr/ui/components/ui_component.hh"
#include <imgui.h>

namespace vkr::ui {

class LoggingPanel final : public UiComponent {
public:
  LoggingPanel();
  ~LoggingPanel() override = default;

private:
  void render() override;

  bool auto_scroll_{true};
  int minimum_level_;
  ImGuiTextFilter filter_{};
};

} // namespace vkr::ui
