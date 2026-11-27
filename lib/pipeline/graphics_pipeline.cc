#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/render_pass.hh"
#include <algorithm>
#include <vulkan/vulkan_format_traits.hpp>

namespace vkr::pipe {

GraphicsPipeline::GraphicsPipeline(const core::Device &device,
                                   const RenderPass &renderPass)
    : device_(device), render_pass_(renderPass) {}

GraphicsPipeline::~GraphicsPipeline() { destroy(); }

GraphicsPipeline::Version::~Version() {
  if (pipeline_ != VK_NULL_HANDLE) {
    vkDestroyPipeline(device_.device(), pipeline_, nullptr);
  }
  if (layout_ != VK_NULL_HANDLE) {
    vkDestroyPipelineLayout(device_.device(), layout_, nullptr);
  }
}

void GraphicsPipeline::destroy() {
  version_.reset();
  shader_modules_.clear();
}

auto GraphicsPipeline::update(const GraphicsPipelineDesc &desc) -> bool {
  auto nextDesc = desc;

  if (!nextDesc.isValid()) {
    VKR_PIPE_ERROR("Invalid graphics pipeline descriptor");
  }

  const auto &input = nextDesc.vertexInput;
  if (!input.isValid()) {
    VKR_PIPE_ERROR("Vertex input requires unique bindings/locations, valid "
                   "rates, and attributes within declared bindings");
  }
  const auto &limits = device_.properties().limits;
  if (input.bindings.size() > limits.maxVertexInputBindings ||
      input.attributes.size() > limits.maxVertexInputAttributes) {
    VKR_PIPE_ERROR("Vertex input exceeds device binding/attribute limits");
  }
  for (const auto &binding : input.bindings) {
    if (binding.binding >= limits.maxVertexInputBindings ||
        binding.stride > limits.maxVertexInputBindingStride) {
      VKR_PIPE_ERROR("Vertex binding {} has an unsupported index or stride {}",
                     binding.binding, binding.stride);
    }
  }
  std::vector<uint32_t> locations;
  locations.reserve(input.attributes.size());
  for (const auto &attribute : input.attributes) {
    if (attribute.location >= limits.maxVertexInputAttributes ||
        attribute.offset > limits.maxVertexInputAttributeOffset) {
      VKR_PIPE_ERROR(
          "Vertex attribute {} exceeds device location/offset limits",
          attribute.location);
    }
    if ((device_.formatProperties(attribute.format).bufferFeatures &
         VK_FORMAT_FEATURE_VERTEX_BUFFER_BIT) == 0) {
      VKR_PIPE_ERROR("Format {} cannot be used for vertex attributes",
                     static_cast<int>(attribute.format));
    }
    const auto format = static_cast<vk::Format>(attribute.format);
    const auto bytes = vk::blockSize(format);
    const auto binding =
        std::find_if(input.bindings.begin(), input.bindings.end(),
                     [&attribute](const auto &value) -> bool {
                       return value.binding == attribute.binding;
                     });
    if (bytes == 0 || bytes > binding->stride - attribute.offset) {
      VKR_PIPE_ERROR("Vertex attribute {} exceeds binding {} stride",
                     attribute.location, attribute.binding);
    }
    const uint32_t span =
        vk::componentBits(format, 0) == 64 && vk::componentCount(format) > 2
            ? 2U
            : 1U;
    if (span > limits.maxVertexInputAttributes - attribute.location) {
      VKR_PIPE_ERROR("Vertex attribute {} spans beyond the device limit",
                     attribute.location);
    }
    for (uint32_t index = 0; index < span; ++index) {
      const auto location = attribute.location + index;
      if (std::find(locations.begin(), locations.end(), location) !=
          locations.end()) {
        VKR_PIPE_ERROR("Vertex attribute locations overlap at {}", location);
      }
      locations.push_back(location);
    }
  }

  if (render_pass_.renderPass() == VK_NULL_HANDLE) {
    VKR_PIPE_ERROR("Graphics pipeline '{}' requires a valid render pass",
                   nextDesc.name);
  }

  std::vector<std::unique_ptr<res::ShaderModule>> nextShaderModules{};
  std::vector<VkPipelineShaderStageCreateInfo> shaderStages{};

  nextShaderModules.reserve(nextDesc.shaders.size());
  shaderStages.reserve(nextDesc.shaders.size());

  for (const auto &shader : nextDesc.shaders) {
    auto module = std::make_unique<res::ShaderModule>(device_);
    module->update(shader.module);

    if (!module->valid()) {
      VKR_PIPE_ERROR("Failed to create shader module for pipeline '{}'",
                     nextDesc.name);
    }

    VkPipelineShaderStageCreateInfo stage{};
    stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stage.stage = shader.stage;
    stage.module = module->module();
    stage.pName = shader.entryPoint.c_str();

    shaderStages.push_back(stage);
    nextShaderModules.push_back(std::move(module));
  }

  VkPipelineVertexInputStateCreateInfo vertexInput{};
  vertexInput.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
  vertexInput.vertexBindingDescriptionCount =
      static_cast<uint32_t>(input.bindings.size());
  vertexInput.pVertexBindingDescriptions =
      input.bindings.empty() ? nullptr : input.bindings.data();
  vertexInput.vertexAttributeDescriptionCount =
      static_cast<uint32_t>(input.attributes.size());
  vertexInput.pVertexAttributeDescriptions =
      input.attributes.empty() ? nullptr : input.attributes.data();

  auto inputAssembly = nextDesc.inputAssembly.createInfo();
  auto tessellation = nextDesc.tessellation.createInfo();
  auto viewport = nextDesc.viewport.createInfo();
  auto rasterization = nextDesc.rasterization.createInfo();
  auto multisample = nextDesc.multisample.createInfo();
  auto depthStencil = nextDesc.depthStencil.createInfo();
  auto colorBlend = nextDesc.colorBlend.createInfo();
  auto dynamicState = nextDesc.dynamicState.createInfo();

  VkPipelineLayoutCreateInfo layoutInfo{};
  layoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  layoutInfo.setLayoutCount =
      static_cast<uint32_t>(nextDesc.layout.setLayouts.size());
  layoutInfo.pSetLayouts = nextDesc.layout.setLayouts.empty()
                               ? nullptr
                               : nextDesc.layout.setLayouts.data();
  layoutInfo.pushConstantRangeCount =
      static_cast<uint32_t>(nextDesc.layout.pushConstants.size());
  layoutInfo.pPushConstantRanges = nextDesc.layout.pushConstants.empty()
                                       ? nullptr
                                       : nextDesc.layout.pushConstants.data();

  auto next = std::make_shared<Version>(device_);
  if (vkCreatePipelineLayout(device_.device(), &layoutInfo, nullptr,
                             &next->layout_) != VK_SUCCESS) {
    VKR_PIPE_ERROR("Failed to create graphics pipeline layout for '{}'",
                   desc.name);
  }

  VkGraphicsPipelineCreateInfo pipelineInfo{};
  pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  pipelineInfo.flags = nextDesc.flags;
  pipelineInfo.stageCount = static_cast<uint32_t>(shaderStages.size());
  pipelineInfo.pStages = shaderStages.data();
  pipelineInfo.pVertexInputState = &vertexInput;
  pipelineInfo.pInputAssemblyState = &inputAssembly;
  pipelineInfo.pTessellationState =
      nextDesc.tessellation.enabled() ? &tessellation : nullptr;
  pipelineInfo.pViewportState = &viewport;
  pipelineInfo.pRasterizationState = &rasterization;
  pipelineInfo.pMultisampleState = &multisample;
  pipelineInfo.pDepthStencilState = &depthStencil;
  pipelineInfo.pColorBlendState = &colorBlend;
  pipelineInfo.pDynamicState = &dynamicState;
  pipelineInfo.layout = next->layout_;
  pipelineInfo.renderPass = render_pass_.renderPass();
  pipelineInfo.subpass = nextDesc.subpass;
  pipelineInfo.basePipelineHandle = nextDesc.basePipeline;
  pipelineInfo.basePipelineIndex = nextDesc.basePipelineIndex;

  if (vkCreateGraphicsPipelines(device_.device(), VK_NULL_HANDLE, 1,
                                &pipelineInfo, nullptr,
                                &next->pipeline_) != VK_SUCCESS) {
    VKR_PIPE_ERROR("Failed to create graphics pipeline '{}'", desc.name);
  }

  shader_modules_ = std::move(nextShaderModules);
  desc_ = std::move(nextDesc);
  version_ = std::move(next);
  ++revision_;

  VKR_PIPE_INFO("Graphics pipeline '{}' created", desc_.name);
  return true;
}

} // namespace vkr::pipe
