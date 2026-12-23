#pragma once
#include "halo2/frontend_canvas.hpp"
#include <cmath>
#include <optional>

namespace halo2 {
// Reach's 1152 x 720 CUI has separate 4:3 and widescreen panel widths.
// Keep the right margin relative to the view and cap expansion at 16:9.
struct ForgeLayout {
  static constexpr unsigned capacity = 8;
  static constexpr float unit = 480.f / 720.f;
  static constexpr float top = 220 * unit;
  static constexpr float list = top + 59 * unit;
  static constexpr float step = 28 * unit;
  static constexpr float help = top + 300 * unit;
  static constexpr float end = top + 390 * unit;
  float right, left, width, dx;

  explicit ForgeLayout(const FrontendCanvas &canvas) {
    const auto view = canvas.background_logical_width();
    const bool standard = view < 720;
    const auto page = std::min(view, 480.f * 16 / 9);
    const auto panel_width = standard ? 350.f * 4 / 3 : 350.f;
    const auto start = standard ? 625.f : 725.f;
    right = 320 + view / 2 - (1152 - start - panel_width) * page / 1152;
    width = panel_width * page / 1152;
    left = right - width;
    dx = width / 350;
  }

  std::optional<unsigned> hit(float x, float y, unsigned first, unsigned count) const {
    if (x < left + 6 * dx || x >= right - 6 * dx || y < list || y >= list + capacity * step)
      return {};
    const auto row = first + unsigned((y - list) / step);
    if (row >= count)
      return {};
    return row;
  }
  float arrow_left() const { return left + 174 * dx; }
  float arrow_right() const { return right - 23 * dx; }
  int adjust(float x) const {
    if (std::abs(x - arrow_left()) < 10.f)
      return -1;
    if (std::abs(x - arrow_right()) < 10.f)
      return 1;
    return 0;
  }
};
} // namespace halo2
