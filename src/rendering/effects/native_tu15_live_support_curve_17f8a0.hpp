#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_frame_curve_remainder.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/effects/native_tu15_curve_table_sample_systems.hpp"
#include <cstdlib>

namespace halo2::native_live_support_curve_detail {
using namespace native_object_tick_detail::boundary;
using Cursor = SourcePhysicsContactRuntimeServices::InstructionCursor;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace curve = native_curve_table_sample;

constexpr std::uint32_t entry = 0x17f8a0u;
constexpr std::uint32_t last = 0x17f98fu;
constexpr std::uint32_t done = 1u;

struct Resume {
    std::uint32_t pc;
};

template<class State>
void push_single(State &state, std::uint32_t bits) {
    state.fp.push(native_live_support::x87::load_single(bits));
}

template<class State>
void push_double(State &state, std::uint64_t bits) {
    const auto value = std::bit_cast<double>(bits);
    long double widened;
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    asm volatile("fldl %1\n\tfstpt %0" : "=m"(widened) : "m"(value) : "st");
#else
    widened = static_cast<long double>(value);
#endif
    state.fp.push(widened);
}

template<class State>
void store_index(State &state, std::uint32_t address) {
    using namespace physics_contact_runtime_detail;
    const auto initial = source_x87_exception_flags();
    const auto rounded = native_live_support::x87::store_int32(state.fp.st(0));
    const auto produced = source_x87_exception_flags();
    if (produced != initial)
        source_load_x87_exception_flags(initial);
    native_two_bone_solve::store_and_commit(state, 0x17f90au, address, std::uint32_t(rounded.bits), [&] {
        if (produced != initial)
            source_load_x87_exception_flags(produced | source_x87_exception_flags());
        state.fp.status = (state.fp.status & ~0x200u) | (rounded.rounded_up ? 0x200u : 0u);
        state.fp.pop();
    });
}

template<class State>
class Sampler {
    State &state;
    const Cursor *cursor;
    decltype(State::gp) &gp = state.gp;
    decltype(State::flags) &flags = state.flags;
    decltype(State::xmm) &xmm = state.xmm;

    void at(std::uint32_t pc) const {
        if (cursor)
            *cursor->position = pc;
    }

    void recheck(std::uint32_t next) const {
        if (cursor ? (cursor->first_trace && *cursor->first_trace) ||
                         (cursor->second_trace && *cursor->second_trace)
                   : bool(state.services.instruction))
            throw Resume{next};
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

    __m128 scalar(std::uint32_t pc, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(pc, address))));
    }

    std::uint32_t local(unsigned offset) const { return gp[esp] + offset; }

    void store_scaled(std::uint32_t pc, std::uint32_t next) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, local(4), 4, native_tu15_leaves::low_bits(xmm[0]));
        recheck(next);
    }

    static std::uint32_t signed_word(std::uint32_t value) {
        return std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }

    void clamp_input() {
        xmm[1] = _mm_setzero_ps();
        gp[esp] = flags.minus(gp[esp], curve::frame_size, 4);
        flags.scalar_compare(xmm[1], xmm[0], false);
        if (flags.cf || flags.zf) {
            xmm[1] = scalar(0x17f8abu, curve::one_const_addr);
            recheck(0x17f8b3u);
            flags.scalar_compare(xmm[0], xmm[1], false);
        }
        if (!flags.cf && !flags.zf)
            xmm[0] = xmm[1];
    }

    template<class ReadWide, class Remainder>
    void divide_scaled_input(ReadWide read_wide, Remainder remainder) {
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0x17f8c4u, curve::lut_max_index_f32_addr));
        recheck(0x17f8ccu);
        at(0x17f8ccu);
        native_two_bone_solve::push_word(state, 0x17f8ccu, gp[esi]);
        recheck(0x17f8cdu);
        gp[esi] = signed_word(gp[eax]);
        store_scaled(0x17f8d0u, 0x17f8d6u);
        gp[esi] = flags.shift(gp[esi], curve::lut_shift, 4);
        push_single(state, read(0x17f8d9u, local(4)));
        recheck(0x17f8ddu);
        gp[esi] = flags.plus(gp[esi], curve::lut_table_base, 4);
        at(0x17f8e3u);
        push_double(state, read_wide(state.memory, curve::fmod_divisor_f64_addr));
        recheck(0x17f8e9u);
        at(0x17f8e9u);
        native_two_bone_solve::push_word(state, 0x17f8e9u, 0x17f8eeu);
        using native_frame_curve_remainder::Sample;
        if (!native_frame_curve_remainder::reduce(state, Sample::transition, cursor ? cursor->position : nullptr))
            remainder(state);
        recheck(0x17f8eeu);
    }

    void calculate_table_index() {
        xmm[0] = scalar(0x17f8eeu, local(4));
        recheck(0x17f8f4u);
        xmm[0] = _mm_sub_ss(xmm[0], scalar(0x17f8f4u, curve::half_const_addr));
        recheck(0x17f8fcu);
        at(0x17f8fcu);
        native_two_bone_solve::x87::store_pop(state, 0x17f8fcu, local(0xc));
        recheck(0x17f900u);
        store_scaled(0x17f900u, 0x17f906u);
        push_single(state, read(0x17f906u, local(4)));
        recheck(0x17f90au);
        at(0x17f90au);
        store_index(state, local(8));
        recheck(0x17f90eu);
        gp[eax] = read(0x17f90eu, local(8));
        recheck(0x17f912u);
        flags.minus(state.reg(eax, 2), curve::lut_last_index, 2);
        xmm[3] = scalar(0x17f916u, curve::one_const_addr);
        recheck(0x17f91eu);
    }

    void sample() {
        if (flags.zf) {
            gp[eax] = read(0x17f920u, gp[esi] + curve::lut_last_index, 1);
            recheck(0x17f927u);
            xmm[0] = _mm_cvtsi32_ss(xmm[0], std::bit_cast<std::int32_t>(gp[eax]));
            xmm[0] = ordered_mul_ss(xmm[0], scalar(0x17f92bu, curve::inv_255_const_addr));
            recheck(0x17f933u);
            return;
        }

        xmm[1] = scalar(0x17f935u, curve::inv_255_const_addr);
        recheck(0x17f93du);
        xmm[2] = scalar(0x17f93du, local(0xc));
        recheck(0x17f943u);
        gp[ecx] = signed_word(gp[eax]);
        gp[edx] = read(0x17f946u, gp[ecx] + gp[esi], 1);
        recheck(0x17f94au);
        gp[eax] = gp[ecx] + gp[esi];
        gp[eax] = read(0x17f94du, gp[eax] + 1u, 1);
        recheck(0x17f951u);

        xmm[0] = ordered_mul_ss(_mm_cvtsi32_ss(xmm[0], std::bit_cast<std::int32_t>(gp[edx])), xmm[1]);
        xmm[4] = _mm_sub_ss(xmm[3], xmm[2]);
        xmm[0] = ordered_mul_ss(xmm[0], xmm[4]);
        xmm[4] = ordered_mul_ss(_mm_cvtsi32_ss(xmm[4], std::bit_cast<std::int32_t>(gp[eax])), xmm[1]);
        xmm[4] = ordered_mul_ss(xmm[4], xmm[2]);
        xmm[0] = ordered_add_ss(xmm[0], xmm[4]);
    }

    std::uint32_t clamp_sample() {
        xmm[1] = _mm_setzero_ps();
        flags.scalar_compare(xmm[1], xmm[0], false);
        at(0x17f97au);
        gp[esi] = state.pop();
        recheck(0x17f97bu);
        if (!flags.cf && !flags.zf) {
            xmm[0] = xmm[1];
            return 0x17f983u;
        }
        flags.scalar_compare(xmm[0], xmm[3], false);
        if (!flags.cf && !flags.zf)
            xmm[0] = xmm[3];
        return last;
    }

public:
    Sampler(State &state, const Cursor *cursor) : state(state), cursor(cursor) {}

    template<class ReadWide, class Remainder>
    void run(ReadWide read_wide, Remainder remainder) {
        clamp_input();
        flags.logic(state.reg(eax, 2), 2);
        auto return_pc = last;
        if (!flags.zf) {
            divide_scaled_input(read_wide, remainder);
            calculate_table_index();
            sample();
            return_pc = clamp_sample();
        }
        gp[esp] = flags.plus(gp[esp], curve::frame_size, 4);
        at(return_pc);
        (void)state.pop();
    }
};

template<class State, class ReadWide, class Remainder>
std::uint32_t bridge(State &s, ReadWide read_wide, Remainder remainder) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_LIVE_SUPPORT_CURVE_17F8A0");
        return value && *value;
    }();
    if (reference || s.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    if (s.reg(eax, 2) && (s.active_mmx || s.fp.count > 6u))
        return 0;
    const auto *cursor = s.immutable_cursor.cursor;
    if (s.services.instruction) {
        if (!cursor || (cursor->first_trace && *cursor->first_trace) ||
            (cursor->second_trace && *cursor->second_trace) || (s.observe && !cursor->observation_only_stores))
            return 0;
        for (const auto pc : cursor->service_sites)
            if (pc >= entry && pc <= last)
                return 0;
    }
    try {
        Sampler<State>(s, cursor).run(read_wide, remainder);
        return done;
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_live_support_curve_detail
