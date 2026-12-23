#pragma once

#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_instance_query.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_surface_filter {
using Word = std::uint32_t;
using Owner = native_frame_tick::Owner;
using State = native_frame_instance_query::State;
using native_frame_inputs::Bytes;
using native_frame_inputs::load;
namespace shape = native_world_leaves::shape_key_filter;

struct Counts {
    unsigned long long calls{}, policy{}, inputs{}, writes{}, batches{}, keys{}, checked{}, reuses{}, stores{};
    ~Counts() {
        if (calls)
            std::fprintf(stderr, "Native surface filters: calls=%llu policy=%llu inputs=%llu writes=%llu "
                         "batches=%llu keys=%llu checked=%llu reuses=%llu stores=%llu\n",
                         calls, policy, inputs, writes, batches, keys, checked, reuses, stores);
    }
};

inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS");
    if (!enabled)
        return nullptr;
    thread_local Counts stats;
    return &stats;
}

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_SURFACE_FILTER", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key))
                return true;
        return false;
    }();
    return disabled;
}

// The only intervening writes are the three words below ESP, and
// instruction-cursor publication. Compare backing addresses, including
// aliases through a second mapping. Never hold a view across a fallback.
struct Surfaces {
    Word ecx{}, edx{}, checked{};
};

inline bool overlaps(Bytes a, Bytes b) {
    const std::less<const std::byte *> before;
    return !a.empty() && !b.empty() && before(a.data(), b.data() + b.size()) &&
           before(b.data(), a.data() + a.size());
}

inline bool solid(const Owner &owner, const State &s, Word count, Surfaces &out) {
    using native_frame_inputs::Inputs;
    const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
    const auto state = std::as_bytes(std::span(&s, 1));
    const auto frame = Inputs{owner.bank, cursor}.view(s.gp[4] - 12, 24);
    if (frame.empty() || overlaps(state, frame) || load<Word>(frame, 16) != 0x1f6d38u ||
        load<Word>(frame, 12) + 0x14u != load<Word>(frame, 20))
        return false;
    const auto pushes = frame.first(12);
    const auto &pc = s.services.instruction_cursor;
    if (overlaps(pushes, std::as_bytes(std::span(&s.services, 1))) ||
        overlaps(pushes, std::as_bytes(pc.service_sites)) ||
        (pc.first_trace && overlaps(pushes, std::as_bytes(std::span(pc.first_trace, 1)))) ||
        (pc.second_trace && overlaps(pushes, std::as_bytes(std::span(pc.second_trace, 1)))))
        return false;
    const auto read = [&](Word address, std::size_t size) -> Bytes {
        const auto bytes = Inputs{owner.bank, pushes}.view(address, size);
        return overlaps(bytes, cursor) || overlaps(bytes, state) ? Bytes{} : bytes;
    };
    const auto header = read(s.gp[6], 8);
    if (header.empty() || load<Word>(header, 4) != count)
        return false;
    const auto keys = read(load<Word>(header), std::size_t(count) * 4);
    if (keys.empty())
        return false;
    // 1F76BA loads the target from the live jump table. In English
    // TU1.5 kind 1 checks a BSP surface and kind 2 takes the solid exit.
    const auto targets = read(native_world_leaves_detail::filter_table, 8);
    if (targets.empty() || load<Word>(targets) != 0x1f7711u || load<Word>(targets, 4) != 0x1f77a7u)
        return false;
    Word first = 0xffffu, last = 0;
    for (Word i = 0; i < count; ++i) {
        const auto key = shape::unpack(load<Word>(keys, 4u * i));
        if (key.kind == 2)
            continue;
        if (key.kind != 1)
            return false;
        ++out.checked;
        first = std::min(first, key.index);
        last = std::max(last, key.index);
    }
    const auto end = shape::unpack(load<Word>(keys, 4u * (count - 1u)));
    out.ecx = end.index;
    out.edx = end.kind - 1;
    if (!out.checked)
        return true;

    const auto structure = read(shape::globals::collision_structure, 4);
    if (structure.empty())
        return false;
    const auto link = read(load<Word>(structure) + shape::structure_surfaces, 4);
    if (link.empty())
        return false;
    const Word table = load<Word>(link);
    constexpr Word stride = sizeof(shape::SurfaceRecord);
    const auto flags = read(table + first * stride + offsetof(shape::SurfaceRecord, flags),
                            (last - first) * stride + 1);
    if (flags.empty())
        return false;
    for (Word i = 0; i < count; ++i) {
        const auto key = shape::unpack(load<Word>(keys, 4u * i));
        if (key.kind == 1 &&
            (load<std::uint8_t>(flags, (key.index - first) * stride) & shape::breakable_flag))
            return false;
    }
    if (end.kind == 1)
        out.edx = table;
    return true;
}

// After 1F6FB1 the normal loop only changes the hit array if a filter
// fails. Resolve the BSP surface table once, but inspect every surface before
// committing any PUSH. A single breakable surface needs the genuine child.
template<class LiveState>
bool batch(LiveState &s, Word count) {
    if (count < 2 || count > 0x3fffffffu)
        return false;
    const auto *provider = native_frame_instance_query::Provider::current;
    if (!provider || !provider->surface_owner)
        return false;
    auto *stats = metrics();
    if (stats)
        ++stats->calls;
    const auto decline = [&](auto reason) {
        if (stats)
            ++(stats->*reason);
        return false;
    };
    namespace leaves = native_world_leaves_detail;
    leaves::Publication publication;
    if (reference() || !s.selected_observation_pcs || s.observe || leaves::verify_mode() ||
        !leaves::admitted(s, std::span<const leaves::Function>(leaves::published::f_1f76a0), publication) ||
        !publication.cursor || !publication.remapped.empty())
        return decline(&Counts::policy);
    const auto *owner = provider->surface_owner(provider->context, s, publication.cursor);
    if (!owner)
        return decline(&Counts::policy);
    auto &g = s.gp;
    const Word esp = g[4];
    Surfaces surfaces;
    if (g[7] || !solid(*owner, s, count, surfaces))
        return decline(&Counts::inputs);
    using Window = SourceRuntimeNativeWriteWindow;
    const SourceRuntimeNativeWriteRange saves{esp - 12, 12};
    if (!owner->unwatched(owner->receipts, saves.address, saves.bytes))
        return decline(&Counts::writes);
    Window window(owner->bank, saves, owner->serial, std::array{owner->receipts}, Window::PinPhysicalPages{});
    if (!window)
        return decline(&Counts::writes);

    const auto push = [&](Word offset, Word value) {
        if (!window.store(esp - offset, std::as_bytes(std::span(&value, 1))))
            std::terminate();
    };
    for (Word i = 0; i < count; ++i) {
        push(4, 0x1f6fbfu);  // 1F6FBA, return PC
        push(8, g[3]);       // 1F76A7, EBX
        push(12, g[6]);      // 1F76B6, ESI
    }
    // 1F77A7 restores ESI and EBX. 1F6FE5
    // overwrites the child's EAX and 1F6FE9 supplies all six flags.
    g[0] = g[7] = count;
    g[1] = surfaces.ecx;
    g[2] = surfaces.edx;
    s.flags.minus(count, count, 4);
    owner->cursor = 0x1f6febu;
    if (stats) {
        ++stats->batches;
        stats->keys += count;
        stats->checked += surfaces.checked;
        if (surfaces.checked)
            stats->reuses += surfaces.checked - 1;
        stats->stores += window.writes();
    }
    return true;
}
} // namespace halo2::native_frame_surface_filter
