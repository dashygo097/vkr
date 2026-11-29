#pragma once

#include <cstdint>
#include <limits>
#include <string>
#include <unordered_map>

#if (defined(VKR_WINDOW_BACKEND_GLFW) + defined(VKR_WINDOW_BACKEND_SDL3) +     \
     defined(VKR_WINDOW_BACKEND_ANDROID)) != 1
#error "Select exactly one VKR window backend"
#endif

#ifdef VKR_WINDOW_BACKEND_SDL3
#include <functional>
#include <memory>
#include <vector>
struct SDL_Window;
union SDL_Event;

#elif defined(VKR_WINDOW_BACKEND_GLFW)
#include <GLFW/glfw3.h>

#elif defined(VKR_WINDOW_BACKEND_ANDROID)
#include <functional>
#include <optional>
struct ANativeWindow;
#endif

namespace vkr::core {

#ifdef VKR_WINDOW_BACKEND_SDL3
using NativeWindow = SDL_Window;

#elif defined(VKR_WINDOW_BACKEND_GLFW)
using NativeWindow = GLFWwindow;

#elif defined(VKR_WINDOW_BACKEND_ANDROID)
using NativeWindow = ANativeWindow;
#endif

struct WindowDesc {
  std::string title{};
  uint32_t width{};
  uint32_t height{};
  bool resizable{true};
#ifdef VKR_WINDOW_BACKEND_ANDROID
  std::optional<std::reference_wrapper<NativeWindow>> nativeWindow{};
#endif

  [[nodiscard]] auto ratio() const noexcept -> float {
    if (height == 0) {
      return 1.0f;
    }

    return static_cast<float>(width) / static_cast<float>(height);
  }

  [[nodiscard]] auto isValid() const noexcept -> bool {
#ifdef VKR_WINDOW_BACKEND_ANDROID
    return nativeWindow.has_value() && width > 0 && height > 0;
#else
    return !title.empty() && width > 0 && height > 0;
#endif
  }
};

struct WindowSnapshot {
  uint32_t width{0};
  uint32_t height{0};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    constexpr auto max = std::numeric_limits<int>::max();
    return width > 0 && height > 0 && width <= max && height <= max;
  }
};

class Window {
public:
  explicit Window() = default;
#ifdef VKR_WINDOW_BACKEND_ANDROID
  explicit Window(NativeWindow &window, uint32_t width, uint32_t height);
  auto resize(uint32_t width, uint32_t height) noexcept -> bool;
#endif
  ~Window();

  Window(const Window &) = delete;
  auto operator=(const Window &) -> Window & = delete;

  [[nodiscard]] auto width() const noexcept -> uint32_t { return width_; }
  [[nodiscard]] auto height() const noexcept -> uint32_t { return height_; }
  [[nodiscard]] auto ratio() const noexcept -> float {
    if (height() == 0) {
      return 1.0f;
    }

    return static_cast<float>(width()) / static_cast<float>(height());
  }

  [[nodiscard]] auto shouldClose() const -> bool;
  void update(const WindowDesc &desc);
  void requestClose() const;
  void pollEvents() const;
  void waitUntilDrawable();

  void restore(const WindowSnapshot &snapshot);
  [[nodiscard]] auto snapshot() const -> WindowSnapshot;

  [[nodiscard]] auto framebufferResized() const noexcept -> bool {
    return framebuffer_resized_;
  }

  [[nodiscard]] auto consumeFramebufferResized() noexcept -> bool {
    const bool resized = framebuffer_resized_;
    framebuffer_resized_ = false;
    return resized;
  }

  [[nodiscard]] auto nativeWindow() const noexcept -> NativeWindow * {
#ifdef VKR_WINDOW_BACKEND_ANDROID
    return window_ ? &window_->get() : nullptr;
#else
    return window_;
#endif
  }

#ifdef VKR_WINDOW_BACKEND_SDL3
  using EventHandler = std::function<void(const SDL_Event &)>;

  [[nodiscard]] static auto observeEvents(NativeWindow &window,
                                          EventHandler handler)
      -> std::shared_ptr<const EventHandler>;
  void setEventHandler(EventHandler handler) const;

#endif

private:
#ifdef VKR_WINDOW_BACKEND_ANDROID
  std::optional<std::reference_wrapper<NativeWindow>> window_;

#else
  NativeWindow *window_{nullptr};
  static std::unordered_map<NativeWindow *, Window *> windows_;
#endif
  mutable uint32_t width_{0};
  mutable uint32_t height_{0};
  mutable bool framebuffer_resized_{false};

  void updateFramebufferSize() const;
#ifdef VKR_WINDOW_BACKEND_SDL3
  mutable bool close_requested_{false};
  mutable std::shared_ptr<const EventHandler> event_handler_{};
  using EventObservers = std::vector<std::weak_ptr<const EventHandler>>;
  mutable std::shared_ptr<const EventObservers> event_observers_{};
  void
  addEventObserver(const std::shared_ptr<const EventHandler> &handler) const;
  static void dispatchEvent(const SDL_Event &event);

#elif defined(VKR_WINDOW_BACKEND_GLFW)
  static void framebufferSizeCallback(GLFWwindow *glfwWindow, int width,
                                      int height);

#elif defined(VKR_WINDOW_BACKEND_ANDROID)
  mutable bool close_requested_{false};
#endif
};

} // namespace vkr::core
