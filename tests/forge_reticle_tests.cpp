#include "halo2/frontend_canvas.hpp"
#include "ui/forge_reticle.hpp"
#include <iostream>
#include <stdexcept>

int main() try {
  using namespace halo2;
  using namespace forge_reticle;
  const auto check = [](bool ok, const char *message) {
    if (!ok)
      throw std::runtime_error(message);
  };
  const auto texture = atlas();
  const auto edge = texture.height;
  check(texture.width == states * edge && texture.format == 11 &&
            texture.pixels.size() == edge * texture.width * 4 && edge > 0,
        "Invalid Forge reticle atlas");
  static_assert(states == 4);
  std::array<float, states> glyph_top{};
  for (unsigned frame = 0; frame < states; ++frame) {
    const auto state = State(frame);
    const auto bounds = uv(state);
    check(std::lround(bounds[0] * texture.width) == frame * edge &&
              std::lround(bounds[2] * texture.width) == (frame + 1) * edge && bounds[1] == 0 &&
              bounds[3] == 1,
          "Reticle selected the wrong tile");
    const auto sample = [&](unsigned x, unsigned y, unsigned c = 3) {
      return unsigned(texture.pixels[4 * (y * texture.width + frame * edge + x) + c]);
    };
    // Measure in canvas units to allow a change in atlas sampling density.
    const auto mid = edge / 2;
    const auto step = size / edge;
    const auto at = [&](float x, float y, unsigned c = 3) {
      return sample(unsigned(mid + x / step), unsigned(mid + y / step), c);
    };
    const auto correct_color = [&](unsigned x, unsigned y) {
      const auto r = sample(x, y, 0), g = sample(x, y, 1), b = sample(x, y, 2);
      switch (state) {
      case State::idle:
        return b > 225 && g > 155 && r + 50 < b;
      case State::target:
        return g > 225 && g > r + 50 && g > b + 30;
      case State::held:
        return r > 225 && g >= 150 && g > b + 40;
      case State::denied:
        return r > 225 && r > g + 70 && r > b + 70;
      }
      return false;
    };
    float rim_area = 0, glyph_area = 0, accent_area = 0;
    unsigned fingers = 0;
    for (unsigned y = 0; y < edge; ++y) {
      const float dy = (y + .5f - mid) * step;
      unsigned lobes = 0;
      bool inside = false;
      for (unsigned x = 0; x < edge; ++x) {
        const auto alpha = sample(x, y);
        if (x <= 1 || y <= 1 || x + 2 >= edge || y + 2 >= edge)
          check(!alpha, "Adjacent reticle tiles can bleed together");
        const float dx = (x + .5f - mid) * step;
        const float r = std::hypot(dx, dy);
        if (r > 11.f) {
          check(alpha == sample(edge - 1 - x, y), "Off-center Forge reticle rim");
          if (alpha >= 235 && correct_color(x, y))
            rim_area += step * step;
          continue;
        }
        if (state == State::idle && r > 3)
          check(!alpha, "Idle decoration obstructs the target");
        const bool solid = alpha > 220;
        if (solid) {
          glyph_area += step * step;
          glyph_top[frame] = std::max(glyph_top[frame], -dy);
          if (correct_color(x, y))
            accent_area += step * step;
        }
        if (solid && !inside)
          ++lobes;
        inside = solid;
      }
      if (dy < -3.f && dy > -6.f)
        fingers = std::max(fingers, lobes);
    }
    check(rim_area > 45.f, "Reticle rim missing or using the wrong state color");
    // The rim is one unbroken arc, open at the bottom and free of ticks.
    for (int degrees = -140; degrees <= 140; ++degrees) {
      const auto a = degrees * .01745329252f;
      check(at(14 * std::sin(a), -14 * std::cos(a)) > 220, "Gap in the Monitor ring");
    }
    check(!at(0, 14) && !at(-3, 14) && !at(3, 14) && !at(17, 0) && !at(0, -17) && !at(-17, 0) &&
              !at(0, -16) && at(12, 9) > 220,
          "Expected a plain tapered Monitor ring with an open bottom");
    if (state == State::idle)
      check(at(0, 0) > 245 && at(0, 0, 0) > 190 && at(0, 0, 2) > 230 && glyph_area > 2.f &&
                glyph_area < 11.f,
            "Missing ice-blue center pip");
    else
      check(accent_area > .7f * glyph_area, "Center glyph does not match its state color");
    if (state == State::target)
      check(fingers == 4 && glyph_area > 90 && at(-5.25f, 1) > 210 && at(-3.5f, .25f) < 200 &&
                at(2, 3) > 210 && at(-1.5f, -6) > 210 && at(5.25f, -6) < 20,
            "Open hand lost its parallel fingers, short pinky, low thumb or palm");
    if (state == State::held)
      check(glyph_area > 90 && at(-4, 0) > 210 && at(2, 3) > 210 &&
                at(0, 0) > 235 && at(-1, -2) > 235 && at(-3.5f, -2.5f) > 235 &&
                glyph_top[frame] + 1 < glyph_top[unsigned(State::target)],
            "Grip should close into a more compact fist");
    if (state == State::denied)
      check(at(0, 0) > 230 && at(4, 4) > 230 && !at(3, -3) && !at(-3, 3) && at(8, 0) > 230 &&
                at(0, 8) > 230,
            "Unavailable symbol lost its slash or surrounding ring");
  }
  for (auto [w, h] : {std::pair{640u, 480u},
                      {800u, 600u},
                      {1280u, 1024u},
                      {1357u, 769u},
                      {1920u, 1080u},
                      {3440u, 1440u}}) {
    const auto c = frontend_canvas(w, h);
    check(std::abs(c.left + 320 * c.scale - w * .5f) < .001f &&
              std::abs(c.top + 240 * c.scale - h * .5f) < .001f && size * .5f < 23,
          "Sight misaligned or touching the object label");
  }
  std::cout << "Forge idle, open hand, closed grip, unavailable, tile isolation and centering passed\n";
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
