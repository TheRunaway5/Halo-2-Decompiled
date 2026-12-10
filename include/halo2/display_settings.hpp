#pragma once
#include <cstdint>
#include "halo2/source_geometry_lod.hpp"
#include "halo2/pstencil/shadow.hpp"
#include "halo2/upscaling_settings.hpp"
namespace halo2 {
inline constexpr unsigned minimum_field_of_view=70, maximum_field_of_view=120;
inline constexpr unsigned default_field_of_view=78;
inline constexpr unsigned default_vehicle_field_of_view=70;
// Native contexts reuse the imported numeric-choice pane without adding retail IDs.
inline constexpr unsigned video_graphics_mode_context=1;
inline constexpr unsigned video_fov_context=2, video_vehicle_fov_context=3;
inline constexpr unsigned video_path_tracing_context=3, video_path_tracing_samples_context=4,
    video_path_tracing_bounces_context=5;
constexpr bool valid_path_tracing_quality(unsigned samples,unsigned bounces) {
    return samples>=1 && samples<=2 && bounces>=1 && bounces<=2;
}
constexpr bool valid_field_of_view(unsigned degrees) {
    return degrees>=minimum_field_of_view && degrees<=maximum_field_of_view;
}
enum class TwoPlayerSplit : std::uint8_t { Horizontal, Vertical };
// Native presentation preferences shared across menu/game renderer lifetimes.
struct DisplaySettings {
    bool crt_filter{};
    bool object_motion_blur{};
    bool framerate_counter{};
    TwoPlayerSplit two_player_split=TwoPlayerSplit::Horizontal;
    unsigned internal_width{}, internal_height{}; // Zero follows the drawable.
    Upscaler upscaler=Upscaler::Off;
    UpscalingQuality upscaling_quality=UpscalingQuality::Quality;
    unsigned brightness=3, gamma=0, detail=0;
    bool safe_area{};
    unsigned field_of_view=default_field_of_view, vehicle_field_of_view=default_vehicle_field_of_view;
    unsigned volume=10, subtitles=0, speakers=4;
    pstencil::GraphicsMode graphics_mode=pstencil::GraphicsMode::Original;
    unsigned path_tracing_samples=1, path_tracing_bounces=1;
    bool operator==(const DisplaySettings &) const = default;
};
// PC590B26: High/Medium share the object policy. Low caps ordinary geometry
// at3 and writes coverage .8, secondary .5, shader metric .3. Retain stricter
// Xbox split-screen policy where applicable; postprocess detail is separate.
inline SourceGeometryLodPolicy native_detail_policy(unsigned detail,unsigned players=1) {
    auto policy=source_geometry_lod_policy(players);
    if(detail==2) {
        if(policy.ordinary_maximum>3)policy.ordinary_maximum=3;
        if(policy.coverage_multiplier>.8f)policy.coverage_multiplier=.8f;
        if(policy.secondary_scale>.5f)policy.secondary_scale=.5f;
        if(policy.effect_scale>.3f)policy.effect_scale=.3f;
    }
    return policy;
}
} // namespace halo2
