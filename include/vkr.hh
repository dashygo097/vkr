#pragma once

#ifdef VKR_WINDOW_BACKEND_GLFW
#define GLFW_INCLUDE_VULKAN
#endif

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE

#ifdef VKR_SDL_ACTIVITY
#include <SDL3/SDL_main.h>
#endif

#include "vkr/core/command/buffer.hh"
#include "vkr/core/sync/fence.hh"
#include "vkr/core/sync/semaphore.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/compute/app.hh"
#include "vkr/exec/compute/executor.hh"
#include "vkr/exec/compute/graph.hh"
#include "vkr/exec/compute/passes/compute.hh"
#include "vkr/exec/graph.hh"
#include "vkr/exec/profiler.hh"
#include "vkr/exec/render/app.hh"
#include "vkr/exec/render/passes/feedback_fullscreen.hh"
#include "vkr/exec/render/passes/fullscreen.hh"
#include "vkr/exec/render/passes/graphics.hh"
#include "vkr/exec/render/passes/overlay.hh"
#include "vkr/exec/render/passes/present.hh"
#include "vkr/exec/render/passes/raster.hh"
#include "vkr/exec/render/passes/ui.hh"
#include "vkr/pipeline/attachment.hh"
#include "vkr/pipeline/compute_pipeline.hh"
#include "vkr/pipeline/targets/frame_history.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/pipeline/targets/swapchain.hh"
#include "vkr/pipeline/vertex_input.hh"
#include "vkr/resource/buffer.hh"
#include "vkr/resource/buffers/storage_buffer.hh"
#include "vkr/resource/buffers/uniform_buffer.hh"
#include "vkr/resource/texture.hh"
#include "vkr/resource/textures/cubemap.hh"
#include "vkr/resource/textures/storage_image.hh"
#include "vkr/resource/textures/texture2d.hh"
#include "vkr/scene/geometry/index_buffer.hh"
#include "vkr/scene/geometry/mesh.hh"
#include "vkr/scene/geometry/vbos.hh"
#include "vkr/scene/geometry/vertex_buffer.hh"
#include "vkr/scene/geometry/vertex_import.hh"
#include "vkr/scene/scene.hh"
#include "vkr/scene/transform.hh"
#include "vkr/util/obj_loader.hh"
#include "vkr/util/runtime_path.hh"
#include <exception>
#include <iostream>

// namespace
namespace vkr {
void init() { Logger::init(); }
} // namespace vkr

// macros
#define VKR_APP_RUN(Application)                                               \
  auto main(int, char **) -> int {                                             \
    try {                                                                      \
      Application app{};                                                       \
      app.run();                                                               \
      return 0;                                                                \
    } catch (const std::exception &e) {                                        \
      std::cerr << #Application " failed: " << e.what() << '\n';               \
      return 1;                                                                \
    }                                                                          \
  }

#define VKR_COMP_APP_BENCHMARK(Application, WarmupRuns, MeasuredRuns)          \
  auto main(int, char **) -> int {                                             \
    try {                                                                      \
      Application app{};                                                       \
      app.benchmark((WarmupRuns), (MeasuredRuns));                             \
      return 0;                                                                \
    } catch (const std::exception &e) {                                        \
      std::cerr << #Application " failed: " << e.what() << '\n';               \
      return 1;                                                                \
    }                                                                          \
  }
