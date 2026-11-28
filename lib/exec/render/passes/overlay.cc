#include "vkr/exec/render/passes/overlay.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/logger.hh"
#include <algorithm>
#include <unordered_set>
#include <utility>

namespace vkr::exec {

auto OverlayPass::dependencies() const
    -> std::vector<std::reference_wrapper<const Pass>> {
  auto result = GraphicsPass::dependencies();
  result.emplace_back(source_);
  return result;
}

auto OverlayPassDesc::wireframe(pipe::GraphicsPipelineDesc pipelineDesc)
    -> OverlayPassDesc {
  pipelineDesc.name += "-wireframe";
  pipelineDesc.shaders.erase(
      std::remove_if(pipelineDesc.shaders.begin(), pipelineDesc.shaders.end(),
                     [](const auto &shader) -> bool {
                       return shader.stage == VK_SHADER_STAGE_FRAGMENT_BIT;
                     }),
      pipelineDesc.shaders.end());
  pipelineDesc.fragmentShader(res::ShaderModuleDesc::fragmentGlslSource(
      R"glsl(#version 450
layout(location = 0) out vec4 outColor;

void main() {
  outColor = vec4(1.0, 0.75, 0.1, 1.0);
}
)glsl",
      pipelineDesc.name + ".frag"));
  pipelineDesc.inputAssembly.lines();
  pipelineDesc.rasterization = pipe::GraphicsRasterizationDesc::noCull();
  pipelineDesc.depthStencil = pipe::GraphicsDepthStencilDesc::readOnly();
  pipelineDesc.colorBlend.opaque().disableLogic();

  OverlayPassDesc desc{};
  desc.pipeline = std::move(pipelineDesc);
  return desc;
}

OverlayPass::OverlayPass(RenderExecutor &executor, const core::Device &device,
                         const core::CommandPool &commandPool, Pass &source)
    : GraphicsPass(executor, device), command_pool_(commandPool),
      source_(source) {}

OverlayPass::~OverlayPass() { destroy(); }

void OverlayPass::update(const OverlayPassDesc &desc) {
  ensureConfigurable();
  if (pipeline_) {
    VKR_EXEC_ERROR("OverlayPass '{}' must be destroyed before updating its "
                   "configuration",
                   name());
  }
  validate(desc);
  if (mesh_) {
    (void)validateMesh(mesh_->get(), desc.pipeline.vertexInput, instances_);
  }
  configureDescriptors(desc.descriptorLayouts.size());
  desc_ = desc;
}

void OverlayPass::create() {
  validate(desc_);
  destroy();

  target_source_ = source_.capability<RenderTargetCapability>();
  if (!target_source_) {
    VKR_EXEC_ERROR("OverlayPass '{}' source '{}' has no render target", name(),
                   source_.name());
  }

  auto pipeline = desc_.pipeline;
  const auto depthFormat = validateTargets();
  pipeline.rendering(target(0).color().desc().format, depthFormat);
  createGraphics(std::move(pipeline), desc_.descriptorLayouts);
  if (mesh_) {
    line_indices_ = createIndices(
        validateMesh(mesh_->get(), desc_.pipeline.vertexInput, instances_));
  }
}

void OverlayPass::destroy() noexcept {
  line_indices_.reset();
  destroyGraphics();
  target_source_.reset();
}

auto OverlayPass::mesh(const scene::IMesh &mesh, uint32_t instances)
    -> OverlayPass & {
  const auto &input =
      pipeline_ ? pipeline_->desc().vertexInput : desc_.pipeline.vertexInput;
  const auto &triangles = validateMesh(mesh, input, instances);
  if (triangles.indices().size() % 3 != 0) {
    VKR_EXEC_ERROR("OverlayPass '{}' requires triangle-list source meshes",
                   name());
  }
  if (pipeline_) {
    auto next = createIndices(triangles);
    if (line_indices_) {
      device_.waitIdle();
    }
    line_indices_ = std::move(next);
  }
  mesh_ = std::cref(mesh);
  instances_ = instances;
  return *this;
}

void OverlayPass::clearMesh() {
  if (line_indices_) {
    device_.waitIdle();
    line_indices_.reset();
  }
  mesh_.reset();
}

auto OverlayPass::target(uint32_t frameIndex) const
    -> const pipe::OffscreenTarget & {
  if (!target_source_) {
    VKR_EXEC_ERROR("OverlayPass '{}' target requested before create", name());
  }
  return target_source_->get().target(frameIndex);
}

void OverlayPass::record() {
  if (!pipeline_) {
    VKR_EXEC_ERROR("OverlayPass '{}' recorded before create", name());
  }
  if (!mesh_) {
    return;
  }

  if (!line_indices_) {
    VKR_EXEC_ERROR("OverlayPass '{}' selected mesh has no line indices",
                   name());
  }
  executor_.beginProfileScope(name());
  const auto &output = target(executor_.frameIndex());
  const auto &pipelineDesc = pipeline_->desc();
  VkImageAspectFlags aspects = VK_IMAGE_ASPECT_COLOR_BIT;
  if (pipelineDesc.depthFormat != VK_FORMAT_UNDEFINED) {
    aspects |= VK_IMAGE_ASPECT_DEPTH_BIT;
  }
  if (pipelineDesc.stencilFormat != VK_FORMAT_UNDEFINED) {
    aspects |= VK_IMAGE_ASPECT_STENCIL_BIT;
  }
  executor_.beginRendering(output, {}, {}, VK_ATTACHMENT_LOAD_OP_LOAD, aspects);
  executor_.setViewportAndScissor(output.extent());
  bindPipeline();
  drawMesh(mesh_->get(), instances_, std::cref(*line_indices_));
  executor_.endRendering();
  executor_.endProfileScope();
}

auto OverlayPass::validateTargets() const -> VkFormat {
  const auto &first = target(0);
  const auto &depthState = desc_.pipeline.depthStencil;
  const bool useDepthStencil =
      depthState.depthTestEnable || depthState.depthWriteEnable ||
      depthState.depthBoundsTestEnable || depthState.stencilTestEnable;
  for (uint32_t frame = 0; frame < executor_.framesInFlight(); ++frame) {
    const auto &output = target(frame);
    if (!output.hasColor() || output.extent().width != first.extent().width ||
        output.extent().height != first.extent().height ||
        output.color().desc().format != first.color().desc().format ||
        output.color().desc().outputStoreOp() != VK_ATTACHMENT_STORE_OP_STORE) {
      VKR_EXEC_ERROR(
          "OverlayPass '{}' requires matching preserved color targets", name());
    }
    if (useDepthStencil && (!output.hasDepthStencil() ||
                            output.depthStencil().desc().format !=
                                first.depthStencil().desc().format ||
                            output.depthStencil().desc().outputStoreOp() !=
                                VK_ATTACHMENT_STORE_OP_STORE)) {
      VKR_EXEC_ERROR(
          "OverlayPass '{}' requires matching preserved depth/stencil targets",
          name());
    }
  }
  return useDepthStencil ? first.depthStencil().desc().format
                         : VK_FORMAT_UNDEFINED;
}

void OverlayPass::validate(const OverlayPassDesc &desc) const {
  if (!desc.pipeline.isValid() ||
      desc.pipeline.inputAssembly.topology != VK_PRIMITIVE_TOPOLOGY_LINE_LIST) {
    VKR_EXEC_ERROR("OverlayPass '{}' requires a valid line pipeline", name());
  }

  VkShaderStageFlags stages{};
  for (const auto &shader : desc.pipeline.shaders) {
    if (shader.stage != VK_SHADER_STAGE_VERTEX_BIT &&
        shader.stage != VK_SHADER_STAGE_FRAGMENT_BIT) {
      VKR_EXEC_ERROR("OverlayPass '{}' supports only vertex and fragment "
                     "shader stages; received stage {}",
                     name(), static_cast<int>(shader.stage));
    }
    if ((stages & shader.stage) != 0) {
      VKR_EXEC_ERROR("OverlayPass '{}' has duplicate shader stage {}", name(),
                     static_cast<int>(shader.stage));
    }
    stages |= shader.stage;
  }
  if (stages != (VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT)) {
    VKR_EXEC_ERROR("OverlayPass '{}' requires one vertex and one fragment "
                   "shader stage",
                   name());
  }
  if (desc.pipeline.inputAssembly.primitiveRestartEnable) {
    VKR_EXEC_ERROR("OverlayPass '{}' line indices do not use primitive restart",
                   name());
  }
}

auto OverlayPass::createIndices(const scene::IndexBuffer &indices) const
    -> std::unique_ptr<scene::IndexBuffer> {
  const auto &triangles = indices.indices();
  if (triangles.size() % 3 != 0) {
    VKR_EXEC_ERROR("OverlayPass '{}' requires triangle-list source meshes",
                   name());
  }
  std::vector<uint16_t> lines{};
  lines.reserve(triangles.size() * 2);
  std::unordered_set<uint32_t> edges{};
  edges.reserve(triangles.size());
  for (size_t triangle = 0; triangle < triangles.size(); triangle += 3) {
    for (size_t edge = 0; edge < 3; ++edge) {
      const auto a = triangles[triangle + edge];
      const auto b = triangles[triangle + (edge + 1) % 3];
      const auto lo = std::min(a, b);
      const auto hi = std::max(a, b);
      const uint32_t key = (static_cast<uint32_t>(lo) << 16) | hi;
      if (lo != hi && edges.insert(key).second) {
        lines.push_back(a);
        lines.push_back(b);
      }
    }
  }
  if (lines.empty()) {
    VKR_EXEC_ERROR("OverlayPass '{}' mesh has no drawable edges", name());
  }
  auto buffer = std::make_unique<scene::IndexBuffer>(device_, command_pool_);
  buffer->update(lines);
  return buffer;
}

} // namespace vkr::exec
