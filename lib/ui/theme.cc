#include "vkr/ui/theme.hh"
#include "vkr/logger.hh"

namespace vkr::ui {

auto Theme::accentColor(ThemeAccent accent) noexcept -> ImVec4 {
  switch (accent) {
  case ThemeAccent::Red:
    return ImVec4{0.95f, 0.25f, 0.25f, 1.00f};
  case ThemeAccent::Blue:
    return ImVec4{0.32f, 0.60f, 0.94f, 1.00f};
  case ThemeAccent::Green:
    return ImVec4{0.25f, 0.80f, 0.45f, 1.00f};
  case ThemeAccent::Purple:
    return ImVec4{0.65f, 0.40f, 1.00f, 1.00f};
  case ThemeAccent::Amber:
    return ImVec4{1.00f, 0.62f, 0.20f, 1.00f};
  }

  return ImVec4{0.32f, 0.60f, 0.94f, 1.00f};
}

auto Theme::accentHoverColor(ThemeAccent accent) noexcept -> ImVec4 {
  ImVec4 color = accentColor(accent);
  color.x = color.x + (1.0f - color.x) * 0.15f;
  color.y = color.y + (1.0f - color.y) * 0.15f;
  color.z = color.z + (1.0f - color.z) * 0.15f;
  color.w = 1.0f;
  return color;
}

auto Theme::accentActiveColor(ThemeAccent accent) noexcept -> ImVec4 {
  ImVec4 color = accentColor(accent);
  color.x *= 0.80f;
  color.y *= 0.80f;
  color.z *= 0.80f;
  color.w = 1.0f;
  return color;
}

namespace {

auto srgbToLinear(float value) -> float {
  return value <= 0.04045f ? value / 12.92f
                           : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

auto linearToSrgb(float value) -> float {
  return value <= 0.0031308f ? value * 12.92f
                             : 1.055f * std::pow(value, 1.0f / 2.4f) - 0.055f;
}

auto color(uint32_t rgb, float alpha = 1.0f) -> ImVec4 {
  return {((rgb >> 16) & 0xff) / 255.0f, ((rgb >> 8) & 0xff) / 255.0f,
          (rgb & 0xff) / 255.0f, alpha};
}

auto lightAccentColor(ThemeAccent accent) noexcept -> ImVec4 {
  switch (accent) {
  case ThemeAccent::Red:
    return color(0x550a13);
  case ThemeAccent::Green:
    return color(0x07361b);
  case ThemeAccent::Purple:
    return color(0x371067);
  case ThemeAccent::Amber:
    return color(0x4b2404);
  case ThemeAccent::Blue:
    return color(0x071d59);
  }
  return color(0x071d59);
}

struct Palette {
  ImVec4 text;
  ImVec4 mutedText;
  ImVec4 panel;
  ImVec4 inset;
  ImVec4 chrome;
  ImVec4 control;
  ImVec4 hover;
  ImVec4 pressed;
  ImVec4 border;
};

void applyPalette(ImGuiStyle &style, const Palette &palette) {
  auto &colors = style.Colors;
  colors[ImGuiCol_Text] = palette.text;
  colors[ImGuiCol_TextDisabled] = palette.mutedText;

  colors[ImGuiCol_WindowBg] = palette.panel;
  colors[ImGuiCol_ChildBg] = palette.inset;
  colors[ImGuiCol_PopupBg] = palette.panel;
  colors[ImGuiCol_MenuBarBg] = palette.chrome;
  colors[ImGuiCol_TitleBg] = palette.chrome;
  colors[ImGuiCol_TitleBgActive] = palette.control;
  colors[ImGuiCol_TitleBgCollapsed] = palette.chrome;
  colors[ImGuiCol_DockingEmptyBg] = palette.inset;

  colors[ImGuiCol_FrameBg] = palette.inset;
  colors[ImGuiCol_FrameBgHovered] = palette.hover;
  colors[ImGuiCol_FrameBgActive] = palette.pressed;
  colors[ImGuiCol_Button] = palette.control;
  colors[ImGuiCol_ButtonHovered] = palette.hover;
  colors[ImGuiCol_ButtonActive] = palette.pressed;
  colors[ImGuiCol_ScrollbarBg] = palette.inset;
  colors[ImGuiCol_ScrollbarGrab] = palette.border;
  colors[ImGuiCol_ScrollbarGrabHovered] = palette.hover;
  colors[ImGuiCol_ScrollbarGrabActive] = palette.pressed;

  colors[ImGuiCol_Tab] = palette.chrome;
  colors[ImGuiCol_TabDimmed] = palette.chrome;
  colors[ImGuiCol_TabDimmedSelected] = palette.panel;
  colors[ImGuiCol_TabSelected] = palette.panel;
  colors[ImGuiCol_TabHovered] = palette.hover;
  colors[ImGuiCol_Border] = palette.border;
  colors[ImGuiCol_BorderShadow] = color(0x000000, 0.0f);
  colors[ImGuiCol_Separator] = palette.border;
  colors[ImGuiCol_TableHeaderBg] = palette.control;
  colors[ImGuiCol_TableBorderStrong] = palette.border;
  colors[ImGuiCol_TableBorderLight] = palette.border;
  colors[ImGuiCol_TableRowBgAlt] = palette.inset;
  colors[ImGuiCol_TreeLines] = palette.border;
  colors[ImGuiCol_ModalWindowDimBg] = color(0x0a1018, 0.48f);
}

} // namespace

void Theme::applyDarkBase(ImGuiStyle &style) {
  const Palette palette{
      /*text=*/color(0xe7edf6),
      /*mutedText=*/color(0xa2afc1),
      /*panel=*/color(0x212731),
      /*inset=*/color(0x171c24),
      /*chrome=*/color(0x191f28),
      /*control=*/color(0x2e3846),
      /*hover=*/color(0x3d4a5c),
      /*pressed=*/color(0x46586e),
      /*border=*/color(0x364251),
  };
  applyPalette(style, palette);
}

void Theme::applyLightBase(ImGuiStyle &style) {
  const Palette palette{
      /*text=*/color(0x070c16),
      /*mutedText=*/color(0x172132),
      /*panel=*/color(0xbec7d3),
      /*inset=*/color(0xafbbca),
      /*chrome=*/color(0x9eacbe),
      /*control=*/color(0xa0afc1),
      /*hover=*/color(0x91a2b8),
      /*pressed=*/color(0x8296af),
      /*border=*/color(0x63748a),
  };
  applyPalette(style, palette);
}

auto Theme::loadFonts() -> std::pair<std::reference_wrapper<ImFont>,
                                     std::reference_wrapper<ImFont>> {
  auto &atlas = *ImGui::GetIO().Fonts;
  if (!atlas.AddFontDefaultVector()) {
    VKR_UI_ERROR("Failed to load the default font");
  }
  auto &font = *atlas.Fonts.back();
  return {font, font};
}

void Theme::apply(const ThemeDesc &config, float dpiScale) {
  if (!config.isValid() || !std::isfinite(dpiScale) || dpiScale <= 0.0f) {
    VKR_UI_ERROR("Invalid theme or DPI scale");
  }

  auto &style = ImGui::GetStyle();
  style = ImGuiStyle{};
  if (config.dark) {
    ImGui::StyleColorsDark(&style);
    applyDarkBase(style);
  } else {
    ImGui::StyleColorsLight(&style);
    applyLightBase(style);
  }

  const ImVec4 accent = config.dark ? accentColor(config.accent)
                                    : lightAccentColor(config.accent);
  const ImVec4 accentHover =
      config.dark ? accentHoverColor(config.accent) : accent;
  const ImVec4 accentActive = config.dark ? accentActiveColor(config.accent)
                                          : style.Colors[ImGuiCol_Text];
  const float headerAlpha = config.dark ? 0.18f : 0.14f;
  const float headerHoverAlpha = config.dark ? 0.24f : 0.23f;
  const float headerActiveAlpha = 0.32f;
  const float selectionAlpha = config.dark ? 0.30f : 0.22f;

  auto &colors = style.Colors;

  colors[ImGuiCol_CheckMark] = accent;
  colors[ImGuiCol_SliderGrab] = accent;
  colors[ImGuiCol_SliderGrabActive] = accentActive;
  colors[ImGuiCol_PlotLines] = accent;
  colors[ImGuiCol_PlotLinesHovered] = config.dark ? accentHover : accentActive;

  colors[ImGuiCol_SeparatorHovered] = accentHover;
  colors[ImGuiCol_SeparatorActive] = accentActive;

  colors[ImGuiCol_ResizeGrip] = ImVec4(accent.x, accent.y, accent.z, 0.35f);
  colors[ImGuiCol_ResizeGripHovered] =
      ImVec4(accentHover.x, accentHover.y, accentHover.z, 0.60f);
  colors[ImGuiCol_ResizeGripActive] =
      ImVec4(accentActive.x, accentActive.y, accentActive.z, 0.90f);

  colors[ImGuiCol_Header] = ImVec4(accent.x, accent.y, accent.z, headerAlpha);
  colors[ImGuiCol_HeaderHovered] =
      ImVec4(accent.x, accent.y, accent.z, headerHoverAlpha);
  colors[ImGuiCol_HeaderActive] =
      ImVec4(accent.x, accent.y, accent.z, headerActiveAlpha);

  colors[ImGuiCol_TabSelectedOverline] =
      ImVec4(accent.x, accent.y, accent.z, config.dark ? 0.80f : 0.90f);
  colors[ImGuiCol_TabDimmedSelectedOverline] =
      ImVec4(accent.x, accent.y, accent.z, config.dark ? 0.45f : 0.65f);

  colors[ImGuiCol_DockingPreview] = ImVec4(accent.x, accent.y, accent.z, 0.45f);
  colors[ImGuiCol_TextSelectedBg] =
      ImVec4(accent.x, accent.y, accent.z, selectionAlpha);
  colors[ImGuiCol_NavCursor] = accent;

  const float rounding = config.rounding;
  style.Alpha = config.alpha;
  style.WindowRounding = rounding;
  style.ChildRounding = rounding;
  style.FrameRounding = rounding;
  style.PopupRounding = rounding;
  style.ScrollbarRounding = rounding;
  style.GrabRounding = rounding;
  style.TabRounding = rounding;

  const bool compact = config.density == ThemeDensity::Compact;
  style.WindowPadding = compact ? ImVec2(10.0f, 8.0f) : ImVec2(12.0f, 10.0f);
  style.FramePadding = compact ? ImVec2(6.0f, 3.0f) : ImVec2(8.0f, 6.0f);
  style.CellPadding = compact ? ImVec2(6.0f, 3.0f) : ImVec2(8.0f, 5.0f);
  style.ItemSpacing = compact ? ImVec2(6.0f, 5.0f) : ImVec2(8.0f, 8.0f);
  style.ItemInnerSpacing = compact ? ImVec2(5.0f, 4.0f) : ImVec2(6.0f, 5.0f);
  style.TouchExtraPadding = ImVec2(0.0f, 0.0f);
  style.IndentSpacing = compact ? 16.0f : 18.0f;
  style.ScrollbarSize = compact ? 11.0f : 13.0f;
  style.GrabMinSize = compact ? 10.0f : 12.0f;
  style.TabBarBorderSize = 0.0f;
  style.TabBarOverlineSize = 2.0f;
  style.DockingSeparatorSize = 2.0f;
  style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
  style.ButtonTextAlign = ImVec2(0.5f, 0.5f);
  style.SelectableTextAlign = ImVec2(0.0f, 0.5f);
  style.SeparatorTextBorderSize = 1.0f;
  style.SeparatorTextPadding = ImVec2(0.0f, 4.0f);
  style.WindowMinSize = ImVec2(140.0f, 100.0f);

  style.WindowBorderSize = 0.0f;
  style.ChildBorderSize = 0.0f;
  style.FrameBorderSize = config.controlBorders ? 1.0f : 0.0f;
  style.PopupBorderSize = 1.0f;
  style.TabBorderSize = 0.0f;
  style.SeparatorTextAlign = ImVec2(0.0f, 0.5f);

  style.FontSizeBase = 15.0f * config.textScale;
  style.FontScaleMain = config.scale;
  style.FontScaleDpi = dpiScale;
  style.ScaleAllSizes(config.scale * dpiScale);
}

void Theme::applyForColorSpace(const ThemeDesc &config, float dpiScale,
                               ThemeColorSpace targetColorSpace) {
  apply(config, dpiScale);
  // The original dark palette uses sRGB values. The light palette was
  // tuned in linear RGB against an sRGB render target.
  const auto paletteColorSpace =
      config.dark ? ThemeColorSpace::Srgb : ThemeColorSpace::Linear;
  if (paletteColorSpace == targetColorSpace) {
    return;
  }

  const auto convert =
      targetColorSpace == ThemeColorSpace::Linear ? srgbToLinear : linearToSrgb;
  for (auto &color : ImGui::GetStyle().Colors) {
    color.x = convert(color.x);
    color.y = convert(color.y);
    color.z = convert(color.z);
  }
}

} // namespace vkr::ui
