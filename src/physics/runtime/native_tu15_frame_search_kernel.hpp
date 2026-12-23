#pragma once

#include "physics/runtime/native_tu15_frame_search.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_search {
using Owner = native_frame_tick::Owner;
using Range = SourceRuntimeNativeWriteRange;

struct Counts {
    std::uint64_t direct{}, probed{}, matches{}, fields{}, declined{}, indirect{};
    ~Counts() {
        if (direct || declined || indirect) std::fprintf(stderr,
            "Native record search: direct=%llu probed=%llu matches=%llu fields=%llu declined=%llu indirect=%llu\n",
            (unsigned long long)direct, (unsigned long long)probed, (unsigned long long)matches,
            (unsigned long long)fields, (unsigned long long)declined, (unsigned long long)indirect);
    }
};

inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

// The dispatcher passes a signed identifier and a row stride. Preserve
// TU1.5's exact midpoint on duplicates and its distinct endpoint flags.
inline bool search(const SourceRuntimeMemory &bank, Query &q, std::span<const Range> outputs,
                   Answer &answer, Word &fields) {
    const auto disjoint = [&](Word at, std::uint64_t size) {
        if (size > (std::uint64_t{1} << 32) - at) return false;
        for (auto range : outputs)
            if (at + size > range.address && at < std::uint64_t(range.address) + range.bytes) return false;
        return true;
    };
    const auto load = [](const std::byte *data) {
        Word value;
        std::memcpy(&value, data, sizeof value);
        return value;
    };
    if (q.definition_offset) {
        if (!disjoint(q.table, 4)) return false;
        const auto field = bank.try_read_view(q.table, 4);
        if (!field) return false;
        ++fields;
        answer.definition_table = q.table = load(field->data()) + q.definition_offset;
    }
    if (!disjoint(q.table, 4)) return false;
    const auto count = bank.try_read_view(q.table, 4);
    if (!count) return false;
    const Word n = load(count->data());
    ++fields;
    // Larger tables can wrap the arithmetic sum or signed bounds.
    // Tiny and disabled tables do not require reading a base pointer.
    if (n > 0x40000000u && n <= 0x80000000u) return false;
    answer.high = n - 1;
    const auto signed_value = [](Word v) { return std::bit_cast<std::int32_t>(v); };
    if (signed_value(answer.high) < 0) return true;
    if (!disjoint(q.table, 8) || q.stride < 4) return false;
    const auto base = bank.try_read_view(q.table + 4, 4);
    if (!base) return false;
    ++fields;
    const Word records = load(base->data());
    const std::uint64_t bytes = std::uint64_t(answer.high) * q.stride + 4;
    if (!records || !disjoint(records, bytes)) return false;
    const auto rows = bank.try_read_view(records, bytes);
    if (!rows) return false;
    answer.probed = true;
    for (;;) {
        answer.endpoint = answer.low == answer.high;
        answer.midpoint = (answer.low + answer.high) >> 1;
        const auto offset = answer.midpoint * q.stride;
        const Word value = load(rows->data() + offset);
        ++fields;
        if (value == q.key) {
            answer.result = records + offset;
            break;
        }
        if (signed_value(value) > signed_value(q.key)) answer.high = answer.midpoint - 1;
        else answer.low = answer.midpoint + 1;
        if (answer.endpoint || signed_value(answer.low) > signed_value(answer.high)) break;
    }
    return true;
}

inline bool submit(const Owner &owner, State &s, const Registers &g, Query q, Saved saved, Answer &answer) {
    auto *stats = metrics();
    const auto decline = [&] { if (stats) ++stats->declined; return false; };
    const auto *pc = s.live_instruction_cursor();
    const auto top = g[4];
    if (std::endian::native != std::endian::little || !pc || pc->position != &owner.cursor ||
        !State::has_literal_service_sites(*pc) || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
        s.observe || s.active_mmx || &s.memory != &owner.bank || !owner.receipts || !owner.unwatched ||
        top < 32 || top - 32 < owner.low || top > owner.high || (top & 3) || saved.count > 3 ||
        (saved.width != 4 && saved.width != 2))
        return decline();
    for (const auto service : pc->service_sites)
        if (service >= 0x1e5810 && service <= 0x1e5870) return decline();
    const std::array ranges{Range{top - 32, 32}, Range{saved.address, saved.width * saved.count}};
    const auto writes = std::span(ranges).first(saved.count ? 2u : 1u);
    if (saved.count && (saved.address < top || std::uint64_t(saved.address) + ranges[1].bytes > owner.high ||
                        (saved.address & 3))) return decline();
    for (auto range : writes)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return decline();

    Word fields = 0;
    if (!search(owner.bank, q, writes, answer, fields)) return decline();
    SourceRuntimeNativeWriteWindow output(owner.bank, writes, owner.serial, std::array{owner.receipts});
    if (!output) return decline();
    // No service or caller can observe the search in progress. Publish
    // the surviving words and preserve the logical store serial. The
    // physical stack is never read to obtain an argument or a return.
    const auto emit = [&](Word at, Word value, Word bytes = 4) {
        if (!output.store(at, std::as_bytes(std::span(&value, 1)).first(bytes))) std::terminate();
    };
    emit(top - 4, q.stride);
    emit(top - 8, q.key);
    emit(top - 12, q.table);
    for (Word i = 0; i < saved.count; ++i) emit(saved.address + saved.width * i, saved.words[i], saved.width);
    emit(top - 16, q.resume);
    emit(top - 20, g[3]);
    emit(top - 24, g[5]);
    emit(top - 28, g[6]);
    emit(top - 32, g[7]);
    emit(top - 12, 0);
    if (answer.result) emit(top - 12, answer.result);
    owner.cursor = 0x1e5870;
    if (stats) {
        ++stats->direct;
        stats->probed += answer.probed;
        stats->matches += answer.result != 0;
        stats->fields += fields;
    }
    return true;
}

class Scope {
    Owner owner_;
    const Provider *previous_ = Provider::current;
    Provider provider_{this,
        [](const void *ctx, State &s, const Registers &g, Query q, Saved saved, Answer &answer) {
            return submit(static_cast<const Scope *>(ctx)->owner_, s, g, q, saved, answer);
        },
        [](const void *ctx, State &s) {
            if (&s.memory == &static_cast<const Scope *>(ctx)->owner_.bank)
                if (auto *stats = metrics()) ++stats->indirect;
        }};
public:
    explicit Scope(Owner owner) : owner_(owner) {
        static const bool reference = [] {
            const char *all = std::getenv("HALO2_REFERENCE_RECORD_SEARCH");
            return (all && *all) || std::getenv("HALO2_REFERENCE_FRAME_SEARCH") != nullptr;
        }();
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_search
