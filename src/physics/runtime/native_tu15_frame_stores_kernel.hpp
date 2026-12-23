#pragma once
#include "physics/runtime/native_tu15_frame_stores.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_stores {
using Owner = native_frame_tick::Owner;
struct Counts {
    std::uint64_t groups{}, fields{}, declined{}, copies{}, words{}, impact_requests{}, weather_blocks{};
    ~Counts() {
        if (groups || declined || copies) std::fprintf(stderr,
            "Native field groups: groups=%llu fields=%llu declined=%llu copies=%llu words=%llu"
            " impact_requests=%llu weather_blocks=%llu\n",
            (unsigned long long)groups, (unsigned long long)fields, (unsigned long long)declined,
            (unsigned long long)copies, (unsigned long long)words,
            (unsigned long long)impact_requests, (unsigned long long)weather_blocks);
    }
};

inline Counts *metrics() {
    static const bool measure = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!measure) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool unobserved(const Owner &owner, State &s) {
    const auto *pc = s.live_instruction_cursor();
    return std::endian::native == std::endian::little && pc && pc->position == &owner.cursor &&
        State::has_literal_service_sites(*pc) && s.image == SourcePhysicsContactImage::TitleUpdate15 &&
        !(pc->first_trace && *pc->first_trace) && !(pc->second_trace && *pc->second_trace) &&
        !s.observe && !s.active_mmx && &s.memory == &owner.bank && owner.receipts && owner.unwatched;
}
inline bool copy(const Owner &owner, State &s, Word site, Word source, Word destination, Word count) {
    if (!unobserved(owner, s) || !count || count > 16 || ((source | destination) & 3)) return false;
    for (auto service : s.instruction_cursor->service_sites) if (site == service) return false;
    const Word bytes = count * 4;
    const auto [low, high] = std::minmax(source, destination);
    if (low < owner.low || std::uint64_t(high) + bytes > owner.high || high - low < bytes ||
        !owner.unwatched(owner.receipts, destination, bytes)) return false;
    // One contiguous view proves the ranges cannot alias through a second
    // mapping. Failure before publication leaves the exact scalar prefix.
    const auto frame = owner.bank.try_read_view(low, high - low + bytes);
    if (!frame) return false;
    std::array<Word, 16> data;
    std::memcpy(data.data(), frame->data() + (source - low), bytes);
    if (!source_runtime_try_write_words(owner.bank, destination, std::span(data).first(count), owner.serial,
                                        std::array{owner.receipts})) return false;
    owner.cursor = site;
    if (auto *stats = metrics()) { ++stats->copies; stats->words += count; }
    return true;
}
inline bool submit(const Owner &owner, State &s, Word base, std::span<const Field> fields) {
    auto *stats = metrics();
    const auto decline = [&] { if (stats) ++stats->declined; return false; };
    if (!unobserved(owner, s) || fields.empty()) return decline();
    const auto *pc = s.instruction_cursor;

    // Preflight the entire span. If any byte is unavailable or observed,
    // the ordinary stores must expose the exact prefix preceding a fault.
    Word first = fields.front().offset, end = 0;
    for (const auto &field : fields) {
        if (field.width != 1 && field.width != 2 && field.width != 4) return decline();
        first = std::min(first, Word(field.offset));
        end = std::max(end, Word(field.offset + field.width));
        for (auto service : pc->service_sites) if (field.site == service) return decline();
    }
    if (std::uint64_t(base) + end > (std::uint64_t{1} << 32) ||
        !owner.unwatched(owner.receipts, base + first, end - first)) return decline();
    const std::array ranges{SourceRuntimeNativeWriteRange{base + first, end - first}};
    // Animation channels can reside in physical memory. Pin the current
    // permissions through the last store. This scope has no child calls
    // or observer callbacks, and a protected page still rejects the group.
    SourceRuntimeNativeWriteWindow output(owner.bank, ranges, owner.serial, std::array{owner.receipts},
                                          SourceRuntimeNativeWriteWindow::PinPhysicalPages{});
    if (!output) return decline();
    for (const auto &field : fields) {
        const auto data = std::as_bytes(std::span(&field.value, 1)).first(field.width);
        if (!output.store(base + field.offset, data)) std::terminate();
    }
    owner.cursor = fields.back().site;
    if (stats) {
        ++stats->groups;
        stats->fields += fields.size();
        if (fields.size() == 11 && fields.front().site == 0x100151 && fields.back().site == 0x1027d6)
            ++stats->impact_requests;
        if (fields.size() == 20 && fields.front().site == 0x5068b)
            ++stats->weather_blocks;
    }
    return true;
}

class Scope {
    Owner owner_;
    const Provider *previous_ = Provider::current;
    Provider provider_{&owner_, [](const void *context, State &s, Word base, std::span<const Field> fields) {
        return submit(*static_cast<const Owner *>(context), s, base, fields);
    }, [](const void *context, State &s, Word site, Word src, Word dst, Word count) {
        return copy(*static_cast<const Owner *>(context), s, site, src, dst, count);
    }};
public:
    explicit Scope(Owner owner) : owner_(owner) {
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_STORES") != nullptr;
        if (!reference) Provider::current = &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_stores
