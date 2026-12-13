#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_observed_segment_sphere {
inline constexpr std::uint32_t title_entry = 0x120fa0u;
inline constexpr std::uint32_t map_pack_entry = 0x11fd00u;

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace sse = native_bsp_surface_2d_detail;
inline constexpr unsigned eax = 0, ecx = 1, edx = 2, esp = 4;

template<std::uint32_t Entry = title_entry, bool Literal = true, class State>
void test(State &state) {
    static_assert(Entry == title_entry || Entry == map_pack_entry);
    native_object_tick_detail::boundary::Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &flags = state.flags;
    auto &start = state.gp[eax], &center = state.gp[ecx], &displacement = state.gp[edx];
    auto &stack = state.gp[esp];
    auto &x = state.xmm;
    const auto pc = [](std::uint32_t title_pc) { return Entry + (title_pc - title_entry); };
    const auto at = [&](std::uint32_t site) { port.at(pc(site)); };
    const auto read = [&](std::uint32_t site, std::uint32_t address) { return port.read(pc(site), address, 4); };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        port.store(pc(site), address, 4, value);
    };
    const auto scalar = [&](std::uint32_t pc, std::uint32_t address) {
        return sse::scalar(read(pc, address));
    };
    const auto finish = [&](std::uint32_t select, std::uint32_t cleanup, std::uint32_t ret,
                            unsigned width, bool accepted) {
        at(select);
        state.set(eax, accepted ? 1u : flags.logic(0u, width), width);
        at(cleanup);
        stack = flags.plus(stack, 12u, 4);
        at(ret);
        state.pop();
        stack += 4u;
    };
    const auto offset = [&](unsigned lane, unsigned component, std::uint32_t center_pc, std::uint32_t start_pc) {
        x[lane] = scalar(center_pc, center + component);
        x[lane] = sse::subtract(x[lane], scalar(start_pc, start + component));
    };

    offset(4, 4u, 0x120fa0u, 0x120fa5u);
    offset(5, 8u, 0x120faau, 0x120fafu);
    offset(3, 0u, 0x120fb4u, 0x120fb8u);
    at(0x120fbcu);
    x[6] = _mm_setzero_ps();
    at(0x120fbfu);
    x[2] = x[5];
    at(0x120fc2u);
    x[2] = sse::multiply(x[2], x[5]);
    at(0x120fc6u);
    x[0] = x[4];
    at(0x120fc9u);
    x[0] = sse::multiply(x[0], x[4]);
    at(0x120fcdu);
    x[2] = sse::add(x[2], x[0]);
    at(0x120fd1u);
    x[0] = x[3];
    at(0x120fd4u);
    x[0] = sse::multiply(x[0], x[3]);
    at(0x120fd8u);
    x[2] = sse::add(x[2], x[0]);
    x[0] = scalar(0x120fdcu, stack + 4u);
    at(0x120fe2u);
    x[1] = x[0];
    at(0x120fe5u);
    x[1] = sse::multiply(x[1], x[0]);
    at(0x120fe9u);
    stack = flags.minus(stack, 12u, 4);
    at(0x120fecu);
    x[2] = sse::subtract(x[2], x[1]);
    at(0x120ff0u);
    flags.scalar_compare(x[6], x[2], false);
    at(0x120ff3u);
    if (!flags.cf && !flags.zf) {
        finish(0x120ff5u, 0x120ff7u, 0x120ffau, 1u, true);
        return;
    }

    // Preserve the three scratch publications and reloads used to acquire
    // the segment displacement before testing whether the ray approaches.
    start = read(0x120ffdu, displacement);
    center = read(0x120fffu, displacement + 4u);
    displacement = read(0x121002u, displacement + 8u);
    store(0x121005u, stack + 8u, displacement);
    x[1] = scalar(0x121009u, stack + 8u);
    at(0x12100fu);
    x[0] = x[1];
    at(0x121012u);
    x[0] = sse::multiply(x[0], x[5]);
    store(0x121016u, stack + 4u, center);
    x[5] = scalar(0x12101au, stack + 4u);
    at(0x121020u);
    x[7] = x[5];
    at(0x121023u);
    x[7] = sse::multiply(x[7], x[4]);
    at(0x121027u);
    x[0] = sse::add(x[0], x[7]);
    store(0x12102bu, stack, start);
    x[4] = scalar(0x12102eu, stack);
    at(0x121033u);
    x[7] = x[4];
    at(0x121036u);
    x[7] = sse::multiply(x[7], x[3]);
    at(0x12103au);
    x[0] = sse::add(x[0], x[7]);
    at(0x12103eu);
    flags.scalar_compare(x[0], x[6], false);
    at(0x121041u);
    if (!flags.cf) {
        finish(0x121043u, 0x121045u, 0x121048u, 1u, false);
        return;
    }

    // Solve the intersection against the finite segment, keeping the
    // original scalar operation order and the discriminant's strict tests.
    at(0x12104bu);
    x[1] = sse::multiply(x[1], x[1]);
    at(0x12104fu);
    x[3] = x[5];
    at(0x121052u);
    x[3] = sse::multiply(x[3], x[5]);
    at(0x121056u);
    x[1] = sse::add(x[1], x[3]);
    at(0x12105au);
    x[3] = x[4];
    at(0x12105du);
    x[3] = sse::multiply(x[3], x[4]);
    at(0x121061u);
    x[1] = sse::add(x[1], x[3]);
    at(0x121065u);
    x[3] = x[0];
    at(0x121068u);
    x[4] = x[1];
    at(0x12106bu);
    x[3] = sse::multiply(x[3], x[0]);
    at(0x12106fu);
    x[4] = sse::multiply(x[4], x[2]);
    at(0x121073u);
    x[3] = sse::subtract(x[3], x[4]);
    at(0x121077u);
    flags.scalar_compare(x[6], x[3], false);
    at(0x12107au);
    if (!flags.cf) {
        finish(0x121043u, 0x121045u, 0x121048u, 1u, false);
        return;
    }

    at(0x12107cu);
    x[2] = x[6];
    at(0x12107fu);
    x[2] = sse::subtract(x[2], x[1]);
    at(0x121083u);
    x[2] = sse::subtract(x[2], x[0]);
    at(0x121087u);
    flags.scalar_compare(x[6], x[2], false);
    at(0x12108au);
    if (!flags.cf && !flags.zf) {
        finish(0x120ff5u, 0x120ff7u, 0x120ffau, 1u, true);
        return;
    }
    at(0x121090u);
    x[0] = x[2];
    at(0x121093u);
    x[0] = sse::multiply(x[0], x[2]);
    at(0x121097u);
    flags.scalar_compare(x[3], x[0], false);
    at(0x12109au);
    if (flags.cf || flags.zf) finish(0x1210a7u, 0x1210a9u, 0x1210acu, 4u, false);
    else finish(0x12109cu, 0x1210a1u, 0x1210a4u, 4u, true);
}

#else
template<std::uint32_t Entry = title_entry, bool Literal = true, class State>
void test(State &) {
    static_assert(Entry == title_entry || Entry == map_pack_entry);
    throw std::runtime_error("Native segment-sphere intersection arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_tu15_observed_segment_sphere
