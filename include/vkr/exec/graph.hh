#pragma once

#include "vkr/exec/pass.hh"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

namespace vkr::exec {

class ComputePass;
class Executor;
class FeedbackFullscreenPass;
class FullscreenPass;
class OverlayPass;
class RasterPass;
struct ComputePassDesc;
struct FeedbackFullscreenPassDesc;
struct FullscreenPassDesc;
struct OverlayPassDesc;
struct RasterPassDesc;

class Graph {
public:
  explicit Graph(Executor &executor);
  ~Graph();

  Graph(const Graph &) = delete;
  auto operator=(const Graph &) -> Graph & = delete;

  template <typename PassT, typename... Args>
  auto addPass(Args &&...args) -> PassT & {
    static_assert(std::is_base_of_v<Pass, PassT>,
                  "PassT must derive from Pass");

    ensureBuilding();
    auto pass = std::make_unique<PassT>(std::forward<Args>(args)...);
    auto &ref = *pass;
    addPass(std::move(pass));
    return ref;
  }

  void addPass(std::unique_ptr<Pass> pass);
  void addDependency(std::string producer, std::string consumer);

  auto compute(std::string name, const ComputePassDesc &desc) -> ComputePass &;
  auto raster(std::string name, const RasterPassDesc &desc) -> RasterPass &;
  auto overlay(std::string name, Pass &source, const OverlayPassDesc &desc)
      -> OverlayPass &;
  auto fullscreen(std::string name, const FullscreenPassDesc &desc)
      -> FullscreenPass &;
  auto feedback(std::string name, const FeedbackFullscreenPassDesc &desc)
      -> FeedbackFullscreenPass &;
  void readback(const res::Buffer &buffer);
  void readback(const res::BufferSlice &slice);

  void compile();
  void create();
  void destroy() noexcept;
  void record();

  [[nodiscard]] auto passes() -> std::vector<std::reference_wrapper<Pass>>;
  [[nodiscard]] auto passes() const
      -> std::vector<std::reference_wrapper<const Pass>>;

  [[nodiscard]] auto executionOrder() const
      -> std::vector<std::reference_wrapper<const Pass>>;
  [[nodiscard]] auto dependencies(const Pass &pass) const
      -> std::vector<std::reference_wrapper<const Pass>>;

  template <typename PassT>
  [[nodiscard]] auto getPass(std::string_view name)
      -> std::optional<std::reference_wrapper<PassT>> {
    for (const auto &pass : passes_) {
      if (pass->name() == name) {
        try {
          return dynamic_cast<PassT &>(*pass);
        } catch (const std::bad_cast &) {
          return std::nullopt;
        }
      }
    }
    return std::nullopt;
  }

  template <typename PassT>
  [[nodiscard]] auto getPass(std::string_view name) const
      -> std::optional<std::reference_wrapper<const PassT>> {
    for (const auto &pass : passes_) {
      if (pass->name() == name) {
        try {
          return dynamic_cast<const PassT &>(*pass);
        } catch (const std::bad_cast &) {
          return std::nullopt;
        }
      }
    }
    return std::nullopt;
  }

private:
  void ensureBuilding() const;

  enum class State {
    Building,
    Compiled,
    Created,
  };

  Executor &executor_;
  std::vector<res::BufferSlice> readbacks_{};
  // The last barrier publishes readback data after the final pass.
  std::vector<VkMemoryBarrier2> barriers_{};
  std::vector<std::unique_ptr<Pass>> passes_{};
  std::unordered_map<std::string, std::vector<std::string>>
      manual_dependencies_{};
  std::vector<size_t> ordered_passes_{};
  std::vector<std::vector<size_t>> dependent_passes_{};

  // states
  State state_{State::Building};

  template <typename PassT, typename Desc, typename... Args>
  auto addConfiguredPass(std::string name, const Desc &desc, Args &&...args)
      -> PassT &;
};

} // namespace vkr::exec
