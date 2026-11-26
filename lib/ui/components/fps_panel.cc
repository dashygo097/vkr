#include "vkr/ui/components/fps_panel.hh"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include <numeric>

namespace vkr::ui {
namespace {

constexpr float defaultTargetFps = 60.0f;
constexpr float maximumFrameLimit = 500.0f;
constexpr std::size_t trendWindow = 12;

struct FrameTimeTrend {
  std::array<float, FPS_PANEL_HISTORY_SIZE> values{};
  std::size_t size{};
  std::size_t window{};
};

auto frameTimeTrend(const std::array<float, FPS_PANEL_HISTORY_SIZE> &samples,
                    std::size_t count) -> FrameTimeTrend {
  FrameTimeTrend trend;
  trend.window = std::min(count, trendWindow);
  trend.size = count - trend.window + 1;
  double sum =
      std::accumulate(samples.begin(), samples.begin() + trend.window, 0.0);
  trend.values[0] = static_cast<float>(sum / trend.window);
  for (std::size_t i = trend.window; i < count; ++i) {
    sum += static_cast<double>(samples[i]) - samples[i - trend.window];
    trend.values[i - trend.window + 1] = static_cast<float>(sum / trend.window);
  }
  return trend;
}

void timingStat(const char *label, float milliseconds, bool singleLine) {
  ImGui::TableNextColumn();
  ImGui::TextDisabled("%s", label);
  if (singleLine) {
    ImGui::SameLine();
  }
  ImGui::Text("%.2f ms", milliseconds);
}

void renderFrameTimeTrend(const FrameTimeTrend &trend, float budget) {
  const float peak = *std::max_element(trend.values.begin(),
                                       trend.values.begin() + trend.size);
  const float ceiling = std::max(budget * 1.25f, peak * 1.1f);
  const auto available = ImGui::GetContentRegionAvail();
  const auto &style = ImGui::GetStyle();
  const float fontSize = ImGui::GetFontSize();
  const float height =
      std::clamp(available.y, fontSize * 2.5f, fontSize * 9.0f);
  char ceilingLabel[24];
  std::snprintf(ceilingLabel, sizeof(ceilingLabel), "%.0f ms", ceiling);
  const float axisWidth = ImGui::CalcTextSize(ceilingLabel).x;
  const bool showAxis = available.x >= axisWidth + fontSize * 10.0f;
  const auto axis = ImGui::GetCursorScreenPos();
  float width = available.x;
  if (showAxis) {
    ImGui::Dummy(ImVec2(axisWidth, height));
    ImGui::SameLine();
    width -= axisWidth + style.ItemSpacing.x;
  }

  ImGui::PlotLines("##frame_time", trend.values.data(),
                   static_cast<int>(trend.size), 0, nullptr, 0.0f, ceiling,
                   ImVec2(width, height));

  const auto min = ImGui::GetItemRectMin();
  const auto max = ImGui::GetItemRectMax();
  const auto padding = style.FramePadding;
  const float innerHeight = max.y - min.y - padding.y * 2.0f;
  const float budgetY = max.y - padding.y - innerHeight * budget / ceiling;
  auto *drawList = ImGui::GetWindowDrawList();
  drawList->AddLine(ImVec2(min.x + padding.x, budgetY),
                    ImVec2(max.x - padding.x, budgetY),
                    ImGui::GetColorU32(ImGuiCol_TextDisabled, 0.60f));
  if (showAxis) {
    const auto labelColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);
    drawList->AddText(ImVec2(axis.x, min.y + padding.y), labelColor,
                      ceilingLabel);
    if (innerHeight >= fontSize * 2.0f) {
      drawList->AddText(ImVec2(axis.x + axisWidth - ImGui::CalcTextSize("0").x,
                               max.y - padding.y - fontSize),
                        labelColor, "0");
    }
  }
}

} // namespace

FPSPanel::FPSPanel(util::Timer &timer)
    : UiComponent("Performance"), timer_(timer) {
  clear();
  if (timer_.maxFPS() > 0.0f) {
    max_fps_edit_ = timer_.maxFPS();
  }
}

void FPSPanel::clear() {
  next_sample_ = 0;
  sample_count_ = 0;
  last_sampled_frame_ = timer_.frameCount();
}

void FPSPanel::sampleFrame() {
  const auto frame = timer_.frameCount();
  if (frame < last_sampled_frame_) {
    clear();
  }
  if (frame == last_sampled_frame_) {
    return;
  }
  last_sampled_frame_ = frame;

  const float milliseconds = timer_.lastFrameDuration() * 1000.0f;
  if (std::isfinite(milliseconds) && milliseconds > 0.0f) {
    frame_times_[next_sample_] = milliseconds;
    next_sample_ = (next_sample_ + 1) % FPS_PANEL_HISTORY_SIZE;
    sample_count_ = std::min(sample_count_ + 1, FPS_PANEL_HISTORY_SIZE);
  }
}

void FPSPanel::renderFrameLimit() {
  const float limit = timer_.maxFPS();
  char limitLabel[32];
  if (limit > 0.0f) {
    std::snprintf(limitLabel, sizeof(limitLabel), "%.0f FPS limit", limit);
  } else {
    std::snprintf(limitLabel, sizeof(limitLabel), "Uncapped");
  }
  ImGui::SetNextItemWidth(ImGui::GetFontSize() * 9.0f);
  if (ImGui::BeginCombo("##frame_limit", limitLabel)) {
    if (ImGui::Selectable("Uncapped", limit <= 0.0f)) {
      timer_.maxFPS(0.0f);
    }
    for (const int preset : {30, 60, 90, 120, 144, 240}) {
      char label[32];
      std::snprintf(label, sizeof(label), "%d FPS", preset);
      if (ImGui::Selectable(label, limit == static_cast<float>(preset))) {
        max_fps_edit_ = static_cast<float>(preset);
        timer_.maxFPS(max_fps_edit_);
      }
    }
    ImGui::Separator();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
    ImGui::InputFloat("Custom FPS", &max_fps_edit_, 0.0f, 0.0f, "%.0f");
    if (ImGui::IsItemDeactivatedAfterEdit() && !std::isnan(max_fps_edit_)) {
      max_fps_edit_ = std::clamp(max_fps_edit_, 1.0f, maximumFrameLimit);
      timer_.maxFPS(max_fps_edit_);
    }
    ImGui::EndCombo();
  }
}

void FPSPanel::render() {
  sampleFrame();
  const float contentWidth = ImGui::GetContentRegionAvail().x;
  const float fontSize = ImGui::GetFontSize();

  auto samples = frame_times_;
  const auto end = samples.begin() + sample_count_;
  if (sample_count_ == FPS_PANEL_HISTORY_SIZE) {
    std::rotate(samples.begin(), samples.begin() + next_sample_, end);
  }

  const auto trend = sample_count_ > 0 ? frameTimeTrend(samples, sample_count_)
                                       : FrameTimeTrend{};
  const float limitWidth = fontSize * 9.0f;
  const float left = ImGui::GetCursorPosX();
  ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.25f);
  if (sample_count_ > 0) {
    ImGui::Text("%.1f FPS", 1000.0f / trend.values[trend.size - 1]);
    ImGui::SetItemTooltip("FPS averaged over %zu frames", trend.window);
  } else {
    ImGui::TextDisabled("-- FPS");
  }
  ImGui::PopFont();
  const float headingWidth =
      ImGui::GetItemRectMax().x - ImGui::GetItemRectMin().x;
  if (contentWidth >=
      headingWidth + limitWidth + ImGui::GetStyle().ItemSpacing.x) {
    ImGui::SameLine();
    ImGui::SetCursorPosX(left + contentWidth - limitWidth);
  }
  renderFrameLimit();

  if (sample_count_ == 0) {
    ImGui::TextDisabled("Waiting for frame timings.");
    return;
  }

  const float average = std::accumulate(samples.begin(), end, 0.0f) /
                        static_cast<float>(sample_count_);
  const float peak = *std::max_element(samples.begin(), end);
  const auto percentile = samples.begin() + (sample_count_ * 95 - 1) / 100;
  std::nth_element(samples.begin(), percentile, end);

  const bool inlineStats = contentWidth >= fontSize * 31.0f;
  const int columns = inlineStats ? 4 : 2;
  bool reset = false;
  if (ImGui::BeginTable("##frame_timing", columns,
                        ImGuiTableFlags_SizingStretchSame)) {
    if (inlineStats) {
      ImGui::TableSetupColumn("Average");
      ImGui::TableSetupColumn("P95");
      ImGui::TableSetupColumn("Peak");
      ImGui::TableSetupColumn("Reset", ImGuiTableColumnFlags_WidthFixed);
    }
    timingStat("Avg", average, inlineStats);
    timingStat("P95", *percentile, inlineStats);
    ImGui::SetItemTooltip("95%% of recent frames finished within this time.");
    timingStat("Peak", peak, inlineStats);
    ImGui::TableNextColumn();
    reset = ImGui::SmallButton("Reset");
    ImGui::SetItemTooltip("Clear the frame time history");
    ImGui::EndTable();
  }
  if (reset) {
    clear();
    return;
  }

  const float limit = timer_.maxFPS();
  const float targetFps =
      std::isfinite(limit) && limit > 0.0f ? limit : defaultTargetFps;
  const float budget = 1000.0f / targetFps;
  renderFrameTimeTrend(trend, budget);
}

} // namespace vkr::ui
