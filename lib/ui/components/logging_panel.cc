#include "vulkgraph/ui/components/logging_panel.hh"
#include "vulkgraph/logger.hh"
#include <algorithm>
#include <array>

namespace vulkgraph::ui {

namespace {

auto messageColor(spdlog::level::level_enum level, const ImGuiStyle &style)
    -> ImVec4 {
  const bool lightBackground = style.Colors[ImGuiCol_WindowBg].x > 0.5f;
  switch (level) {
  case spdlog::level::trace:
    return style.Colors[ImGuiCol_TextDisabled];
  case spdlog::level::debug: {
    const auto &text = style.Colors[ImGuiCol_Text];
    const auto &accent = style.Colors[ImGuiCol_CheckMark];
    constexpr float tint = 0.65f;
    return {text.x + (accent.x - text.x) * tint,
            text.y + (accent.y - text.y) * tint,
            text.z + (accent.z - text.z) * tint, 1.0f};
  }
  case spdlog::level::warn:
    return lightBackground ? ImVec4(0.29f, 0.12f, 0.02f, 1.0f)
                           : ImVec4(1.0f, 0.78f, 0.35f, 1.0f);
  case spdlog::level::err:
  case spdlog::level::critical:
    return lightBackground ? ImVec4(0.37f, 0.04f, 0.06f, 1.0f)
                           : ImVec4(1.0f, 0.48f, 0.48f, 1.0f);
  default:
    return style.Colors[ImGuiCol_Text];
  }
}

} // namespace

LoggingPanel::LoggingPanel()
    : UiComponent("Logging"), minimum_level_(spdlog::level::info) {}

void LoggingPanel::render() {
  constexpr std::array levels{"Trace and up", "Debug and up",
                              "Info and up",  "Warnings and up",
                              "Error and up", "Critical only"};
  auto &sink = vulkgraph::Logger::getUiSink();
  const float panelWidth = ImGui::GetContentRegionAvail().x;
  const float fontSize = ImGui::GetFontSize();

  ImGui::SetNextItemWidth(fontSize * 10.5f);
  const bool levelChanged =
      ImGui::Combo("##log_level", &minimum_level_, levels.data(),
                   static_cast<int>(levels.size()));
  if (panelWidth >= fontSize * 17.0f) {
    ImGui::SameLine();
  }
  const bool followChanged = ImGui::Checkbox("Follow", &auto_scroll_);
  if (panelWidth >= fontSize * 27.0f) {
    ImGui::SameLine();
  }
  const bool copyRequested = ImGui::Button("Copy visible");
  ImGui::SameLine();
  if (ImGui::Button("Clear")) {
    sink->clear();
  }
  if (panelWidth >= fontSize * 43.0f) {
    ImGui::SameLine();
  }
  ImGui::SetNextItemWidth(-1.0f);
  const bool filterChanged =
      ImGui::InputTextWithHint("##log_filter", "Search messages",
                               filter_.InputBuf, sizeof(filter_.InputBuf));
  if (filterChanged) {
    filter_.Build();
  }

  auto messages = sink->getMessages();
  const bool hasMessages = !messages.empty();
  const auto hidden = std::remove_if(
      messages.begin(), messages.end(), [this](const LogMessage &message) {
        return message.level < minimum_level_ ||
               !filter_.PassFilter(message.text.c_str());
      });
  messages.erase(hidden, messages.end());

  if (copyRequested && !messages.empty()) {
    std::string text;
    for (const auto &message : messages) {
      text += message.text;
      text += '\n';
    }
    ImGui::SetClipboardText(text.c_str());
  }

  ImGui::Separator();

  if (!ImGui::BeginChild("LogScrollRegion", ImVec2(0, 0), ImGuiChildFlags_None,
                         ImGuiWindowFlags_HorizontalScrollbar)) {
    ImGui::EndChild();
    return;
  }
  const bool wasAtBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f;

  if (messages.empty()) {
    ImGui::TextDisabled("%s", hasMessages ? "No matching messages."
                                          : "No log messages yet.");
  }

  const auto &style = ImGui::GetStyle();
  for (const auto &message : messages) {
    ImGui::PushStyleColor(ImGuiCol_Text, messageColor(message.level, style));
    ImGui::TextUnformatted(message.text.c_str());
    ImGui::PopStyleColor();
  }

  if (!messages.empty() && auto_scroll_ &&
      (wasAtBottom || followChanged || levelChanged || filterChanged)) {
    ImGui::SetScrollHereY(1.0f);
  }

  ImGui::EndChild();
}

} // namespace vulkgraph::ui
