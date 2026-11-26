#pragma once

#include <cmath>
#include <cstdint>
#include <functional>
#include <imgui.h>
#include <utility>

namespace vkr::ui {

enum class ThemeAccent : uint8_t {
  Red = 0,
  Blue = 1,
  Green = 2,
  Purple = 3,
  Amber = 4,
};

enum class ThemeDensity : uint8_t {
  Comfortable = 1,
  Compact = 0,
};

enum class ThemeColorSpace : uint8_t {
  Srgb,
  Linear,
};

struct ThemeDesc {
  static constexpr float minTextScale = 0.85f;
  static constexpr float maxTextScale = 1.40f;

  ThemeAccent accent{ThemeAccent::Red};
  float rounding{3.0f};
  float alpha{1.0f};
  bool dark{true};
  ThemeDensity density{ThemeDensity::Comfortable};
  float scale{1.0f};
  float textScale{1.0f};
  bool controlBorders{false};

  [[nodiscard]] auto isValid() const noexcept -> bool {
    return accent <= ThemeAccent::Amber &&
           (density == ThemeDensity::Compact ||
            density == ThemeDensity::Comfortable) &&
           std::isfinite(rounding) && rounding >= 0.0f && rounding <= 10.0f &&
           std::isfinite(alpha) && alpha >= 0.35f && alpha <= 1.0f &&
           std::isfinite(scale) && scale >= 0.75f && scale <= 2.0f &&
           std::isfinite(textScale) && textScale >= minTextScale &&
           textScale <= maxTextScale;
  }

  template <typename Archive> auto serialize(Archive &ar) -> void {
    ar("accent", accent);
    ar("alpha", alpha);
    ar("dark", dark);
    ar("rounding", rounding);
    ar("density", density);
    ar("scale", scale);
    ar("textScale", textScale);
    ar("controlBorders", controlBorders);
  }
};

class Theme {
public:
  static void apply(const ThemeDesc &config, float dpiScale);
  static void applyForColorSpace(const ThemeDesc &config, float dpiScale,
                                 ThemeColorSpace targetColorSpace);

  [[nodiscard]] static auto loadFonts()
      -> std::pair<std::reference_wrapper<ImFont>,
                   std::reference_wrapper<ImFont>>;

  static auto accentColor(ThemeAccent accent) noexcept -> ImVec4;
  static auto accentHoverColor(ThemeAccent accent) noexcept -> ImVec4;
  static auto accentActiveColor(ThemeAccent accent) noexcept -> ImVec4;

private:
  static void applyDarkBase(ImGuiStyle &style);
  static void applyLightBase(ImGuiStyle &style);
};

} // namespace vkr::ui
