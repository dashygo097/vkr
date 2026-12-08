#include "vulkgraph/ui/components/fps_panel.hh"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>
#include <numeric>

namespace vulkgraph::ui {
namespace {

constexpr float defaultTargetFps = 60.0f;
constexpr float maximumFrameLimit = 500.0f;
constexpr uint32_t fpsWindow = 12;
constexpr uint32_t framesPerBar = 8;
constexpr float slowFrameMargin = 0.5f;

void timingStat(const char *label, float milliseconds, bool singleLine) {
  ImGui::TableNextColumn();
  ImGui::TextDisabled("%s", label);
  if (singleLine) {
    ImGui::SameLine();
  }
  ImGui::Text("%.2f ms", milliseconds);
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
  if (paused_) {
    return;
  }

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
  if (std::isfinite(limit) && limit > 0.0f) {
    std::snprintf(limitLabel, sizeof(limitLabel), "%.0f FPS limit", limit);
  } else {
    std::snprintf(limitLabel, sizeof(limitLabel), "Uncapped");
  }
  ImGui::SetNextItemWidth(
      std::min(ImGui::GetContentRegionAvail().x, ImGui::GetFontSize() * 9.0f));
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
    if (ImGui::IsItemDeactivatedAfterEdit() && std::isfinite(max_fps_edit_)) {
      max_fps_edit_ = std::clamp(max_fps_edit_, 1.0f, maximumFrameLimit);
      timer_.maxFPS(max_fps_edit_);
    }
    ImGui::EndCombo();
  }
}

void FPSPanel::renderHistory(float budget, float ceiling) {
  const auto available = ImGui::GetContentRegionAvail();
  if (available.x <= 0.0f) {
    return;
  }
  const auto &style = ImGui::GetStyle();
  const float fontSize = ImGui::GetFontSize();
  const float height =
      std::clamp(available.y, fontSize * 3.0f, fontSize * 8.0f);
  ImGui::InvisibleButton("##frame_times", ImVec2(available.x, height));
  if (!ImGui::IsItemVisible()) {
    return;
  }

  const auto min = ImGui::GetItemRectMin();
  const auto max = ImGui::GetItemRectMax();
  const float markerHeight = std::max(4.0f, fontSize * 0.25f);
  const ImVec2 plotMin{min.x + style.FramePadding.x,
                       min.y + style.FramePadding.y + markerHeight};
  const ImVec2 plotMax{max.x - style.FramePadding.x,
                       max.y - style.FramePadding.y};
  const float plotWidth = plotMax.x - plotMin.x;
  const float plotHeight = plotMax.y - plotMin.y;
  if (plotWidth < 1.0f || plotHeight < 1.0f) {
    return;
  }

  auto *draw = ImGui::GetWindowDrawList();
  draw->AddRectFilled(min, max, ImGui::GetColorU32(ImGuiCol_FrameBg),
                      style.FrameRounding);

  auto oldest = (next_sample_ + FPS_PANEL_HISTORY_SIZE - sample_count_) %
                FPS_PANEL_HISTORY_SIZE;
  auto count = sample_count_;
  if (count >= framesPerBar) {
    // Keep the same frame groups as the ring advances.
    const auto leading = (framesPerBar - oldest % framesPerBar) % framesPerBar;
    oldest += leading;
    count = (count - leading) / framesPerBar * framesPerBar;
  }
  const auto groupSize = std::min(count, framesPerBar);
  const auto groups = count / groupSize;
  const auto columns =
      static_cast<uint32_t>(std::min(plotWidth, static_cast<float>(groups)));
  const float columnWidth = plotWidth / static_cast<float>(columns);
  const float gap = columnWidth >= 3.0f ? 1.0f : 0.0f;
  const auto positionY = [=](float milliseconds) -> float {
    return plotMax.y - plotHeight * std::min(milliseconds / ceiling, 1.0f);
  };
  int hoveredColumn = -1;
  if (ImGui::IsItemHovered()) {
    const auto mouseX = ImGui::GetIO().MousePos.x;
    hoveredColumn =
        std::clamp(static_cast<int>((mouseX - plotMin.x) / columnWidth), 0,
                   static_cast<int>(columns) - 1);
  }

  const auto frameColor = ImGui::GetColorU32(ImGuiCol_PlotLines, 0.65f);
  const auto slowColor = ImGui::GetColorU32(ImGuiCol_PlotLinesHovered);
  const auto guideColor = ImGui::GetColorU32(ImGuiCol_TextDisabled);
  uint32_t hoveredCount = 0;
  float hoveredAverage = 0.0f;
  float hoveredPeak = 0.0f;
  for (uint32_t column = 0; column < columns; ++column) {
    const auto first = column * groups / columns * groupSize;
    const auto end = (column + 1) * groups / columns * groupSize;
    float total = 0.0f;
    float peak = 0.0f;
    for (auto offset = first; offset < end; ++offset) {
      const auto duration =
          frame_times_[(oldest + offset) % FPS_PANEL_HISTORY_SIZE];
      total += duration;
      peak = std::max(peak, duration);
    }

    const float x = plotMin.x + static_cast<float>(column) * columnWidth;
    const float right = x + columnWidth - gap;
    const auto average = total / static_cast<float>(end - first);
    const float top = std::min(plotMax.y - 1.0f, positionY(average));
    draw->AddRectFilled({x, top}, {right, plotMax.y},
                        average > budget + slowFrameMargin ? slowColor
                                                           : frameColor);
    if (peak > budget + slowFrameMargin) {
      const float markerY = plotMin.y - markerHeight * 0.5f;
      draw->AddLine({x, markerY}, {right, markerY}, slowColor, 2.0f);
    }
    if (static_cast<int>(column) == hoveredColumn) {
      hoveredCount = end - first;
      hoveredAverage = average;
      hoveredPeak = peak;
      draw->AddLine({x, plotMin.y}, {x, plotMax.y}, guideColor);
    }
  }

  const float budgetY = positionY(budget);
  draw->AddLine({plotMin.x, budgetY}, {plotMax.x, budgetY}, guideColor);
  if (hoveredColumn >= 0 && ImGui::BeginTooltip()) {
    ImGui::Text("Average %.2f ms over %u frames", hoveredAverage, hoveredCount);
    ImGui::Text("Peak %.2f ms", hoveredPeak);
    ImGui::EndTooltip();
  }
}

void FPSPanel::render() {
  sampleFrame();
  const float contentWidth = ImGui::GetContentRegionAvail().x;
  const float fontSize = ImGui::GetFontSize();
  if (contentWidth < fontSize * 7.0f) {
    return;
  }

  ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 1.25f);
  if (sample_count_ == 0) {
    ImGui::TextDisabled("-- FPS");
  } else {
    const uint32_t count = std::min(sample_count_, fpsWindow);
    float total = 0.0f;
    for (uint32_t offset = 0; offset < count; ++offset) {
      const auto index =
          (next_sample_ + FPS_PANEL_HISTORY_SIZE - count + offset) %
          FPS_PANEL_HISTORY_SIZE;
      total += frame_times_[index];
    }
    ImGui::Text("%.1f FPS", 1000.0f * static_cast<float>(count) / total);
    ImGui::SetItemTooltip("Average pace over the last %u sampled frames.",
                          count);
  }
  ImGui::PopFont();

  if (contentWidth >= fontSize * 29.0f) {
    ImGui::SameLine();
  }
  renderFrameLimit();
  if (contentWidth >= fontSize * 17.0f) {
    ImGui::SameLine();
  }
  if (ImGui::Button(paused_ ? "Resume" : "Pause")) {
    paused_ = !paused_;
  }
  ImGui::SetItemTooltip("Hold the history while you inspect slow frames.");
  ImGui::SameLine();
  if (ImGui::Button("Clear")) {
    clear();
  }

  if (sample_count_ == 0) {
    ImGui::TextDisabled(paused_ ? "History paused."
                                : "Waiting for frame timings.");
    return;
  }

  const float limit = timer_.maxFPS();
  const float targetFps =
      std::isfinite(limit) && limit > 0.0f ? limit : defaultTargetFps;
  const float budget = 1000.0f / targetFps;
  auto samples = frame_times_;
  const auto end = samples.begin() + sample_count_;
  const float average = std::accumulate(samples.begin(), end, 0.0f) /
                        static_cast<float>(sample_count_);
  const float peak = *std::max_element(samples.begin(), end);
  const auto percentile = samples.begin() + (sample_count_ * 95 - 1) / 100;
  std::nth_element(samples.begin(), percentile, end);
  const float p95 = *percentile;
  const auto slowFrames =
      std::count_if(frame_times_.begin(), frame_times_.begin() + sample_count_,
                    [budget](float duration) -> bool {
                      return duration > budget + slowFrameMargin;
                    });

  const bool wideStats = contentWidth >= fontSize * 40.0f;
  const bool inlineStats = contentWidth >= fontSize * 18.0f;
  const int columns = wideStats ? 4 : contentWidth >= fontSize * 13.0f ? 2 : 1;
  if (ImGui::BeginTable("##frame_timing", columns,
                        ImGuiTableFlags_SizingStretchSame)) {
    timingStat("Average", average, inlineStats);
    timingStat("P95", p95, inlineStats);
    ImGui::SetItemTooltip("95%% of recent frames finished within this time.");
    timingStat("Peak", peak, inlineStats);
    ImGui::TableNextColumn();
    ImGui::TextDisabled("Slow frames");
    if (wideStats) {
      ImGui::SameLine();
    }
    ImGui::Text("%td / %u", slowFrames, sample_count_);
    ImGui::SetItemTooltip("Frames more than %.1f ms over the %.2f ms budget.",
                          slowFrameMargin, budget);
    ImGui::EndTable();
  }

  const float ceiling = budget * 2.0f;
  ImGui::TextDisabled("Frame time");
  ImGui::SetItemTooltip("Each bar averages %u frames. Marks along the top "
                        "indicate slow frames. Hover for the peak.",
                        framesPerBar);
  if (contentWidth >= fontSize * 15.0f) {
    ImGui::SameLine();
  }
  if (contentWidth >= fontSize * 23.0f) {
    ImGui::TextDisabled("%.1f ms budget   %.1f ms scale", budget, ceiling);
  } else {
    ImGui::TextDisabled("%.1f ms budget", budget);
  }
  renderHistory(budget, ceiling);
}

} // namespace vulkgraph::ui
