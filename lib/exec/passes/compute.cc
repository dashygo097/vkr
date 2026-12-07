#include "vkr/exec/passes/compute.hh"
#include "vkr/exec/executor.hh"
#include "vkr/logger.hh"

namespace vkr::exec {

ComputePass::ComputePass(Executor &executor, const core::Device &device)
    : PipelinePass(executor, device, VK_SHADER_STAGE_COMPUTE_BIT) {}

ComputePass::~ComputePass() { destroy(); }

void ComputePass::create() {
  validate(desc_);
  destroy();

  auto pipeline = desc_.pipeline;
  createDescriptors(desc_.descriptorLayouts, pipeline.layout.setLayouts);
  pipeline_ = std::make_unique<pipe::ComputePipeline>(device_);
  pipeline_->update(pipeline);
}

void ComputePass::destroy() noexcept {
  pipeline_.reset();
  destroyDescriptors();
}

void ComputePass::update(const ComputePassDesc &desc) {
  ensureConfigurable();
  if (pipeline_) {
    VKR_EXEC_ERROR("ComputePass '{}' must be destroyed before updating its "
                   "configuration",
                   name());
  }
  validate(desc);
  configureDescriptors(desc.descriptorLayouts.size());
  desc_ = desc;
}

void ComputePass::record() {
  if (!pipeline_ || !pipeline_->valid()) {
    VKR_EXEC_ERROR("ComputePass '{}' recorded without a valid compute pipeline",
                   name());
  }

  executor_.bindPipeline(*pipeline_);
  uint32_t setIndex = 0;
  for (auto &set : descriptorSets()) {
    executor_.bindDescriptorSet(*pipeline_, setIndex++, set);
  }
  const auto &groups = desc_.groupCount;
  executor_.dispatch(groups.width, groups.height, groups.depth);
}

void ComputePass::validate(const ComputePassDesc &desc) const {
  if (!desc.pipeline.isValid()) {
    VKR_EXEC_ERROR("ComputePass '{}' has an invalid pipeline descriptor",
                   name());
  }
  if (desc.groupCount.width == 0 || desc.groupCount.height == 0 ||
      desc.groupCount.depth == 0) {
    VKR_EXEC_ERROR("ComputePass '{}' has invalid dispatch group counts",
                   name());
  }
}

} // namespace vkr::exec
