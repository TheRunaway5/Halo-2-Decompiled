#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_combat_action_melee_result {
using native_tu15_weapon_reload::Frame;
using native_tu15_leaves::ordered_difference_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

template<class State>
bool enabled(State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_MELEE_RESULT_E8110");
        return value && *value;
    }();
    return !reference && state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx;
}

template<class State>
class Selection {
    State &state;
    Frame<State> frame{state};
    decltype(Frame<State>::gp) gp = frame.gp;
    decltype(Frame<State>::flags) flags = frame.flags;
    decltype(State::xmm) &xmm = state.xmm;

    std::uint32_t stack(std::uint32_t offset) const { return gp[esp] + offset; }

    __m128 scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(frame.read(site, address))));
    }

    void restore(std::uint32_t ebp_pc, std::uint32_t ebx_pc, std::uint32_t adjust_pc, std::uint32_t return_pc) {
        frame.pop(ebp_pc, ebp);
        frame.pop(ebx_pc, ebx);
        frame.at(adjust_pc);
        gp[esp] = flags.plus(gp[esp], 0x18u, 4);
        frame.finish(return_pc, 8);
    }

    void first(std::uint32_t esi_pc, std::uint32_t store_pc, std::uint32_t eax_pc,
               std::uint32_t ebp_pc, std::uint32_t ebx_pc, std::uint32_t adjust_pc, std::uint32_t return_pc) {
        frame.pop(esi_pc, esi);
        frame.store(store_pc, stack(0x24u), 4, gp[ebp]);
        frame.at(eax_pc);
        gp[eax] = gp[ebp];
        restore(ebp_pc, ebx_pc, adjust_pc, return_pc);
    }

    void second() {
        frame.store(0xe8286u, stack(0x28u), 4, gp[esi]);
        rejected();
    }

    bool compare_yaw() {
        xmm[2] = scalar(0xe822cu, stack(0xcu));
        frame.at(0xe8232u);
        xmm[0] = _mm_setzero_ps();
        frame.at(0xe8235u);
        flags.scalar_compare(xmm[2], xmm[0], false);
        frame.at(0xe8238u);
        if (flags.cf) {
            frame.at(0xe823fu);
            xmm[1] = xmm[0];
            frame.at(0xe8242u);
            xmm[1] = ordered_difference_ss(xmm[1], xmm[2]);
        } else {
            frame.at(0xe823au);
            xmm[1] = xmm[2];
            frame.at(0xe823du);
        }

        xmm[2] = scalar(0xe8246u, stack(0x18u));
        frame.at(0xe824cu);
        flags.scalar_compare(xmm[2], xmm[0], false);
        frame.at(0xe824fu);
        if (flags.cf) {
            frame.at(0xe8256u);
            xmm[0] = ordered_difference_ss(xmm[0], xmm[2]);
        } else {
            frame.at(0xe8251u);
            xmm[0] = xmm[2];
            frame.at(0xe8254u);
        }
        frame.at(0xe825au);
        flags.scalar_compare(xmm[0], xmm[1], false);
        frame.at(0xe825du);
        return !flags.cf && !flags.zf;
    }

    void both_passed() {
        xmm[0] = scalar(0xe820eu, 0x456914u);
        xmm[1] = scalar(0xe8216u, stack(0x14u));
        frame.at(0xe821cu);
        flags.scalar_compare(xmm[0], xmm[1], false);
        xmm[2] = scalar(0xe821fu, stack(0x20u));
        frame.at(0xe8225u);
        if (!flags.cf && !flags.zf) {
            frame.at(0xe8227u);
            flags.scalar_compare(xmm[0], xmm[2], false);
            frame.at(0xe822au);
            if (!flags.cf && !flags.zf) {
                if (compare_yaw())
                    first(0xe825fu, 0xe8260u, 0xe8264u, 0xe8266u, 0xe8267u, 0xe8268u, 0xe826bu);
                else
                    second();
                return;
            }
        }

        frame.at(0xe826eu);
        flags.scalar_compare(xmm[2], xmm[1], false);
        frame.at(0xe8271u);
        if (flags.cf || flags.zf)
            second();
        else
            first(0xe8273u, 0xe8274u, 0xe8278u, 0xe827au, 0xe827bu, 0xe827cu, 0xe827fu);
    }

public:
    explicit Selection(State &s) : state(s) {}

    void rejected() {
        gp[eax] = frame.read(0xe828au, stack(0x28u));
        frame.pop(0xe828eu, esi);
        restore(0xe828fu, 0xe8290u, 0xe8291u, 0xe8294u);
    }

    void compare() {
        state.set(ecx, frame.read(0xe8202u, stack(0x2cu), 1), 1, 0);
        frame.at(0xe8206u);
        flags.logic(state.reg(ecx, 1, 0), 1);
        frame.at(0xe8208u);
        if (flags.zf) {
            frame.at(0xe8282u);
            flags.logic(state.reg(eax, 1, 0), 1);
            frame.at(0xe8284u);
            if (flags.zf)
                rejected();
            else
                second();
            return;
        }

        frame.at(0xe820au);
        flags.logic(state.reg(eax, 1, 0), 1);
        frame.at(0xe820cu);
        if (flags.zf)
            first(0xe8273u, 0xe8274u, 0xe8278u, 0xe827au, 0xe827bu, 0xe827cu, 0xe827fu);
        else
            both_passed();
    }
};

template<class State>
bool compare(State &state) {
    if (!enabled(state) || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
        return false;
    Selection<State>(state).compare();
    return true;
}

template<class State>
bool rejected(State &state) {
    if (!enabled(state))
        return false;
    Selection<State>(state).rejected();
    return true;
}
} // namespace halo2::native_combat_action_melee_result
