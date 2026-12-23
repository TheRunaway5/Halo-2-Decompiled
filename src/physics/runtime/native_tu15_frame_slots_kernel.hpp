#pragma once
#include "physics/runtime/native_tu15_frame_slots.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_slots {
using Owner = native_frame_tick::Owner;
using native_frame_inputs::Inputs;
using native_frame_inputs::load;
inline constexpr Word none = 0xffffffffu;

struct Counts {
    std::uint64_t direct{}, found{}, candidates{}, words{}, stores{}, declined{};
    ~Counts() {
        if (direct || declined) std::fprintf(stderr,
            "Native frame slots: direct=%llu found=%llu candidates=%llu words=%llu stores=%llu declined=%llu\n",
            (unsigned long long)direct, (unsigned long long)found, (unsigned long long)candidates,
            (unsigned long long)words, (unsigned long long)stores, (unsigned long long)declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

struct Scan {
    Word pc{0x16ea98}, saved{1}, candidates{}, words{};
    // A single ordinary bitmap view is valid only for this leaf. The
    // caller can delete, replace or allocate slots between any two scans.
    bool run(const Inputs &input, Query q, Answer &out) {
        physics_contact_runtime_detail::Flags flags{};
        out = {none, q.array, q.start, 0};
        if (std::bit_cast<std::int32_t>(q.start) < 0) {
            flags.logic(q.start, 4);
            out.flags = flags.bits();
            return true;
        }
        if (q.array > none - 0x4b) return false;
        const auto header = input.view(q.array + 0x38, 20);
        if (header.empty()) return false;
        const Word limit = load<Word>(header);
        if (std::bit_cast<std::int32_t>(q.start) >= std::bit_cast<std::int32_t>(limit)) {
            saved = 2;
            flags.minus(q.start, limit, 4);
            out.flags = flags.bits();
            return true;
        }

        saved = 4;
        const Word first = q.start >> 5, last = (limit - 1) >> 5;
        const auto address = std::uint64_t(load<Word>(header, 0x10)) + first * 4;
        if (address > none) return false;
        const auto bits = input.view(Word(address), (last - first + 1u) * 4u);
        if (bits.empty()) return false;
        Word mask = none << (q.start & 31);
        for (Word i = first; i <= last; ++i) {
            ++words;
            const Word occupied = load<Word>(bits, (i - first) * 4u) & mask;
            mask = none;
            if (!occupied) continue;
            const Word bit = std::countr_zero(occupied);
            const Word index = (i << 5) + bit;
            if (index >= limit) break;
            flags.logic(1u << bit, 4); // final TEST, including the sign bit
            out = {index, i, index, flags.bits()};
            candidates = index - q.start + 1;
            return true;
        }
        // Falling off the end takes the distinct RET at 16EA92. ECX
        // still names the last word, EDX has advanced one slot past it.
        flags.minus(limit, limit, 4);
        out = {none, last, limit, flags.bits()};
        candidates = limit - q.start;
        pc = 0x16ea92;
        return true;
    }
};

struct Binding {
    Owner owner;
    const Services &live;
    bool submit(const SourcePhysicsContactMemory &memory, const Services &services, Word *position,
                Query q, Answer &out) const {
        auto *stats = metrics();
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        const auto &pc = services.instruction_cursor;
        if (std::endian::native != std::endian::little || &memory != &owner.bank ||
            !services.required_owner || !services.instruction || !pc.callback_type ||
            services.instruction.target_type() != *pc.callback_type ||
            pc.executor != std::this_thread::get_id() || !State::has_literal_service_sites(pc) ||
            pc.position != &owner.cursor || position != pc.position ||
            (pc.first_trace && *pc.first_trace) || (pc.second_trace && *pc.second_trace) ||
            !owner.receipts || !owner.unwatched || (q.top & 3) || q.top < 16 ||
            q.top - 16 < owner.low || q.top > owner.high) return decline();
        if (&services != &live && (!live.required_owner ||
            services.required_owner_policy.owner != live.required_owner_policy.owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services))) return decline();

        Scan scan;
        {
            const auto stack = owner.bank.try_write_extent(q.top - 16, 16);
            if (!stack || !scan.run({owner.bank, *stack}, q, out)) return decline();
        }
        // Publish the exact CALL and saved-register residue together. Its
        // logical store count remains visible to live write serials.
        const Word bottom = q.top - scan.saved * 4;
        const std::array residue{q.saved_b, q.saved_si, q.saved_di, q.resume};
        if (!owner.unwatched(owner.receipts, bottom, scan.saved * 4) ||
            !source_runtime_try_write_words(owner.bank, bottom, std::span(residue).last(scan.saved),
                                            owner.serial, std::array{owner.receipts})) return decline();
        owner.cursor = scan.pc;
        if (stats) {
            ++stats->direct;
            stats->found += out.index != none;
            stats->candidates += scan.candidates;
            stats->words += scan.words;
            stats->stores += scan.saved;
        }
        return true;
    }
};

class Scope {
    Binding binding_;
    const Provider *previous_ = Provider::current;
    Provider provider_{&binding_,
        [](const void *ctx, const SourcePhysicsContactMemory &memory, const Services &services,
           Word *pc, Query query, Answer &out) {
            return static_cast<const Binding *>(ctx)->submit(memory, services, pc, query, out);
        }};
public:
    Scope(Owner owner, const Services &services) : binding_{owner, services} {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_FRAME_SLOTS", "HALO2_REFERENCE_EFFECT_SLOT_SCAN"})
                if (const char *v = std::getenv(name); v && *v) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_slots
