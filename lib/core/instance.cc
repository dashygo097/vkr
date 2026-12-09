#include "vulkgraph/core/instance.hh"
#include "vulkgraph/logger.hh"
#include <algorithm>
#include <vector>

#ifdef VULKGRAPH_WINDOW_BACKEND_SDL3
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>

#elif defined(VULKGRAPH_WINDOW_BACKEND_GLFW)
#include <GLFW/glfw3.h>

#elif defined(VULKGRAPH_WINDOW_BACKEND_ANDROID)
#include <vulkan/vulkan_android.h>

#endif

namespace vulkgraph::core {

void Instance::update(const InstanceDesc &desc) {
  if (vk_instance_ != VK_NULL_HANDLE) {
    VULKGRAPH_CORE_ERROR("Instance is already initialized");
  }
  VULKGRAPH_CORE_DEBUG("Creating Vulkan Instance: {} ({}.{}.{})", desc.name,
                       VK_VERSION_MAJOR(desc.version),
                       VK_VERSION_MINOR(desc.version),
                       VK_VERSION_PATCH(desc.version));
  VULKGRAPH_CORE_DEBUG("Requested Vulkan API version: {}.{}.{}",
                       VK_API_VERSION_MAJOR(desc.apiVersion),
                       VK_API_VERSION_MINOR(desc.apiVersion),
                       VK_API_VERSION_PATCH(desc.apiVersion));

  if (!desc.isValid()) {
    VULKGRAPH_CORE_ERROR(
        "Invalid instance descriptor: provide an application name, "
        "a nonzero application version, and Vulkan API version "
        "1.2 or later with variant 0");
  }

  const auto enumerateInstanceVersion =
      reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
          vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
  if (!enumerateInstanceVersion) {
    VULKGRAPH_CORE_ERROR("VulkGraph requires a Vulkan 1.2 or later loader");
  }
  uint32_t loaderVersion = 0;
  const auto versionResult = enumerateInstanceVersion(&loaderVersion);
  if (versionResult != VK_SUCCESS) {
    VULKGRAPH_CORE_ERROR("Failed to query Vulkan loader version. VkResult: {}",
                         static_cast<int>(versionResult));
  }
  if (VK_API_VERSION_VARIANT(loaderVersion) != 0 ||
      loaderVersion < VK_API_VERSION_1_2) {
    VULKGRAPH_CORE_ERROR(
        "VulkGraph requires a Vulkan 1.2 or later loader; found {}.{}.{}",
        VK_API_VERSION_MAJOR(loaderVersion),
        VK_API_VERSION_MINOR(loaderVersion),
        VK_API_VERSION_PATCH(loaderVersion));
  }

  querySupport();
  resolveExtensions(desc);
  resolveLayers();

#ifndef NDEBUG
  if (!hasExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
    VULKGRAPH_CORE_WARN("{} is not available; debug messenger disabled",
                        VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
  }
#endif

  VkApplicationInfo appInfo{};
  appInfo.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  appInfo.pApplicationName = desc.name.c_str();
  appInfo.applicationVersion = desc.version;
  appInfo.pEngineName = "vulkgraph";
  appInfo.engineVersion = VK_MAKE_VERSION(1, 0, 0);
  appInfo.apiVersion = desc.apiVersion;

  VkInstanceCreateInfo createInfo{};
  createInfo.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  createInfo.pApplicationInfo = &appInfo;
#ifdef __APPLE__
  if (hasExtension(VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME)) {
    createInfo.flags = VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
  }
#else
  createInfo.flags = 0;
#endif

  std::vector<const char *> enabledExtensionNames{};
  enabledExtensionNames.reserve(enabled_extensions_.size());
  for (const auto &extension : enabled_extensions_) {
    enabledExtensionNames.push_back(extension.c_str());
  }

  createInfo.enabledExtensionCount =
      static_cast<uint32_t>(enabledExtensionNames.size());
  createInfo.ppEnabledExtensionNames = enabledExtensionNames.data();

  VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo{};
#ifndef NDEBUG
  std::vector<const char *> enabledLayerNames{};
  enabledLayerNames.reserve(enabled_layers_.size());
  for (const auto &layer : enabled_layers_) {
    enabledLayerNames.push_back(layer.c_str());
  }

  createInfo.enabledLayerCount =
      static_cast<uint32_t>(enabledLayerNames.size());
  createInfo.ppEnabledLayerNames = enabledLayerNames.data();

  if (!enabled_layers_.empty() &&
      hasExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
    DebugMessenger::populateCreateInfo(debugCreateInfo);
    createInfo.pNext = &debugCreateInfo;
  } else {
    createInfo.pNext = nullptr;
  }
#else
  createInfo.enabledLayerCount = 0;

  createInfo.pNext = nullptr;
#endif

  VkInstance instance{VK_NULL_HANDLE};
  const auto result = vkCreateInstance(&createInfo, nullptr, &instance);
  if (result != VK_SUCCESS) {
    VULKGRAPH_CORE_ERROR("Failed to create Vulkan instance. VkResult: {}",
                         static_cast<int>(result));
  }

#ifndef NDEBUG
  if (!enabled_layers_.empty() &&
      hasExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME)) {
    try {
      debug_messenger_ = std::make_unique<DebugMessenger>(instance);
    } catch (...) {
      vkDestroyInstance(instance, nullptr);
      throw;
    }
  }
#endif

  vk_instance_ = instance;
  api_version_ = desc.apiVersion;

  for (const auto &ext : enabled_extensions_) {
    VULKGRAPH_CORE_TRACE("Enabled Extension: {}", ext);
  }
  for (const auto &layer : enabled_layers_) {
    VULKGRAPH_CORE_TRACE("Enabled Layer: {}", layer);
  }

  VULKGRAPH_CORE_INFO("Vulkan Instance created successfully.");
}

Instance::~Instance() {
#ifndef NDEBUG
  debug_messenger_.reset();
#endif
  if (vk_instance_ != VK_NULL_HANDLE) {
    vkDestroyInstance(vk_instance_, nullptr);
  }
}

void Instance::querySupport() {
  uint32_t extensionCount = 0;
  vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount, nullptr);
  available_extensions_.resize(extensionCount);
  vkEnumerateInstanceExtensionProperties(nullptr, &extensionCount,
                                         available_extensions_.data());

  uint32_t layerCount = 0;
  vkEnumerateInstanceLayerProperties(&layerCount, nullptr);
  available_layers_.resize(layerCount);
  vkEnumerateInstanceLayerProperties(&layerCount, available_layers_.data());
}

void Instance::resolveExtensions(const InstanceDesc &desc) {
  enabled_extensions_.clear();

  if (desc.presentation) {
    uint32_t extensionCount = 0;
#ifdef VULKGRAPH_WINDOW_BACKEND_SDL3
    const auto extensions = SDL_Vulkan_GetInstanceExtensions(&extensionCount);
    if (!extensions || extensionCount == 0) {
      VULKGRAPH_CORE_ERROR("Failed to query SDL Vulkan extensions: {}",
                           SDL_GetError());
    }
#elif defined(VULKGRAPH_WINDOW_BACKEND_GLFW)
    const auto extensions = glfwGetRequiredInstanceExtensions(&extensionCount);
    if (!extensions || extensionCount == 0) {
      VULKGRAPH_CORE_ERROR("Failed to query GLFW Vulkan extensions");
    }
#elif defined(VULKGRAPH_WINDOW_BACKEND_ANDROID)
    const char *const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME,
                                      VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    extensionCount = 2;
#endif

    for (uint32_t i = 0; i < extensionCount; ++i) {
      const std::string extension{extensions[i]};
      if (!supportsExtension(extension)) {
        VULKGRAPH_CORE_ERROR(
            "Required window instance extension is not available: {}",
            extension);
      }

      if (std::find(enabled_extensions_.begin(), enabled_extensions_.end(),
                    extension) == enabled_extensions_.end()) {
        enabled_extensions_.push_back(extension);
      }
    }
  }

#ifdef __APPLE__
  const std::vector<std::string> platformRequiredExtensions{
      VK_KHR_PORTABILITY_ENUMERATION_EXTENSION_NAME,
      VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME,
  };

  for (const auto &extension : platformRequiredExtensions) {
    if (!supportsExtension(extension)) {
      VULKGRAPH_CORE_ERROR(
          "Required Apple instance extension is not available: {}", extension);
    }

    if (std::find(enabled_extensions_.begin(), enabled_extensions_.end(),
                  extension) == enabled_extensions_.end()) {
      enabled_extensions_.push_back(extension);
    }
  }
#endif

  for (const auto &extension : desc.requiredExtensions) {
    if (!supportsExtension(extension)) {
      VULKGRAPH_CORE_ERROR("Required instance extension is not available: {}",
                           extension);
    }

    if (std::find(enabled_extensions_.begin(), enabled_extensions_.end(),
                  extension) == enabled_extensions_.end()) {
      enabled_extensions_.push_back(extension);
    }
  }

  for (const auto &extension : desc.optionalExtensions) {
    if (!supportsExtension(extension)) {
      VULKGRAPH_CORE_WARN("Optional instance extension is not available: {}",
                          extension);
      continue;
    }

    if (std::find(enabled_extensions_.begin(), enabled_extensions_.end(),
                  extension) == enabled_extensions_.end()) {
      enabled_extensions_.push_back(extension);
    }
  }

#ifndef NDEBUG
  if (supportsExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME) &&
      std::find(enabled_extensions_.begin(), enabled_extensions_.end(),
                VK_EXT_DEBUG_UTILS_EXTENSION_NAME) ==
          enabled_extensions_.end()) {
    enabled_extensions_.emplace_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
  }
#endif
}

void Instance::resolveLayers() {
  enabled_layers_.clear();

#ifndef NDEBUG
  const std::string validationLayer{"VK_LAYER_KHRONOS_validation"};
  if (supportsLayer(validationLayer)) {
    enabled_layers_.push_back(validationLayer);
  } else {
    VULKGRAPH_CORE_WARN(
        "validation layers requested, but not available; continuing "
        "without validation layers");
  }
#endif
}

auto Instance::supportsExtension(const std::string &extension) const -> bool {
  for (const auto &available : available_extensions_) {
    if (extension == available.extensionName) {
      return true;
    }
  }

  return false;
}

auto Instance::supportsLayer(const std::string &layer) const -> bool {
  for (const auto &available : available_layers_) {
    if (layer == available.layerName) {
      return true;
    }
  }

  return false;
}

auto Instance::hasExtension(const std::string &extension) const noexcept
    -> bool {
  return std::find(enabled_extensions_.begin(), enabled_extensions_.end(),
                   extension) != enabled_extensions_.end();
}

auto Instance::hasLayer(const std::string &layer) const noexcept -> bool {
  return std::find(enabled_layers_.begin(), enabled_layers_.end(), layer) !=
         enabled_layers_.end();
}
} // namespace vulkgraph::core
