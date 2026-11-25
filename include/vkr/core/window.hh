#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vulkan/vulkan.h>

#if defined(VKR_WINDOW_BACKEND_GLFW) == defined(VKR_WINDOW_BACKEND_SDL3)
#error "Select exactly one VKR window backend"
#endif

#ifdef VKR_WINDOW_BACKEND_SDL3
#include <functional>
struct SDL_Window;
union SDL_Event;

#elif defined(VKR_WINDOW_BACKEND_GLFW)
#include <GLFW/glfw3.h>

#endif

namespace vkr::core {

#ifdef VKR_WINDOW_BACKEND_SDL3
using NativeWindow = SDL_Window;

#elif defined(VKR_WINDOW_BACKEND_GLFW)
using NativeWindow = GLFWwindow;

#endif

struct WindowDesc {
  std::string title{};
  uint32_t width{};
  uint32_t height{};
  bool resizable{true};

  [[nodiscard]] auto ratio() const noexcept -> float {
    if (height == 0) {
      return 1.0f;
    }

    return static_cast<float>(width) / static_cast<float>(height);
  }

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return !title.empty() && width > 0 && height > 0;
  }

  template <typename Archive> auto serialize(Archive &ar) -> void {
    ar("title", title);
    ar("width", width);
    ar("height", height);
    ar("resizable", resizable);
  }
};

class Window {
public:
  explicit Window(WindowDesc &desc);
  ~Window();

  Window(const Window &) = delete;
  auto operator=(const Window &) -> Window & = delete;

  [[nodiscard]] auto width() const noexcept -> uint32_t { return desc_.width; }

  [[nodiscard]] auto height() const noexcept -> uint32_t {
    return desc_.height;
  }

  [[nodiscard]] auto ratio() const noexcept -> float {
    if (height() == 0) {
      return 1.0f;
    }

    return static_cast<float>(width()) / static_cast<float>(height());
  }

  [[nodiscard]] auto shouldClose() const -> bool;
  void requestClose() const;
  void pollEvents() const;
  [[nodiscard]] auto framebufferSize() const -> VkExtent2D;
  void waitForFramebufferSize();

  [[nodiscard]] auto framebufferResized() const noexcept -> bool {
    return framebuffer_resized_;
  }

  [[nodiscard]] auto consumeFramebufferResized() noexcept -> bool {
    const bool resized = framebuffer_resized_;
    framebuffer_resized_ = false;
    return resized;
  }

  [[nodiscard]] auto nativeWindow() const noexcept -> NativeWindow * {
    return window_;
  }

#ifdef VKR_WINDOW_BACKEND_SDL3
  void setEventHandler(std::function<void(const SDL_Event &)> handler) const;

#elif defined(VKR_WINDOW_BACKEND_GLFW)
  [[nodiscard]] auto glfwWindow() const noexcept -> GLFWwindow * {
    return nativeWindow();
  }

#endif

private:
  // components
  WindowDesc &desc_;
  NativeWindow *window_{nullptr};
  bool framebuffer_resized_{false};

  void handleFramebufferResize(VkExtent2D extent);
#ifdef VKR_WINDOW_BACKEND_SDL3
  mutable bool close_requested_{false};
  mutable std::function<void(const SDL_Event &)> event_handler_;
  static void dispatchEvent(const SDL_Event &event);

#elif defined(VKR_WINDOW_BACKEND_GLFW)
  static void framebufferSizeCallback(GLFWwindow *glfwWindow, int width,
                                      int height);

#endif

  static std::unordered_map<NativeWindow *, Window *> windows_;
};

} // namespace vkr::core
