#pragma once

#include "vkr/resource/buffer.hh"
#include <functional>
#include <optional>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>

namespace vkr::res {
class Texture;
} // namespace vkr::res

namespace vkr::exec {

class Pass {
public:
  Pass() = default;
  virtual ~Pass() = default;

  Pass(const Pass &) = delete;
  auto operator=(const Pass &) -> Pass & = delete;

  [[nodiscard]] auto name() const noexcept -> const std::string & {
    return name_;
  }

  auto name(std::string name) -> Pass &;
  auto read(const res::Buffer &buffer, VkPipelineStageFlags stages,
            VkAccessFlags access) -> Pass &;
  auto read(const res::BufferSlice &slice, VkPipelineStageFlags stages,
            VkAccessFlags access) -> Pass &;
  auto read(const res::Texture &texture, VkPipelineStageFlags stages,
            VkAccessFlags access) -> Pass &;
  auto write(const res::Buffer &buffer, VkPipelineStageFlags stages,
             VkAccessFlags access) -> Pass &;
  auto write(const res::BufferSlice &slice, VkPipelineStageFlags stages,
             VkAccessFlags access) -> Pass &;
  auto write(const res::Texture &texture, VkPipelineStageFlags stages,
             VkAccessFlags access) -> Pass &;

  [[nodiscard]] auto resourceReadCount() const noexcept -> size_t;
  [[nodiscard]] auto resourceWriteCount() const noexcept -> size_t;

  template <typename CapabilityT>
  [[nodiscard]] auto capability() noexcept
      -> std::optional<std::reference_wrapper<CapabilityT>> {
    static_assert(std::is_polymorphic_v<CapabilityT>,
                  "CapabilityT must be a polymorphic interface");

    try {
      return std::ref(dynamic_cast<CapabilityT &>(*this));
    } catch (const std::bad_cast &) {
      return std::nullopt;
    }
  }

  template <typename CapabilityT>
  [[nodiscard]] auto capability() const noexcept
      -> std::optional<std::reference_wrapper<const CapabilityT>> {
    static_assert(std::is_polymorphic_v<CapabilityT>,
                  "CapabilityT must be a polymorphic interface");

    try {
      return std::cref(dynamic_cast<const CapabilityT &>(*this));
    } catch (const std::bad_cast &) {
      return std::nullopt;
    }
  }

protected:
  virtual void create() = 0;
  virtual void destroy() noexcept = 0;
  virtual void record() = 0;
  [[nodiscard]] virtual auto requiredQueueFlags() const noexcept
      -> VkQueueFlags {
    return 0;
  }

  [[nodiscard]] virtual auto dependencies() const
      -> std::vector<std::reference_wrapper<const Pass>>;

  void ensureConfigurable() const;

private:
  friend class Graph;

  auto addAccess(const res::BufferSlice &slice, VkMemoryBarrier2 scope)
      -> Pass &;
  auto addAccess(const res::Texture &texture, VkMemoryBarrier2 scope) -> Pass &;
  [[nodiscard]] auto
  bufferDependency(const res::BufferSlice &slice,
                   const VkMemoryBarrier2 &scope) const noexcept
      -> VkMemoryBarrier2;
  static void mergeDependency(VkMemoryBarrier2 &barrier,
                              const VkMemoryBarrier2 &source,
                              const VkMemoryBarrier2 &destination) noexcept;
  void validateResources() const;
  [[nodiscard]] auto memoryDependency(const Pass &source) const noexcept
      -> VkMemoryBarrier2;
  [[nodiscard]] auto
  memoryDependency(const res::BufferSlice &readback) const noexcept
      -> VkMemoryBarrier2;

  std::string name_{};
  // The source scope holds writes and the destination scope holds reads.
  std::vector<std::pair<res::BufferSlice, VkMemoryBarrier2>> buffers_{};
  std::vector<
      std::pair<std::reference_wrapper<const res::Texture>, VkMemoryBarrier2>>
      textures_{};

  // states
  bool configuration_locked_{false};
};

} // namespace vkr::exec
