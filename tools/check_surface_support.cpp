#include "vk_tool_common.hh"

#ifdef VULKGRAPH_WINDOW_BACKEND_GLFW
#include <GLFW/glfw3.h>

#elif defined(VULKGRAPH_WINDOW_BACKEND_SDL3)
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <SDL3/SDL_vulkan.h>

#elif defined(VULKGRAPH_WINDOW_BACKEND_ANDROID)
#include <vulkan/vulkan_android.h>
#endif

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {

auto presentModeString(VkPresentModeKHR mode) -> const char * {
  switch (mode) {
  case VK_PRESENT_MODE_IMMEDIATE_KHR:
    return "immediate";
  case VK_PRESENT_MODE_MAILBOX_KHR:
    return "mailbox";
  case VK_PRESENT_MODE_FIFO_KHR:
    return "fifo";
  case VK_PRESENT_MODE_FIFO_RELAXED_KHR:
    return "fifo-relaxed";
  default:
    return "unknown";
  }
}

auto colorSpaceString(VkColorSpaceKHR colorSpace) -> const char * {
  switch (colorSpace) {
  case VK_COLOR_SPACE_SRGB_NONLINEAR_KHR:
    return "srgb-nonlinear";
  case VK_COLOR_SPACE_DISPLAY_P3_NONLINEAR_EXT:
    return "display-p3-nonlinear";
  case VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT:
    return "extended-srgb-linear";
  case VK_COLOR_SPACE_DISPLAY_P3_LINEAR_EXT:
    return "display-p3-linear";
  case VK_COLOR_SPACE_DCI_P3_NONLINEAR_EXT:
    return "dci-p3-nonlinear";
  case VK_COLOR_SPACE_BT709_LINEAR_EXT:
    return "bt709-linear";
  case VK_COLOR_SPACE_BT709_NONLINEAR_EXT:
    return "bt709-nonlinear";
  case VK_COLOR_SPACE_HDR10_ST2084_EXT:
    return "hdr10-st2084";
  case VK_COLOR_SPACE_DOLBYVISION_EXT:
    return "dolbyvision";
  case VK_COLOR_SPACE_HDR10_HLG_EXT:
    return "hdr10-hlg";
  case VK_COLOR_SPACE_ADOBERGB_LINEAR_EXT:
    return "adobergb-linear";
  case VK_COLOR_SPACE_ADOBERGB_NONLINEAR_EXT:
    return "adobergb-nonlinear";
  case VK_COLOR_SPACE_PASS_THROUGH_EXT:
    return "pass-through";
  case VK_COLOR_SPACE_EXTENDED_SRGB_NONLINEAR_EXT:
    return "extended-srgb-nonlinear";
  default:
    return "unknown";
  }
}

auto extentString(VkExtent2D extent) -> std::string {
  return std::to_string(extent.width) + "x" + std::to_string(extent.height);
}

struct SurfaceProbe {
  VkInstance instance{VK_NULL_HANDLE};
  VkSurfaceKHR surface{VK_NULL_HANDLE};
#ifdef VULKGRAPH_WINDOW_BACKEND_GLFW
  GLFWwindow *window{nullptr};
#elif defined(VULKGRAPH_WINDOW_BACKEND_SDL3)
  SDL_Window *window{nullptr};
#endif
  bool videoInitialized{false};

  ~SurfaceProbe() {
    if (surface != VK_NULL_HANDLE) {
#ifdef VULKGRAPH_WINDOW_BACKEND_SDL3
      SDL_Vulkan_DestroySurface(instance, surface, nullptr);
#else
      vkDestroySurfaceKHR(instance, surface, nullptr);
#endif
    }
    if (instance != VK_NULL_HANDLE) {
      vkDestroyInstance(instance, nullptr);
    }
#ifdef VULKGRAPH_WINDOW_BACKEND_GLFW
    if (window) {
      glfwDestroyWindow(window);
    }
    if (videoInitialized) {
      glfwTerminate();
    }
#elif defined(VULKGRAPH_WINDOW_BACKEND_SDL3)
    if (window) {
      SDL_DestroyWindow(window);
    }
    if (videoInitialized) {
      SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
#endif
  }

  void open(
#ifdef VULKGRAPH_WINDOW_BACKEND_ANDROID
      ANativeWindow &nativeWindow
#endif
  ) {
    const char *const *extensions = nullptr;
    uint32_t extensionCount = 0;
#ifdef VULKGRAPH_WINDOW_BACKEND_GLFW
    videoInitialized = glfwInit() == GLFW_TRUE;
    if (!videoInitialized) {
      throw std::runtime_error("failed to initialize GLFW");
    }
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    window =
        glfwCreateWindow(640, 480, "check_surface_support", nullptr, nullptr);
    if (!window) {
      throw std::runtime_error("failed to create a GLFW window");
    }
    extensions = glfwGetRequiredInstanceExtensions(&extensionCount);
#elif defined(VULKGRAPH_WINDOW_BACKEND_SDL3)
#ifdef SDL_MAIN_HANDLED
    SDL_SetMainReady();
#endif
    videoInitialized = SDL_InitSubSystem(SDL_INIT_VIDEO);
    if (!videoInitialized) {
      throw std::runtime_error(std::string("failed to initialize SDL3: ") +
                               SDL_GetError());
    }
    window = SDL_CreateWindow("check_surface_support", 640, 480,
                              SDL_WINDOW_VULKAN | SDL_WINDOW_HIDDEN);
    if (!window) {
      throw std::runtime_error(
          std::string("failed to create an SDL3 window: ") + SDL_GetError());
    }
    extensions = SDL_Vulkan_GetInstanceExtensions(&extensionCount);
#elif defined(VULKGRAPH_WINDOW_BACKEND_ANDROID)
    constexpr const char *androidExtensions[] = {
        VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_ANDROID_SURFACE_EXTENSION_NAME};
    extensions = androidExtensions;
    extensionCount = 2;
#endif
    if (!extensions || extensionCount == 0) {
      throw std::runtime_error(
          "failed to query required Vulkan surface extensions");
    }
    instance = vktool::createInstance(
        "check_surface_support",
        std::vector<const char *>(extensions, extensions + extensionCount));

#ifdef VULKGRAPH_WINDOW_BACKEND_GLFW
    if (glfwCreateWindowSurface(instance, window, nullptr, &surface) !=
        VK_SUCCESS) {
      throw std::runtime_error("failed to create a GLFW Vulkan surface");
    }
#elif defined(VULKGRAPH_WINDOW_BACKEND_SDL3)
    if (!SDL_Vulkan_CreateSurface(window, instance, nullptr, &surface)) {
      throw std::runtime_error(
          std::string("failed to create an SDL3 Vulkan surface: ") +
          SDL_GetError());
    }
#elif defined(VULKGRAPH_WINDOW_BACKEND_ANDROID)
    const auto create = reinterpret_cast<PFN_vkCreateAndroidSurfaceKHR>(
        vkGetInstanceProcAddr(instance, "vkCreateAndroidSurfaceKHR"));
    VkAndroidSurfaceCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_ANDROID_SURFACE_CREATE_INFO_KHR;
    info.window = &nativeWindow;
    if (!create || create(instance, &info, nullptr, &surface) != VK_SUCCESS) {
      throw std::runtime_error("failed to create an Android Vulkan surface");
    }
#endif
  }
};

} // namespace

#ifdef VULKGRAPH_WINDOW_BACKEND_ANDROID
extern "C" auto vulkgraph_check_surface_support(ANativeWindow *window) -> int {
#else
auto main(int, char **) -> int {
#endif
  try {
    SurfaceProbe probe;
#ifdef VULKGRAPH_WINDOW_BACKEND_ANDROID
    if (!window) {
      throw std::invalid_argument("the surface probe requires a native window");
    }
    probe.open(*window);
#else
    probe.open();
#endif
    const auto surface = probe.surface;
    const auto devices = vktool::physicalDevices(probe.instance);

    std::cout << "Surface Support:\n";
    std::cout << "================\n";

    for (uint32_t deviceIndex = 0; deviceIndex < devices.size();
         ++deviceIndex) {
      VkPhysicalDeviceProperties props{};
      vkGetPhysicalDeviceProperties(devices[deviceIndex], &props);

      std::cout << "GPU" << deviceIndex << ": " << props.deviceName << "\n";

      uint32_t familyCount = 0;
      vkGetPhysicalDeviceQueueFamilyProperties(devices[deviceIndex],
                                               &familyCount, nullptr);
      std::vector<VkQueueFamilyProperties> families(familyCount);
      vkGetPhysicalDeviceQueueFamilyProperties(devices[deviceIndex],
                                               &familyCount, families.data());

      std::cout << "        present support per queue family:\n";
      for (uint32_t familyIndex = 0; familyIndex < familyCount; ++familyIndex) {
        VkBool32 presentSupported = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(devices[deviceIndex], familyIndex,
                                             surface, &presentSupported);
        std::cout << "          [" << familyIndex << "] present = "
                  << (presentSupported == VK_TRUE ? "true" : "false")
                  << ", flags ="
                  << vktool::queueFlagsString(families[familyIndex].queueFlags)
                  << "\n";
      }

      VkSurfaceCapabilitiesKHR capabilities{};
      vkGetPhysicalDeviceSurfaceCapabilitiesKHR(devices[deviceIndex], surface,
                                                &capabilities);

      std::cout << "        minImageCount      = " << capabilities.minImageCount
                << "\n";
      std::cout << "        maxImageCount      = " << capabilities.maxImageCount
                << "\n";
      std::cout << "        currentExtent      = "
                << extentString(capabilities.currentExtent) << "\n";
      std::cout << "        minImageExtent     = "
                << extentString(capabilities.minImageExtent) << "\n";
      std::cout << "        maxImageExtent     = "
                << extentString(capabilities.maxImageExtent) << "\n";
      std::cout << "        currentTransform   = 0x" << std::hex
                << capabilities.currentTransform << std::dec << "\n";
      std::cout << "        supportedTransforms= 0x" << std::hex
                << capabilities.supportedTransforms << std::dec << "\n";
      std::cout << "        compositeAlpha     = 0x" << std::hex
                << capabilities.supportedCompositeAlpha << std::dec << "\n";
      std::cout << "        supportedUsage     = 0x" << std::hex
                << capabilities.supportedUsageFlags << std::dec << "\n";

      uint32_t formatCount = 0;
      vkGetPhysicalDeviceSurfaceFormatsKHR(devices[deviceIndex], surface,
                                           &formatCount, nullptr);
      std::vector<VkSurfaceFormatKHR> formats(formatCount);
      vkGetPhysicalDeviceSurfaceFormatsKHR(devices[deviceIndex], surface,
                                           &formatCount, formats.data());

      std::cout << "        surfaceFormats = " << formats.size() << "\n";
      for (const auto &format : formats) {
        std::cout << "          format = " << format.format
                  << ", colorSpace = " << colorSpaceString(format.colorSpace)
                  << "\n";
      }

      uint32_t presentModeCount = 0;
      vkGetPhysicalDeviceSurfacePresentModesKHR(devices[deviceIndex], surface,
                                                &presentModeCount, nullptr);
      std::vector<VkPresentModeKHR> presentModes(presentModeCount);
      vkGetPhysicalDeviceSurfacePresentModesKHR(devices[deviceIndex], surface,
                                                &presentModeCount,
                                                presentModes.data());

      std::cout << "        presentModes = " << presentModes.size() << "\n";
      for (const auto mode : presentModes) {
        std::cout << "          " << presentModeString(mode) << "\n";
      }
      std::cout << "\n";
    }
  } catch (const std::exception &e) {
    std::cerr << "check_surface_support failed: " << e.what() << "\n";
    return EXIT_FAILURE;
  }

  return EXIT_SUCCESS;
}
