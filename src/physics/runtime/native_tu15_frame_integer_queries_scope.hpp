#pragma once

#include "physics/runtime/native_tu15_frame_integer_queries.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_both_slots.hpp"
#include "physics/runtime/native_tu15_cluster_visible.hpp"
#include "physics/runtime/native_tu15_kind_entry.hpp"
#include "physics/runtime/native_tu15_game_hold.hpp"
#include "physics/runtime/native_tu15_slot_handle.hpp"
#include "rendering/native_observed_object_hierarchy_root.hpp"
#include <cstdio>

namespace halo2::native_frame_integer_queries {
struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{};
    unsigned long long cluster{}, hierarchy{}, slot{}, kind{}, both{}, channel{}, hold{}, stopped{};
    ~Counts() {
        if (calls) std::fprintf(stderr, "Native frame integer queries: calls=%llu direct=%llu policy=%llu "
            "inputs=%llu cluster=%llu hierarchy=%llu slot=%llu kind=%llu both=%llu channel=%llu hold=%llu stopped=%llu\n",
            calls, direct, policy, inputs, cluster, hierarchy, slot, kind, both, channel, hold, stopped);
    }
};
inline Counts *counts() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}

inline bool reference() {
    static const bool disabled = [] {
        for (const auto *name : {"HALO2_REFERENCE_FRAME_INTEGER_QUERIES", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_SMALL_QUERIES", "HALO2_VERIFY_SMALL_QUERIES",
                "HALO2_REFERENCE_OBJECT_SLOTS", "HALO2_VERIFY_OBJECT_SLOTS",
                "HALO2_REFERENCE_KIND_ENTRY", "HALO2_VERIFY_KIND_ENTRY", "HALO2_REFERENCE_EFFECT_RUNTIME",
                "HALO2_REFERENCE_OBJECT_HIERARCHY_ROOT", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES"})
            if (std::getenv(name)) return true;
        return false;
    }();
    return disabled;
}

#if defined(__x86_64__) && !defined(_MSC_VER)
// Keep the native owners' fault boundaries. The five register ports publish
// only after the last access. The walker and channel publish as they read.
template<class Port>
void finish(Port port, std::atomic<std::uint64_t> &coverage) {
    port.load();
    const auto exit = port.evaluate();
    port.gp[4] += 4;
    port.publish(exit);
    coverage.fetch_or(port.hit, std::memory_order_relaxed);
}

// ShadowFrame owns this target before the live-support sibling is tested.
// This invocation is a regular CALL without a continuation assertion.
struct Hierarchy : native_observed_object_hierarchy_root::HierarchyFrame<true, State> {
    using HierarchyFrame::HierarchyFrame;
    void finish(bool value) { restore(value); }
};

inline bool enter(State &s, Word &pc, Query query, Counts *stats) {
    // No FP arithmetic in these leaves. The original packet round trip
    // refreshed the logical TOP and sticky exceptions on entry and exit.
    s.fp.status = s.fp.word();
    if (stats) ++stats->direct;
    try {
        switch (query) {
        case Query::cluster:
            if (stats) ++stats->cluster;
            finish(native_cluster_visible_detail::Query<State>{s, &pc, nullptr}, native_cluster_visible_detail::coverage());
            break;
        case Query::hierarchy: {
            if (stats) ++stats->hierarchy;
            Hierarchy frame{s, std::nullopt};
            native_object_hierarchy_root::object_hierarchy_root::check(frame, frame);
            pc = 0xbbd47;
            s.gp[4] += 4;
            break;
        }
        case Query::slot:
            if (stats) ++stats->slot;
            finish(native_slot_handle_detail::SlotHandle<State>{s, &pc, nullptr}, native_slot_handle_detail::coverage());
            break;
        case Query::kind: {
            if (stats) ++stats->kind;
            native_kind_entry_detail::LocalCases canonical;
            finish(native_kind_entry_detail::KindEntry<State, decltype(canonical)>{s, &pc, nullptr, canonical},
                   native_kind_entry_detail::coverage());
            break;
        }
        case Query::both:
            if (stats) ++stats->both;
            finish(native_both_slots_detail::BothSlots<State>{s, &pc, nullptr}, native_both_slots_detail::coverage());
            break;
        case Query::hold:
            if (stats) ++stats->hold;
            finish(native_game_hold_detail::Query<State>{s, &pc, nullptr}, native_game_hold_detail::coverage());
            break;
        case Query::channel:
            if (stats) ++stats->channel;
            effect_channel(s.gp[0], s.gp[1], [&](Word at, Word address) {
                pc = at;
                return physics_step_detail::r(s.memory, address, 4);
            });
            pc = 0x22ac99;
            s.gp[4] += 4;
            break;
        case Query::none: throw std::logic_error("Missing TU1.5 integer query");
        }
    } catch (...) {
        if (stats) ++stats->stopped;
        s.fp.status = s.fp.word();
        throw;
    }
    s.fp.status = s.fp.word();
    return true;
}
#endif

template<class World> class Scope {
    const native_frame_tick::Owner owner_;
    const SourcePhysicsWorldRuntimeServices &services_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word site, Query query) {
        return static_cast<const Scope *>(p)->invoke(s, site, query);
    }};

    bool aliases_cursor(std::span<const std::byte> bytes) const noexcept {
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        return before(bytes.data(), pc.data() + pc.size()) && before(pc.data(), bytes.data() + bytes.size());
    }
    bool kind_case(Word index) const {
        if (index >= native_kind_entry::table_kinds) return true;
        // The owning unit's resolver handles all other values, including a
        // changed table. The native owner still reads this word at 11E069.
        const auto word = owner_.bank.try_read_view(native_kind_entry::globals::kind_table + index * 4, 4);
        if (!word || aliases_cursor(*word)) return false;
        Word target;
        std::memcpy(&target, word->data(), 4);
        return target == native_kind_entry::first_case || target == native_kind_entry::second_case;
    }
    bool stack(State &s, Word saved) const {
        const Word slot = s.gp[4];
        if (slot < saved || slot - saved < owner_.low || std::uint64_t(slot) + 4 > owner_.high ||
            !owner_.unwatched(owner_.receipts, slot - saved, saved + 4)) return false;
        const auto *page = s.memory.direct_page(slot - saved, saved + 4);
        return page && !aliases_cursor({page->bytes + ((slot - saved) & 4095), saved + 4});
    }
    bool invoke(State &s, Word site, Query query) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = counts();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(world_, owner_, services_, s, &owner_.cursor) ||
            owner_.cursor != site || s.fp.top > 7 || (s.other_flags & 0x8d5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const bool save = query == Query::both || query == Query::hierarchy;
        if (!stack(s, save ? 4 : 0) || (query == Query::kind && !kind_case(s.gp[2]))) {
            if (stats) ++stats->inputs;
            return false;
        }
        if (save) {
            // PUSH/POP EBX or ESI remains observable. Retain the physical
            // word, its serial and any object-table alias. Exclude callbacks
            // that could retire the return page between PUSH and RET.
            const SourceRuntimeNativeWriteRange saved{s.gp[4] - 4, 4};
            const auto lease = SourceRuntimeNativeWriteLease::for_guarded_stores(
                owner_.bank, {&saved, 1}, owner_.serial, {&owner_.receipts, 1});
            if (!lease) {
                if (stats) ++stats->inputs;
                return false;
            }
            return enter(s, owner_.cursor, query, stats);
        }
        return enter(s, owner_.cursor, query, stats);
#else
        return false;
#endif
    }
public:
    Scope(const native_frame_tick::Owner &owner, const SourcePhysicsWorldRuntimeServices &services,
          const World &world, SourcePhysicsFactoryFloatingPoint fp)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = !reference() && (fp.x87_control_word & 63u) == 63u &&
            (fp.mxcsr & 0xffff1f80u) == 0x1f80u ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_integer_queries
