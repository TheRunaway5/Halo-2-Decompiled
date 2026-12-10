#pragma once

#include "physics/runtime/physics_step_internal.hpp"
#include <utility>

namespace halo2::native_tu15_melee_local_damage {

// D2180 owns the melee request and chooses its recipient. Dispatch runs the
// actual damage, collision, and bookkeeping owners against the prepared ABI.
template<class State, class Dispatch>
class MeleeLocalDamage {
public:
    MeleeLocalDamage(State &state, Dispatch dispatch)
        : state_(state), dispatch_(std::move(dispatch)) {}

    void execute() {
        initialize_request();
        stage_impact();
        if (flags().zf) {
            submit_bsp_damage();
        } else {
            notify_equipment();
            submit_object_damage();
            mark(0xd22feu);
        }
        finish();
    }

private:
    enum Register { eax, ecx, edx, ebx, esp, ebp, esi, edi };
    static constexpr std::uint32_t none = 0xffffffffu;
    static constexpr std::uint32_t request = 0x14u;
    static constexpr std::uint32_t local_size = 0xf8u;
    static constexpr std::uint32_t object_headers = 0x4ecbd0u;

    State &state_;
    Dispatch dispatch_;

    auto &gp() { return state_.gp; }
    auto &flags() { return state_.flags; }
    auto &xmm0() { return state_.xmm[0]; }
    void mark(std::uint32_t pc) { state_.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t address, unsigned size = 4) {
        return physics_step_detail::r(state_.memory, address, size);
    }
    std::uint32_t stack(std::uint32_t offset) { return read(gp()[esp] + offset); }
    void write_stack(std::uint32_t pc, std::uint32_t offset, std::uint32_t value, unsigned size = 4) {
        mark(pc);
        physics_step_detail::w(state_.memory, state_.observe, pc, gp()[esp] + offset, size, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        mark(pc);
        state_.push(pc, value);
    }
    void pop(std::uint32_t pc, Register destination) {
        mark(pc);
        gp()[destination] = state_.pop();
    }
    void call(std::uint32_t site, std::uint32_t resume, std::uint32_t entry) {
        push(site, resume);
        dispatch_(state_, entry, site);
    }

    void initialize_request() {
        mark(0xd2180u);
        gp()[esp] = flags().minus(gp()[esp], local_size, 4);
        mark(0xd2186u);
        gp()[ecx] = read(object_headers);
        mark(0xd218cu);
        gp()[edx] = read(gp()[ecx] + 0x44u);
        push(0xd218fu, gp()[ebx]);
        push(0xd2190u, gp()[ebp]);
        mark(0xd2191u);
        gp()[ebp] = stack(0x10cu);
        push(0xd2198u, gp()[esi]);
        push(0xd2199u, gp()[edi]);
        mark(0xd219au);
        gp()[edi] = stack(0x10cu);
        mark(0xd21a1u);
        gp()[eax] = gp()[edi];
        mark(0xd21a3u);
        gp()[eax] = flags().logic(gp()[eax] & 0xffffu, 4);
        mark(0xd21a8u);
        gp()[eax] *= 3u;
        mark(0xd21abu);
        gp()[esi] = read(gp()[edx] + gp()[eax] * 4u + 8u);
        mark(0xd21afu);
        gp()[eax] = stack(0x110u);
        push(0xd21b6u, gp()[eax]);
        mark(0xd21b7u);
        gp()[edx] = gp()[esp] + request;
        write_stack(0xd21bbu, 0x90u, none, 2);
        call(0xd21c5u, 0xd21cau, 0xd8bb0u);

        mark(0xd21cau);
        gp()[ebx] = stack(request);
        mark(0xd21ceu);
        state_.set(ecx, read(gp()[ebp] + 0x18u, 1), 1, 0);
        write_stack(0xd21d1u, 0x94u, gp()[ecx], 1);
        write_stack(0xd21d8u, 0x28u, gp()[edi]);
        mark(0xd21dcu);
        gp()[ebx] = flags().logic(gp()[ebx] | 1u, 4);
        write_stack(0xd21dfu, request, gp()[ebx]);
        mark(0xd21e3u);
        gp()[edx] = read(gp()[esi] + 0x28u);
        mark(0xd21e6u);
        gp()[ecx] = gp()[esp] + 0x18u;
        write_stack(0xd21eau, 0x2cu, gp()[edx]);
        mark(0xd21eeu);
        gp()[eax] = read(gp()[esi] + 0x2cu);
        push(0xd21f1u, gp()[ecx]);
        push(0xd21f2u, gp()[edi]);
        write_stack(0xd21f3u, 0x38u, gp()[eax]);
        call(0xd21f7u, 0xd21fcu, 0xd8c20u);

        push(0xd21fcu, 1);
        push(0xd21feu, 0x4000095u);
        push(0xd2203u, gp()[edi]);
        mark(0xd2204u);
        state_.set(ecx, flags().logic(0, 1), 1, 0);
        mark(0xd2206u);
        gp()[ebx] = gp()[esp] + 0xa4u;
        call(0xd220du, 0xd2212u, 0xbad60u);
    }

    void stage_impact() {
        // The marker transform supplies the impact origin. Keep the three
        // reads ahead of the writes and retain the repeated object-vector reads.
        mark(0xd2212u);
        gp()[edx] = stack(0xf8u);
        mark(0xd2219u);
        gp()[eax] = stack(0xfcu);
        mark(0xd2220u);
        gp()[ecx] = stack(0x100u);
        write_stack(0xd2227u, 0x34u, gp()[edx]);
        write_stack(0xd222bu, 0x38u, gp()[eax]);
        write_stack(0xd222fu, 0x3cu, gp()[ecx]);
        mark(0xd2233u);
        gp()[edx] = gp()[esi] + 0x30u;
        mark(0xd2236u);
        gp()[eax] = read(gp()[edx]);
        write_stack(0xd2238u, 0x40u, gp()[eax]);
        mark(0xd223cu);
        gp()[ecx] = read(gp()[edx] + 4u);
        write_stack(0xd223fu, 0x44u, gp()[ecx]);
        mark(0xd2243u);
        gp()[edx] = read(gp()[edx] + 8u);
        mark(0xd2246u);
        xmm0() = _mm_set_ss(physics_step_detail::f(read(gp()[ebp] + 0x14u)));
        mark(0xd224bu);
        gp()[eax] = gp()[esi] + 0x168u;
        write_stack(0xd2251u, 0x48u, gp()[edx]);
        mark(0xd2255u);
        gp()[ecx] = gp()[eax];
        mark(0xd2257u);
        gp()[edx] = read(gp()[ecx]);
        write_stack(0xd2259u, 0x4cu, gp()[edx]);
        mark(0xd225du);
        gp()[edx] = read(gp()[ecx] + 4u);
        write_stack(0xd2260u, 0x50u, gp()[edx]);
        mark(0xd2264u);
        gp()[ecx] = read(gp()[ecx] + 8u);
        write_stack(0xd2267u, 0x54u, gp()[ecx]);
        mark(0xd226bu);
        gp()[edx] = read(gp()[eax]);
        write_stack(0xd226du, 0x58u, gp()[edx]);
        mark(0xd2271u);
        gp()[ecx] = read(gp()[eax] + 4u);
        write_stack(0xd2274u, 0x5cu, gp()[ecx]);
        mark(0xd2278u);
        gp()[edx] = read(gp()[eax] + 8u);
        mark(0xd227bu);
        state_.set(eax, read(gp()[ebp] + 0x10u, 2), 2, 0);
        write_stack(0xd227fu, 0x8cu, gp()[eax], 2);
        mark(0xd2287u);
        gp()[eax] = read(gp()[ebp]);
        mark(0xd228au);
        flags().minus(gp()[eax], none, 4);
        write_stack(0xd228du, 0x60u, gp()[edx]);
        write_stack(0xd2291u, 0x64u, physics_step_detail::u(_mm_cvtss_f32(xmm0())));
        mark(0xd2297u);
    }

    void notify_equipment() {
        mark(0xd2299u);
        gp()[ecx] = read(object_headers);
        mark(0xd229fu);
        gp()[edx] = read(gp()[ecx] + 0x44u);
        mark(0xd22a2u);
        gp()[ecx] = gp()[eax];
        mark(0xd22a4u);
        gp()[ecx] = flags().logic(gp()[ecx] & 0xffffu, 4);
        mark(0xd22aau);
        gp()[ecx] *= 3u;
        mark(0xd22adu);
        gp()[ecx] = read(gp()[edx] + gp()[ecx] * 4u + 8u);
        mark(0xd22b1u);
        flags().minus(read(gp()[ecx] + 0xaau, 1), 7u, 1);
        mark(0xd22b8u);
        if (!flags().zf) return;

        mark(0xd22bau);
        gp()[ecx] = gp()[eax];
        mark(0xd22bcu);
        gp()[ecx] = flags().logic(gp()[ecx] & 0xffffu, 4);
        mark(0xd22c2u);
        gp()[ecx] *= 3u;
        mark(0xd22c5u);
        gp()[edx] = read(gp()[edx] + gp()[ecx] * 4u + 8u);
        mark(0xd22c9u);
        flags().logic(read(gp()[edx] + 0x1ccu, 1) & 0x20u, 1);
        mark(0xd22d0u);
        if (flags().zf) return;
        mark(0xd22d2u);
        xmm0() = _mm_set_ss(physics_step_detail::f(read(0x46a0d0u)));
        mark(0xd22dau);
        gp()[edi] = gp()[eax];
        call(0xd22dcu, 0xd22e1u, 0x10c420u);
        mark(0xd22e1u);
        gp()[edi] = stack(0x10cu);
    }

    void submit_object_damage() {
        mark(0xd22e8u);
        gp()[eax] = read(gp()[ebp]);
        push(0xd22ebu, 0);
        push(0xd22edu, none);
        push(0xd22efu, none);
        push(0xd22f1u, none);
        push(0xd22f3u, gp()[eax]);
        mark(0xd22f4u);
        gp()[ecx] = gp()[esp] + 0x24u;
        push(0xd22f8u, gp()[ecx]);
        call(0xd22f9u, 0xd22feu, 0xda0d0u);
    }

    void submit_bsp_damage() {
        mark(0xd2300u);
        gp()[eax] = read(gp()[ebp] + 4u);
        mark(0xd2303u);
        flags().minus(gp()[eax], none, 4);
        mark(0xd2306u);
        if (flags().zf) return;
        mark(0xd2308u);
        gp()[edx] = read(gp()[ebp] + 0xcu);
        push(0xd230bu, gp()[edx]);
        mark(0xd230cu);
        gp()[ecx] = gp()[esp] + request;
        push(0xd2310u, gp()[ecx]);
        push(0xd2311u, gp()[eax]);
        mark(0xd2312u);
        gp()[eax] = read(gp()[ebp] + 8u);
        call(0xd2315u, 0xd231au, 0x186ed0u);
    }

    void finish() {
        push(0xd231au, 0);
        mark(0xd231cu);
        gp()[eax] = gp()[edi];
        call(0xd231eu, 0xd2323u, 0xc7c20u);
        pop(0xd2323u, edi);
        pop(0xd2324u, esi);
        pop(0xd2325u, ebp);
        pop(0xd2326u, ebx);
        mark(0xd2327u);
        gp()[esp] = flags().plus(gp()[esp], local_size, 4);
        mark(0xd232du);
        state_.pop();
        gp()[esp] += 12u;
    }
};

} // namespace halo2::native_tu15_melee_local_damage
