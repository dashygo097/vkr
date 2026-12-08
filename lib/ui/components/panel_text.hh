#pragma once

#include <imgui.h>
#include <string_view>

namespace vulkgraph::ui {

inline void panelText(std::string_view text, ImGuiCol color = ImGuiCol_Text) {
  const char *begin = text.empty() ? "" : text.data();
  const char *end = begin + text.size();
  const float availableWidth = ImGui::GetContentRegionAvail().x;
  const bool wrap = availableWidth >= ImGui::GetFontSize() * 8.0f;

  ImGui::PushTextWrapPos(wrap ? 0.0f : -1.0f);
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(color));
  ImGui::TextUnformatted(begin, end);
  ImGui::PopStyleColor();
  ImGui::PopTextWrapPos();

  if (!wrap && ImGui::CalcTextSize(begin, end).x > availableWidth) {
    ImGui::SetItemTooltip("%.*s", static_cast<int>(text.size()), begin);
  }
}

} // namespace vulkgraph::ui
