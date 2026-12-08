#pragma once

#include "vulkgraph/core/command/pool.hh"
#include "vulkgraph/core/device.hh"
#include "vulkgraph/core/instance.hh"
#include "vulkgraph/exec/executor.hh"
#include "vulkgraph/exec/graph.hh"
#include "vulkgraph/exec/profiler.hh"
#include "vulkgraph/logger.hh"
#include "vulkgraph/util/asset.hh"
#include "vulkgraph/util/timer.hh"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string_view>

namespace vulkgraph::exec {

struct ComputeAppDesc {
  util::AssetDesc asset{};
  core::InstanceDesc instance{};
  core::DeviceDesc device{};
  core::CommandPoolDesc commandPool{core::CommandQueueRole::Compute};
  ProfilerDesc profiler{};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return asset.isValid() && instance.isValid() && device.isValid() &&
           commandPool.isValid() && profiler.isValid();
  }
};

class ComputeApplication {
public:
  ComputeApplication() = default;
  virtual ~ComputeApplication() = default;

  ComputeApplication(const ComputeApplication &) = delete;
  auto operator=(const ComputeApplication &) -> ComputeApplication & = delete;

  void run();
  void benchmark(uint32_t warmupRuns, uint32_t measuredRuns);

protected:
  ComputeAppDesc ctx{};

  [[nodiscard]] auto assetSystem() -> util::AssetSystem & {
    if (!asset_system_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::assetSystem() requested before initialization");
    }
    return *asset_system_;
  }

  [[nodiscard]] auto assetSystem() const -> const util::AssetSystem & {
    if (!asset_system_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::assetSystem() requested before initialization");
    }
    return *asset_system_;
  }

  [[nodiscard]] auto timer() -> util::Timer & {
    if (!timer_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::timer() requested before initialization");
    }
    return *timer_;
  }

  [[nodiscard]] auto timer() const -> const util::Timer & {
    if (!timer_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::timer() requested before initialization");
    }
    return *timer_;
  }

  [[nodiscard]] auto instance() -> core::Instance & {
    if (!instance_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::instance() requested before initialization");
    }
    return *instance_;
  }

  [[nodiscard]] auto instance() const -> const core::Instance & {
    if (!instance_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::instance() requested before initialization");
    }
    return *instance_;
  }

  [[nodiscard]] auto device() -> core::Device & {
    if (!device_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::device() requested before initialization");
    }
    return *device_;
  }

  [[nodiscard]] auto device() const -> const core::Device & {
    if (!device_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::device() requested before initialization");
    }
    return *device_;
  }

  [[nodiscard]] auto commandPool() -> core::CommandPool & {
    if (!command_pool_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::commandPool() requested before initialization");
    }
    return *command_pool_;
  }

  [[nodiscard]] auto commandPool() const -> const core::CommandPool & {
    if (!command_pool_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::commandPool() requested before initialization");
    }
    return *command_pool_;
  }

  [[nodiscard]] auto executor() -> Executor & {
    if (!executor_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::executor() requested before initialization");
    }
    return *executor_;
  }

  [[nodiscard]] auto executor() const -> const Executor & {
    if (!executor_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::executor() requested before initialization");
    }
    return *executor_;
  }

  [[nodiscard]] auto graph() -> Graph & {
    if (!graph_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::graph() requested before initialization");
    }
    return *graph_;
  }

  [[nodiscard]] auto graph() const -> const Graph & {
    if (!graph_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::graph() requested before initialization");
    }
    return *graph_;
  }

  [[nodiscard]] auto profiler() -> Profiler & {
    if (!profiler_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::profiler() requested before initialization");
    }
    return *profiler_;
  }

  [[nodiscard]] auto profiler() const -> const Profiler & {
    if (!profiler_) {
      VULKGRAPH_EXEC_ERROR(
          "ComputeApplication::profiler() requested before initialization");
    }
    return *profiler_;
  }

  [[nodiscard]] auto resolve(std::string_view path) const
      -> std::filesystem::path {
    return assetSystem().resolve(path);
  }

  virtual void configure() {}
  virtual void createResources() {}
  virtual void buildGraph() = 0;
  virtual void afterExecute(const ProfileReport &) {}

private:
  // components
  std::unique_ptr<util::AssetSystem> asset_system_{};
  std::unique_ptr<util::Timer> timer_{};
  std::unique_ptr<core::Instance> instance_{};
  std::unique_ptr<core::Device> device_{};
  std::unique_ptr<core::CommandPool> command_pool_{};
  std::unique_ptr<Executor> executor_{};
  std::unique_ptr<Graph> graph_{};
  std::unique_ptr<Profiler> profiler_{};

  // helpers
  void initVulkan();
  [[nodiscard]] auto execute(bool capture) -> ProfileReport;
};

} // namespace vulkgraph::exec
