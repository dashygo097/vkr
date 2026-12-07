#include "vkr/exec/graph.hh"
#include "vkr/exec/capability.hh"
#include "vkr/exec/executor.hh"
#include "vkr/exec/passes/compute.hh"
#include "vkr/exec/passes/feedback_fullscreen.hh"
#include "vkr/exec/passes/fullscreen.hh"
#include "vkr/exec/passes/overlay.hh"
#include "vkr/exec/passes/raster.hh"
#include "vkr/logger.hh"
#include <algorithm>
#include <queue>

namespace vkr::exec {

Graph::Graph(Executor &executor) : executor_(executor) {}

Graph::~Graph() { destroy(); }

void Graph::ensureBuilding() const {
  if (state_ != State::Building) {
    VKR_EXEC_ERROR(
        "Graph configuration is frozen; destroy it before changing it");
  }
}

void Graph::addPass(std::unique_ptr<Pass> pass) {
  ensureBuilding();

  if (!pass) {
    VKR_EXEC_ERROR("Cannot add a null graph pass");
  }

  passes_.push_back(std::move(pass));
}

void Graph::addDependency(std::string producer, std::string consumer) {
  ensureBuilding();

  if (producer.empty()) {
    VKR_EXEC_ERROR("Graph dependency has an empty producer");
  }

  if (consumer.empty()) {
    VKR_EXEC_ERROR("Graph dependency has an empty consumer");
  }

  if (producer == consumer) {
    VKR_EXEC_ERROR("Graph pass '{}' cannot depend on itself", producer);
  }

  manual_dependencies_[std::move(producer)].push_back(std::move(consumer));
}

template <typename PassT, typename Desc, typename... Args>
auto Graph::addConfiguredPass(std::string name, const Desc &desc,
                              Args &&...args) -> PassT & {
  ensureBuilding();
  auto pass = std::make_unique<PassT>(std::forward<Args>(args)...);
  pass->name(std::move(name));
  pass->update(desc);
  auto &result = *pass;
  addPass(std::move(pass));
  return result;
}

auto Graph::compute(std::string name, const ComputePassDesc &desc)
    -> ComputePass & {
  return addConfiguredPass<ComputePass>(std::move(name), desc, executor_,
                                        executor_.device_);
}

auto Graph::raster(std::string name, const RasterPassDesc &desc)
    -> RasterPass & {
  return addConfiguredPass<RasterPass>(std::move(name), desc, executor_,
                                       executor_.device_);
}

auto Graph::overlay(std::string name, Pass &source, const OverlayPassDesc &desc)
    -> OverlayPass & {
  if (!source.capability<RenderTargetCapability>() ||
      std::none_of(passes_.begin(), passes_.end(),
                   [&source](const auto &pass) -> bool {
                     return pass.get() == &source;
                   })) {
    VKR_EXEC_ERROR("Overlay source '{}' must be a target in this graph",
                   source.name());
  }
  return addConfiguredPass<OverlayPass>(std::move(name), desc, executor_,
                                        executor_.device_,
                                        executor_.command_pool_, source);
}

auto Graph::fullscreen(std::string name, const FullscreenPassDesc &desc)
    -> FullscreenPass & {
  return addConfiguredPass<FullscreenPass>(std::move(name), desc, executor_,
                                           executor_.device_);
}

auto Graph::feedback(std::string name, const FeedbackFullscreenPassDesc &desc)
    -> FeedbackFullscreenPass & {
  return addConfiguredPass<FeedbackFullscreenPass>(
      std::move(name), desc, executor_, executor_.device_);
}

auto Graph::readback(const res::Buffer &buffer) -> Graph & {
  return readback(buffer.slice(0, buffer.size()));
}

auto Graph::readback(const res::BufferSlice &slice) -> Graph & {
  ensureBuilding();
  if (!slice.valid() || !slice.hostVisible()) {
    VKR_EXEC_ERROR("Graph readback requires a valid host-visible buffer range");
  }
  readbacks_.push_back(slice);
  return *this;
}

void Graph::compile() {
  if (state_ == State::Created) {
    VKR_EXEC_ERROR("Destroy the graph before recompiling it");
  }
  if (state_ == State::Compiled) {
    return;
  }

  const size_t passCount = passes_.size();
  std::unordered_map<std::string, size_t> indices{};
  indices.reserve(passCount);

  for (size_t index = 0; index < passCount; ++index) {
    const auto &name = passes_[index]->name();
    if (name.empty()) {
      VKR_EXEC_ERROR("Graph pass at index {} has an empty name", index);
    }
    if (!indices.emplace(name, index).second) {
      VKR_EXEC_ERROR("Graph pass '{}' is duplicated", name);
    }
  }

  for (const auto &pass : passes_) {
    const auto flags = pass->requiredQueueFlags();
    if ((executor_.queueFlags() & flags) != flags) {
      VKR_EXEC_ERROR(
          "Pass '{}' requires queue flags {:#x}, queue provides {:#x}",
          pass->name(), flags, executor_.queueFlags());
    }
    pass->validateResources();
  }

  std::vector<std::vector<size_t>> dependencies(passCount);
  auto addDependency = [&dependencies](size_t producer,
                                       size_t consumer) -> void {
    if (producer == consumer) {
      return;
    }
    auto &consumers = dependencies[producer];
    if (std::find(consumers.begin(), consumers.end(), consumer) ==
        consumers.end()) {
      consumers.push_back(consumer);
    }
  };

  for (const auto &[producerName, consumers] : manual_dependencies_) {
    const auto producer = indices.find(producerName);
    if (producer == indices.end()) {
      VKR_EXEC_ERROR("Graph dependency references unknown producer '{}'",
                     producerName);
    }

    for (const auto &consumerName : consumers) {
      const auto consumer = indices.find(consumerName);
      if (consumer == indices.end()) {
        VKR_EXEC_ERROR("Graph dependency references unknown consumer '{}'",
                       consumerName);
      }
      addDependency(producer->second, consumer->second);
    }
  }

  for (size_t consumer = 0; consumer < passCount; ++consumer) {
    for (const auto &dependency : passes_[consumer]->dependencies()) {
      const auto &source = dependency.get();
      const auto producer = indices.find(source.name());
      if (producer == indices.end() ||
          std::addressof(*passes_[producer->second]) !=
              std::addressof(source)) {
        VKR_EXEC_ERROR("Pass '{}' input '{}' does not belong to the graph",
                       passes_[consumer]->name(), source.name());
      }
      if (producer->second == consumer) {
        VKR_EXEC_ERROR("Graph pass '{}' cannot depend on itself",
                       source.name());
      }
      addDependency(producer->second, consumer);
    }
  }

  std::vector<size_t> indegree(passCount, 0);
  for (const auto &consumers : dependencies) {
    for (const size_t consumer : consumers) {
      indegree[consumer]++;
    }
  }

  std::priority_queue<size_t, std::vector<size_t>, std::greater<>> ready;
  for (size_t index = 0; index < passCount; ++index) {
    if (indegree[index] == 0) {
      ready.push(index);
    }
  }

  std::vector<size_t> ordered{};
  ordered.reserve(passCount);
  while (!ready.empty()) {
    const size_t index = ready.top();
    ready.pop();
    ordered.push_back(index);
    for (const size_t consumer : dependencies[index]) {
      if (--indegree[consumer] == 0) {
        ready.push(consumer);
      }
    }
  }

  if (ordered.size() != passCount) {
    VKR_EXEC_ERROR("Graph contains a dependency cycle");
  }

  const auto mergeBarrier = [](VkMemoryBarrier2 &barrier,
                               const VkMemoryBarrier2 &dependency) -> void {
    barrier.srcStageMask |= dependency.srcStageMask;
    barrier.srcAccessMask |= dependency.srcAccessMask;
    barrier.dstStageMask |= dependency.dstStageMask;
    barrier.dstAccessMask |= dependency.dstAccessMask;
  };

  std::vector<VkMemoryBarrier2> barriers(passCount + 1);
  for (size_t current = 0; current < ordered.size(); ++current) {
    const auto consumer = ordered[current];
    for (size_t previous = 0; previous < ordered.size(); ++previous) {
      const auto producer = ordered[previous];
      const auto dependency =
          passes_[consumer]->memoryDependency(*passes_[producer]);
      if (dependency.srcStageMask == 0) {
        continue;
      }
      mergeBarrier(barriers[consumer], dependency);
      if (previous < current) {
        addDependency(producer, consumer);
      }
    }
  }

  for (const auto &slice : readbacks_) {
    if (!slice.valid() || !slice.hostVisible()) {
      VKR_EXEC_ERROR(
          "Graph readback requires a valid host-visible buffer range");
    }
    VkMemoryBarrier2 readback{};
    for (const auto &pass : passes_) {
      mergeBarrier(readback, pass->memoryDependency(slice));
    }
    if (readback.srcStageMask == 0) {
      VKR_EXEC_ERROR("Graph readback needs a matching buffer write");
    }
    mergeBarrier(barriers.back(), readback);
  }

  barriers_ = std::move(barriers);
  VKR_EXEC_INFO("Graph compiled: passes={}", passCount);
  ordered_passes_ = std::move(ordered);
  dependent_passes_ = std::move(dependencies);
  for (const auto &pass : passes_) {
    pass->configuration_locked_ = true;
  }
  state_ = State::Compiled;
}

void Graph::create() {
  if (state_ == State::Created) {
    VKR_EXEC_ERROR("Graph is already created");
  }
  if (state_ == State::Building) {
    compile();
  }

  size_t attempted = 0;
  try {
    for (const size_t index : ordered_passes_) {
      attempted++;
      passes_[index]->create();
    }
  } catch (...) {
    while (attempted > 0) {
      passes_[ordered_passes_[--attempted]]->destroy();
    }
    throw;
  }

  state_ = State::Created;
}

void Graph::destroy() noexcept {
  if (state_ == State::Created) {
    for (auto it = ordered_passes_.rbegin(); it != ordered_passes_.rend();
         ++it) {
      passes_[*it]->destroy();
    }
  }

  for (const auto &pass : passes_) {
    pass->configuration_locked_ = false;
  }
  ordered_passes_.clear();
  dependent_passes_.clear();
  barriers_.clear();
  state_ = State::Building;
}

void Graph::record() {
  if (state_ != State::Created) {
    VKR_EXEC_ERROR("Graph executed before create");
  }
  executor_.ensureRecording("Graph::record");

  const auto recordBarrier = [this](const VkMemoryBarrier2 &barrier) -> void {
    if (barrier.srcStageMask != 0) {
      executor_.barrier(static_cast<VkPipelineStageFlags>(barrier.srcStageMask),
                        static_cast<VkAccessFlags>(barrier.srcAccessMask),
                        static_cast<VkPipelineStageFlags>(barrier.dstStageMask),
                        static_cast<VkAccessFlags>(barrier.dstAccessMask));
    }
  };
  const auto profiler = executor_.profiler_;
  for (const size_t index : ordered_passes_) {
    recordBarrier(barriers_[index]);
    auto &pass = *passes_[index];
    if (profiler) {
      profiler->get().beginScope(executor_.commandBuffer(), pass.name());
    }
    pass.record();
    if (profiler) {
      profiler->get().endScope(executor_.commandBuffer());
    }
  }
  recordBarrier(barriers_.back());
}

auto Graph::passes() -> std::vector<std::reference_wrapper<Pass>> {
  std::vector<std::reference_wrapper<Pass>> result{};
  result.reserve(passes_.size());

  for (const auto &pass : passes_) {
    result.emplace_back(*pass);
  }

  return result;
}

auto Graph::passes() const -> std::vector<std::reference_wrapper<const Pass>> {
  std::vector<std::reference_wrapper<const Pass>> result{};
  result.reserve(passes_.size());

  for (const auto &pass : passes_) {
    result.emplace_back(*pass);
  }

  return result;
}

auto Graph::executionOrder() const
    -> std::vector<std::reference_wrapper<const Pass>> {
  if (state_ == State::Building) {
    VKR_EXEC_ERROR("Compile the graph before inspecting its execution order");
  }

  std::vector<std::reference_wrapper<const Pass>> result{};
  result.reserve(ordered_passes_.size());
  for (const size_t index : ordered_passes_) {
    result.emplace_back(*passes_[index]);
  }
  return result;
}

auto Graph::dependencies(const Pass &pass) const
    -> std::vector<std::reference_wrapper<const Pass>> {
  if (state_ == State::Building) {
    VKR_EXEC_ERROR("Compile the graph before inspecting its dependencies");
  }

  const auto consumer = std::find_if(
      passes_.begin(), passes_.end(), [&pass](const auto &entry) -> bool {
        return std::addressof(*entry) == std::addressof(pass);
      });
  if (consumer == passes_.end()) {
    VKR_EXEC_ERROR("Pass '{}' does not belong to the graph", pass.name());
  }
  const size_t consumerIndex = static_cast<size_t>(consumer - passes_.begin());

  std::vector<std::reference_wrapper<const Pass>> result{};
  for (const size_t producer : ordered_passes_) {
    const auto &consumers = dependent_passes_[producer];
    if (std::find(consumers.begin(), consumers.end(), consumerIndex) !=
        consumers.end()) {
      result.emplace_back(*passes_[producer]);
    }
  }
  return result;
}

} // namespace vkr::exec
