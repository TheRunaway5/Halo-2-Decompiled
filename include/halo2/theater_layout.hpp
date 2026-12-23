#pragma once
#include "halo2/frontend_canvas.hpp"
#include <SDL_rect.h>
#include <cmath>

namespace halo2 {
// Both the painter and SDL hit testing use the centered Halo 2 foreground
// canvas. Only the pad origin tracks the extra width of a wide viewport.
struct TheaterLayout {
  static constexpr unsigned slots=6;
  static constexpr float pitch=47*.75f, row=36*.75f;
  static constexpr float pad_width=pitch*slots, pad_height=92*.75f;
  float x,y;
  SDL_FRect timeline;

  explicit TheaterLayout(const FrontendCanvas &canvas) {
    // saved_film_control_pad, scn3 192a. Interpolate between its two
    // authored origins and keep the 16:9 safe area on ultrawide displays.
    const float width=canvas.background_logical_width();
    const float wide=std::clamp((width-640.f)/(480.f*16/9-640),0.f,1.f);
    x=std::lerp(384.f,320.f+(783-576)*.75f,wide);
    // The standard origin (y=310) clips the top of Halo 2's match clock.
    // Use the wide vertical position on both, keeping the pad stationary
    // when toggling the player HUD or changing camera mode.
    y=400*.75f;

    // The separate saved_film CHUD projects anchor 36 at top center.
    // Fit the full 1280x720 reference inside narrower viewports.
    const float hud=std::min(width/1280,480.f/720);
    timeline={320-200*hud,240+(120-360)*hud,400*hud,20*hud};
  }
  SDL_FRect control(unsigned slot) const {
    return {x+slot*pitch,y,pitch,row};
  }
  SDL_FRect more() const { return {x+pad_width-60,y+46,60,pad_height-46}; }
};
} // namespace halo2
