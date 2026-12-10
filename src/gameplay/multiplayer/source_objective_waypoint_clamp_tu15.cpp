#include "halo2/source_objective_waypoint_tu15.hpp"
#include <bit>

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include <xmmintrin.h>

namespace halo2 {
namespace {
float ellipse_scale(Vec2 scaled,float area) {
    float result;
    asm volatile(
        "flds %[area]\n\tfmuls %[area]\n\t"
        "flds %[y]\n\tfmuls %[y]\n\tflds %[x]\n\tfmuls %[x]\n\t"
        "faddp %%st,%%st(1)\n\tfdivrp %%st,%%st(1)\n\tfsqrt\n\tfstps %[result]"
        : [result]"=m"(result)
        : [area]"m"(area),[x]"m"(scaled.x),[y]"m"(scaled.y)
        : "st","st(1)","st(2)");
    return result;
}

bool normalize_length(Vec2 offset,float& length) {
    constexpr float minimum=std::bit_cast<float>(0x38d1b717u);
    unsigned char too_small;
    asm volatile(
        "flds %[x]\n\tfmul %%st,%%st(0)\n\t"
        "flds %[y]\n\tfmul %%st,%%st(0)\n\tfaddp %%st,%%st(1)\n\tfsqrt\n\t"
        "fsts %[length]\n\tfabs\n\tflds %[minimum]\n\t"
        "fcomip %%st(1),%%st\n\tfstp %%st(0)\n\tseta %[too_small]"
        : [length]"=m"(length),[too_small]"=qm"(too_small)
        : [x]"m"(offset.x),[y]"m"(offset.y),[minimum]"m"(minimum)
        : "cc","st","st(1)");
    return !too_small;
}

__m128 multiply(__m128 left,__m128 right) {
    asm volatile("mulss %1,%0":"+x"(left):"x"(right));
    return left;
}
}

SourceObjectiveWaypointClampTu15 source_objective_waypoint_clamp_tu15(
    Vec2 direction,Vec2 safe_scaled_direction,float safe_half_area) {
    SourceObjectiveWaypointClampTu15 result;
    result.scale=ellipse_scale(safe_scaled_direction,safe_half_area);
    const auto scale=_mm_set_ss(result.scale);
    result.offset={_mm_cvtss_f32(multiply(scale,_mm_set_ss(direction.x))),
                   _mm_cvtss_f32(multiply(scale,_mm_set_ss(direction.y)))};
    result.facing=result.offset;
    if(normalize_length(result.offset,result.length)) {
        const auto inverse_length=_mm_div_ss(_mm_set_ss(1.f),_mm_set_ss(result.length));
        result.facing={_mm_cvtss_f32(multiply(_mm_set_ss(result.offset.x),inverse_length)),
                       _mm_cvtss_f32(multiply(inverse_length,_mm_set_ss(result.offset.y)))};
    }
    return result;
}
} // namespace halo2
#endif
