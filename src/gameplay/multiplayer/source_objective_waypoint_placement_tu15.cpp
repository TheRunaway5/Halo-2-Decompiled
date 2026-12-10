#include "halo2/source_objective_waypoint_tu15.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "rendering/models/native_tu15_model_vector_length.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2 {
namespace {
constexpr std::uint32_t distance_factor_address=0x46aa18u;
constexpr std::uint32_t up_pointer_address=0x474d10u;

std::uint32_t word(const SourcePhysicsContactMemory& memory,std::uint32_t address) {
    return prt_projection_detail::read(memory,address);
}

float scalar(const SourcePhysicsContactMemory& memory,std::uint32_t address) {
    return std::bit_cast<float>(word(memory,address));
}

double distance_factor(const SourcePhysicsContactMemory& memory) {
    std::array<std::byte,8> bytes{};
    memory.read(distance_factor_address,bytes);
    return std::bit_cast<double>(bytes);
}

float capped_lift(float distance,double factor,float authored_cap) {
    // The comparison uses the unrounded product. An unordered comparison
    // retains the authored value, including its original payload.
    asm volatile(
        "flds %[distance]\n\tfmull %[factor]\n\tflds %[cap]\n\t"
        "fcomip %%st(1),%%st\n\tjbe 1f\n\tfstps %[cap]\n\tjmp 2f\n\t"
        "1: fstp %%st(0)\n\t2:"
        : [cap]"+m"(authored_cap)
        : [distance]"m"(distance),[factor]"m"(factor)
        : "cc","st","st(1)");
    return authored_cap;
}

float add(float left,float right) {
    auto result=_mm_set_ss(left);
    asm volatile("addss %1,%0":"+x"(result):"x"(_mm_set_ss(right)));
    return _mm_cvtss_f32(result);
}

float multiply(float left,float right) {
    auto result=_mm_set_ss(left);
    asm volatile("mulss %1,%0":"+x"(result):"x"(_mm_set_ss(right)));
    return _mm_cvtss_f32(result);
}

float subtract(float left,float right) {
    auto result=_mm_set_ss(left);
    asm volatile("subss %1,%0":"+x"(result):"x"(_mm_set_ss(right)));
    return _mm_cvtss_f32(result);
}

bool greater(float left,float right) {
    unsigned char result;
    asm volatile("comiss %2,%1\n\tseta %0"
        :"=qm"(result):"x"(_mm_set_ss(left)),"x"(_mm_set_ss(right)):"cc");
    return result!=0;
}

bool unit(float scale,float one) {
    unsigned char ordered,equal;
    asm volatile("ucomiss %3,%2\n\tsetnp %0\n\tsete %1"
        :"=qm"(ordered),"=qm"(equal):"x"(_mm_set_ss(scale)),"x"(_mm_set_ss(one)):"cc");
    return ordered && equal;
}
}

SourceObjectiveWaypointWorldPointTu15 source_objective_waypoint_world_point_tu15(
    const SourcePhysicsContactMemory& memory,std::uint32_t descriptor,std::uint32_t eye) {
    const auto point=descriptor+8u;
    const auto extended=model_vector_length_detail::distance(memory,eye,point);
    const auto distance=std::bit_cast<float>(prt_basis_detail::round_single(extended).bits);
    const auto authored_cap=scalar(memory,descriptor+0x18u);
    const auto lift=capped_lift(distance,distance_factor(memory),authored_cap);
    const auto up=word(memory,up_pointer_address);
    const auto height=add(scalar(memory,descriptor+0x14u),lift);
    const auto coordinate=[&](unsigned i) {
        return add(multiply(scalar(memory,up+i),height),scalar(memory,point+i));
    };
    return {{coordinate(0),coordinate(4),coordinate(8)},distance,lift};
}

Vec3 source_objective_waypoint_transform_point_tu15(Vec3 point,const Transform& transform,float unit_scale) {
    if(!unit(transform.scale,unit_scale)) {
        point={multiply(transform.scale,point.x),multiply(transform.scale,point.y),multiply(transform.scale,point.z)};
    }
    const auto& x=transform.basis[0];
    const auto& y=transform.basis[1];
    const auto& z=transform.basis[2];
    const auto row=[&](float x_coefficient,float y_coefficient,float z_coefficient,float translation) {
        const auto zy=add(multiply(z_coefficient,point.z),multiply(y_coefficient,point.y));
        return add(add(zy,multiply(x_coefficient,point.x)),translation);
    };
    return {row(x.x,y.x,z.x,transform.position.x),row(x.y,y.y,z.y,transform.position.y),
        row(x.z,y.z,z.z,transform.position.z)};
}

std::optional<SourceObjectiveWaypointAnchorTu15> source_objective_waypoint_anchor_tu15(
    Vec2 relative_position,const std::array<std::int16_t,4>& viewport,float eye_distance,
    float maximum_distance_term,float vertical_offset,const SourceObjectiveWaypointAnchorConstantsTu15& constants) {
    std::uint16_t caller_control;
    asm volatile("fnstcw %0":"=m"(caller_control));
    const auto mxcsr=_mm_getcsr();
    if((caller_control&0x3fu)!=0x3fu || (mxcsr&0x1f80u)!=0x1f80u)return std::nullopt;

    SourceObjectiveWaypointAnchorTu15 result;
    const int top=viewport[0],left=viewport[1],bottom=viewport[2],right=viewport[3];
    result.screen_position={add(float((right-left)/2),relative_position.x),
                            add(float((bottom-top)/2),relative_position.y)};
    result.draw_position={add(float(left),result.screen_position.x),add(float(top),result.screen_position.y)};
    auto distance=multiply(eye_distance,constants.distance_scale);
    if(greater(0.f,distance))distance=0.f;
    else if(greater(distance,maximum_distance_term))distance=maximum_distance_term;
    const auto far_term=multiply(subtract(maximum_distance_term,distance),constants.far_scale);
    result.distance_term=multiply(distance,constants.near_scale);
    const auto size=add(add(far_term,result.distance_term),constants.bias);
    if((std::bit_cast<std::uint32_t>(size)&0x7f800000u)==0x7f800000u) {
        _mm_setcsr(mxcsr);
        return std::nullopt;
    }

    // 2B440 widens its input for CRT floor. The ordinary 32B199 route
    // compares the rounded double to the input before restoring the
    // caller's control. The original caller then scales the extended result.
    double rounded;
    asm volatile(
        "fldcw %[floor_mode]\n\tfnstcw %[active_mode]\n\t"
        "flds %[size]\n\tfrndint\n\tfstpl %[integer]\n\t"
        "flds %[size]\n\tfldl %[integer]\n\tfcompp\n\t"
        "fldcw %[caller_mode]\n\tfldl %[integer]\n\tfmuls %[scale]\n\t"
        "fstps %[result]\n\tfnstsw %[status]"
        : [active_mode]"=m"(result.floor_control),[integer]"=&m"(rounded),
          [result]"=m"(result.sized_scale),[status]"=m"(result.x87_status)
        : [floor_mode]"m"(constants.floor_control),[size]"m"(size),
          [caller_mode]"m"(caller_control),[scale]"m"(constants.result_scale)
        : "st","st(1)");
    result.draw_position.y=subtract(result.draw_position.y,vertical_offset);
    return result;
}
} // namespace halo2
#endif
