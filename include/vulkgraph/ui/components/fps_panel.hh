#pragma once

#include "vulkgraph/ui/components/ui_component.hh"
#include "vulkgraph/util/timer.hh"
#include <array>
#include <cstdint>

namespace vulkgraph::ui {
static constexpr uint32_t FPS_PANEL_HISTORY_SIZE = 256;

class FPSPanel final : public UiComponent {
public:
  explicit FPSPanel(util::Timer &timer);
  ~FPSPanel() override = default;

  FPSPanel(const FPSPanel &) = delete;
  auto operator=(const FPSPanel &) -> FPSPanel & = delete;

  void clear();
  void sampleFrame();

private:
  void render() override;
  void renderFrameLimit();
  void renderHistory(float budget, float ceiling);

  // dependencies
  util::Timer &timer_;

  // components
  std::array<float, FPS_PANEL_HISTORY_SIZE> frame_times_{};
  uint32_t next_sample_{0};
  uint32_t sample_count_{0};
  uint64_t last_sampled_frame_{0};
  float max_fps_edit_{60.0f};
  bool paused_{false};
};
} // namespace vulkgraph::ui
