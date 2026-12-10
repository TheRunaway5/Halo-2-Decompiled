#pragma once

#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_damage_amount {

// The authored range samples one primary RNG word. Keep its publication
// separate from the x87 conversion and the completed spill notification.
template<class State, class ObservePc>
void sample_bounds(State &state, ObservePc &observe_pc) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    native_raw_x87_detail::Scope scope{state};
    enum Register { eax, ecx, edx, ebx, esp };
    auto &gp = state.gp;
    auto &flags = state.flags;
    const bool update = state.image == SourcePhysicsContactImage::TitleUpdate15;
    const auto mark = [&](std::uint32_t actual) {
        const auto pc = observe_pc(actual - 0xf50u, actual);
        if (state.services.instruction)
            scope.io([&] { state.services.instruction(pc); });
        return pc;
    };
    const auto read = [&](std::uint32_t pc, std::uint32_t address) {
        mark(pc);
        std::uint32_t value{};
        scope.io([&] { value = physics_step_detail::r(state.memory, address, 4); });
        return value;
    };
    const auto write = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        const auto observed = mark(pc);
        scope.io([&] { physics_step_detail::w(state.memory, state.observe, observed, address, 4, value); });
    };

    gp[edx] = read(0xdc0c7u, update ? 0x4f3cd8u : 0x4ee9d8u);
    const auto upper = read(0xdc0cdu, gp[ecx] + 0x14u);
    scope.require_capacity(1);
    asm volatile("flds %0" :: "m"(upper) : "memory", "st");
    gp[eax] = read(0xdc0d0u, gp[edx]);
    const auto lower = read(0xdc0d2u, gp[ecx] + 0x10u);
    scope.require_capacity(1);
    asm volatile("flds %0" :: "m"(lower) : "memory", "st");
    mark(0xdc0d5u);
    gp[eax] = flags.product(gp[eax], 0x19660du);
    mark(0xdc0dbu);
    gp[eax] = flags.plus(gp[eax], 0x3c6ef35fu, 4);
    write(0xdc0e0u, gp[edx], gp[eax]);
    mark(0xdc0e2u);
    gp[eax] = flags.right(gp[eax], 16, 4, false);
    mark(0xdc0e5u);
    flags.logic(gp[eax], 4);
    write(0xdc0e7u, gp[esp] + 8u, gp[eax]);
    const auto integer = read(0xdc0ebu, gp[esp] + 8u);
    scope.require_capacity(1);
    asm volatile("fildl %0" :: "m"(integer) : "memory", "st");
    // SHR leaves a zero-extended high word, so the original JGE always skips
    // the signed-to-unsigned correction after testing that word.
    mark(0xdc0efu);
    const auto random_scale = read(0xdc0f7u, update ? 0x46a160u : 0x4650c0u);
    asm volatile("fmuls %0" :: "m"(random_scale) : "memory", "st");
    mark(0xdc0fdu);
    asm volatile("fxch %%st(2)" ::: "memory", "st", "st(1)", "st(2)");
    mark(0xdc0ffu);
    asm volatile("fsub %%st(1), %%st(0)" ::: "memory", "st");
    mark(0xdc101u);
    asm volatile("fmulp %%st, %%st(2)" ::: "memory", "st", "st(1)", "st(2)");
    mark(0xdc103u);
    asm volatile("fxch %%st(1)" ::: "memory", "st", "st(1)");
    mark(0xdc105u);
    asm volatile("fadd %%st(1), %%st(0)" ::: "memory", "st");

    const auto spill_site = mark(0xdc107u);
    const auto spill = scope.stage_single(true);
    const auto destination = gp[esp] + 8u;
    const auto bits = std::bit_cast<std::array<std::byte, 4>>(spill.bits);
    SourcePhysicsContactRecordStore event{spill_site, destination, {}, {}};
    const bool record_store = bool(state.observe);
    if (record_store)
        scope.io([&] {
            event.before.resize(4);
            state.memory.read(destination, event.before);
            event.written.assign(bits.begin(), bits.end());
        });
    scope.io([&] { state.memory.write(destination, bits); });
    scope.commit(spill);
    if (record_store && state.observe)
        scope.io([&] { state.observe(event); });

    state.xmm[0] = _mm_set_ss(physics_step_detail::f(read(0xdc10bu, destination)));
    mark(0xdc111u);
    asm volatile("fstp %%st(0)" ::: "memory", "st");
#else
    (void)state;
    (void)observe_pc;
    throw std::runtime_error("Required original damage sampler x87 backend unavailable");
#endif
}

} // namespace halo2::native_tu15_damage_amount
