#pragma once
#include "halo2/cache.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace halo2::forge_reticle {
enum class State : unsigned { idle, target, held, denied };
constexpr unsigned states = 4;
constexpr float size = 40.f; // Centered 640 x 480 HUD coordinates.

constexpr std::array<float, 4> uv(State state) {
  return {float(unsigned(state)) / states, 0, float(unsigned(state) + 1) / states, 1};
}

// The editor hand reads as one solid shape. The open palm has three
// tall, parallel fingers and a shorter little finger. In the closed pose
// the thumb and fingertips only affect the outside contour.
inline float hand(float x, float y, bool held) {
  const auto finger = [&](float center, float tip, float radius) {
    return std::hypot(x - center, y - std::clamp(y, tip, 1.f)) - radius;
  };
  if (held) {
    const auto heel = std::hypot(x, std::max(0.f, y - .43f) * .92f) - 5.67f;
    const auto thumb = std::hypot(x + 4.07f, y - .08f) - 1.6f;
    const auto base = std::max(std::abs(x - .86f) - 4.89f, std::abs(y + 1.2f) - 1.96f);
    const auto knuckles = std::min({finger(-2.59f, -4.04f, 1.46f), finger(-.14f, -4.82f, 1.56f),
                                    finger(2.32f, -3.93f, 1.48f), finger(4.41f, -2.89f, 1.34f)});
    return std::min({std::max(heel, -.05f - y), base, thumb, knuckles});
  }

  // The low thumb points up and out, with a small valley at its base.
  const float along = std::clamp((x + 5.17f) * .54f + (y - .83f) * .842f, 0.f, 4.91f);
  const auto thumb = std::hypot(x + 5.17f - .54f * along, y - .83f - .842f * along) - (1.06f - along * .048f);
  const auto heel = std::hypot(x - 1.1f, std::max(y - 2.31f, 0.f) * .85f) - 4.97f;
  const auto palm =
      std::max({heel, -.65f - y, std::min(x - 4.01f, .35f - y), std::min(-2.23f - x, 2.48f - y)});
  return std::min({palm, thumb, finger(-1.39f, -6.13f, .87f), finger(.9f, -7.14f, .94f),
                   finger(3.18f, -6.11f, .85f), finger(5.27f, -3.83f, .81f)});
}

// Render a single tapered arc with the Halo 2 HUD outline at four
// samples per axis per HUD pixel. The opening stays fixed in every state.
inline Texture atlas() {
  constexpr unsigned edge = unsigned(size) * 4;
  Texture image{edge * states, edge, 11};
  std::vector<std::byte> rgba(image.width * image.height * 4);
  constexpr Vec3 blue{.35f, .79f, 1}, green{.43f, 1, .64f}, amber{1, .79f, .31f}, red{1, .39f, .29f};
  constexpr Vec3 ice{.84f, .96f, 1}, shadow{.008f, .048f, .11f};
  const auto byte = [](float c) { return std::byte(std::lround(255 * std::clamp(c, 0.f, 1.f))); };
  const auto coverage = [](float d) { return std::clamp(.5f - d * 2.f, 0.f, 1.f); };
  for (unsigned frame = 0; frame < states; ++frame) {
    const auto state = State(frame);
    const bool held = state == State::held, target = state == State::target;
    const auto accent = held ? amber : target ? green : state == State::denied ? red : blue;
    for (unsigned j = 0; j < edge; ++j)
      for (unsigned i = 0; i < edge; ++i) {
        const float x = (i + .5f) * size / edge - .5f * size;
        const float y = (j + .5f) * size / edge - .5f * size;
        const float r = std::hypot(x, y), side = std::abs(x);
        float glyph = r - 1.4f;
        if (held || target)
          glyph = hand(x, y, held);
        if (state == State::denied)
          glyph = std::min(std::abs(r - 8.25f) - 1.f, std::max(.7071f * std::abs(x - y) - 1.f, r - 8.f));
        const float thickness = .55f + 1.43f * std::clamp((y + 14.f) / 25.f, 0.f, 1.f);
        const float rim = std::max(std::abs(r - 14.f) - thickness, .58f * y - .815f * side);
        const float distance = std::min(glyph, rim);
        const float ink = coverage(distance);
        const auto tint = state == State::idle && glyph < rim ? ice : accent;
        auto *pixel = rgba.data() + 4 * (j * image.width + frame * edge + i);
        pixel[0] = byte(std::lerp(shadow.x, tint.x, ink));
        pixel[1] = byte(std::lerp(shadow.y, tint.y, ink));
        pixel[2] = byte(std::lerp(shadow.z, tint.z, ink));
        pixel[3] = byte(std::lerp(.73f * coverage(distance - .63f), 1.f, ink));
      }
  }
  image.pixels = std::move(rgba);
  return image;
}
} // namespace halo2::forge_reticle
