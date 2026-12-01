#include "vkr/exec/passes/ui.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/executor.hh"
#include "vkr/exec/presentation.hh"
#include "vkr/logger.hh"
#include "vkr/pipeline/targets/offscreen.hh"
#include "vkr/ui/ui.hh"

namespace vkr::exec {

UiPass::UiPass(Executor &executor, const Presentation &presentation,
               const core::Device &device, const Pass &source, ui::UI &ui)
    : executor_(executor), presentation_(presentation), device_(device),
      source_(source), ui_(ui), target_(device, presentation.swapchain()),
      viewport_layout_(device), descriptor_pool_(device) {}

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
  created_ = true;
}

void UiPass::destroy() noexcept {
  created_ = false;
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
  executor_.beginRendering(target_, presentation_.imageIndex());
  executor_.setViewportAndScissor(target_.extent());
  ui_.render(commandBuffer, set.set());
  executor_.endRendering();
  executor_.endProfileScope();
}

} // namespace vkr::exec
