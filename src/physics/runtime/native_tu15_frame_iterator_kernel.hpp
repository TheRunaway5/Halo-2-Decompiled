#pragma once

#include "physics/runtime/native_tu15_frame_iterator.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace halo2::native_frame_iterator {
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;

struct Counts {
    std::uint64_t direct{}, matched{}, rows{}, fields{}, stores{}, declined{};
    ~Counts() {
        if (direct || declined) std::fprintf(stderr,
            "Native frame iterator: direct=%llu matched=%llu rows=%llu fields=%llu stores=%llu declined=%llu\n",
            (unsigned long long)direct, (unsigned long long)matched, (unsigned long long)rows,
            (unsigned long long)fields, (unsigned long long)stores, (unsigned long long)declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// The borrow lasts for one advance. Children of the caller can delete or
// replace pool entries, change flags or resize the table between advances.
inline bool submit(const Owner &owner, const SourcePhysicsWorldRuntimeServices &live,
                   State &s, const Registers &g, Word *cursor, Word it, Word resume,
                   bool pushed, Answer &answer) {
    auto *stats = metrics();
    const auto decline = [&] { if (stats) ++stats->declined; return false; };
    const auto *pc = s.live_instruction_cursor();
    const Word top = g[4] + (pushed ? 4u : 0u);
    if (std::endian::native != std::endian::little || !pc || pc->position != &owner.cursor ||
        cursor != pc->position || !State::has_literal_service_sites(*pc) ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
        s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
        &s.memory != &owner.bank || !owner.receipts || !owner.unwatched ||
        top < 24 || top - 24 < owner.low || top > owner.high ||
        ((top | it) & 3) || it < top || std::uint64_t(it) + 16 > owner.high)
        return decline();
    if (&s.services != &live &&
        (!s.services.required_owner || !live.required_owner ||
         s.services.required_owner_policy.owner != live.required_owner_policy.owner ||
         !native_required_owner_policy_detail::preserves_instruction_policy(s.services)))
        return decline();

    // The original loads the pool and row pointers between saved-register
    // stores and loads the object after writing its datum. Retain the
    // ordered route for any possible input/output overlap or address wrap.
    using native_frame_inputs::load;
    const auto stack = owner.bank.try_write_extent(top - 24, it - top + 40);
    if (!stack || (pushed && load<Word>(*stack, 20) != it)) return decline();
    const auto iterator = stack->last(16);
    const native_frame_inputs::Inputs input{owner.bank, *stack};
    const auto global = input.view(0x4ecbd0u, 4);
    if (global.empty()) return decline();
    answer.pool = load<Word>(global);
    if (answer.pool > 0xffffffffu - 0x47) return decline();
    const auto header = input.view(answer.pool + 0x38, 16);
    if (header.empty()) return decline();
    answer.limit = load<Word>(header);
    const Word rows = load<Word>(header, 12);
    const Word first = load<std::uint16_t>(iterator, 6);
    if (first > 0x7fff || answer.limit > 0x7fff) return decline();
    std::span<const std::byte> records;
    if (first < answer.limit) {
        records = input.view(rows, answer.limit * 12u);
        if (records.empty()) return decline();
    }
    Word next = first, fields = 4;
    const auto word = [&](Word at, Word width = 4) {
        ++fields;
        if (at == it) return load<Word>(iterator);
        if (at == it + 4) return Word(load<std::uint8_t>(iterator, 4));
        if (width == 1) return Word(load<std::uint8_t>(records, at - rows));
        if (width == 2) return Word(load<std::uint16_t>(records, at - rows));
        return load<Word>(records, at - rows);
    };
    answer.result = native_tu15_scan_object_rows({{it}, rows, first, answer.limit}, word,
        [&](Word, Word at, Word value, Word) { if (at == it + 6) next = value; });
    const bool match = answer.result.exit == NativeTu15ObjectScanExit::matched;
    const std::array ranges{Range{top - 24, pushed ? 20u : 24u}, Range{it + 6, match ? 6u : 2u}};
    for (auto range : ranges)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return decline();
    SourceRuntimeNativeWriteWindow output(owner.bank, ranges, owner.serial, std::array{owner.receipts});
    if (!output) return decline();
    const std::array words{g[7], g[6], g[5], g[3], resume, it};
    if (!output.store_words(top - 24, std::span(words).first(pushed ? 5 : 6)) ||
        (match && !output.store(it + 8, std::as_bytes(std::span(&answer.result.datum, 1)))) ||
        !output.store(it + 6, std::as_bytes(std::span(&next, 1)).first(2))) std::terminate();
    if (stats) {
        ++stats->direct;
        stats->matched += match;
        stats->rows += next - first;
        stats->fields += fields;
        stats->stores += output.writes();
    }
    return true;
}

class Scope {
    Owner owner_;
    const SourcePhysicsWorldRuntimeServices &live_;
    const Provider *previous_ = Provider::current;
    Provider provider_{this, [](const void *ctx, State &s, const Registers &g, Word *pc,
                                Word it, Word resume, bool pushed, Answer &answer) {
        const auto &self = *static_cast<const Scope *>(ctx);
        return submit(self.owner_, self.live_, s, g, pc, it, resume, pushed, answer);
    }};
public:
    Scope(Owner owner, const SourcePhysicsWorldRuntimeServices &live) : owner_(owner), live_(live) {
        static const bool reference = [] {
            for (const auto *name : {"HALO2_REFERENCE_OBJECT_SCAN", "HALO2_REFERENCE_FRAME_ITERATOR"})
                if (const auto *value = std::getenv(name); value && *value) return true;
            return false;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_iterator
