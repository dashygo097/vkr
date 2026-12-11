#include "vulkgraph/exec/apps/render.hh"
#include "vulkgraph/exec/capability.hh"
#include "vulkgraph/exec/passes/present.hh"
#include "vulkgraph/exec/passes/ui.hh"
#include "vulkgraph/logger.hh"

namespace vulkgraph::exec {

RenderApplication::~RenderApplication() {
  if (ui_) {
    ui_->unbindGraph();
  }
}

void RenderApplication::run() {
  initVulkan();

  try {
    mainLoop();
    static_cast<void>(snapshot().save(snapshotPath()));
  } catch (...) {
    device_->waitIdle();
    static_cast<void>(snapshot().save(snapshotPath()));
    throw;
  }
}

void RenderApplication::initVulkan() {
  configure();
  ctx.instance.presentation = true;
  ctx.commandPool.queueRole = core::CommandQueueRole::Graphics;

  if (!ctx.isValid()) {
    VULKGRAPH_EXEC_ERROR("invalid app config");
  }

  // asset
  asset_system_ = std::make_unique<util::AssetSystem>();
  asset_system_->update(ctx.asset);

  // window
  window_.update(ctx.window);
  window_.waitUntilDrawable();

  // input
  input_tracer_ = std::make_unique<util::InputTracer>(&window_.nativeWindow());
  input_tracer_->installCallbacks();

  // timer and camera
  timer_ = std::make_unique<util::Timer>();
  camera_ = std::make_unique<scene::Camera>(*timer_, *input_tracer_);
  auto cameraDesc = ctx.camera;
  if (cameraDesc.aspectRatio == 0.0f) {
    cameraDesc.aspectRatio = window_.ratio();
  }
  camera_->update(cameraDesc);

  const auto saved = loadSnapshot();
  if (saved) {
    window_.restore(saved->window);
    camera_->restore(saved->camera);
  }

  // instance
  instance_ = std::make_unique<core::Instance>();
  instance_->update(ctx.instance);

  // surface
  surface_ = std::make_unique<core::Surface>(*instance_, window_);

  // device
  device_ = std::make_unique<core::Device>(*instance_, *surface_);
  device_->update(ctx.device);
  if (!device_->supportsGraphics() || !device_->supportsPresent()) {
    VULKGRAPH_EXEC_ERROR(
        "rendering requires graphics and present queue support");
  }

  // swapchain
  swapchain_ = std::make_unique<core::Swapchain>(*surface_, *device_);
  auto swapchainDesc = ctx.swapchain;
  if (swapchainDesc.extent.width == 0 || swapchainDesc.extent.height == 0) {
    swapchainDesc.extent = {window_.width(), window_.height()};
  }
  swapchain_->update(swapchainDesc);
  (void)window_.consumeFramebufferResized();

  // command pool
  command_pool_ = std::make_unique<core::CommandPool>(*device_);
  command_pool_->update(ctx.commandPool);

  // profiler
  profiler_ =
      std::make_unique<Profiler>(*device_, *command_pool_, ctx.profiler);

  // executor
  executor_ =
      std::make_unique<Executor>(*device_, *command_pool_, ctx.framesInFlight);
  presentation_ = std::make_unique<Presentation>(*executor_, *swapchain_);
  executor_->setProfiler(*profiler_);

  // scene
  scene_ = std::make_unique<scene::Scene>(*device_, *command_pool_,
                                          executor_->framesInFlight());

  // user resources
  createResources();

  if (ctx.ui) {
    ui_ = std::make_unique<ui::UI>(window_, *instance_, *device_, *scene_,
                                   *asset_system_, *camera_, *input_tracer_,
                                   *timer_);
    ui_->update(*ctx.ui);
    if (saved && saved->ui) {
      ui_->restore(*saved->ui);
    }
  }
  createGraph();
}

void RenderApplication::present(const Pass &source) {
  if (presentation_source_) {
    VULKGRAPH_EXEC_ERROR("A presentation source is already selected");
  }
  const auto producer = graph().getPass<Pass>(source.name());
  if (!producer || &producer->get() != &source ||
      !source.capability<RenderTargetCapability>()) {
    VULKGRAPH_EXEC_ERROR(
        "Presentation source '{}' must be a render target in the graph",
        source.name());
  }
  presentation_source_ = std::cref(source);
}

void RenderApplication::createGraph() {
  graph_ = std::make_unique<Graph>(*executor_, swapchain_->extent2D());
  presentation_source_.reset();
  buildGraph();
  if (!presentation_source_) {
    VULKGRAPH_EXEC_ERROR("RenderApplication requires a presentation source");
  }
  const auto &source = presentation_source_->get();

  Pass &output =
      ui_ ? static_cast<Pass &>(graph_->ui("ui", {}, *presentation_, *ui_))
          : static_cast<Pass &>(graph_->present("present", {}, *presentation_));
  graph_->sample(output, source, 0, 0);
  graph_->create();
  if (ui_) {
    ui_->bindGraph(*graph_, source, output);
  }
}

void RenderApplication::mainLoop() {
  timer_->start();
  while (!window_.shouldClose() && !shouldClose()) {
    timer_->beginFrame();
    input_tracer_->beginFrame();

    window_.pollEvents();
    if (window_.shouldClose()) {
      break;
    }
    input_tracer_->update();

    if (window_.consumeFramebufferResized()) {
      recreateSwapchain();
      if (window_.shouldClose()) {
        break;
      }
    }

    timer_->update();
    drawFrame();

    timer_->endFrame();
  }

  device_->waitIdle();
}

void RenderApplication::drawFrame() {
  const auto acquired = presentation_->acquire();
  if (acquired != VK_SUCCESS && acquired != VK_SUBOPTIMAL_KHR) {
    handlePresentationResult(acquired);
    return;
  }

  if (ui_) {
    graph_->getPass<UiPass>("ui")->get().prepare();
    ui().trackCamera();
  } else {
    camera_->track();
  }
  onDraw();
  profiler_->beginScope(executor_->commandBuffer(), "render_graph");
  graph_->record();
  profiler_->endScope(executor_->commandBuffer());

  const auto presented = presentation_->present();
  const auto report = profiler_ ? profiler_->collect() : ProfileReport{};
  if (ctx.profiler.logReport && !report.gpuSamples.empty()) {
    VULKGRAPH_EXEC_TRACE("Device profile report:");
    for (const auto &sample : report.gpuSamples) {
      VULKGRAPH_EXEC_TRACE("  {}: {:.6f} ms", sample.name, sample.milliseconds);
    }
  }

  handlePresentationResult(presented);
}

void RenderApplication::handlePresentationResult(VkResult result) {
  switch (result) {
  case VK_SUCCESS:
  case VK_NOT_READY:
  case VK_TIMEOUT:
    break;
  case VK_ERROR_OUT_OF_DATE_KHR:
  case VK_SUBOPTIMAL_KHR:
    recreateSwapchain();
    break;
  case VK_ERROR_SURFACE_LOST_KHR:
    VULKGRAPH_EXEC_ERROR("The render window surface was lost");
  default:
    VULKGRAPH_EXEC_ERROR("Swapchain operation failed: {}",
                         static_cast<int>(result));
  }
}

void RenderApplication::recreateSwapchain() {
  device_->waitIdle();
  window_.waitUntilDrawable();
  (void)window_.consumeFramebufferResized();

  if (window_.shouldClose()) {
    return;
  }

  const auto previousFormat = swapchain_->format();
  swapchain_->recreate({window_.width(), window_.height()});
  presentation_->update();

  if (swapchain_->format() == previousFormat) {
    graph_->resize(swapchain_->extent2D());
    return;
  }

  if (ui_) {
    ui_->unbindGraph();
  }
  presentation_source_.reset();
  graph_.reset();
  createGraph();
}

auto RenderApplication::snapshot() const -> RenderAppSnapshot {
  RenderAppSnapshot saved;
  saved.window = window_.snapshot();
  if (camera_ && camera_->valid()) {
    saved.camera = camera_->snapshot();
  }
  if (ui_) {
    saved.ui = ui().snapshot();
  }
  return saved;
}

auto RenderApplication::loadSnapshot() const
    -> std::optional<RenderAppSnapshot> {
  const auto path = snapshotPath();
  if (!std::filesystem::exists(path)) {
    return std::nullopt;
  }
  auto saved = snapshot();
  if (ctx.ui) {
    ui::Theme theme;
    theme.update(ctx.ui->theme);
    saved.ui = ui::UiSnapshot{ctx.ui->layoutMode, theme.snapshot(),
                              ctx.ui->viewportFlipY};
  }
  if (!saved.load(path)) {
    return std::nullopt;
  }
  return saved;
}

} // namespace vulkgraph::exec
