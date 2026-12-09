#include "vulkgraph/core/window.hh"
#include "vulkgraph/logger.hh"
#include <algorithm>

#if defined(VULKGRAPH_WINDOW_BACKEND_SDL3)
#include "window_sdl3.inc"

#elif defined(VULKGRAPH_WINDOW_BACKEND_GLFW)
#include "window_glfw.inc"

#elif defined(VULKGRAPH_WINDOW_BACKEND_ANDROID)
#include "window_android.inc"

#endif

namespace vulkgraph::core {

Window::~Window() {
#ifdef VULKGRAPH_WINDOW_BACKEND_SDL3
  if (window_) {
    windows_.erase(&window_->get());
  }
#endif
  if (owns_window_) {
    destroy(window_->get());
  }
}

void Window::update(const WindowDesc &desc) {
  if (window_) {
    VULKGRAPH_CORE_ERROR("Window is already initialized");
  }
  if (!desc.isValid()) {
    VULKGRAPH_CORE_ERROR("Invalid window descriptor");
  }

  const bool owned = !desc.nativeWindow;
  auto &window = owned ? create(desc) : desc.nativeWindow->get();
  uint32_t width = 0;
  uint32_t height = 0;

  try {
    readSize(window, width, height);

#ifdef VULKGRAPH_WINDOW_BACKEND_SDL3
    if (!windows_.emplace(&window, this).second) {
      VULKGRAPH_CORE_ERROR("SDL window is already bound");
    }
#elif defined(VULKGRAPH_WINDOW_BACKEND_GLFW)
    if (!owned) {
      glfw_initialized_by_vulkgraph = false;
    }
#endif
  } catch (...) {
    if (owned) {
      destroy(window);
    }
    throw;
  }

  window_.emplace(window);
  owns_window_ = owned;
  width_ = width;
  height_ = height;
}

void Window::restore(const WindowSnapshot &size) {
  if (!window_ || !size.isValid()) {
    VULKGRAPH_CORE_ERROR(
        "Window restore requires a bound window and a valid size");
  }
  if (!owns_window_) {
    return;
  }
  const auto current = snapshot();
  if (current.width != size.width || current.height != size.height) {
    resize(nativeWindow(), size);
    (void)refresh();
  }
}

auto Window::nativeWindow() const -> NativeWindow & {
  if (!window_) {
    VULKGRAPH_CORE_ERROR("Window is not initialized");
  }
  return window_->get();
}

auto Window::refresh() -> bool {
  uint32_t width = 0;
  uint32_t height = 0;
  readSize(nativeWindow(), width, height);

  const bool resized = width != width_ || height != height_;
  width_ = width;
  height_ = height;
  framebuffer_resized_ |= resized;
  return resized;
}

void Window::waitUntilDrawable() {
  (void)refresh();
  while (!shouldClose() && (width_ == 0 || height_ == 0)) {
    waitEvents();
    (void)refresh();
  }
}

} // namespace vulkgraph::core
