#include "vkr/exec/render/passes/raster.hh"
#include "vkr/exec/render/executor.hh"
#include "vkr/logger.hh"
#include <algorithm>

namespace vkr::exec {

RasterPass::RasterPass(RenderExecutor &executor, const core::Device &device)
    : GraphicsPass(executor, device) {}

RasterPass::~RasterPass() { destroy(); }

void RasterPass::create() {
  validate(desc_);
  for (const auto &[mesh, instances] : meshes_) {
    (void)validateMesh(mesh.get(), desc_.pipeline.vertexInput, instances);
  }
  destroy();

  target_ = std::make_unique<pipe::OffscreenTarget>(device_);
  target_->update(desc_.target);

  auto pipeline = desc_.pipeline;
  pipeline.rendering(target_->desc());
  createGraphics(std::move(pipeline), desc_.descriptorLayouts);
}

void RasterPass::destroy() noexcept {
  destroyGraphics();
  target_.reset();
}

void RasterPass::update(const RasterPassDesc &desc) {
  ensureConfigurable();
  if (target_ || pipeline_) {
    VKR_EXEC_ERROR("RasterPass '{}' must be destroyed before updating its "
                   "configuration",
                   name());
  }
  validate(desc);
  for (const auto &[mesh, instances] : meshes_) {
    (void)validateMesh(mesh.get(), desc.pipeline.vertexInput, instances);
  }
  configureDescriptors(desc.descriptorLayouts.size());
  desc_ = desc;
}

auto RasterPass::mesh(const scene::IMesh &mesh, uint32_t instanceCount)
    -> RasterPass & {
  const auto &input =
      pipeline_ ? pipeline_->desc().vertexInput : desc_.pipeline.vertexInput;
  (void)validateMesh(mesh, input, instanceCount);
  const auto existing = std::find_if(
      meshes_.begin(), meshes_.end(), [&mesh](const auto &entry) -> bool {
        return std::addressof(entry.first.get()) == std::addressof(mesh);
      });
  if (existing == meshes_.end()) {
    meshes_.push_back({std::cref(mesh), instanceCount});
  } else {
    existing->second = instanceCount;
  }
  return *this;
}

void RasterPass::record() {
  if (!target_ || !pipeline_) {
    VKR_EXEC_ERROR("RasterPass '{}' recorded before create", name());
  }

  executor_.beginProfileScope(name());
  executor_.beginRendering(*target_, desc_.colorClear, desc_.depthClear);
  executor_.setViewportAndScissor(target_->extent());

  bindPipeline();
  for (const auto &[mesh, instances] : meshes_) {
    drawMesh(mesh.get(), instances);
  }

  executor_.endRendering();
  executor_.endProfileScope();
}

auto RasterPass::target(uint32_t) const -> const pipe::OffscreenTarget & {
  if (!target_) {
    VKR_EXEC_ERROR("RasterPass '{}' target requested before create", name());
  }

  return *target_;
}

void RasterPass::validate(const RasterPassDesc &desc) const {
  if (!desc.target.isValid()) {
    VKR_EXEC_ERROR("RasterPass '{}' has an invalid target descriptor", name());
  }
  if (!desc.pipeline.isValid()) {
    VKR_EXEC_ERROR("RasterPass '{}' has an invalid pipeline descriptor",
                   name());
  }
}

} // namespace vkr::exec
