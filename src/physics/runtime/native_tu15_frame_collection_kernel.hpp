#pragma once
#include "physics/runtime/native_tu15_frame_collection.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_collection {
struct Counts {
    std::uint64_t filters{}, shapes{}, queries{}, stores{}, policy{}, inputs{}, target{}, refused{}, faults{};
    ~Counts() {
        if (filters || shapes || queries || policy || inputs || target || refused)
            std::fprintf(stderr, "Native collection arguments: filters=%llu shapes=%llu queries=%llu stores=%llu "
                "policy=%llu inputs=%llu target=%llu refused=%llu faults=%llu\n",
                (unsigned long long)filters, (unsigned long long)shapes, (unsigned long long)queries,
                (unsigned long long)stores,
                (unsigned long long)policy, (unsigned long long)inputs, (unsigned long long)target,
                (unsigned long long)refused, (unsigned long long)faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}

inline bool submit(Entry enter, const Owner &owner, State &s, const Registers &gp,
                   const Flags &flags, Method method, bool admitted) {
    static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_COLLECTION_ARGUMENTS") ||
                                  std::getenv("HALO2_VERIFY_COLLISION_PAIR_2F88D0") ||
                                  std::getenv("HALO2_REFERENCE_COLLECTION_FILTER_WORLD") ||
                                  std::getenv("HALO2_VERIFY_OBJECT_MOTION_TAIL");
    if (!enter || reference || method == Method::mopp_shape) return false;
    auto *counts = metrics();
    const auto refuse = [&](std::uint64_t Counts::*field) {
        if (counts) ++(counts->*field);
        return false;
    };
    if (!admitted || s.fp.top || (s.other_flags & 0x400u)) return refuse(&Counts::policy);
    const bool filter = method == Method::filter, query = method == Method::query_aabb;
    const Word top = gp[4], span = filter ? 0x140u : query ? 0x10cu : 20u;
    if ((top & 15) || top < span || top - span < owner.low ||
        std::uint64_t(top) + 0x3b0 > owner.high) return refuse(&Counts::inputs);
    Arguments args{method, top, gp[0], filter ? top + 0x17u : gp[0]};
    {
        // The real pushes precede the virtual slot load. Do not move a
        // read across them when the caller can address those same bytes.
        using namespace native_frame_inputs;
        const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
        // 2F4A4C also writes a local at top+3AC before fetching the vtable.
        const auto reserved = Inputs{owner.bank, cursor}.view(top - span, span + (query ? 0x3b0u : 0u));
        if (reserved.empty()) return refuse(&Counts::inputs);
        const Inputs input{owner.bank, reserved};
        const auto read = [&](Word at, Word offset, Word &out) {
            if (std::uint64_t(at) + offset + 4u > 0x100000000ull) return false;
            const auto field = input.view(at + offset, 4);
            if (field.empty()) return false;
            const std::less<const std::byte *> before;
            if (before(field.data(), cursor.data() + cursor.size()) &&
                before(cursor.data(), field.data() + field.size())) return false;
            out = load<Word>(field);
            return true;
        };
        Word table = gp[2];
        if (query) {
            args.query = top + 0x30;
            args.output = gp[2];
            if (gp[0] || args.output != top + 0x90 || !read(gp[1], 0, table)) return refuse(&Counts::inputs);
            args.collection = table;
        } else if (filter) {
            args.first_body = gp[3];
            args.query = gp[7];
            if (!read(top, 12, args.collection) || !read(gp[5], 12, args.second_body) ||
                !read(args.first_body, 12, args.parent)) return refuse(&Counts::inputs);
        } else if (args.output != top + 0x2a0u || !read(gp[6], 0, args.key)) {
            return refuse(&Counts::inputs);
        }
        Word target;
        if (!read(table, filter ? 0 : query ? 0x30u : 0x34u, target)) return refuse(&Counts::inputs);
        if (target != (filter ? 0x1cbe70u : query ? 0x1f6d10u : 0x1f7c10u)) return refuse(&Counts::target);
    }
    try {
        if (!enter(s, owner, gp, flags, args)) return refuse(&Counts::refused);
    } catch (...) {
        if (counts) ++counts->faults;
        throw;
    }
    return true;
}
} // namespace halo2::native_frame_collection
