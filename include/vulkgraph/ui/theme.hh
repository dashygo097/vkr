#pragma once

#include <cstdint>

struct ImGuiStyle;

namespace vulkgraph::ui {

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
  ThemeAccent accent{ThemeAccent::Red};
  float rounding{3.0f};
  float alpha{1.0f};
  bool dark{true};
  ThemeDensity density{ThemeDensity::Comfortable};
  float scale{1.0f};
  float textScale{1.0f};
  bool controlBorders{false};

  [[nodiscard]] auto isValid() const noexcept -> bool;
};

struct ThemeSnapshot {
  ThemeAccent accent{ThemeAccent::Red};
  float rounding{3.0f};
  float alpha{1.0f};
  bool dark{true};
  ThemeDensity density{ThemeDensity::Comfortable};
  float scale{1.0f};
  float textScale{1.0f};
  bool controlBorders{false};

  [[nodiscard]] auto isValid() const noexcept -> bool;
};

class Theme {
public:
  static constexpr float minTextScale = 0.85f;
  static constexpr float maxTextScale = 1.40f;

  void update(const ThemeDesc &desc);
  void restore(const ThemeSnapshot &snapshot);
  [[nodiscard]] auto snapshot() const noexcept -> ThemeSnapshot;

  void apply(ImGuiStyle &style, float dpiScale,
             ThemeColorSpace targetColorSpace) const;

private:
  // state
  ThemeAccent accent_{ThemeAccent::Red};
  ThemeDensity density_{ThemeDensity::Comfortable};
  float rounding_{3.0f};
  float alpha_{1.0f};
  bool dark_{true};
  float scale_{1.0f};
  float text_scale_{1.0f};
  bool control_borders_{false};
};

} // namespace vulkgraph::ui
