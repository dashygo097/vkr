#include "vulkgraph/exec/apps/compute.hh"
#include <vector>

namespace vulkgraph::exec {

void ComputeApplication::run() {
  initVulkan();

  try {
    const auto report = execute(true);
    if (ctx.profiler.logReport) {
      report.log();
    }
    afterExecute(report);
  } catch (...) {
    device_->waitIdle();
    throw;
  }
}

void ComputeApplication::benchmark(uint32_t warmupRuns, uint32_t measuredRuns) {
  if (measuredRuns == 0) {
    VULKGRAPH_EXEC_ERROR(
        "Compute benchmark requires at least one measured run");
  }

  initVulkan();
  try {
    for (uint32_t run = 0; run < warmupRuns; ++run) {
      (void)execute(false);
    }

    std::vector<ProfileReport> captures{};
    captures.reserve(measuredRuns);
    for (uint32_t run = 0; run < measuredRuns; ++run) {
      captures.push_back(execute(true));
    }

    const auto report = ProfileReport::aggregate(captures);
    if (ctx.profiler.logReport) {
      report.log();
    }
    afterExecute(report);
  } catch (...) {
    device_->waitIdle();
    throw;
  }
}

void ComputeApplication::initVulkan() {
  if (instance_) {
    VULKGRAPH_EXEC_ERROR("ComputeApplication has already been initialized");
  }

  configure();
  ctx.instance.presentation = false;
  ctx.commandPool.queueRole = core::CommandQueueRole::Compute;

  if (!ctx.isValid()) {
    VULKGRAPH_EXEC_ERROR("invalid compute app config");
  }

  asset_system_ = std::make_unique<util::AssetSystem>();
  asset_system_->update(ctx.asset);
  timer_ = std::make_unique<util::Timer>();

  instance_ = std::make_unique<core::Instance>();
  instance_->update(ctx.instance);
  device_ = std::make_unique<core::Device>(*instance_);
  device_->update(ctx.device);
  if (!device_->supportsCompute()) {
    VULKGRAPH_EXEC_ERROR("compute application requires compute queue support");
  }

  command_pool_ = std::make_unique<core::CommandPool>(*device_);
  command_pool_->update(ctx.commandPool);
  profiler_ =
      std::make_unique<Profiler>(*device_, *command_pool_, ctx.profiler);
  executor_ = std::make_unique<Executor>(*device_, *command_pool_);

  createResources();

  graph_ = std::make_unique<Graph>(*executor_);
  buildGraph();
  graph_->create();
}

auto ComputeApplication::execute(bool capture) -> ProfileReport {
  if (capture) {
    executor_->setProfiler(*profiler_);
  } else {
    executor_->clearProfiler();
  }

  executor_->beginRecording();
  if (capture) {
    timer_->reset();
    profiler_->beginScope(executor_->commandBuffer(), "compute_graph");
  }
  graph_->record();

  double recordMs = 0.0;
  if (capture) {
    profiler_->endScope(executor_->commandBuffer());
    timer_->update();
    recordMs = timer_->elapsedMilliseconds();
    timer_->reset();
  }

  executor_->submitAndWait();
  double submitWaitMs = 0.0;
  if (capture) {
    timer_->update();
    submitWaitMs = timer_->elapsedMilliseconds();
  }

  if (!capture) {
    return {};
  }

  auto report = profiler_->collect();
  report.cpuSamples.push_back(ProfileSample{
      .name = "compute_graph.record",
      .milliseconds = recordMs,
      .minMilliseconds = recordMs,
      .medianMilliseconds = recordMs,
      .maxMilliseconds = recordMs,
  });
  report.cpuSamples.push_back(ProfileSample{
      .name = "compute_graph.submit_wait",
      .milliseconds = submitWaitMs,
      .minMilliseconds = submitWaitMs,
      .medianMilliseconds = submitWaitMs,
      .maxMilliseconds = submitWaitMs,
  });
  return report;
}

} // namespace vulkgraph::exec
