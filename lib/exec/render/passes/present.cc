#include "vkr/exec/render/passes/present.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/exec/render/framebuffers.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/descriptors/layout.hh"
#include "vkr/pipeline/descriptors/pool.hh"
#include "vkr/pipeline/descriptors/set.hh"
#include "vkr/pipeline/graphics_pipeline.hh"
#include "vkr/pipeline/render_pass.hh"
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

PresentPass::PresentPass(RenderExecutor &executor, const core::Device &device,
                         const core::Swapchain &swapchain, const Pass &source)
    : executor_(executor), device_(device), source_(source),
      target_(device, swapchain), render_pass_(device),
      framebuffers_(device, render_pass_), descriptor_layout_(device),
      descriptor_pool_(device), pipeline_(device, render_pass_) {}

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

  target_.update(pipe::SwapchainTargetDesc::colorOnly());

  render_pass_.update(pipe::RenderPassDesc::makeSwapchain(target_.format()));

  framebuffers_.update({.width = target_.width(),
                        .height = target_.height(),
                        .layers = 1,
                        .attachments = target_.attachmentViews()});

  pipe::DescriptorSetLayoutDesc layout;
  layout.texture(0, VK_SHADER_STAGE_FRAGMENT_BIT);
  descriptor_layout_.update(layout);

  const auto frames = executor_.framesInFlight();
  descriptor_pool_.update(pipe::DescriptorPoolDesc::sets(layout, frames));
  descriptor_sets_.reserve(frames);
  for (uint32_t frame = 0; frame < frames; ++frame) {
    auto &set = descriptor_sets_.emplace_back(device_, descriptor_pool_,
                                              descriptor_layout_);
    set.texture(0, source->get().target(frame), VK_IMAGE_ASPECT_COLOR_BIT);
    set.create();
  }

  auto pipeline = pipe::GraphicsPipelineDesc::fullscreen("present");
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
  framebuffers_.destroy();
  render_pass_.destroy();
  target_.destory();
}

void PresentPass::record() {
  if (!pipeline_.valid()) {
    VKR_EXEC_ERROR("PresentPass recorded before create");
  }

  executor_.beginProfileScope(name());
  executor_.beginPass(render_pass_, framebuffers_,
                      {VkClearValue{.color = {{0.0f, 0.0f, 0.0f, 1.0f}}}},
                      executor_.imageIndex());
  executor_.setViewportAndScissor({target_.width(), target_.height()});
  executor_.bindPipeline(pipeline_, descriptor_sets_.at(executor_.frameIndex()),
                         0);
  executor_.drawFullscreenTriangle();
  executor_.endPass();
  executor_.endProfileScope();
}

void PresentPass::present() { executor_.presentFrame(); }

} // namespace vkr::exec
