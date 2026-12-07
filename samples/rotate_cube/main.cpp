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
  vkr::Logger::init(spdlog::level::trace);

  // window
  Window window;
  window.update({.title = "rotate_cube",
                 .width = 600,
                 .height = 480,
                 .resizable = false});

  // instance
  InstanceDesc instDesc{};
  instDesc.name = "rotate_cube";
  instDesc.version = VK_MAKE_VERSION(1, 0, 0);
  instDesc.presentation = true;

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
  swapchainDesc.extent = {window.width(), window.height()};

  Swapchain swapchain{surface, device};
  swapchain.update(swapchainDesc);

  // command pool
  CommandPoolDesc commandPoolDesc{};
  commandPoolDesc.queueRole = CommandQueueRole::Graphics;

  CommandPool commandPool{device};
  commandPool.update(commandPoolDesc);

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

  // swapchain attachments
  constexpr auto depthFormat = VK_FORMAT_D32_SFLOAT;
  SwapchainTarget target{device, swapchain};
  target.update(SwapchainTargetDesc::colorDepth(depthFormat));

  std::vector<UniformBuffer> uniforms;
  uniforms.reserve(MAX_FRAMES_IN_FLIGHT);
  for (uint32_t frame = 0; frame < MAX_FRAMES_IN_FLIGHT; ++frame) {
    uniforms.emplace_back(device, sizeof(UniformObject));
  }

  // descriptors
  constexpr uint32_t uniformSet = 0;
  constexpr uint32_t uniformBinding = 0;
  DescriptorSetLayoutDesc layoutDesc{};
  layoutDesc.uniform(uniformBinding, VK_SHADER_STAGE_VERTEX_BIT);
  DescriptorSetLayout layout{device};
  layout.update(layoutDesc);

  DescriptorPool pool{device};
  pool.update(DescriptorPoolDesc::sets(layoutDesc, MAX_FRAMES_IN_FLIGHT));

  auto descriptorSets = pool.allocate(layout, MAX_FRAMES_IN_FLIGHT);
  for (uint32_t frame = 0; frame < MAX_FRAMES_IN_FLIGHT; ++frame) {
    descriptorSets[frame].uniform(uniformBinding, uniforms[frame]).update();
  }

  // graphics pipeline
  const auto shaders = executableDir() / "assets" / "shaders";
  constexpr uint32_t vertexBinding = 0;
  VertexInputDesc vertexInput{};
  vertexInput.binding<CubeVertex>(vertexBinding)
      .attribute(0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(CubeVertex, pos),
                 vertexBinding)
      .attribute(1, VK_FORMAT_R8G8B8A8_UNORM, offsetof(CubeVertex, color),
                 vertexBinding);
  auto pipelineDesc =
      GraphicsPipelineDesc::mesh("cube", std::move(vertexInput));
  pipelineDesc.descriptorSetLayout(uniformSet, layout.layout())
      .vertexShader(ShaderModuleDesc::vertexGlslFile(shaders / "cube.vert"))
      .fragmentShader(ShaderModuleDesc::fragmentGlslFile(shaders / "cube.frag"))
      .noCull();

  pipelineDesc.rendering(target.format(), target.depthStencil().desc().format);
  GraphicsPipeline pipeline{device};
  pipeline.update(pipelineDesc);

  // render executor
  Executor executor{device, commandPool, MAX_FRAMES_IN_FLIGHT};
  Presentation presentation{executor, swapchain};

  // input tracer / timer / camera
  InputTracer inputTracer{&window.nativeWindow()};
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

    const auto acquired = presentation.acquire();
    if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR) {
      break;
    }
    const auto frameSlot = executor.frameSlot();
    const auto swapchainImage = presentation.imageIndex();

    UniformObject ubo{};
    ubo.model = glm::translate(glm::mat4{1.0f}, {0.0f, 0.0f, -4.0f});
    ubo.model = glm::rotate(ubo.model, timer.elapsedTime(),
                            glm::vec3{0.0f, 1.0f, 0.0f});
    ubo.view = camera.view();
    ubo.proj = camera.proj();
    uniforms[frameSlot].update(ubo);

    executor.beginRendering(target, swapchainImage);
    executor.bindPipeline(pipeline);
    executor.bindDescriptorSet(pipeline, uniformSet, descriptorSets[frameSlot]);
    executor.bindVertexBuffer(vertexBinding, vertices);
    executor.drawIndexed(indices);
    executor.endRendering();

    const auto presented = presentation.present();

    timer.endFrame();
    if (presented != VK_SUCCESS) {
      break;
    }
  }

  device.waitIdle();
  return 0;
}
