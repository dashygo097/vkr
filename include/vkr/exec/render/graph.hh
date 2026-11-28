#pragma once

#include "vkr/exec/graph.hh"
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace vkr::core {
class CommandPool;
class Device;
} // namespace vkr::core

namespace vkr::exec {

struct FeedbackFullscreenPassDesc;
struct FullscreenPassDesc;
struct OverlayPassDesc;
struct RasterPassDesc;
class FeedbackFullscreenPass;
class FullscreenPass;
class OverlayPass;
class PresentCapability;
class RasterPass;
class RenderExecutor;

class RenderGraph final : public Graph {
public:
  RenderGraph(RenderExecutor &executor, const core::Device &device,
              const core::CommandPool &commandPool);
  ~RenderGraph() override = default;

  void compile() override;
  void destroy() noexcept override;

  auto raster(std::string name, RasterPassDesc desc) -> RasterPass &;
  auto overlay(std::string name, Pass &source, OverlayPassDesc desc)
      -> OverlayPass &;
  auto fullscreen(std::string name, FullscreenPassDesc desc)
      -> FullscreenPass &;
  auto feedback(std::string name, FeedbackFullscreenPassDesc desc)
      -> FeedbackFullscreenPass &;

  void present(Pass &source);
  void present();
  [[nodiscard]] auto presentationSource() const -> const Pass &;

private:
  // dependencies
  RenderExecutor &executor_;
  const core::Device &device_;
  const core::CommandPool &command_pool_;

  // state
  std::optional<std::reference_wrapper<Pass>> presentation_source_{};
  std::optional<std::reference_wrapper<PresentCapability>> presenter_{};

  void validateSource(const Pass &source) const;
  void validate() const override;
};

} // namespace vkr::exec
