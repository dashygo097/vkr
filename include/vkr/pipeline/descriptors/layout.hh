#pragma once

#include "vkr/core/device.hh"
#include "vkr/pipeline/descriptors/binding.hh"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace vkr::pipe {

struct DescriptorSetLayoutDesc {
  std::vector<DescriptorBinding> bindings{};

  auto binding(uint32_t index, VkDescriptorType type, VkShaderStageFlags stages,
               uint32_t count = 1) -> DescriptorSetLayoutDesc & {
    bindings.push_back({.layout = {index, type, count, stages}});
    return *this;
  }

  auto uniform(uint32_t index, VkShaderStageFlags stages)
      -> DescriptorSetLayoutDesc & {
    return binding(index, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, stages);
  }

  auto storage(uint32_t index, VkShaderStageFlags stages)
      -> DescriptorSetLayoutDesc & {
    return binding(index, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, stages);
  }

  auto storageImage(uint32_t index, VkShaderStageFlags stages)
      -> DescriptorSetLayoutDesc & {
    return binding(index, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, stages);
  }

  auto texture(uint32_t index, VkShaderStageFlags stages)
      -> DescriptorSetLayoutDesc & {
    return binding(index, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, stages);
  }

  [[nodiscard]] auto isValid() const noexcept -> bool {
    for (std::size_t index = 0; index < bindings.size(); ++index) {
      const auto &binding = bindings[index].layout;
      if (binding.descriptorCount == 0 || binding.stageFlags == 0) {
        return false;
      }
      for (std::size_t previous = 0; previous < index; ++previous) {
        if (bindings[previous].layout.binding == binding.binding) {
          return false;
        }
      }
    }
    return true;
  }
};

class DescriptorSetLayout {
public:
  explicit DescriptorSetLayout(const core::Device &device);
  ~DescriptorSetLayout();

  DescriptorSetLayout(const DescriptorSetLayout &) = delete;
  auto operator=(const DescriptorSetLayout &) -> DescriptorSetLayout & = delete;

  DescriptorSetLayout(DescriptorSetLayout &&) = delete;
  auto operator=(DescriptorSetLayout &&) -> DescriptorSetLayout & = delete;

  void create();
  void destroy();
  void update(const DescriptorSetLayoutDesc &desc);

  void label(std::string value) noexcept;
  [[nodiscard]] auto label() const noexcept -> const std::string & {
    return label_;
  }

  [[nodiscard]] auto desc() const noexcept -> const DescriptorSetLayoutDesc & {
    return desc_;
  }

  [[nodiscard]] auto layout() const noexcept -> VkDescriptorSetLayout {
    return layout_;
  }

  [[nodiscard]] auto valid() const noexcept -> bool {
    return layout_ != VK_NULL_HANDLE;
  }

private:
  friend class DescriptorPool;

  // dependencies
  const core::Device &device_;

  // components
  std::string label_{"Descriptor set"};
  DescriptorSetLayoutDesc desc_{};
  VkDescriptorSetLayout layout_{VK_NULL_HANDLE};
};

} // namespace vkr::pipe
