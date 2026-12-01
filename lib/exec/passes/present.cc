#include "vkr/exec/passes/present.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/executor.hh"
#include "vkr/exec/presentation.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/descriptors/pool.hh"
#include "vkr/pipeline/descriptors/set.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/pipeline/targets/swapchain.hh"

namespace vkr::exec {
namespace {

constexpr char vertexShader[] = R"glsl(#version 450
layout(location = 0) out vec2 uv;

void main() {
    const vec2 positions[3] = vec2[3](vec2(-1.0, -1.0),
                                       vec2(3.0, -1.0),
                                       vec2(-1.0, 3.0));
    const vec2 position = positions[gl_VertexIndex];
    gl_Position = vec4(position, 0.0, 1.0);
    uv = position * 0.5 + 0.5;
}
)glsl";

constexpr char fragmentShader[] = R"glsl(#version 450
layout(set = 0, binding = 0) uniform sampler2D sourceImage;
layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 color;

void main() {
    color = texture(sourceImage, uv);
}
)glsl";

} // namespace

PresentPass::PresentPass(Executor &executor, const Presentation &presentation,
                         const core::Device &device, const Pass &source)
    : executor_(executor), presentation_(presentation), device_(device),
      source_(source), target_(device, presentation.swapchain()),
      descriptor_layout_(device), descriptor_pool_(device), pipeline_(device) {}

auto PresentPass::dependencies() const
    -> std::vector<std::reference_wrapper<const Pass>> {
  return {source_};
}

void PresentPass::create() {
  destroy();

  const auto source = source_.capability<RenderTargetCapability>();
  if (!source) {
    VKR_EXEC_ERROR("Presentation source '{}' has no render target",
                   source_.name());
  }

  target_.update({});

  pipe::DescriptorSetLayoutDesc layout;
  layout.texture(0, VK_SHADER_STAGE_FRAGMENT_BIT);
  descriptor_layout_.update(layout);

  const auto frames = executor_.framesInFlight();
  descriptor_pool_.update(pipe::DescriptorPoolDesc::sets(layout, frames));
  descriptor_sets_.reserve(frames);
  for (uint32_t frame = 0; frame < frames; ++frame) {
    auto &set = descriptor_sets_.emplace_back(device_, descriptor_pool_,
                                              descriptor_layout_);
    set.texture(0, source->get().target(frame).color());
    set.create();
  }

  auto pipeline = pipe::GraphicsPipelineDesc::fullscreen("present");
  pipeline.rendering(target_.format());
  pipeline.descriptorSetLayout(descriptor_layout_.layout())
      .vertexShader(
          res::ShaderModuleDesc::vertexGlslSource(vertexShader, "present.vert"))
      .fragmentShader(res::ShaderModuleDesc::fragmentGlslSource(
          fragmentShader, "present.frag"));
  pipeline_.update(pipeline);
}

void PresentPass::destroy() noexcept {
  pipeline_.destroy();
  descriptor_sets_.clear();
  descriptor_pool_.destroy();
  descriptor_layout_.destroy();
  target_.destroy();
}

void PresentPass::record() {
  if (!pipeline_.valid()) {
    VKR_EXEC_ERROR("PresentPass recorded before create");
  }

  executor_.beginProfileScope(name());
  executor_.beginRendering(target_, presentation_.imageIndex());
  executor_.setViewportAndScissor(target_.extent());
  executor_.bindPipeline(pipeline_, descriptor_sets_.at(executor_.frameIndex()),
                         0);
  executor_.drawFullscreenTriangle();
  executor_.endRendering();
  executor_.endProfileScope();
}

} // namespace vkr::exec
