#include <array>
#include <cstddef>
#include <cstdint>
#include <glm/gtc/matrix_transform.hpp>
#include <utility>
#include <vector>
#include <vkr.hh>
#include <vkr/pipeline/targets/swapchain.hh>

using namespace vkr::util;
using namespace vkr::core;
using namespace vkr::exec;
using namespace vkr::res;
using namespace vkr::pipe;
using namespace vkr::scene;

struct UniformObject {
  alignas(16) glm::mat4 model;
  alignas(16) glm::mat4 view;
  alignas(16) glm::mat4 proj;
};

struct CubeVertex {
  glm::vec3 pos{};
  std::array<uint8_t, 4> color{};
};

constexpr uint32_t MAX_FRAMES_IN_FLIGHT = 2;

auto main(int, char **) -> int {
  vkr::Logger::init();

  // window
  WindowDesc windowDesc{};
  windowDesc.title = "rotate_cube";
  windowDesc.width = 600;
  windowDesc.height = 480;
  windowDesc.resizable = false;

  Window window;
  window.update(windowDesc);

  // instance
  InstanceDesc instDesc{};
  instDesc.name = "rotate_cube";
  instDesc.version = VK_MAKE_VERSION(1, 0, 0);
  instDesc.surfaceIntegration = defaultSurfaceIntegration;

  Instance instance;
  instance.update(instDesc);

  // surface
  Surface surface{instance, window};

  // device
  DeviceDesc deviceDesc{};

  Device device{instance, surface};
  device.update(deviceDesc);

  // swapchain
  SwapchainDesc swapchainDesc{};

  Swapchain swapchain{window, surface, device};
  swapchain.update(swapchainDesc);

  // command pool
  CommandPoolDesc commandPoolDesc{};
  commandPoolDesc.queueRole = CommandQueueRole::Graphics;

  CommandPool commandPool{device};
  commandPool.update(commandPoolDesc);

  // command buffers
  auto commands = commandPool.allocate(MAX_FRAMES_IN_FLIGHT);

  // cube geometry
  VertexBuffer<CubeVertex> vertices{device, commandPool};
  vertices.update({
      CubeVertex{{-0.5f, -0.5f, -0.5f}, {255, 51, 51, 255}},
      CubeVertex{{0.5f, -0.5f, -0.5f}, {51, 255, 51, 255}},
      CubeVertex{{0.5f, 0.5f, -0.5f}, {51, 51, 255, 255}},
      CubeVertex{{-0.5f, 0.5f, -0.5f}, {255, 255, 51, 255}},
      CubeVertex{{-0.5f, -0.5f, 0.5f}, {255, 51, 255, 255}},
      CubeVertex{{0.5f, -0.5f, 0.5f}, {51, 255, 255, 255}},
      CubeVertex{{0.5f, 0.5f, 0.5f}, {255, 255, 255, 255}},
      CubeVertex{{-0.5f, 0.5f, 0.5f}, {128, 77, 255, 255}},
  });

  IndexBuffer indices{device, commandPool};
  indices.update({
      0, 2, 1, 0, 3, 2, // back
      4, 5, 6, 4, 6, 7, // front
      0, 4, 7, 0, 7, 3, // left
      1, 2, 6, 1, 6, 5, // right
      0, 1, 5, 0, 5, 4, // bottom
      3, 7, 6, 3, 6, 2, // top
  });

  // swapchain attachments / render pass / framebuffers
  SwapchainTarget target{device, swapchain};
  target.update(SwapchainTargetDesc::colorDepth(
      swapchain.width(), swapchain.height(), VK_FORMAT_D32_SFLOAT));

  RenderPass renderPass{device};
  renderPass.update(
      RenderPassDesc::makeSwapchain(swapchain.format(), VK_FORMAT_D32_SFLOAT));

  Framebuffers framebuffers{device, renderPass};
  FramebuffersDesc framebufferDesc{};
  framebufferDesc.extent(swapchain.width(), swapchain.height())
      .attachmentViews(target.attachmentViews());
  framebuffers.update(framebufferDesc);

  std::vector<UniformBuffer> uniforms;
  uniforms.reserve(commands.size());
  for (size_t frame = 0; frame < commands.size(); ++frame) {
    uniforms.emplace_back(device, sizeof(UniformObject));
  }

  // descriptors
  DescriptorSetLayoutDesc layoutDesc{};
  layoutDesc.uniform(0, VK_SHADER_STAGE_VERTEX_BIT);
  DescriptorSetLayout layout{device};
  layout.update(layoutDesc);

  DescriptorPool pool{device};
  pool.update(DescriptorPoolDesc::sets(layoutDesc, commands.size()));

  auto descriptorSets = pool.allocate(layout, commands.size());
  for (uint32_t frame = 0; frame < commands.size(); ++frame) {
    descriptorSets[frame].uniform(0, uniforms[frame]).update();
  }

  // graphics pipeline
  const auto shaders = executableDir() / "assets" / "shaders";
  VertexInputDesc vertexInput{};
  vertexInput.binding<CubeVertex>(0)
      .attribute(0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(CubeVertex, pos))
      .attribute(1, VK_FORMAT_R8G8B8A8_UNORM, offsetof(CubeVertex, color));
  auto pipelineDesc =
      GraphicsPipelineDesc::mesh("cube", std::move(vertexInput));
  pipelineDesc.descriptorSetLayout(0, layout.layout())
      .vertexShader(ShaderModuleDesc::vertexGlslFile(shaders / "cube.vert"))
      .fragmentShader(ShaderModuleDesc::fragmentGlslFile(shaders / "cube.frag"))
      .noCull();

  GraphicsPipeline pipeline{device, renderPass};
  pipeline.update(pipelineDesc);

  // render executor
  std::vector<VkClearValue> clearValues(2);
  clearValues[0].color = {{0.025f, 0.025f, 0.04f, 1.0f}};
  clearValues[1].depthStencil = {1.0f, 0};

  RenderExecutor executor{device, swapchain, commandPool, commands};

  // input tracer / timer / camera
  InputTracer inputTracer{window.nativeWindow()};
  inputTracer.installCallbacks();

  Timer timer{};

  CameraDesc cameraDesc{};
  cameraDesc.movementSpeed = 5.0f;
  cameraDesc.mouseSensitivity = 0.5f;
  cameraDesc.aspectRatio =
      static_cast<float>(swapchain.width()) / swapchain.height();

  Camera camera{timer, inputTracer};
  camera.update(cameraDesc);

  // main loop
  while (!window.shouldClose()) {
    timer.beginFrame();
    inputTracer.beginFrame();
    window.pollEvents();
    inputTracer.update();
    if (window.shouldClose() || inputTracer.wasKeyPressed(key::escape)) {
      break;
    }
    timer.update();
    camera.track();

    if (!executor.beginFrame()) {
      break;
    }
    const auto frame = executor.frameIndex();

    UniformObject ubo{};
    ubo.model = glm::translate(glm::mat4{1.0f}, {0.0f, 0.0f, -4.0f});
    ubo.model = glm::rotate(ubo.model, timer.elapsedTime(),
                            glm::vec3{0.0f, 1.0f, 0.0f});
    ubo.view = camera.view();
    ubo.proj = camera.proj();
    uniforms[frame].update(ubo);

    executor.beginPass(renderPass, framebuffers, clearValues,
                       executor.imageIndex());
    executor.setViewportAndScissor(swapchain.extent2D());
    executor.bindPipeline(pipeline, descriptorSets[frame], 0);
    executor.bindVertexBuffer(0, vertices);
    executor.drawIndexed(indices);
    executor.endPass();

    executor.submitFrame();
    executor.presentFrame();
    executor.endFrame();

    timer.endFrame();
    if (executor.swapchainOutOfDate()) {
      break;
    }
  }

  device.waitIdle();
  return 0;
}
