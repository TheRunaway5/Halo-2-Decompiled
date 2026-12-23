#pragma once

#include "physics/runtime/native_tu15_frame_mopp_ray_kernel.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_mopp_ray_traversal.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer_kernel.hpp"

namespace halo2::native_frame_updates {
void ray_program(physics_world_runtime_detail::WorldState &, SourcePhysicsFactoryFloatingPoint,
                 const native_frame_mopp_ray::Program &);
}

namespace halo2::native_frame_mopp_ray::program {

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{}, stores{}, faults{};
    ~Counts() {
        if (calls)
            std::fprintf(stderr,
                         "Native MOPP programs: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
                         "stores=%llu faults=%llu\n",
                         calls, direct, policy, inputs, writes, stores, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled)
        return nullptr;
    thread_local Counts result;
    return &result;
}

inline bool reference() {
    static const bool disabled = [] {
        for (auto key : {"HALO2_REFERENCE_FRAME_RAY_PROGRAM", "HALO2_REFERENCE_FRAME_WORDS",
                         "HALO2_REFERENCE_LIVE_ENTRY_SCAN", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                         "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS",
                         "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                         "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS"})
            if (std::getenv(key))
                return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 30B93E to the first program class at 30AAA0. Only the setup caller in
// LiveSupport can offer these words. The program can be in ordinary
// mounted data, including a physical alias of this stack.
template <class Action>
bool invoke(State &s, const Owner &owner, const void *world, Validate valid, Action action) {
    auto *stats = metrics();
    if (stats)
        ++stats->calls;
    const auto refuse = [&](unsigned long long Counts::*reason) {
        if (stats)
            ++(stats->*reason);
        return false;
    };
    const auto *pc = s.live_instruction_cursor();
    if (reference() || !world || !valid || !owner.receipts || !owner.unwatched || &s.memory != &owner.bank ||
        !pc || pc->position != &owner.cursor || s.observe || s.active_mmx || s.fp.count || s.fp.top ||
        (s.other_flags & 0x400u) || !s.services.required_owner ||
        !native_mopp_ray_traversal_detail::admitted(s) || !valid(world, owner, s.services))
        return refuse(&Counts::policy);

    auto &g = s.gp;
    const Word top = g[4] - 16u;
    const Word local = ((top - 4u) & ~15u) - 0x1a0u;
    if (top < 0x1b0u || local < owner.low || std::uint64_t(top) + 0x60u != (g[5] & ~15u) ||
        std::uint64_t(g[5]) + 28 > owner.high || g[2] != top + 0x40u)
        return refuse(&Counts::inputs);
    Program args{top + 0x20u, g[6], g[2], 0};
    {
        using namespace native_frame_inputs;
        const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
        const auto stack = Inputs{owner.bank, cursor}.view(local, top + 0x60u - local);
        if (stack.empty())
            return refuse(&Counts::inputs);
        const auto first = Inputs{owner.bank, stack}.view(args.address, 1);
        if (first.empty() || overlap(first, cursor))
            return refuse(&Counts::inputs);
        args.opcode = load<std::uint8_t>(first);
        if (args.opcode > 0x6bu)
            return refuse(&Counts::inputs);
    }
    {
        using Range = SourceRuntimeNativeWriteRange;
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array ranges{Range{top - 4u, 20}, Range{args.bounds, 32}, Range{local, 64}};
        for (const auto &r : ranges)
            if (!owner.unwatched(owner.receipts, r.address, r.bytes))
                return refuse(&Counts::writes);
        Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts},
                      Window::PinPhysicalPages{});
        if (!window)
            return refuse(&Counts::writes);

        const auto put = [&](Word address, Word value) {
            if (!window.store(address, std::as_bytes(std::span(&value, 1))))
                std::terminate();
        };
        const auto vector = [&](Word address, const __m128 &value) {
            const auto bytes = std::as_bytes(std::span(&value, 1));
            if (!window.store(address, bytes.first(8)) || !window.store(address + 8, bytes.last(8)))
                std::terminate();
        };
        put(top + 12, args.bounds);
        put(top + 8, args.address);
        g[0] = args.variables;
        s.xmm[1] = native_tu15_leaves::ordered_mul_ps(s.xmm[1], s.xmm[2]);
        put(top + 4, args.variables);
        vector(args.bounds, s.xmm[4]);
        vector(args.bounds + 16, s.xmm[1]);
        put(top, 0x30b957u);
        g[4] = top;
        owner.cursor = 0x30b952u;
        // No callbacks, guards or other inputs can intervene before
        // 30AA9D. Keep the actual frame for recursion and later reads.
        put(top - 4, g[5]);
        put(local + 8, g[3]);
        put(local + 4, g[6]);
        put(local, g[7]);
        put(local + 0x28, g[1]);
        put(local + 0x3c, 999u);
        if (stats) {
            ++stats->direct;
            stats->stores += window.writes();
        }
    }
    try {
        action(s, native_motion_transfer::controls(), args);
    } catch (...) {
        if (stats)
            ++stats->faults;
        throw;
    }
    return true;
}

inline bool launch(const void *world, const Owner &owner, Validate valid, State &s) {
    return invoke(s, owner, world, valid,
                  [&](State &parent, SourcePhysicsFactoryFloatingPoint fp, const Program &args) {
                      native_indexed_gate_transfer::Scope gate(
                          owner, parent.services, world, valid,
                          native_indexed_gate_transfer::Unit::death_cycle);
                      native_frame_updates::ray_program(parent, fp, args);
                  });
}
#endif
} // namespace halo2::native_frame_mopp_ray::program
