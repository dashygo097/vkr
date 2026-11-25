#include "vkr/core/surface.hh"
#include "vkr/logger.hh"

#ifdef VKR_WINDOW_BACKEND_SDL3
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#endif

namespace vkr::core {
Surface::Surface(const Instance &instance, const Window &window)
    : instance_(instance), window_(window) {
  VKR_CORE_INFO("Creating window surface...");

  create();

  VKR_CORE_INFO("Window surface created.");
}

Surface::~Surface() {
  if (surface_ != VK_NULL_HANDLE) {
#ifdef VKR_WINDOW_BACKEND_SDL3
    SDL_Vulkan_DestroySurface(instance_.instance(), surface_, nullptr);

#elif defined(VKR_WINDOW_BACKEND_GLFW)
    vkDestroySurfaceKHR(instance_.instance(), surface_, nullptr);

#endif
    surface_ = VK_NULL_HANDLE;
  }
}

void Surface::create() {
  if (instance_.surfaceIntegration() != defaultSurfaceIntegration) {
    VKR_CORE_ERROR("Cannot create a surface without the active window backend");
  }
#ifdef VKR_WINDOW_BACKEND_SDL3
  if (!SDL_Vulkan_CreateSurface(window_.nativeWindow(), instance_.instance(),
                                nullptr, &surface_)) {
    VKR_CORE_ERROR("Failed to create SDL Vulkan surface: {}", SDL_GetError());
  }

#elif defined(VKR_WINDOW_BACKEND_GLFW)
  if (glfwCreateWindowSurface(instance_.instance(), window_.nativeWindow(),
                              nullptr, &surface_) != VK_SUCCESS) {
    VKR_CORE_ERROR("Failed to create window surface!");
  }

#endif
}

} // namespace vkr::core
