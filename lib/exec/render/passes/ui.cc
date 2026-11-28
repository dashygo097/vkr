#include "vkr/exec/render/passes/ui.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/exec/render/graph.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/ui/ui.hh"

namespace vkr::exec {

UiPass::UiPass(RenderExecutor &executor, const core::Device &device,
               const core::Swapchain &swapchain, RenderGraph &graph, ui::UI &ui)
    : executor_(executor), device_(device), graph_(graph), ui_(ui),
      target_(device, swapchain), viewport_layout_(device),
      descriptor_pool_(device) {}

UiPass::~UiPass() { destroy(); }

auto UiPass::dependencies() const
    -> std::vector<std::reference_wrapper<const Pass>> {
  return {graph_.presentationSource()};
}

void UiPass::create() {
  destroy();

  const auto &output = graph_.presentationSource();
  const auto source = output.capability<RenderTargetCapability>();
  if (!source) {
    VKR_EXEC_ERROR("UiPass '{}' source '{}' has no render target", name(),
                   output.name());
  }

  target_.update({});
  pipe::DescriptorSetLayoutDesc layout;
  layout.texture(0, VK_SHADER_STAGE_FRAGMENT_BIT);
  viewport_layout_.update(layout);

  const auto frames = executor_.framesInFlight();
  descriptor_pool_.update(pipe::DescriptorPoolDesc::sets(layout, frames));

  viewport_sets_.reserve(frames);
  for (uint32_t frame = 0; frame < frames; ++frame) {
    auto &set = viewport_sets_.emplace_back(device_, descriptor_pool_,
                                            viewport_layout_);
    set.texture(0, source->get().target(frame).color());
    set.create();
  }

  ui_.configureRenderer(target_.format(), frames);
  ui_.bindGraph(graph_);
  created_ = true;
}

void UiPass::destroy() noexcept {
  if (created_) {
    ui_.unbindGraph();
    created_ = false;
  }
  viewport_sets_.clear();
  descriptor_pool_.destroy();
  viewport_layout_.destroy();
  target_.destroy();
}

void UiPass::record() {
  if (!created_) {
    VKR_EXEC_ERROR("UiPass '{}' recorded before create", name());
  }

  executor_.beginProfileScope(name());
  const auto frame = executor_.frameIndex();
  const auto commandBuffer = executor_.commandBuffer();
  auto &set = viewport_sets_.at(frame);
  set.update();
  ui_.prepare(frame, commandBuffer);
  executor_.beginRendering(target_);
  executor_.setViewportAndScissor(target_.extent());
  ui_.render(commandBuffer, set.set());
  executor_.endRendering();
  executor_.endProfileScope();
}

void UiPass::present() { executor_.presentFrame(); }

} // namespace vkr::exec
