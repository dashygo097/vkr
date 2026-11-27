#pragma once

#include "vkr/core/command/buffer.hh"
#include "vkr/core/command/pool.hh"
#include "vkr/core/device.hh"
#include "vkr/core/instance.hh"
#include "vkr/core/surface.hh"
#include "vkr/core/swapchain.hh"
#include "vkr/core/window.hh"
#include "vkr/exec/profiler.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/exec/render/graph.hh"
#include "vkr/logger.hh"
#include "vkr/scene/camera.hh"
#include "vkr/scene/scene.hh"
#include "vkr/ui/ui.hh"
#include "vkr/util/asset.hh"
#include "vkr/util/input_tracer.hh"
#include "vkr/util/snapshot.hh"
#include "vkr/util/timer.hh"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace vkr::exec {

struct RenderAppDesc {
  util::AssetDesc asset{};
  core::WindowDesc window{};
  core::InstanceDesc instance{};
  core::DeviceDesc device{};
  core::SwapchainDesc swapchain{};
  core::CommandPoolDesc commandPool{};
  exec::ProfilerDesc profiler{};
  scene::CameraDesc camera{};
  std::optional<ui::UiDesc> ui{};

  uint32_t framesInFlight{0};

  [[nodiscard]] static auto
  windowed(std::string appName, std::string windowTitle, uint32_t width = 1200,
           uint32_t height = 900, uint32_t framesInFlight = 2)
      -> RenderAppDesc {
    RenderAppDesc desc{};
    desc.window = {
        .title = std::move(windowTitle),
        .width = width,
        .height = height,
    };
    desc.instance = {
        .name = std::move(appName),
        .version = VK_MAKE_VERSION(1, 0, 0),
        .surfaceIntegration = core::defaultSurfaceIntegration,
    };
    desc.framesInFlight = framesInFlight;
    return desc;
  }

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return asset.isValid() && window.isValid() && instance.isValid() &&
           device.isValid() && swapchain.isValid() && commandPool.isValid() &&
           framesInFlight > 0 && profiler.isValid() && camera.isValid() &&
           (!ui || ui->isValid());
  }
};

struct RenderAppSnapshot : util::Snapshot {
  core::WindowSnapshot window{};
  scene::CameraSnapshot camera{};
  std::optional<ui::UiSnapshot> ui{};

private:
  [[nodiscard]] auto toToml() const -> toml::table override;
  [[nodiscard]] auto fromToml(const toml::table &data) -> bool override;
};

class RenderApplication {
public:
  explicit RenderApplication() = default;
  virtual ~RenderApplication() = default;

  RenderApplication(const RenderApplication &) = delete;
  auto operator=(const RenderApplication &) -> RenderApplication & = delete;

  void run();
  [[nodiscard]] auto snapshot() const -> RenderAppSnapshot;
  [[nodiscard]] auto hasUI() const noexcept -> bool {
    return static_cast<bool>(ui_);
  }

protected:
  RenderAppDesc ctx{};

  [[nodiscard]] auto assetSystem() -> util::AssetSystem & {
    if (!asset_system_) {
      VKR_EXEC_ERROR(
          "RenderApplication::assetSystem() requested before initialization");
    }
    return *asset_system_;
  }

  [[nodiscard]] auto assetSystem() const -> const util::AssetSystem & {
    if (!asset_system_) {
      VKR_EXEC_ERROR(
          "RenderApplication::assetSystem() requested before initialization");
    }
    return *asset_system_;
  }

  [[nodiscard]] auto window() -> core::Window & {
    if (!window_) {
      VKR_EXEC_ERROR(
          "RenderApplication::window() requested before initialization");
    }
    return *window_;
  }

  [[nodiscard]] auto window() const -> const core::Window & {
    if (!window_) {
      VKR_EXEC_ERROR(
          "RenderApplication::window() requested before initialization");
    }
    return *window_;
  }

  [[nodiscard]] auto instance() -> core::Instance & {
    if (!instance_) {
      VKR_EXEC_ERROR(
          "RenderApplication::instance() requested before initialization");
    }
    return *instance_;
  }

  [[nodiscard]] auto instance() const -> const core::Instance & {
    if (!instance_) {
      VKR_EXEC_ERROR(
          "RenderApplication::instance() requested before initialization");
    }
    return *instance_;
  }

  [[nodiscard]] auto surface() -> core::Surface & {
    if (!surface_) {
      VKR_EXEC_ERROR(
          "RenderApplication::surface() requested before initialization");
    }
    return *surface_;
  }

  [[nodiscard]] auto surface() const -> const core::Surface & {
    if (!surface_) {
      VKR_EXEC_ERROR(
          "RenderApplication::surface() requested before initialization");
    }
    return *surface_;
  }

  [[nodiscard]] auto device() -> core::Device & {
    if (!device_) {
      VKR_EXEC_ERROR(
          "RenderApplication::device() requested before initialization");
    }
    return *device_;
  }

  [[nodiscard]] auto device() const -> const core::Device & {
    if (!device_) {
      VKR_EXEC_ERROR(
          "RenderApplication::device() requested before initialization");
    }
    return *device_;
  }

  [[nodiscard]] auto swapchain() -> core::Swapchain & {
    if (!swapchain_) {
      VKR_EXEC_ERROR(
          "RenderApplication::swapchain() requested before initialization");
    }
    return *swapchain_;
  }

  [[nodiscard]] auto swapchain() const -> const core::Swapchain & {
    if (!swapchain_) {
      VKR_EXEC_ERROR(
          "RenderApplication::swapchain() requested before initialization");
    }
    return *swapchain_;
  }

  [[nodiscard]] auto commandPool() -> core::CommandPool & {
    if (!command_pool_) {
      VKR_EXEC_ERROR(
          "RenderApplication::commandPool() requested before initialization");
    }
    return *command_pool_;
  }

  [[nodiscard]] auto commandPool() const -> const core::CommandPool & {
    if (!command_pool_) {
      VKR_EXEC_ERROR(
          "RenderApplication::commandPool() requested before initialization");
    }
    return *command_pool_;
  }

  [[nodiscard]] auto commandBuffers() -> std::vector<core::CommandBuffer> & {
    if (command_buffers_->empty()) {
      VKR_EXEC_ERROR("RenderApplication::commandBuffers() requested before "
                     "initialization");
    }
    return *command_buffers_;
  }

  [[nodiscard]] auto commandBuffers() const
      -> const std::vector<core::CommandBuffer> & {
    if (command_buffers_->empty()) {
      VKR_EXEC_ERROR("RenderApplication::commandBuffers() requested before "
                     "initialization");
    }
    return *command_buffers_;
  }

  [[nodiscard]] auto scene() -> scene::Scene & {
    if (!scene_) {
      VKR_EXEC_ERROR(
          "RenderApplication::scene() requested before initialization");
    }
    return *scene_;
  }

  [[nodiscard]] auto scene() const -> const scene::Scene & {
    if (!scene_) {
      VKR_EXEC_ERROR(
          "RenderApplication::scene() requested before initialization");
    }
    return *scene_;
  }

  [[nodiscard]] auto inputTracer() -> util::InputTracer & {
    if (!input_tracer_) {
      VKR_EXEC_ERROR(
          "RenderApplication::inputTracer() requested before initialization");
    }
    return *input_tracer_;
  }

  [[nodiscard]] auto inputTracer() const -> const util::InputTracer & {
    if (!input_tracer_) {
      VKR_EXEC_ERROR(
          "RenderApplication::inputTracer() requested before initialization");
    }
    return *input_tracer_;
  }

  [[nodiscard]] auto executor() -> RenderExecutor & {
    if (!executor_) {
      VKR_EXEC_ERROR(
          "RenderApplication::executor() requested before initialization");
    }
    return *executor_;
  }

  [[nodiscard]] auto executor() const -> const RenderExecutor & {
    if (!executor_) {
      VKR_EXEC_ERROR(
          "RenderApplication::executor() requested before initialization");
    }
    return *executor_;
  }

  [[nodiscard]] auto graph() -> RenderGraph & {
    if (!graph_) {
      VKR_EXEC_ERROR(
          "RenderApplication::graph() requested before initialization");
    }
    return *graph_;
  }

  [[nodiscard]] auto graph() const -> const RenderGraph & {
    if (!graph_) {
      VKR_EXEC_ERROR(
          "RenderApplication::graph() requested before initialization");
    }
    return *graph_;
  }

  [[nodiscard]] auto profiler() -> Profiler & {
    if (!profiler_) {
      VKR_EXEC_ERROR(
          "RenderApplication::profiler() requested before initialization");
    }
    return *profiler_;
  }

  [[nodiscard]] auto profiler() const -> const Profiler & {
    if (!profiler_) {
      VKR_EXEC_ERROR(
          "RenderApplication::profiler() requested before initialization");
    }
    return *profiler_;
  }

  [[nodiscard]] auto camera() -> scene::Camera & {
    if (!camera_) {
      VKR_EXEC_ERROR(
          "RenderApplication::camera() requested before initialization");
    }
    return *camera_;
  }

  [[nodiscard]] auto camera() const -> const scene::Camera & {
    if (!camera_) {
      VKR_EXEC_ERROR(
          "RenderApplication::camera() requested before initialization");
    }
    return *camera_;
  }

  [[nodiscard]] auto timer() -> util::Timer & {
    if (!timer_) {
      VKR_EXEC_ERROR(
          "RenderApplication::timer() requested before initialization");
    }
    return *timer_;
  }

  [[nodiscard]] auto timer() const -> const util::Timer & {
    if (!timer_) {
      VKR_EXEC_ERROR(
          "RenderApplication::timer() requested before initialization");
    }
    return *timer_;
  }

  [[nodiscard]] auto ui() -> ui::UI & {
    if (!ui_) {
      VKR_EXEC_ERROR("UI requested before initialization");
    }
    return *ui_;
  }

  [[nodiscard]] auto ui() const -> const ui::UI & {
    if (!ui_) {
      VKR_EXEC_ERROR("UI requested before initialization");
    }
    return *ui_;
  }

  [[nodiscard]] auto resolve(std::string_view path) const
      -> std::filesystem::path {
    return assetSystem().resolve(path);
  }

  virtual void configure() {}
  virtual void onDraw() {}
  virtual void createResources() {}
  virtual void buildGraph() = 0;
  [[nodiscard]] virtual auto shouldClose() const -> bool { return false; }

  [[nodiscard]] virtual auto snapshotPath() const -> std::filesystem::path {
    return "snapshot.toml";
  }

private:
  // components
  std::unique_ptr<util::AssetSystem> asset_system_{};
  std::unique_ptr<core::Window> window_{};
  std::unique_ptr<core::Instance> instance_{};
  std::unique_ptr<core::Surface> surface_{};
  std::unique_ptr<core::Device> device_{};
  std::unique_ptr<core::Swapchain> swapchain_{};
  std::unique_ptr<core::CommandPool> command_pool_{};
  std::unique_ptr<std::vector<core::CommandBuffer>> command_buffers_{};
  std::unique_ptr<scene::Scene> scene_{};
  std::unique_ptr<util::InputTracer> input_tracer_{};
  std::unique_ptr<Profiler> profiler_{};
  std::unique_ptr<util::Timer> timer_{};
  std::unique_ptr<scene::Camera> camera_{};
  std::unique_ptr<RenderExecutor> executor_{};
  std::unique_ptr<ui::UI> ui_{};
  std::unique_ptr<RenderGraph> graph_{};

  // helpers
  void initVulkan();

  void mainLoop();
  void drawFrame();
  void createRenderGraph();
  void recreateSwapchain();

  [[nodiscard]] auto loadSnapshot() const -> std::optional<RenderAppSnapshot>;
};

inline auto RenderAppSnapshot::fromToml(const toml::table &data) -> bool {
  auto next = *this;
  const auto readValue = [](toml::node_view<const toml::node> node,
                            auto &field) -> bool {
    if (!node) {
      return true;
    }
    using Value = std::remove_reference_t<decltype(field)>;
    if constexpr (std::is_same_v<Value, bool>) {
      if (!node.is_boolean()) {
        return false;
      }
    } else if constexpr (std::is_integral_v<Value>) {
      if (!node.is_integer()) {
        return false;
      }
    }
    const auto value = node.value<Value>();
    if (!value) {
      return false;
    }
    field = *value;
    return true;
  };
  const auto readVector = [](toml::node_view<const toml::node> node,
                             glm::vec3 &field) -> bool {
    if (!node) {
      return true;
    }
    const auto *array = node.as_array();
    if (!array || array->size() != 3) {
      return false;
    }
    const auto x = (*array)[0].value<float>();
    const auto y = (*array)[1].value<float>();
    const auto z = (*array)[2].value<float>();
    if (!x || !y || !z) {
      return false;
    }
    field = glm::vec3{*x, *y, *z};
    return true;
  };

  const auto windowData = data["window"];
  const auto cameraData = data["camera"];
  if ((windowData && !windowData.is_table()) ||
      (cameraData && !cameraData.is_table())) {
    return false;
  }
  if (!readValue(windowData["width"], next.window.width) ||
      !readValue(windowData["height"], next.window.height)) {
    return false;
  }

  auto &pose = next.camera;
  if (!readValue(cameraData["locked"], pose.locked) ||
      !readValue(cameraData["movementSpeed"], pose.movementSpeed) ||
      !readValue(cameraData["mouseSensitivity"], pose.mouseSensitivity) ||
      !readValue(cameraData["fov"], pose.fov) ||
      !readValue(cameraData["aspectRatio"], pose.aspectRatio) ||
      !readValue(cameraData["nearPlane"], pose.nearPlane) ||
      !readValue(cameraData["farPlane"], pose.farPlane) ||
      !readVector(cameraData["pos"], pose.pos) ||
      !readVector(cameraData["worldUp"], pose.worldUp) ||
      !readValue(cameraData["yaw"], pose.yaw) ||
      !readValue(cameraData["pitch"], pose.pitch)) {
    return false;
  }

  if (const auto uiData = data["ui"]) {
    const auto themeData = uiData["theme"];
    if (!uiData.is_table() || (themeData && !themeData.is_table())) {
      return false;
    }

    auto state = next.ui.value_or(ui::UiSnapshot{});
    auto mode = static_cast<int64_t>(state.layoutMode);
    if (!readValue(uiData["layoutMode"], mode) ||
        (mode != ui::LayoutMode::Standard &&
         mode != ui::LayoutMode::FullScreen) ||
        !readValue(uiData["viewportFlipY"], state.viewportFlipY)) {
      return false;
    }
    state.layoutMode = static_cast<ui::LayoutMode>(mode);

    auto &theme = state.theme;
    auto accent = static_cast<uint8_t>(theme.accent);
    auto density = static_cast<uint8_t>(theme.density);
    if (!readValue(themeData["accent"], accent) ||
        !readValue(themeData["rounding"], theme.rounding) ||
        !readValue(themeData["alpha"], theme.alpha) ||
        !readValue(themeData["dark"], theme.dark) ||
        !readValue(themeData["density"], density) ||
        !readValue(themeData["scale"], theme.scale) ||
        !readValue(themeData["textScale"], theme.textScale) ||
        !readValue(themeData["controlBorders"], theme.controlBorders)) {
      return false;
    }
    theme.accent = static_cast<ui::ThemeAccent>(accent);
    theme.density = static_cast<ui::ThemeDensity>(density);
    next.ui = state;
  }

  if (!next.window.isValid() || !pose.isValid() ||
      (next.ui && !next.ui->isValid())) {
    return false;
  }
  *this = next;
  return true;
}

inline auto RenderAppSnapshot::toToml() const -> toml::table {
  const auto vector = [](const glm::vec3 &value) -> toml::array {
    return toml::array{value.x, value.y, value.z};
  };
  toml::table data{
      {"window",
       toml::table{{"width", window.width}, {"height", window.height}}},
      {"camera",
       toml::table{
           {"locked", camera.locked},
           {"movementSpeed", camera.movementSpeed},
           {"mouseSensitivity", camera.mouseSensitivity},
           {"fov", camera.fov},
           {"aspectRatio", camera.aspectRatio},
           {"nearPlane", camera.nearPlane},
           {"farPlane", camera.farPlane},
           {"pos", vector(camera.pos)},
           {"worldUp", vector(camera.worldUp)},
           {"yaw", camera.yaw},
           {"pitch", camera.pitch},
       }},
  };

  if (ui) {
    const auto &theme = ui->theme;
    data.insert("ui", toml::table{
                          {"layoutMode", static_cast<int64_t>(ui->layoutMode)},
                          {"viewportFlipY", ui->viewportFlipY},
                          {"theme",
                           toml::table{
                               {"accent", static_cast<int64_t>(theme.accent)},
                               {"rounding", theme.rounding},
                               {"alpha", theme.alpha},
                               {"dark", theme.dark},
                               {"density", static_cast<int64_t>(theme.density)},
                               {"scale", theme.scale},
                               {"textScale", theme.textScale},
                               {"controlBorders", theme.controlBorders},
                           }},
                      });
  }
  return data;
}

} // namespace vkr::exec
