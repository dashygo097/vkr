#include "vulkgraph/core/debug_messenger.hh"
#include "vulkgraph/logger.hh"

namespace vulkgraph::core {

DebugMessenger::DebugMessenger(VkInstance instance) : instance_(instance) {
  VkDebugUtilsMessengerCreateInfoEXT createInfo{};
  populateCreateInfo(createInfo);

  const auto createDebugUtilsMessenger =
      reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
          vkGetInstanceProcAddr(instance_, "vkCreateDebugUtilsMessengerEXT"));
  if (!createDebugUtilsMessenger) {
    VULKGRAPH_CORE_WARN("Vulkan debug messenger is unavailable");
    return;
  }

  const auto result = createDebugUtilsMessenger(instance_, &createInfo, nullptr,
                                                &vk_messenger_);
  if (result != VK_SUCCESS) {
    VULKGRAPH_CORE_ERROR("Failed to create Vulkan debug messenger. VkResult: {}",
                   static_cast<int>(result));
  }
  VULKGRAPH_CORE_DEBUG("Vulkan debug messenger created");
}

DebugMessenger::~DebugMessenger() {
  if (vk_messenger_ == VK_NULL_HANDLE) {
    return;
  }
  const auto destroyDebugUtilsMessenger =
      reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
          vkGetInstanceProcAddr(instance_, "vkDestroyDebugUtilsMessengerEXT"));

  if (destroyDebugUtilsMessenger) {
    destroyDebugUtilsMessenger(instance_, vk_messenger_, nullptr);
  }
}

void DebugMessenger::populateCreateInfo(
    VkDebugUtilsMessengerCreateInfoEXT &createInfo) {
  createInfo = {};
  createInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
  createInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                               VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                               VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
  createInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
  createInfo.pfnUserCallback = debugCallback;
  createInfo.pUserData = nullptr;
}

VKAPI_ATTR auto VKAPI_CALL
DebugMessenger::debugCallback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                              VkDebugUtilsMessageTypeFlagsEXT,
                              const VkDebugUtilsMessengerCallbackDataEXT *data,
                              void *) noexcept -> VkBool32 {
  auto level = spdlog::level::trace;
  switch (severity) {
  case VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT:
    level = spdlog::level::err;
    break;
  case VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT:
    level = spdlog::level::warn;
    break;
  case VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT:
    level = spdlog::level::info;
    break;
  default:
    break;
  }

  try {
    Logger::getCoreLogger()->log(level, spdlog::string_view_t{data->pMessage});
  } catch (...) {
  }

  return VK_FALSE;
}

} // namespace vulkgraph::core
