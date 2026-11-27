#pragma once

#include <vulkan/vulkan.h>

namespace vkr::exec {

enum class RenderPassInputKind {
  Color,
  Depth,
};

struct RenderPassInputDesc {
  uint32_t setIndex{0};
  uint32_t binding{0};
  VkShaderStageFlags stageFlags{VK_SHADER_STAGE_FRAGMENT_BIT};
  RenderPassInputKind kind{RenderPassInputKind::Color};

  [[nodiscard]] auto aspect() const noexcept -> VkImageAspectFlagBits {
    switch (kind) {
    case RenderPassInputKind::Color:
      return VK_IMAGE_ASPECT_COLOR_BIT;
    case RenderPassInputKind::Depth:
      return VK_IMAGE_ASPECT_DEPTH_BIT;
    }
    return VK_IMAGE_ASPECT_NONE;
  }

  [[nodiscard]] static auto
  color(uint32_t setIndex, uint32_t binding,
        VkShaderStageFlags stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT)
      -> RenderPassInputDesc {
    return {.setIndex = setIndex,
            .binding = binding,
            .stageFlags = stageFlags,
            .kind = RenderPassInputKind::Color};
  }

  [[nodiscard]] static auto
  depth(uint32_t setIndex, uint32_t binding,
        VkShaderStageFlags stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT)
      -> RenderPassInputDesc {
    return {.setIndex = setIndex,
            .binding = binding,
            .stageFlags = stageFlags,
            .kind = RenderPassInputKind::Depth};
  }
};

} // namespace vkr::exec
