#pragma once

#include "physics/runtime/native_tu15_frame_player_walk.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace halo2::native_frame_player_walk {
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;
using Valid = bool (*)(const void *, const Owner &, const Services &) noexcept;
using native_frame_inputs::load;
constexpr Word none = std::numeric_limits<Word>::max();

struct Counts {
    std::uint64_t direct{}, linked{}, active{}, matched{}, skipped{}, scans{}, saved{}, stores{}, declined{};
    ~Counts() {
        if (direct || declined) std::fprintf(stderr,
            "Native player walk: direct=%llu linked=%llu active=%llu matched=%llu skipped=%llu "
            "scans=%llu saved=%llu stores=%llu declined=%llu\n",
            (unsigned long long)direct, (unsigned long long)linked, (unsigned long long)active,
            (unsigned long long)matched, (unsigned long long)skipped, (unsigned long long)scans,
            (unsigned long long)saved, (unsigned long long)stores, (unsigned long long)declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// 16EA60 finds the first occupied slot. 1A8E50 and 1A8F10 then advance
// within the same bitmap while inactive or unlinked records are skipped.
// Take fresh views on every call. A team or teleporter callback between
// advances may change any record, the bitmap or the table itself.
struct Advance {
    struct Row { Word index, handle, record; };
    static constexpr Word capacity = 16;
    std::array<Row, capacity + 1> rows;
    Word array{}, used{}, edx{};
    bool scanned{};

    bool prepare(const Owner &owner, Request q) {
        if (q.top < 28 || q.top - 28 < owner.low || q.iterator < q.top ||
            ((q.top | q.iterator) & 3) || std::uint64_t(q.iterator) + 16 > owner.high) return false;
        const auto storage = owner.bank.try_write_extent(q.top - 28, q.iterator - q.top + 44);
        if (!storage) return false;
        const auto iterator = storage->last(16);
        const native_frame_inputs::Inputs input{owner.bank, *storage};
        array = load<Word>(iterator, 4);
        const Word start = load<Word>(iterator, 12) + 1u;
        if (array > none - 0x4b) return false;
        const auto header = input.view(array + 0x20, 0x2c);
        if (header.empty()) return false;
        const Word maximum = load<Word>(header), limit = load<Word>(header, 0x18);
        if (!maximum || maximum > capacity || limit > maximum || start > maximum + 1) return false;
        scanned = start < limit;
        edx = scanned ? limit : start;
        if (scanned) {
            const auto bits = input.view(load<Word>(header, 0x28), 4);
            if (bits.empty()) return false;
            Word remaining = load<Word>(bits) & ((1u << limit) - 1u) & (none << start);
            if (remaining) {
                const Word stride = load<Word>(header, 4), data = load<Word>(header, 0x24);
                const bool linked = q.filter == Filter::linked;
                const auto length = std::uint64_t(stride) * limit;
                if (!data || stride < (linked ? 0x30u : 3u) || length > none ||
                    length + data > std::uint64_t(none) + 1) return false;
                const auto records = input.view(data, std::size_t(length));
                if (records.empty()) return false;
                do {
                    const Word index = std::countr_zero(remaining);
                    const Word offset = stride * index;
                    const Word handle = (Word(load<std::uint16_t>(records, offset)) << 16) | index;
                    rows[used++] = {index, handle, data + offset};
                    if (linked ? load<Word>(records, offset + 0x2c) != none
                               : !(load<std::uint8_t>(records, offset + 2) & 2u)) {
                        edx = handle;
                        return true;
                    }
                    // The second scan reloads EDX from the iterator. If it
                    // runs out of slots that array address survives RET.
                    edx = array;
                    remaining &= remaining - 1;
                } while (remaining);
            }
        }
        rows[used++] = {maximum, none, 0};
        return true;
    }

    // Keep every original store in order including the child CALL slot
    // overwritten by PUSH EBX when the first scan found a record.
    template<class Store>
    void publish(Request q, Store store) const {
        store(q.top - 4, q.resume);
        store(q.top - 8, q.saved_bp);
        store(q.top - 12, q.saved_di);
        store(q.top - 16, q.filter == Filter::linked ? 0x1a8f20u : 0x1a8e60u);
        store(q.top - 20, array);
        if (scanned) {
            store(q.top - 24, q.iterator);
            store(q.top - 28, q.saved_b);
        }
        for (Word i = 0; i < used; ++i) {
            const auto &row = rows[i];
            store(q.iterator + 12, row.index);
            store(q.iterator + 8, row.handle);
            store(q.iterator, row.record);
            if (!i && row.record) store(q.top - 16, q.saved_b);
        }
    }
};

struct Binding {
    Owner owner;
    const Services &live;
    const void *context;
    Valid valid;

    bool submit(const SourcePhysicsContactMemory &memory, const Services &services, const Word *cursor,
                Request q, Result &out) const {
        auto *stats = metrics();
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
#if (defined(__x86_64__) || defined(__i386__)) && !defined(_MSC_VER)
        const auto controls = native_motion_transfer::controls();
        std::uint16_t status;
        asm volatile("fnstsw %0" : "=m"(status) :: "memory");
        if ((controls.x87_control_word & 63u) != 63u || (controls.mxcsr & 0x1f80u) != 0x1f80u ||
            (status & 0x80u)) return decline();
#else
        return decline();
#endif
        const auto &pc = services.instruction_cursor;
        if (std::endian::native != std::endian::little || &memory != &owner.bank || &services != &live ||
            !valid(context, owner, services) || !owner.receipts || !owner.unwatched ||
            !pc.callback_type || !services.instruction || services.instruction.target_type() != *pc.callback_type ||
            pc.executor != std::this_thread::get_id() || pc.position != &owner.cursor || pc.position != cursor ||
            !physics_world_runtime_detail::WorldState::has_literal_service_sites(pc) ||
            (pc.first_trace && *pc.first_trace) || (pc.second_trace && *pc.second_trace)) return decline();
        Advance step;
        if (!step.prepare(owner, q)) return decline();
        const Word saved_bytes = step.scanned ? 28u : 20u;
        const std::array ranges{Range{q.top - saved_bytes, saved_bytes}, Range{q.iterator, 4},
                                Range{q.iterator + 8, 8}};
        for (auto range : ranges)
            if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return decline();
        SourceRuntimeNativeWriteWindow output(owner.bank, ranges, owner.serial, std::array{owner.receipts});
        if (!output) return decline();
        step.publish(q, [&](Word address, Word value) {
            if (!output.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
        });
        out = {step.rows[step.used - 1].record, step.edx};
        owner.cursor = q.filter == Filter::linked ? 0x1a8fafu : 0x1a8eefu;
        if (stats) {
            ++stats->direct;
            stats->linked += q.filter == Filter::linked;
            stats->active += q.filter == Filter::active;
            stats->matched += out.record != 0;
            stats->skipped += step.used - 1;
            stats->scans += step.scanned;
            stats->saved += step.rows[0].record != 0;
            stats->stores += output.writes();
        }
        return true;
    }
};

class Scope {
    Binding binding_;
    const Provider *previous_ = Provider::current;
    Provider provider_{&binding_,
        [](const void *ctx, const SourcePhysicsContactMemory &memory, const Services &services,
           const Word *pc, Request q, Result &out) {
            return static_cast<const Binding *>(ctx)->submit(memory, services, pc, q, out);
        }};
public:
    Scope(Owner owner, const Services &services, const void *ctx, Valid valid)
        : binding_{owner, services, ctx, valid} {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_PLAYER_WALK", "HALO2_REFERENCE_FRAME_SLOTS",
                                     "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS",
                                     "HALO2_REFERENCE_LITERAL_INSTRUCTIONS", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                                     "HALO2_INSTRUCTION_CENSUS", "HALO2_CENSUS_NATIVE_BRIDGES",
                                     "HALO2_REFERENCE_EFFECT_SLOT_SCAN", "HALO2_VERIFY_EFFECT_SLOT_SCAN",
                                     "HALO2_REFERENCE_FILTERED_ITERATOR", "HALO2_VERIFY_FILTERED_ITERATOR",
                                     "HALO2_REFERENCE_LINKED_ITERATOR", "HALO2_VERIFY_LINKED_ITERATOR"})
                if (const auto *value = std::getenv(name); value && *value) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_player_walk
