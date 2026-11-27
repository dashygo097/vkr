#pragma once

#include "vkr/core/debug_messenger.hh"
#include <memory>
#include <string>
#include <vector>

namespace vkr::core {

enum class SurfaceIntegration {
  None,
  GLFW,
  SDL,
};

#ifdef VKR_WINDOW_BACKEND_SDL3
inline constexpr auto defaultSurfaceIntegration = SurfaceIntegration::SDL;

#elif defined(VKR_WINDOW_BACKEND_GLFW)
inline constexpr auto defaultSurfaceIntegration = SurfaceIntegration::GLFW;

#endif

struct InstanceDesc {
  std::string name{};
  uint32_t version{VK_MAKE_VERSION(1, 0, 0)};
  uint32_t apiVersion{VK_API_VERSION_1_4};
  SurfaceIntegration surfaceIntegration{SurfaceIntegration::None};
  std::vector<std::string> requiredExtensions{};
  std::vector<std::string> optionalExtensions{};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return !name.empty() && version != 0 &&
           VK_API_VERSION_VARIANT(apiVersion) == 0 &&
           apiVersion >= VK_API_VERSION_1_2;
  }
};

class Instance {
public:
  explicit Instance() = default;
  ~Instance();

  Instance(const Instance &) = delete;
  auto operator=(const Instance &) -> Instance & = delete;

  void update(const InstanceDesc &desc);

  [[nodiscard]] auto instance() const noexcept -> VkInstance {
    return vk_instance_;
  }

  [[nodiscard]] auto availableExtensions() const noexcept
      -> const std::vector<VkExtensionProperties> & {
    return available_extensions_;
  }

  [[nodiscard]] auto availableLayers() const noexcept
      -> const std::vector<VkLayerProperties> & {
    return available_layers_;
  }

  [[nodiscard]] auto enabledExtensions() const noexcept
      -> const std::vector<std::string> & {
    return enabled_extensions_;
  }

  [[nodiscard]] auto enabledLayers() const noexcept
      -> const std::vector<std::string> & {
    return enabled_layers_;
  }

  [[nodiscard]] auto surfaceIntegration() const noexcept -> SurfaceIntegration {
    return surface_integration_;
  }

  [[nodiscard]] auto hasExtension(const std::string &extension) const noexcept
      -> bool;
  [[nodiscard]] auto hasLayer(const std::string &layer) const noexcept -> bool;

  [[nodiscard]] auto apiVersion() const noexcept -> uint32_t {
    return api_version_;
  }

private:
  // components
  SurfaceIntegration surface_integration_{SurfaceIntegration::None};
  uint32_t api_version_{0};
  VkInstance vk_instance_{VK_NULL_HANDLE};
  std::vector<VkExtensionProperties> available_extensions_{};
  std::vector<VkLayerProperties> available_layers_{};
  std::vector<std::string> enabled_extensions_{};
  std::vector<std::string> enabled_layers_{};

#ifndef NDEBUG
  std::unique_ptr<DebugMessenger> debug_messenger_;
#endif

  void querySupport();
  void resolveExtensions(const InstanceDesc &desc);
  void resolveLayers();
  [[nodiscard]] auto supportsExtension(const std::string &extension) const
      -> bool;
  [[nodiscard]] auto supportsLayer(const std::string &layer) const -> bool;
};
} // namespace vkr::core
