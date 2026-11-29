#include "vkr/core/window.hh"
#include "vkr/logger.hh"
#include <algorithm>

#ifdef VKR_WINDOW_BACKEND_SDL3
#include <SDL3/SDL.h>
#include <utility>

#elif defined(VKR_WINDOW_BACKEND_ANDROID)
#include <android/native_window.h>

#endif

namespace vkr::core {

#if defined(VKR_WINDOW_BACKEND_SDL3) || defined(VKR_WINDOW_BACKEND_GLFW)
std::unordered_map<NativeWindow *, Window *> Window::windows_{};
#endif

#ifdef VKR_WINDOW_BACKEND_ANDROID
Window::Window(NativeWindow &window, uint32_t width, uint32_t height)
    : window_(std::ref(window)), width_(width), height_(height) {
  ANativeWindow_acquire(&window);
}

Window::~Window() {
  if (window_) {
    ANativeWindow_release(nativeWindow());
  }
}

void Window::update(const WindowDesc &desc) {
  if (window_) {
    VKR_CORE_ERROR("Window is already initialized");
  }
  if (!desc.isValid()) {
    VKR_CORE_ERROR(
        "Android requires a native window and positive pixel dimensions");
  }

  window_ = desc.nativeWindow;
  ANativeWindow_acquire(nativeWindow());
  width_ = desc.width;
  height_ = desc.height;
}

auto Window::resize(uint32_t width, uint32_t height) noexcept -> bool {
  const bool resized = width_ != width || height_ != height;
  width_ = width;
  height_ = height;
  framebuffer_resized_ |= resized;
  return resized;
}

auto Window::shouldClose() const -> bool {
  return !window_ || close_requested_;
}

void Window::requestClose() const { close_requested_ = true; }

// Android dispatches events through the host. Query the current pixel size
// here.
void Window::pollEvents() const { updateFramebufferSize(); }

#elif defined(VKR_WINDOW_BACKEND_SDL3)
void Window::update(const WindowDesc &desc) {
  if (window_) {
    VKR_CORE_ERROR("Window is already initialized");
  }
  if (!desc.isValid()) {
    VKR_CORE_ERROR("Invalid window descriptor");
  }

  const bool firstWindow = windows_.empty();
  if (firstWindow && !SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    VKR_CORE_ERROR("Failed to initialize SDL video: {}", SDL_GetError());
  }

  try {
    SDL_WindowFlags flags = SDL_WINDOW_VULKAN | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (desc.resizable) {
      flags |= SDL_WINDOW_RESIZABLE;
    }
    window_ =
        SDL_CreateWindow(desc.title.c_str(), desc.width, desc.height, flags);
    if (!window_) {
      VKR_CORE_ERROR("Failed to create SDL Vulkan window: {}", SDL_GetError());
    }
    windows_.emplace(window_, this);
    updateFramebufferSize();
    framebuffer_resized_ = false;
  } catch (...) {
    if (window_) {
      windows_.erase(window_);
      SDL_DestroyWindow(window_);
      window_ = nullptr;
    }
    if (firstWindow) {
      SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    throw;
  }
}

Window::~Window() {
  if (!window_) {
    return;
  }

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

auto Window::observeEvents(NativeWindow &window, EventHandler handler)
    -> std::shared_ptr<const EventHandler> {
  const auto registered = windows_.find(&window);
  if (registered == windows_.end() || !handler) {
    return {};
  }

  auto connection = std::make_shared<const EventHandler>(std::move(handler));
  registered->second->addEventObserver(connection);
  return connection;
}

void Window::setEventHandler(EventHandler handler) const {
  if (!handler) {
    event_handler_.reset();
    return;
  }
  auto connection = std::make_shared<const EventHandler>(std::move(handler));
  addEventObserver(connection);
  event_handler_ = std::move(connection);
}

void Window::addEventObserver(
    const std::shared_ptr<const EventHandler> &handler) const {
  auto observers = std::make_shared<EventObservers>();
  if (event_observers_) {
    observers->reserve(event_observers_->size() + 1);
    for (const auto &observer : *event_observers_) {
      if (!observer.expired()) {
        observers->push_back(observer);
      }
    }
  }
  observers->emplace_back(handler);
  event_observers_ = std::move(observers);
}

void Window::dispatchEvent(const SDL_Event &event) {
  const auto notify = [&event](Window &window) -> void {
    const auto observers = window.event_observers_;
    if (!observers) {
      return;
    }
    for (const auto &observer : *observers) {
      if (const auto handler = observer.lock()) {
        (*handler)(event);
      }
    }
  };
  const auto it = windows_.find(SDL_GetWindowFromEvent(&event));
  if (it == windows_.end()) {
    for (auto &entry : windows_) {
      auto &window = *entry.second;
      if (event.type == SDL_EVENT_QUIT) {
        window.requestClose();
      }
      notify(window);
    }
    return;
  }

  auto &window = *it->second;
  if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
    window.requestClose();
  } else if (event.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
             event.type == SDL_EVENT_WINDOW_MINIMIZED ||
             event.type == SDL_EVENT_WINDOW_RESTORED) {
    window.updateFramebufferSize();
  }
  notify(window);
}
#elif defined(VKR_WINDOW_BACKEND_GLFW)
void Window::update(const WindowDesc &desc) {
  if (window_) {
    VKR_CORE_ERROR("Window is already initialized");
  }
  if (!desc.isValid()) {
    VKR_CORE_ERROR("Invalid window descriptor");
  }

  VKR_CORE_INFO("Creating window: {} ({}x{})...", desc.title, desc.width,
                desc.height);
  const bool firstWindow = windows_.empty();
  if (firstWindow && !glfwInit()) {
    VKR_CORE_ERROR("Failed to initialize GLFW!");
  }

  try {
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_RESIZABLE, desc.resizable ? GLFW_TRUE : GLFW_FALSE);

    window_ = glfwCreateWindow(desc.width, desc.height, desc.title.c_str(),
                               nullptr, nullptr);
    if (!window_) {
      VKR_CORE_ERROR("Failed to create GLFW window!");
    }

    windows_.emplace(window_, this);
    glfwSetFramebufferSizeCallback(window_, framebufferSizeCallback);
    updateFramebufferSize();
    framebuffer_resized_ = false;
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

void Window::framebufferSizeCallback(GLFWwindow *glfwWindow, int, int) {
  const auto it = windows_.find(glfwWindow);
  if (it != windows_.end()) {
    it->second->updateFramebufferSize();
  }
}
#endif

void Window::waitUntilDrawable() {
  updateFramebufferSize();
  while (!shouldClose() && (width_ == 0 || height_ == 0)) {
#ifdef VKR_WINDOW_BACKEND_SDL3
    SDL_Event event;
    if (!SDL_WaitEvent(&event)) {
      VKR_CORE_ERROR("Failed while waiting for SDL events: {}", SDL_GetError());
    }
    dispatchEvent(event);
#elif defined(VKR_WINDOW_BACKEND_GLFW)
    glfwWaitEvents();

#elif defined(VKR_WINDOW_BACKEND_ANDROID)
    VKR_CORE_ERROR("The Android native window has no drawable surface");

#endif
    updateFramebufferSize();
  }
}

void Window::restore(const WindowSnapshot &snapshot) {
  if (!window_) {
    VKR_CORE_ERROR("Window restored before initialization");
  }
  if (!snapshot.isValid()) {
    VKR_CORE_ERROR("Invalid window snapshot");
  }
  const auto current = this->snapshot();
  if (current.width == snapshot.width && current.height == snapshot.height) {
    return;
  }

#ifdef VKR_WINDOW_BACKEND_SDL3
  if (!SDL_SetWindowSize(window_, static_cast<int>(snapshot.width),
                         static_cast<int>(snapshot.height))) {
    VKR_CORE_WARN("Failed to restore SDL window size: {}", SDL_GetError());
  }

#elif defined(VKR_WINDOW_BACKEND_GLFW)
  glfwSetWindowSize(window_, static_cast<int>(snapshot.width),
                    static_cast<int>(snapshot.height));

#endif
  updateFramebufferSize();
}

auto Window::snapshot() const -> WindowSnapshot {
  if (!window_) {
    return {};
  }
#ifdef VKR_WINDOW_BACKEND_ANDROID
  return {width_, height_};

#else
  int width = 0;
  int height = 0;

#ifdef VKR_WINDOW_BACKEND_SDL3
  if (!SDL_GetWindowSize(window_, &width, &height)) {
    VKR_CORE_ERROR("Failed to query SDL window size: {}", SDL_GetError());
  }

#elif defined(VKR_WINDOW_BACKEND_GLFW)
  glfwGetWindowSize(window_, &width, &height);

#endif
  return {static_cast<uint32_t>(std::max(width, 0)),
          static_cast<uint32_t>(std::max(height, 0))};
#endif
}

void Window::updateFramebufferSize() const {
  if (!window_) {
    return;
  }
  int width = 0;
  int height = 0;
#ifdef VKR_WINDOW_BACKEND_SDL3
  if ((SDL_GetWindowFlags(window_) & SDL_WINDOW_MINIMIZED) == 0 &&
      !SDL_GetWindowSizeInPixels(window_, &width, &height)) {
    VKR_CORE_ERROR("Failed to query SDL framebuffer size: {}", SDL_GetError());
  }

#elif defined(VKR_WINDOW_BACKEND_GLFW)
  glfwGetFramebufferSize(window_, &width, &height);

#elif defined(VKR_WINDOW_BACKEND_ANDROID)
  width = ANativeWindow_getWidth(nativeWindow());
  height = ANativeWindow_getHeight(nativeWindow());

#endif

  const auto framebufferWidth = static_cast<uint32_t>(std::max(width, 0));
  const auto framebufferHeight = static_cast<uint32_t>(std::max(height, 0));
  framebuffer_resized_ |=
      width_ != framebufferWidth || height_ != framebufferHeight;
  width_ = framebufferWidth;
  height_ = framebufferHeight;
}

} // namespace vkr::core
