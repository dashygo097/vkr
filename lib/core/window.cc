#include "vkr/core/window.hh"
#include "vkr/logger.hh"
#include <algorithm>

#ifdef VKR_WINDOW_BACKEND_SDL3
#include "vkr/util/input_tracer.hh"
#include <SDL3/SDL.h>
#include <utility>
#endif

namespace vkr::core {

std::unordered_map<NativeWindow *, Window *> Window::windows_{};

namespace {
auto pixelExtent(int width, int height) -> VkExtent2D {
  return {static_cast<uint32_t>(std::max(width, 0)),
          static_cast<uint32_t>(std::max(height, 0))};
}
} // namespace

#ifdef VKR_WINDOW_BACKEND_SDL3
Window::Window(WindowDesc &desc) : desc_(desc) {
  const bool firstWindow = windows_.empty();
  if (firstWindow && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    VKR_CORE_ERROR("Failed to initialize SDL video: {}", SDL_GetError());
  }

  try {
    SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (desc_.resizable) {
      flags |= SDL_WINDOW_RESIZABLE;
    }
    window_ =
        SDL_CreateWindow(desc_.title.c_str(), desc_.width, desc_.height, flags);
    if (!window_) {
      VKR_CORE_ERROR("Failed to create SDL Vulkan window: {}", SDL_GetError());
    }
    windows_.emplace(window_, this);
    const auto extent = framebufferSize();
    if (extent.width != 0 && extent.height != 0) {
      desc_.width = extent.width;
      desc_.height = extent.height;
    }
  } catch (...) {
    if (window_) {
      windows_.erase(window_);
      SDL_DestroyWindow(window_);
    }
    if (firstWindow) {
      SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    throw;
  }
}

Window::~Window() {
  windows_.erase(window_);
  SDL_DestroyWindow(window_);
  if (windows_.empty()) {
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
  }
}

auto Window::shouldClose() const -> bool { return close_requested_; }

void Window::requestClose() const { close_requested_ = true; }

void Window::pollEvents() const {
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    dispatchEvent(event);
  }
}

auto Window::framebufferSize() const -> VkExtent2D {
  if (SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) {
    return {};
  }
  int width = 0;
  int height = 0;
  if (!SDL_GetWindowSizeInPixels(window_, &width, &height)) {
    VKR_CORE_ERROR("Failed to query SDL framebuffer size: {}", SDL_GetError());
  }
  return pixelExtent(width, height);
}

void Window::setEventHandler(
    std::function<void(const SDL_Event &)> handler) const {
  event_handler_ = std::move(handler);
}

void Window::dispatchEvent(const SDL_Event &event) {
  const auto it = windows_.find(SDL_GetWindowFromEvent(&event));
  if (it == windows_.end()) {
    for (auto &entry : windows_) {
      auto &window = *entry.second;
      if (event.type == SDL_EVENT_QUIT) {
        window.requestClose();
      }
      if (window.event_handler_) {
        window.event_handler_(event);
      }
    }
    return;
  }

  auto &window = *it->second;
  if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
    window.requestClose();
  } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
             event.type == SDL_EVENT_WINDOW_MINIMIZED ||
             event.type == SDL_EVENT_WINDOW_RESTORED) {
    window.handleFramebufferResize(window.framebufferSize());
  }
  util::InputTracer::processEvent(window.window_, event);
  if (window.event_handler_) {
    window.event_handler_(event);
  }
}
#elif defined(VKR_WINDOW_BACKEND_GLFW)
Window::Window(WindowDesc &desc) : desc_(desc) {
  VKR_CORE_INFO("Creating window: {} ({}x{})...", desc_.title, desc_.width,
                desc_.height);
  const bool firstWindow = windows_.empty();
  if (firstWindow && !glfwInit()) {
    VKR_CORE_ERROR("Failed to initialize GLFW!");
  }

  try {
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, desc_.resizable ? GLFW_TRUE : GLFW_FALSE);

    window_ = glfwCreateWindow(desc_.width, desc_.height, desc_.title.c_str(),
                               nullptr, nullptr);
    if (!window_) {
      VKR_CORE_ERROR("Failed to create GLFW window!");
    }

    windows_.emplace(window_, this);
    glfwSetFramebufferSizeCallback(window_, framebufferSizeCallback);
    VKR_CORE_INFO("Window created successfully.");
  } catch (...) {
    if (window_) {
      glfwSetFramebufferSizeCallback(window_, nullptr);
      windows_.erase(window_);
      glfwDestroyWindow(window_);
      window_ = nullptr;
    }
    if (firstWindow) {
      glfwTerminate();
    }
    throw;
  }
}

Window::~Window() {
  if (!window_) {
    return;
  }

  glfwSetFramebufferSizeCallback(window_, nullptr);
  windows_.erase(window_);
  glfwDestroyWindow(window_);
  window_ = nullptr;
  if (windows_.empty()) {
    glfwTerminate();
  }
}

auto Window::shouldClose() const -> bool {
  return glfwWindowShouldClose(window_);
}

void Window::requestClose() const {
  glfwSetWindowShouldClose(window_, GLFW_TRUE);
}

void Window::pollEvents() const { glfwPollEvents(); }

auto Window::framebufferSize() const -> VkExtent2D {
  int width = 0;
  int height = 0;
  glfwGetFramebufferSize(window_, &width, &height);
  return pixelExtent(width, height);
}

void Window::framebufferSizeCallback(GLFWwindow *glfwWindow, int width,
                                     int height) {
  const auto it = windows_.find(glfwWindow);
  if (it != windows_.end()) {
    it->second->handleFramebufferResize(pixelExtent(width, height));
  }
}
#endif

void Window::waitForFramebufferSize() {
  auto extent = framebufferSize();
  while (!shouldClose() && (extent.width == 0 || extent.height == 0)) {
#ifdef VKR_WINDOW_BACKEND_SDL3
    SDL_Event event;
    if (!SDL_WaitEvent(&event)) {
      VKR_CORE_ERROR("Failed while waiting for SDL events: {}", SDL_GetError());
    }
    dispatchEvent(event);
#elif defined(VKR_WINDOW_BACKEND_GLFW)
    glfwWaitEvents();
#endif
    extent = framebufferSize();
  }
  handleFramebufferResize(extent);
}

void Window::handleFramebufferResize(VkExtent2D extent) {
  desc_.width = extent.width;
  desc_.height = extent.height;
  framebuffer_resized_ = true;
}

} // namespace vkr::core
