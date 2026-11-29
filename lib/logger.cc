#include "vkr/logger.hh"
#include <spdlog/pattern_formatter.h>
#ifdef VKR_WINDOW_BACKEND_ANDROID
#include <spdlog/sinks/android_sink.h>
#else
#include <spdlog/sinks/basic_file_sink.h>
#endif
#include <vector>

namespace vkr {

std::shared_ptr<UiLogSink> Logger::ui_sink_;
std::shared_ptr<spdlog::logger> Logger::util_logger_;
std::shared_ptr<spdlog::logger> Logger::core_logger_;
std::shared_ptr<spdlog::logger> Logger::resource_logger_;
std::shared_ptr<spdlog::logger> Logger::pipeline_logger_;
std::shared_ptr<spdlog::logger> Logger::exec_logger_;
std::shared_ptr<spdlog::logger> Logger::scene_logger_;
std::shared_ptr<spdlog::logger> Logger::ui_logger_;
std::shared_ptr<spdlog::logger> Logger::ml_logger_;

void Logger::init() {
  static std::once_flag once;

  std::call_once(once, []() -> void {
    std::vector<spdlog::sink_ptr> sinks;

#ifdef VKR_WINDOW_BACKEND_ANDROID
    sinks.push_back(std::make_shared<spdlog::sinks::android_sink_mt>("VKR"));
#else

    auto console_formatter = std::make_unique<spdlog::pattern_formatter>();
    console_formatter->add_flag<Formatter>('*');
    console_formatter->set_pattern("%^%*%$ \033[2mlibvkr::%n\033[0m %v");

    auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    console_sink->set_formatter(std::move(console_formatter));
    sinks.push_back(console_sink);

    auto file_sink =
        std::make_shared<spdlog::sinks::basic_file_sink_mt>("vkr.log", true);
    file_sink->set_pattern("[%T] [%l] %n: %v");
    sinks.push_back(file_sink);
#endif

    ui_sink_ = std::make_shared<UiLogSink>(1000);
    ui_sink_->set_pattern(" %-5l %-16n %v");
    sinks.push_back(ui_sink_);

    util_logger_ =
        std::make_shared<spdlog::logger>("util ", sinks.begin(), sinks.end());
    core_logger_ =
        std::make_shared<spdlog::logger>("core ", sinks.begin(), sinks.end());
    resource_logger_ =
        std::make_shared<spdlog::logger>("res  ", sinks.begin(), sinks.end());
    pipeline_logger_ =
        std::make_shared<spdlog::logger>("pipe ", sinks.begin(), sinks.end());
    exec_logger_ =
        std::make_shared<spdlog::logger>("exec ", sinks.begin(), sinks.end());
    scene_logger_ =
        std::make_shared<spdlog::logger>("scene", sinks.begin(), sinks.end());
    ui_logger_ =
        std::make_shared<spdlog::logger>("ui   ", sinks.begin(), sinks.end());
    ml_logger_ =
        std::make_shared<spdlog::logger>("ml   ", sinks.begin(), sinks.end());

    util_logger_->set_level(spdlog::level::trace);
    core_logger_->set_level(spdlog::level::trace);
    resource_logger_->set_level(spdlog::level::trace);
    pipeline_logger_->set_level(spdlog::level::trace);
    exec_logger_->set_level(spdlog::level::trace);
    scene_logger_->set_level(spdlog::level::trace);
    ui_logger_->set_level(spdlog::level::trace);
    ml_logger_->set_level(spdlog::level::trace);
  });
}

auto Logger::getUiSink() -> std::shared_ptr<UiLogSink> & {
  init();
  return ui_sink_;
}

auto Logger::getUtilLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return util_logger_;
}

auto Logger::getCoreLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return core_logger_;
}

auto Logger::getResourceLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return resource_logger_;
}

auto Logger::getPipelineLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return pipeline_logger_;
}

auto Logger::getExecLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return exec_logger_;
}

auto Logger::getSceneLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return scene_logger_;
}

auto Logger::getUiLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return ui_logger_;
}

auto Logger::getMlLogger() -> std::shared_ptr<spdlog::logger> & {
  init();
  return ml_logger_;
}

} // namespace vkr
