#pragma once

#include "physics/runtime/native_tu15_frame_bound_sweep.hpp"
#include "physics/runtime/native_tu15_frame_bound_reserve.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_bound_compose {
using native_frame_bound_sweep::State;
using native_frame_bound_sweep::Word;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
namespace matrix = native_tu15_leaves;

struct Counts {
    unsigned long long calls{}, direct{}, declined{}, arguments{}, vectors{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native bound compose: calls=%llu direct=%llu declined=%llu arguments=%llu vectors=%llu stores=%llu\n",
            calls, direct, declined, arguments, vectors, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// The caller spills both arguments and 2E44D0 saves EBP, ESI and EDI.
// Their words stay visible in the original frame. For this one proven
// disjoint frame no store can change the values between push and pop.
struct Transform {
    const std::array<Word, 8> &caller;
    Bytes right, parent, output;
    Word &cursor;
    SourceRuntimeNativeWriteWindow &window;
    void at(Word site) const { cursor = site; }
    void st(Word site, Word address, unsigned width, std::uint64_t data) const {
        at(site);
        if (!window.store(address, std::as_bytes(std::span(&data, 1)).first(width))) std::terminate();
    }
    Word rd(Word site, Word, unsigned) const {
        switch (site) {
        case 0x2e44d9u: return caller[0];
        case 0x2e44dcu: return caller[1] + 32u;
        case 0x2e4534u: return caller[7];
        case 0x2e453cu: return caller[6];
        case 0x2e453fu: return caller[5];
        case 0x2e4540u: return 0x2e8c59u;
        default: std::terminate();
        }
    }
    __m128 vec(Word site, Word address) const {
        if (site == 0x2e44f0u) return load<__m128>(right, address - caller[0]);
        // The translation is added to the freshly stored fourth row.
        if (site == 0x2e4530u) return load<__m128>(output, 48);
        return load<__m128>(parent, address - caller[1]);
    }
};

inline bool attempt(State &s, const native_frame_tick::Owner &owner, bool admitted) {
    static const bool reference = [] {
        for (const auto *name : {"HALO2_REFERENCE_FRAME_BOUND_COMPOSE", "HALO2_REFERENCE_COLLISION_TRANSFORM_COMPOSE"}) {
            const auto *v = std::getenv(name);
            if (v && *v) return true;
        }
        return matrix::reference_mode() || matrix::verify_mode();
    }();
    if (reference) return false;
    auto *stats = metrics();
    if (stats) ++stats->calls;
    const auto decline = [&] { if (stats) ++stats->declined; return false; };
    const auto &g = s.gp;
    const Word top = g[4];
    if (!admitted || matrix::bypass() || top < 32u || top - 32u < owner.low ||
        ((top | g[0] | g[1]) & 15u) || std::uint64_t(top) + 0xb0u != (g[5] & ~15u) ||
        std::uint64_t(g[5]) + 20u > owner.high || std::uint64_t(g[6]) + 16u != g[0] ||
        g[0] > 0xffffffc0u || g[1] > 0xffffffa0u) return decline();

    const native_frame_inputs::Inputs bank{owner.bank, std::as_bytes(std::span(&owner.cursor, 1))};
    const auto frame = bank.view(top - 32u, 0xd0u);
    const auto right = bank.view(g[0], 64), parent = bank.view(g[1], 96);
    if (frame.empty() || right.empty() || parent.empty() ||
        native_frame_bound_reserve::overlaps(frame, right) || native_frame_bound_reserve::overlaps(frame, parent))
        return decline();
    const std::array ranges{SourceRuntimeNativeWriteRange{top - 32u, 32u},
                            SourceRuntimeNativeWriteRange{top + 0x30u, 0x80u}};
    for (const auto &range : ranges)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return decline();
    const std::array<const void *, 1> inert{owner.receipts};
    SourceRuntimeNativeWriteWindow window(owner.bank, ranges, owner.serial, inert);
    if (!window) return decline();

    Transform io{g, right, parent, frame.subspan(0x90, 64), owner.cursor, window};
    matrix::Machine<decltype(s.flags)> m{};
    m.gp = g;
    m.flags = s.flags;
    std::memcpy(m.x, s.xmm, sizeof m.x);
    auto &x = m.x;
    matrix::push(io, m, 0x2e8c26u, g[0]);
    x[2] = matrix::ordered_mul_ps(x[2], x[6]);
    x[1] = matrix::ordered_add_ps(x[1], x[5]);
    io.st(0x2e8c2du, top + 0x44u, 4, g[2]);
    x[1] = matrix::ordered_add_ps(x[1], x[2]);
    matrix::store_vec(io, 0x2e8c34u, top + 0x30u, x[1]);
    x[0] = load<__m128>(parent);
    matrix::store_vec(io, 0x2e8c3eu, top + 0x50u, x[0]);
    x[0] = load<__m128>(parent, 16);
    matrix::push(io, m, 0x2e8c4au, g[1] + 32u);
    m.gp[1] = top + 0x70u;
    matrix::store_vec(io, 0x2e8c4fu, top + 0x60u, x[0]);
    matrix::push(io, m, 0x2e8c54u, 0x2e8c59u);
    matrix::kernel_2e44d0(io, m);
    matrix::publish_machine(s, m);
    owner.cursor = 0x2e4540u;
    if (stats) {
        ++stats->direct;
        stats->arguments += 2;
        stats->vectors += 20;
        stats->stores += window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_bound_compose
