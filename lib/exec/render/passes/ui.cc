#include "vkr/exec/render/passes/ui.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/logger.hh"
#include "vkr/ui/ui.hh"
#include <imgui_impl_vulkan.h>

namespace vkr::exec {

UiPass::UiPass(RenderExecutor &executor, const core::Device &device,
               const core::Swapchain &swapchain, const Pass &source,
               Graph &graph, ui::UI &ui)
    : executor_(executor), device_(device), source_(source), graph_(graph),
      ui_(ui), target_(device, swapchain), render_pass_(device),
      framebuffers_(device, render_pass_), viewport_layout_(device),
      descriptor_pool_(device) {}

UiPass::~UiPass() { destroy(); }

auto UiPass::dependencies() const
    -> std::vector<std::reference_wrapper<const Pass>> {
  return {source_};
}

void UiPass::create() {
  destroy();

  const auto source = source_.capability<RenderTargetCapability>();
  if (!source) {
    VKR_EXEC_ERROR("UiPass '{}' source '{}' has no render target", name(),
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
  viewport_layout_.update(layout);

  const auto frames = executor_.framesInFlight();
  const auto descriptorCount =
      frames + IMGUI_IMPL_VULKAN_MINIMUM_IMAGE_SAMPLER_POOL_SIZE;
  descriptor_pool_.update({
      .poolSizes = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
                     descriptorCount}},
      .maxSets = descriptorCount,
  });

  viewport_sets_.reserve(frames);
  for (uint32_t frame = 0; frame < frames; ++frame) {
    auto &set = viewport_sets_.emplace_back(device_, descriptor_pool_,
                                            viewport_layout_);
    set.texture(0, source->get().target(frame), VK_IMAGE_ASPECT_COLOR_BIT);
    set.create();
  }

  ui_.attachPresentation(render_pass_, descriptor_pool_, graph_,
                         source_.name());
  attached_ = true;
}

void UiPass::destroy() noexcept {
  if (attached_) {
    ui_.detachPresentation();
    attached_ = false;
  }
  viewport_sets_.clear();
  descriptor_pool_.destroy();
  viewport_layout_.destroy();
  framebuffers_.destroy();
  render_pass_.destroy();
  target_.destory();
}

void UiPass::record() {
  if (!attached_) {
    VKR_EXEC_ERROR("UiPass '{}' recorded before create", name());
  }

  executor_.beginProfileScope(name());
  const auto frame = executor_.frameIndex();
  auto &set = viewport_sets_.at(frame);
  set.update();
  ui_.prepare(frame);
  executor_.beginPass(render_pass_, framebuffers_,
                      {VkClearValue{.color = {{0.0f, 0.0f, 0.0f, 1.0f}}}},
                      executor_.imageIndex());
  executor_.setViewportAndScissor({target_.width(), target_.height()});
  ui_.render(executor_.commandBuffer(), set.set());
  executor_.endPass();
  executor_.endProfileScope();
}

void UiPass::present() { executor_.presentFrame(); }

} // namespace vkr::exec
