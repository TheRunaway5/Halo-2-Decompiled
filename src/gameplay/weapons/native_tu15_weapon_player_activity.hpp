#pragma once

#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain.hpp"

namespace halo2::native_tu15_weapon_player_activity {

struct OutputSites {
    std::uint32_t argument, push_state, push_argument, push_player;
    std::uint32_t call, restore, release, complete;
};

template<class State, class Dispatch> struct Activity {
    State &state;
    Dispatch &dispatch;
    void at(std::uint32_t pc) { state.instruction_literal(pc); }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4u) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

    void write(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        state.push(pc, value);
    }

    void notify(OutputSites sites) {
        auto &g = state.gp;
        g[2] = read(sites.argument, g[4] + 0x10u);
        push(sites.push_state, g[6]);
        push(sites.push_argument, g[2]);
        push(sites.push_player, g[7]);
        push(sites.call, sites.restore);
        dispatch(state, 0x16b736u, sites.call);
        at(sites.restore); g[3] = state.pop();
        at(sites.release); g[4] = state.flags.plus(g[4], 8u, 4u);
        at(sites.complete); state.pop(); g[4] += 4u;
    }

    void render_activity(std::uint32_t start, std::uint32_t activity) {
        auto &g = state.gp;
        auto &flags = state.flags;
        at(start); g[1] = g[6];
        at(start + 2u); g[1] = flags.minus(0, g[1], 4u);
        at(start + 4u); g[1] = flags.borrow(g[1], g[1], 4u);
        at(start + 6u); g[1] = flags.logic(g[1] & 3u, 4u);
        at(start + 9u); g[1] = flags.plus(g[1], activity, 4u);
        push(start + 12u, g[0]);
        push(start + 13u, start + 18u);
        dispatch(state, 0xe8e10u, start + 13u);
        notify({start + 18u, start + 22u, start + 23u, start + 24u,
                start + 25u, start + 30u, start + 31u, start + 34u});
    }

    struct TimerSites {
        std::uint32_t bank, tick_rate, convert, scale, single, load, round, rounded, publish;
        unsigned tick_reg, bank_reg, scratch, result, field;
    };

    void write_timer(TimerSites sites) {
        auto &g = state.gp;
        auto &fp = state.fp;
        auto &scalar = state.xmm[0];
        g[sites.bank_reg] = read(sites.bank, 0x51df54u);
        const auto rate = std::int16_t(read(sites.tick_rate, g[sites.bank_reg] + 2u, 2u));
        g[sites.tick_reg] = std::uint32_t(std::int32_t(rate));
        at(sites.convert); scalar = _mm_cvtsi32_ss(scalar, rate);
        const auto duration = physics_step_detail::f(read(sites.scale, 0x456918u));
        scalar = _mm_mul_ss(scalar, _mm_set_ss(duration));
        write(sites.single, g[4] + sites.scratch, 4u, physics_step_detail::u(_mm_cvtss_f32(scalar)));
        using namespace physics_contact_runtime_detail;
        fp.push(ext(physics_step_detail::f(read(sites.load, g[4] + sites.scratch))));
        fp.status &= ~0x200u;
        at(sites.round);
        const auto ticks = integer_spill(fp.st(0), fp.status);
        physics_step_detail::w(state.memory, state.observe, sites.round, g[4] + sites.result, 4u, ticks);
        fp.pop();
        const auto rounded = read(sites.rounded, g[4] + sites.result, 1u);
        state.set(sites.bank_reg, rounded, 1u, 0);
        write(sites.publish, g[0] + sites.field, 1u, rounded);
    }

    void weapon_timer() {
        auto &g = state.gp;
        auto &flags = state.flags;
        at(0xf0c8bu); g[0] = flags.logic(g[0] & 0xffffu, 4u);
        at(0xf0c90u); flags.logic(g[6], 4u);
        at(0xf0c92u); g[2] = g[0] * 3u;
        g[0] = read(0xf0c95u, 0x4ecbd0u);
        g[1] = read(0xf0c9au, g[0] + 0x44u);
        g[0] = read(0xf0c9du, g[1] + g[2] * 4u + 8u);
        at(0xf0ca1u);
        if (flags.zf) {
            write_timer({0xf0ca3u, 0xf0ca9u, 0xf0cadu, 0xf0cb1u, 0xf0cb9u, 0xf0cbfu,
                         0xf0cc3u, 0xf0cc7u, 0xf0ccbu, 1u, 2u, 4u, 8u, 0x1fau});
            notify({0xf0cd1u, 0xf0cd5u, 0xf0cd6u, 0xf0cd7u, 0xf0cd8u, 0xf0cddu, 0xf0cdeu, 0xf0ce1u});
            return;
        }
        write_timer({0xf0ce4u, 0xf0ceau, 0xf0ceeu, 0xf0cf2u, 0xf0cfau, 0xf0d00u,
                     0xf0d04u, 0xf0d08u, 0xf0d0cu, 2u, 1u, 8u, 4u, 0x1fbu});
        notify_default();
    }

    void notify_default() {
        notify({0xf0d12u, 0xf0d16u, 0xf0d17u, 0xf0d18u, 0xf0d19u, 0xf0d1eu, 0xf0d1fu, 0xf0d22u});
    }

    std::uint32_t select_route() {
        auto &g = state.gp;
        auto &flags = state.flags;
        constexpr std::uint32_t ordinary = 0xf0d12u;
        at(0xf0be0u); g[4] = flags.minus(g[4], 8u, 4u);
        at(0xf0be3u); flags.minus(g[7], 0xffffffffu, 4u);
        push(0xf0be6u, g[3]);
        at(0xf0be7u); g[3] = g[0];
        at(0xf0be9u);
        if (flags.zf) return ordinary;

        g[0] = read(0xf0befu, 0x4f54f0u);
        g[0] = read(0xf0bf4u, g[0] + g[7] * 4u + 12u);
        at(0xf0bf8u); flags.minus(g[0], 0xffffffffu, 4u);
        at(0xf0bfbu); state.set(1, !flags.zf, 1u, 0);
        at(0xf0bfeu); flags.logic(state.reg(1, 1u, 0), 1u);
        at(0xf0c00u);
        if (flags.zf) return ordinary;

        g[1] = read(0xf0c06u, 0x4f54f4u);
        g[2] = read(0xf0c0cu, g[1] + 0x44u);
        at(0xf0c0fu); g[0] = flags.logic(g[0] & 0xffffu, 4u);
        at(0xf0c14u); g[0] = flags.product(g[0], 0x21cu);
        g[0] = read(0xf0c1au, g[0] + g[2] + 0x2cu);
        at(0xf0c1eu); flags.minus(g[0], 0xffffffffu, 4u);
        at(0xf0c21u);
        if (flags.zf) return ordinary;

        at(0xf0c27u); g[1] = g[3] - 1u;
        at(0xf0c2au); flags.minus(g[1], 14u, 4u);
        at(0xf0c2du);
        if (!flags.cf && !flags.zf) return ordinary;
        g[1] = read(0xf0c33u, 0xf0d38u + g[1], 1u);
        return read(0xf0c3au, 0xf0d28u + g[1] * 4u);
    }

    void run() {
        switch (select_route()) {
        case 0xf0c41u: render_activity(0xf0c41u, 0x36u); return;
        case 0xf0c66u: render_activity(0xf0c66u, 0x38u); return;
        case 0xf0c8bu: weapon_timer(); return;
        case 0xf0d12u: notify_default(); return;
        default: throw std::runtime_error("Unknown TU1.5 player activity route");
        }
    }

    template<class Play> void present(Play play) {
        auto &g = state.gp;
        auto &flags = state.flags;
        at(0xe8e10u); g[4] = flags.minus(g[4], 0x20u, 4u);
        at(0xe8e13u); g[0] = flags.logic(0u, 4u);
        constexpr std::array sites{0xe8e15u, 0xe8e18u, 0xe8e1cu, 0xe8e20u,
                                   0xe8e24u, 0xe8e28u, 0xe8e2cu};
        for (std::size_t i = 0; i < sites.size(); ++i)
            write(sites[i], g[4] + std::uint32_t(i) * 4u, 4u, 0u);
        push(0xe8e30u, g[7]);
        write(0xe8e31u, g[4] + 0x20u, 4u, 0u);
        g[0] = read(0xe8e35u, g[4] + 0x28u);
        at(0xe8e39u); g[7] = g[4] + 4u;
        write(0xe8e3du, g[7], 4u, g[1]);
        push(0xe8e41u, 0xe8e46u);
        play(state);
        at(0xe8e46u); g[7] = state.pop();
        at(0xe8e47u); g[4] = flags.plus(g[4], 0x20u, 4u);
        at(0xe8e4au); state.pop(); g[4] += 4u;
    }

    template<class RecordHistory> void play_descriptor(RecordHistory record_history) {
        auto &g = state.gp;
        auto &flags = state.flags;
        push(0xe8e50u, g[1]);
        push(0xe8e51u, g[3]);
        push(0xe8e52u, g[6]);
        at(0xe8e53u); g[6] = g[0];
        g[0] = read(0xe8e55u, g[7]);
        g[3] = read(0xe8e57u, 0x473d28u + g[0] * 4u);
        at(0xe8e5eu); g[0] = g[6];
        if (!native_frame_wake_chain::transfer_live(state, 0xe8e60u, 0xe8e65u, g[0])) {
            push(0xe8e60u, 0xe8e65u);
            dispatch(state, 0xb9390u, 0xe8e60u);
        }
        push(0xe8e65u, g[7]);
        push(0xe8e66u, g[6]);
        const auto handler = read(0xe8e67u, g[3]);
        state.push(0xe8e67u, 0xe8e69u);
        dispatch(state, handler, 0xe8e67u);
        at(0xe8e69u); flags.minus(g[6], 0xffffffffu, 4u);
        at(0xe8e6cu); state.set(3, state.reg(0, 1u, 0), 1u, 0);
        write(0xe8e6eu, g[4] + 8u, 1u, state.reg(3, 1u, 0));
        at(0xe8e72u);
        if (!flags.zf) {
            g[2] = read(0xe8e74u, 0x4ecbd0u);
            g[0] = read(0xe8e7au, g[2] + 0x44u);
            at(0xe8e7du); g[6] = flags.logic(g[6] & 0xffffu, 4u);
            at(0xe8e83u); g[1] = g[6] * 3u;
            g[0] = read(0xe8e86u, g[0] + g[1] * 4u + 8u);
            g[0] = read(0xe8e8au, g[0] + 0x13cu);
            at(0xe8e90u); flags.minus(g[0], 0xffffffffu, 4u);
            at(0xe8e93u);
            if (!flags.zf) {
                g[1] = read(0xe8e95u, g[4] + 8u);
                g[2] = read(0xe8e99u, g[7]);
                push(0xe8e9bu, g[1]);
                push(0xe8e9cu, g[2]);
                push(0xe8e9du, 0xe8ea2u);
                record_history(state);
            }
        }
        at(0xe8ea2u); g[6] = state.pop();
        at(0xe8ea3u); state.set(0, state.reg(3, 1u, 0), 1u, 0);
        at(0xe8ea5u); g[3] = state.pop();
        at(0xe8ea6u); g[1] = state.pop();
        at(0xe8ea7u); state.pop();
    }

    template<class Play> void select_animation(Play animation) {
        auto &g = state.gp;
        auto &scalar = state.xmm[0];
        push(0xe9990u, g[1]);
        g[0] = read(0xe9991u, g[4] + 12u);
        g[0] = read(0xe9995u, g[0]);
        scalar = _mm_set_ss(physics_step_detail::f(read(0xe9997u, 0x46aa4cu)));
        g[1] = read(0xe999fu, 0xe9bb6u + g[0], 1u);
        write(0xe99a6u, g[4], 4u, physics_step_detail::u(_mm_cvtss_f32(scalar)));
        const auto blend_route = read(0xe99abu, 0xe9ba8u + g[1] * 4u);
        switch (blend_route) {
        case 0xe99b2u:
            at(0xe99b2u); scalar = _mm_setzero_ps();
            write(0xe99b5u, g[4], 4u, 0u);
            [[fallthrough]];
        case 0xe99bau:
            at(0xe99bau); g[1] = state.flags.logic(0u, 4u);
            at(0xe99bcu);
            break;
        case 0xe99beu:
            at(0xe99beu); g[1] = 3u;
            break;
        case 0u:
            state.required(0xe99abu, 0u, true);
            return;
        default: throw std::runtime_error("Unknown TU1.5 activity blend route");
        }

        g[2] = read(0xe99c3u, 0xe9c3eu + g[0], 1u);
        const auto entry = read(0xe99cau, 0xe9bf4u + g[2] * 4u);
        if (entry == 0u) {
            state.required(0xe99cau, 0u, true);
            return;
        }
        constexpr std::array names{0x06000006u, 0x06000007u, 0x09000004u, 0x09000005u,
                                    0x09000008u, 0x09000009u, 0x0b00053eu, 0x0b00053fu,
                                    0x0e00053cu, 0x0e00053du, 0x0e000540u, 0x0e000541u,
                                    0x0b00006du, 0x0a000066u, 0x08000071u, 0x1000067eu,
                                    0x0f00067fu, 0x0d000680u};
        const auto offset = entry - 0xe99d1u;
        if (offset % 26u != 0u || offset / 26u >= names.size())
            throw std::runtime_error("Unknown TU1.5 activity animation route");

        g[2] = read(entry, g[4]);
        push(entry + 3u, 0u);
        push(entry + 5u, g[2]);
        at(entry + 6u); g[0] = names[offset / 26u];
        push(entry + 11u, g[0]);
        g[0] = read(entry + 12u, g[4] + 20u);
        push(entry + 16u, g[0]);
        push(entry + 17u, entry + 22u);
        animation(state);
        at(entry + 22u); g[1] = state.pop();
        at(entry + 23u); state.pop(); g[4] += 8u;
    }

    template<class Record> void activity_history(Record record) {
        auto &g = state.gp;
        auto &flags = state.flags;
        g[1] = read(0x1efa70u, 0x4f54f4u);
        g[2] = read(0x1efa76u, g[1] + 0x44u);
        at(0x1efa79u); g[0] = flags.logic(g[0] & 0xffffu, 4u);
        at(0x1efa7eu); g[0] = flags.product(g[0], 0x21cu);
        at(0x1efa84u); g[0] = flags.plus(g[0], g[2], 4u);
        state.set(0, read(0x1efa86u, g[0] + 0x28u, 2u), 2u, 0);
        at(0x1efa8au); flags.minus(state.reg(0, 2u, 0), 0xffffu, 2u);
        at(0x1efa8eu);
        if (flags.zf) { at(0x1efaaau); state.pop(); g[4] += 8u; return; }
        at(0x1efa90u); g[2] = std::uint32_t(std::int32_t(std::int16_t(state.reg(0, 2u, 0))));
        g[0] = read(0x1efa93u, 0x52be64u);
        at(0x1efa98u); g[2] = flags.product(g[2], 0x1b0u);
        at(0x1efa9eu); g[0] += g[2] + 0x150u;
        at(0x1efaa5u); record(state);
    }
};

} // namespace halo2::native_tu15_weapon_player_activity
