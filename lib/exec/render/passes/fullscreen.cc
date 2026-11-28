#include "vkr/exec/render/passes/fullscreen.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/logger.hh"

namespace vkr::exec {

FullscreenPass::FullscreenPass(RenderExecutor &executor,
                               const core::Device &device)
    : GraphicsPass(executor, device) {}

FullscreenPass::~FullscreenPass() { destroy(); }

void FullscreenPass::create() {
  validate(desc_);
  destroy();

  target_ = std::make_unique<pipe::OffscreenTarget>(device_);
  target_->update(desc_.target);

  auto pipeline = desc_.pipeline;
  pipeline.rendering(target_->desc());
  createGraphics(std::move(pipeline), desc_.descriptorLayouts);
}

void FullscreenPass::destroy() noexcept {
  destroyGraphics();
  target_.reset();
}

void FullscreenPass::update(const FullscreenPassDesc &desc) {
  ensureConfigurable();
  if (target_ || pipeline_) {
    VKR_EXEC_ERROR("FullscreenPass '{}' must be destroyed before updating its "
                   "configuration",
                   name());
  }
  validate(desc);
  configureDescriptors(desc.descriptorLayouts.size());
  desc_ = desc;
}

void FullscreenPass::record() {
  if (!target_) {
    VKR_EXEC_ERROR("FullscreenPass '{}' recorded before create", name());
  }

  executor_.beginProfileScope(name());
  executor_.beginRendering(*target_, desc_.colorClear, desc_.depthClear);
  executor_.setViewportAndScissor(target_->extent());

  if (pipeline_ && pipeline_->valid()) {
    bindPipeline();
    executor_.drawFullscreenTriangle();
  }

  executor_.endRendering();
  executor_.endProfileScope();
}

auto FullscreenPass::target(uint32_t) const -> const pipe::OffscreenTarget & {
  if (!target_) {
    VKR_EXEC_ERROR("FullscreenPass '{}' target requested before create",
                   name());
  }

  return *target_;
}

void FullscreenPass::validate(const FullscreenPassDesc &desc) const {
  if (!desc.target.isValid()) {
    VKR_EXEC_ERROR("FullscreenPass '{}' has an invalid target descriptor",
                   name());
  }
  if (!desc.pipeline.isValid()) {
    VKR_EXEC_ERROR("FullscreenPass '{}' has an invalid pipeline descriptor",
                   name());
  }
}

} // namespace vkr::exec
