#pragma once

#include "vkr/exec/pass.hh"
#include "vkr/pipeline/descriptors/pool.hh"
#include <memory>

namespace vkr::res {
class UniformBuffer;
} // namespace vkr::res

namespace vkr::pipe {
class OffscreenTarget;
} // namespace vkr::pipe

namespace vkr::exec {

class Executor;
struct SampledAttachment;

class PipelinePass : public Pass {
public:
  ~PipelinePass() override;
  auto sample(const Pass &source, uint32_t set, uint32_t binding,
              VkImageAspectFlagBits aspect = VK_IMAGE_ASPECT_COLOR_BIT,
              VkShaderStageFlags stages = 0) -> PipelinePass &;

  auto uniform(uint32_t setIndex, uint32_t binding, const res::Buffer &buffer)
      -> PipelinePass &;
  auto uniform(uint32_t setIndex, uint32_t binding,
               const res::BufferSlice &slice) -> PipelinePass &;
  auto uniform(uint32_t setIndex, uint32_t binding,
               const std::vector<res::UniformBuffer> &buffers)
      -> PipelinePass &;

  auto texture(uint32_t setIndex, uint32_t binding, const res::Texture &texture,
               const res::Sampler &sampler) -> PipelinePass &;
  auto storageImage(uint32_t setIndex, uint32_t binding,
                    const res::Texture &texture) -> PipelinePass &;

  auto texture(uint32_t setIndex, uint32_t binding,
               const res::Texture2D &texture) -> PipelinePass &;
  auto texture(uint32_t setIndex, uint32_t binding, const res::Cubemap &cubemap)
      -> PipelinePass &;
  auto texture(uint32_t setIndex, uint32_t binding,
               const pipe::Attachment &attachment) -> PipelinePass &;

  auto storage(uint32_t setIndex, uint32_t binding, const res::Buffer &buffer)
      -> PipelinePass &;
  auto storage(uint32_t setIndex, uint32_t binding,
               const res::BufferSlice &slice) -> PipelinePass &;

protected:
  [[nodiscard]] auto dependencies() const
      -> std::vector<std::reference_wrapper<const Pass>> override;

  PipelinePass(Executor &executor, const core::Device &device,
               VkShaderStageFlagBits defaultSampleStage);

  void configureDescriptors(size_t setCount);
  void createDescriptors(std::vector<pipe::DescriptorSetLayoutDesc> layouts,
                         std::vector<VkDescriptorSetLayout> &pipelineLayouts);
  void destroyDescriptors() noexcept;
  [[nodiscard]] auto descriptorSets() -> std::vector<pipe::DescriptorSet> &;
  [[nodiscard]] virtual auto historyTarget(uint32_t frameIndex) const
      -> const pipe::OffscreenTarget &;

  Executor &executor_;
  const core::Device &device_;

private:
  template <typename Bind>
  auto bindResource(uint32_t setIndex, uint32_t binding, Bind bind)
      -> PipelinePass &;
  void resizeSets(size_t count);

  VkShaderStageFlagBits default_sample_stage_;
  pipe::DescriptorPool descriptor_pool_;
  std::vector<std::unique_ptr<pipe::DescriptorSetLayout>> descriptor_layouts_{};
  std::vector<std::vector<pipe::DescriptorSet>> descriptor_sets_{};
  std::vector<SampledAttachment> inputs_;
  bool descriptors_created_{false};
};

} // namespace vkr::exec
