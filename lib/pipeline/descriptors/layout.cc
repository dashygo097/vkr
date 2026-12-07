#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/logger.hh"
#include <utility>

namespace vkr::pipe {

DescriptorSetLayout::DescriptorSetLayout(const core::Device &device)
    : device_(device) {}

DescriptorSetLayout::~DescriptorSetLayout() { destroy(); }

void DescriptorSetLayout::label(std::string value) noexcept {
  label_ = std::move(value);
}

void DescriptorSetLayout::create() {
  if (!desc_.isValid()) {
    VKR_PIPE_ERROR("{}: descriptor bindings require nonzero counts/stages and "
                   "unique indices",
                   label_);
  }
  destroy();

  VKR_PIPE_DEBUG("Creating descriptor set layout({} bindings)",
                 desc_.bindings.size());

  std::vector<VkDescriptorSetLayoutBinding> vkBindings{};
  vkBindings.reserve(desc_.bindings.size());

  for (const auto &binding : desc_.bindings) {
    vkBindings.push_back(binding.layout);
    VKR_PIPE_TRACE("Added binding: {}", binding.toString());
  }

  VkDescriptorSetLayoutCreateInfo layoutInfo{};
  layoutInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  layoutInfo.bindingCount = static_cast<uint32_t>(vkBindings.size());
  layoutInfo.pBindings = vkBindings.empty() ? nullptr : vkBindings.data();

  const auto result = vkCreateDescriptorSetLayout(device_.device(), &layoutInfo,
                                                  nullptr, &layout_);
  if (result != VK_SUCCESS) {
    VKR_PIPE_ERROR("{}: failed to create descriptor set layout. VkResult: {}",
                   label_, static_cast<int>(result));
  }

  VKR_PIPE_DEBUG("Descriptor set layout created successfully.");
}

void DescriptorSetLayout::destroy() {
  if (layout_ != VK_NULL_HANDLE) {
    vkDestroyDescriptorSetLayout(device_.device(), layout_, nullptr);
    layout_ = VK_NULL_HANDLE;
  }
}

void DescriptorSetLayout::update(const DescriptorSetLayoutDesc &desc) {
  if (!desc.isValid()) {
    VKR_PIPE_ERROR("{}: descriptor bindings require nonzero counts/stages and "
                   "unique indices",
                   label_);
  }
  auto nextDesc = desc;
  desc_ = std::move(nextDesc);
  create();
}

} // namespace vkr::pipe
