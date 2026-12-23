#pragma once

#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_motion_storage {
using Word=std::uint32_t;
using native_frame_tick::Owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace math=physics_step_detail;
using enum native_object_tick_detail::boundary::Register;

struct Vector {Word x{},y{},z{};};
static_assert(sizeof(Vector)==12);

// A movement solver can be nested inside a movement service with a different
// activation. Admit only this executor's original, unobserved scratch. A
// versioned native window makes its stores indivisible to call-boundary
// subscribers. No window spans a child, a rebind or a protection change.
struct Inputs {
    const Owner& owner;
    Word first,end,output{},output_bytes=sizeof(Vector);
    bool valid=true;

    template<class T=Word>
    T read(Word base,std::uint64_t delta=0) {
        T result{};
        if(!valid)return result;
        const auto at=std::uint64_t(base)+delta,last=at+sizeof(T);
        if(last>0x100000000ull || (at<end && last>first) ||
           (output && at<std::uint64_t(output)+output_bytes && last>output)) {
            valid=false;
            return result;
        }
        if(auto bytes=owner.bank.try_read_view(Word(at),sizeof(T)))
            std::memcpy(&result,bytes->data(),sizeof(T));
        else valid=false;
        return result;
    }
};
struct Writes {
    SourceRuntimeNativeWriteWindow& window;
    void byte(Word at,Word value) const noexcept {
        const auto narrow=std::byte(value&255u);
        if(!window.store(at,std::span(&narrow,1)))std::terminate();
    }
    void word(Word at,Word value) const noexcept {
        // All offsets are compile-time bounded by the admitted scratch
        // and vector result. No callback-free rejection can occur here.
        if(!window.store(at,std::as_bytes(std::span(&value,1))))std::terminate();
    }
    void vector(Word at,const Vector& v) const noexcept {
        word(at,v.x);word(at+4,v.y);word(at+8,v.z);
    }
};
inline __m128 lane(Word value) noexcept {
    return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<int>(value)));
}
inline Word bits(__m128 value) noexcept {return Word(_mm_cvtsi128_si32(_mm_castps_si128(value)));}
inline long double square(Word value) {
    const auto x=math::ext(math::f(value));
    return math::mul(x,x);
}
inline Word low_byte(Word value,Word low) noexcept {return (value&~255u)|(low&255u);}

template<class State>
bool available(const Owner& owner,const State& s,Word top,Word depth,Word first,Word last) {
    Word* cursor{};
    const auto* policy=s.live_instruction_cursor();
    return policy && s.has_literal_service_sites(*policy) && &s.memory==&owner.bank &&
           !s.observe && !s.active_mmx && s.fp.count<=3u &&
           top>=owner.low && top-owner.low>=depth && top<=owner.high && !(top&3u) &&
           native_object_tick_detail::admitted(s,first,last,cursor) && cursor==&owner.cursor;
}
} // namespace halo2::native_motion_storage
