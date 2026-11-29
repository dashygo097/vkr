#include "vkr/exec/render/app.hh"
#include "vkr/exec/render/passes/present.hh"
#include "vkr/exec/render/passes/ui.hh"
#include "vkr/logger.hh"

namespace vkr::exec {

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
  Logger::init();
  configure();
  ctx.instance.presentation = true;
  ctx.commandPool.queueRole = core::CommandQueueRole::Graphics;

  if (!ctx.isValid()) {
    VKR_CORE_ERROR("invalid app config");
  }

  // asset
  asset_system_ = std::make_unique<util::AssetSystem>();
  asset_system_->update(ctx.asset);

  // window
  window_ = std::make_unique<core::Window>();
  window_->update(ctx.window);

  // input
  input_tracer_ = std::make_unique<util::InputTracer>(window_->nativeWindow());
  input_tracer_->installCallbacks();

  // timer and camera
  timer_ = std::make_unique<util::Timer>();
  camera_ = std::make_unique<scene::Camera>(*timer_, *input_tracer_);
  camera_->update(ctx.camera);

  const auto saved = loadSnapshot();
  if (saved) {
    window_->restore(saved->window);
    (void)window_->consumeFramebufferResized();
    camera_->restore(saved->camera);
  }

  // instance
  instance_ = std::make_unique<core::Instance>();
  instance_->update(ctx.instance);

  // surface
  surface_ = std::make_unique<core::Surface>(*instance_, *window_);

  // device
  device_ = std::make_unique<core::Device>(*instance_, *surface_);
  device_->update(ctx.device);
  if (!device_->supportsGraphics() || !device_->supportsPresent()) {
    VKR_CORE_ERROR("rendering requires graphics and present queue support");
  }

  // swapchain
  swapchain_ = std::make_unique<core::Swapchain>(*surface_, *device_);
  swapchain_->update(ctx.swapchain, {window_->width(), window_->height()});

  // command pool
  command_pool_ = std::make_unique<core::CommandPool>(*device_);
  command_pool_->update(ctx.commandPool);

  // profiler
  profiler_ =
      std::make_unique<Profiler>(*device_, *command_pool_, ctx.profiler);

  // executor
  executor_ = std::make_unique<RenderExecutor>(
      *device_, *swapchain_, *command_pool_, ctx.framesInFlight);
  executor_->setProfiler(*profiler_);

  // scene
  scene_ = std::make_unique<scene::Scene>(*device_, *command_pool_,
                                          executor_->framesInFlight());

  // user resources
  createResources();

  if (ctx.ui) {
    ui_ = std::make_unique<ui::UI>(*window_, *instance_, *device_, *scene_,
                                   *asset_system_, *camera_, *input_tracer_,
                                   *timer_);
    ui_->update(*ctx.ui);
    if (saved && saved->ui) {
      ui_->restore(*saved->ui);
    }
  }
  createRenderGraph();
}

void RenderApplication::createRenderGraph() {
  graph_ = std::make_unique<RenderGraph>(*executor_, *device_, *command_pool_);
  buildGraph();
  if (ui_) {
    graph_->addPass<UiPass>(*executor_, *device_, *swapchain_, *graph_, *ui_)
        .name("ui");
  } else {
    graph_
        ->addPass<PresentPass>(*executor_, *device_, *swapchain_,
                               graph_->presentationSource())
        .name("present");
  }

  graph_->compile();
  graph_->create();
}

void RenderApplication::mainLoop() {
  timer_->start();
  while (!window_->shouldClose() && !shouldClose()) {
    timer_->beginFrame();
    input_tracer_->beginFrame();

    window_->pollEvents();
    if (window_->shouldClose()) {
      break;
    }
    input_tracer_->update();

    if (window_->consumeFramebufferResized()) {
      recreateSwapchain();
      if (window_->shouldClose()) {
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
  if (!executor_->beginFrame()) {
    if (executor_->surfaceLost()) {
      VKR_EXEC_ERROR("The render window surface was lost");
    }
    if (executor_->consumeSwapchainOutOfDate()) {
      recreateSwapchain();
    }
    return;
  }

  if (ui_) {
    ui().beginFrame();
    ui().trackCamera();
  } else {
    camera_->track();
  }
  onDraw();
  executor_->beginProfileScope("render_graph");
  graph_->record();
  executor_->endProfileScope();

  executor_->submitFrame();
  const auto report = profiler_ ? profiler_->collect() : ProfileReport{};
  if (ctx.profiler.logReport && !report.gpuSamples.empty()) {
    VKR_EXEC_INFO("Device profile report:");
    for (const auto &sample : report.gpuSamples) {
      VKR_EXEC_INFO("  {}: {:.6f} ms", sample.name, sample.milliseconds);
    }
  }

  graph_->present();
  executor_->endFrame();

  if (executor_->surfaceLost()) {
    VKR_EXEC_ERROR("The render window surface was lost");
  }
  if (executor_->consumeSwapchainOutOfDate()) {
    recreateSwapchain();
  }
}

void RenderApplication::recreateSwapchain() {
  device_->waitIdle();
  window_->waitUntilDrawable();
  (void)window_->consumeFramebufferResized();

  if (window_->shouldClose()) {
    return;
  }

  graph_->destroy();
  graph_.reset();
  const auto framesInFlight = executor_->framesInFlight();
  executor_.reset();

  swapchain_->recreate({window_->width(), window_->height()});

  executor_ = std::make_unique<RenderExecutor>(*device_, *swapchain_,
                                               *command_pool_, framesInFlight);
  executor_->setProfiler(*profiler_);

  createRenderGraph();
}

auto RenderApplication::snapshot() const -> RenderAppSnapshot {
  RenderAppSnapshot saved;
  if (window_) {
    saved.window = window_->snapshot();
  }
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

} // namespace vkr::exec
