#pragma once

#include "vkr/core/device.hh"
#include "vkr/core/instance.hh"
#include "vkr/core/window.hh"
#include "vkr/scene/camera.hh"
#include "vkr/scene/scene.hh"
#include "vkr/ui/components/assets_panel.hh"
#include "vkr/ui/components/camera_panel.hh"
#include "vkr/ui/components/exec_graph_panel.hh"
#include "vkr/ui/components/fps_panel.hh"
#include "vkr/ui/components/inspector_panel.hh"
#include "vkr/ui/components/logging_panel.hh"
#include "vkr/ui/components/mesh_editor_panel.hh"
#include "vkr/ui/components/resource_tree.hh"
#include "vkr/ui/components/shader_editor.hh"
#include "vkr/ui/components/ui_component.hh"
#include "vkr/ui/components/viewport_panel.hh"
#include "vkr/ui/selection.hh"
#include "vkr/ui/theme.hh"
#include "vkr/util/asset.hh"
#include "vkr/util/input_tracer.hh"
#include "vkr/util/timer.hh"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace vkr::exec {
class RenderApplication;
class Graph;
class Pass;
class UiPass;
} // namespace vkr::exec

namespace vkr::ui {

enum LayoutMode {
  FullScreen,
  Standard,
};

struct UiDesc {
  LayoutMode layoutMode{LayoutMode::Standard};
  ThemeDesc theme{};
  bool viewportFlipY{false};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return (layoutMode == LayoutMode::FullScreen ||
            layoutMode == LayoutMode::Standard) &&
           theme.isValid();
  }
};

struct UiSnapshot {
  LayoutMode layoutMode{LayoutMode::Standard};
  ThemeSnapshot theme{};
  bool viewportFlipY{false};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return (layoutMode == LayoutMode::FullScreen ||
            layoutMode == LayoutMode::Standard) &&
           theme.isValid();
  }
};

class UI {
public:
  explicit UI(const core::Window &window, const core::Instance &instance,
              const core::Device &device, scene::Scene &scene,
              const util::AssetSystem &assetSystem, scene::Camera &camera,
              const util::InputTracer &input, util::Timer &timer);
  ~UI();

  UI(const UI &) = delete;
  auto operator=(const UI &) -> UI & = delete;

  void update(const UiDesc &desc);
  [[nodiscard]] auto valid() const noexcept -> bool { return created_; }

  void restore(const UiSnapshot &snapshot);
  [[nodiscard]] auto snapshot() const noexcept -> UiSnapshot;

  void layoutMode(LayoutMode mode) noexcept { layout_mode_ = mode; }

  void switchLayoutMode() noexcept {
    switch (layout_mode_) {
    case LayoutMode::FullScreen:
      layout_mode_ = LayoutMode::Standard;
      break;
    case LayoutMode::Standard:
      layout_mode_ = LayoutMode::FullScreen;
      break;
    }
  }

  void viewport(const VkViewport &viewport) noexcept { viewport_ = viewport; }

  void requestViewportFocus() noexcept { viewport_focus_requested_ = true; }

  [[nodiscard]] auto layoutMode() const noexcept -> LayoutMode {
    return layout_mode_;
  }

  [[nodiscard]] auto viewport() const noexcept -> const VkViewport & {
    return viewport_;
  }

  [[nodiscard]] auto viewportFocused() const noexcept -> bool {
    return viewport_focused_;
  }

  [[nodiscard]] auto viewportHovered() const noexcept -> bool {
    return viewport_hovered_;
  }

  [[nodiscard]] auto theme() const noexcept -> ThemeSnapshot {
    return theme_.snapshot();
  }

private:
  friend class exec::RenderApplication;
  friend class exec::UiPass;

  void create();
  void destroy() noexcept;
  void configureRenderer(VkFormat colorFormat, uint32_t framesInFlight);
  void shutdownRenderer() noexcept;
  void bindGraph(exec::Graph &graph, const exec::Pass &source,
                 const exec::Pass &output);
  void unbindGraph() noexcept;
  void beginFrame();
  void trackCamera();
  void prepare(uint32_t frameIndex, VkCommandBuffer commandBuffer);
  void render(VkCommandBuffer commandBuffer, VkDescriptorSet viewportTexture);

  // dependencies
  const core::Window &window_;
  const core::Instance &instance_;
  const core::Device &device_;
  scene::Scene &scene_;
  const util::AssetSystem &asset_system_;
  scene::Camera &camera_;
  const util::InputTracer &input_;
  util::Timer &timer_;

  // components
  std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context_{
      nullptr, &ImGui::DestroyContext};
  std::unique_ptr<ViewportPanel> viewport_panel_;
  std::unique_ptr<ResourceTree> resource_tree_;
  std::unique_ptr<ExecGraphPanel> graph_panel_;
  std::unique_ptr<AssetsPanel> assets_panel_;
  std::unique_ptr<CameraPanel> camera_panel_;
  std::unique_ptr<MeshEditorPanel> mesh_editor_panel_;
  std::unique_ptr<InspectorPanel> inspector_panel_;
  std::unique_ptr<FPSPanel> fps_panel_;
  std::unique_ptr<ShaderEditor> shader_editor_;
  std::unique_ptr<LoggingPanel> logging_panel_;

  // state
  uint32_t frames_in_flight_{0};
  LayoutMode layout_mode_{LayoutMode::Standard};
  Theme theme_{};
  ThemeColorSpace theme_color_space_{ThemeColorSpace::Srgb};
  bool viewport_flip_y_{false};
  Selection selection_{};
  VkViewport viewport_{};
  bool camera_input_blocked_{false};
  bool viewport_focused_{false};
  bool viewport_hovered_{false};
  bool viewport_focus_requested_{false};
  bool platform_initialized_{false};
  VkFormat color_format_{VK_FORMAT_UNDEFINED};
  bool created_{false};
  bool frame_started_{false};
  std::string output_name_{};
  ImGuiID dockspace_id_{0};
  bool dock_layout_dirty_{false};
  float dpi_scale_{1.0f};
  bool theme_dirty_{true};
  std::vector<std::reference_wrapper<UiComponent>> dock_components_{};
#ifdef VKR_WINDOW_BACKEND_SDL3
  std::shared_ptr<const core::Window::EventHandler> platform_events_{};
#endif

  // helpers
  void updateTheme();
  void select(Selection selection);
  void renderFullScreen(VkDescriptorSet viewportTexture);
  void renderDockspace();
  void setupDockingLayout();
  void resetDockingLayout() noexcept;
  void renderMainMenu();
  void renderStatusBar();
  void renderWorkspacePanels(VkDescriptorSet viewportTexture);
  void renderThemeControls();
};

} // namespace vkr::ui
