#pragma once

#include "gameplay/objects/native_tu15_indexed_gate_transfer.hpp"
#include "gameplay/objects/native_tu15_indexed_datum_gate_source_owner.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <span>
#include <xmmintrin.h>

namespace halo2::native_indexed_gate_transfer {
using Owner = native_frame_tick::Owner;
using Bytes = std::span<const std::byte>;
enum class Unit { particle_draw, death_cycle };
struct Counts {
    unsigned long long calls{}, elements{}, views{}, locations{}, basis{}, activity{};
    unsigned long long matches{}, stores{}, policy{}, inputs{}, writes{};
    ~Counts() {
        std::fprintf(stderr, "Native indexed gate: calls=%llu elements=%llu views=%llu locations=%llu "
                     "basis=%llu activity=%llu matches=%llu stores=%llu policy=%llu inputs=%llu writes=%llu\n",
                     calls, elements, views, locations, basis, activity, matches, stores, policy, inputs, writes);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts total;
    return &total;
}

inline bool overlaps(Bytes x, Bytes y) noexcept {
    const auto a = reinterpret_cast<std::uintptr_t>(x.data());
    const auto b = reinterpret_cast<std::uintptr_t>(y.data());
    return a < b ? b - a < x.size() : a - b < y.size();
}

// Use the existing 3EB10 predicate. Before writing the original return and
// saved registers, prove every input it reaches can be read unchanged, even
// when two different Xbox addresses alias the same physical storage.
struct Inputs {
    static constexpr auto globals = native_indexed_datum_gate_detail::title_update_15;
    const SourceRuntimeMemory &bank;
    Bytes scratch, cursor;
    Word datum, descriptor;
    Word index{}, bytes{4}, row_count{};
    bool valid{true}, matched{};

    template<unsigned Width>
    Word load(Word address) noexcept {
        if (!valid || address > 0u - Width) {
            valid = false;
            return 0;
        }
        Bytes word{};
        if (const auto *page = bank.direct_page(address, Width))
            word = {page->bytes + (address & 4095u), Width};
        else word = bank.try_read_view(address, Width).value_or(Bytes{});
        if (word.size() != Width || overlaps(word, scratch) || overlaps(word, cursor)) {
            valid = false;
            return 0;
        }
        Word value{};
        std::memcpy(&value, word.data(), Width);
        return value;
    }
    bool valid_datum() const { return datum != 0xffffffffu; }
    bool enabled() {
        const auto value = load<1>(globals.enabled);
        descriptor = (descriptor & 0xffffff00u) | value;
        return value != 0;
    }
    void save_index_register() { bytes = 8; }
    bool has_index() {
        index = load<4>(globals.index);
        return valid && index != 0xffffffffu;
    }
    bool has_selection() {
        const auto selection = load<2>(globals.selection);
        return valid && selection != 0xffffu;
    }
    bool has_rows() {
        descriptor = load<4>(globals.header);
        bytes = 12;
        row_count = load<4>(descriptor + 0xacu);
        return std::bit_cast<std::int32_t>(row_count) > 0;
    }
    bool matches_row() {
        // Both address arithmetic operations wrap at 32 bits. The count
        // gates presence only. The original never clamps the selected index.
        const auto rows = load<4>(descriptor + 0xb0u);
        descriptor = (load<2>(rows + 2u * index) ^ 0x8000u) - 0x8000u;
        return valid && descriptor == datum;
    }
    void accept() { matched = true; }
    bool finish(bool) const { return matched; }
};

class Scope {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    Scope(Owner owner, const Services &services, const void *world, Validate validate, Unit unit)
        : owner_(owner), services_(services), world_(world), validate_(validate), unit_(unit) {
        Provider::current = &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    Unit unit_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, const SourcePhysicsContactMemory &bank,
                                    const Services &services, Word *cursor, Query query) noexcept {
        return static_cast<const Scope *>(self)->run(bank, services, cursor, query);
    }};
    bool owns(Word site) const noexcept {
        if (unit_ == Unit::particle_draw) return site == 0x177152u || site == 0x17756eu;
        return site == 0x17b4bdu || site == 0x17ba8eu || site == 0x17c5ffu;
    }
    bool admitted(const SourcePhysicsContactMemory &bank, const Services &services,
                  Word *cursor, Word site) const noexcept {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (&bank != &owner_.bank || &services != &services_ || cursor != &owner_.cursor ||
            !services.instruction || !services.required_owner || !owner_.receipts || !owner_.unwatched ||
            !owns(site) || !world_ || !validate_ || !validate_(world_, owner_, services) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services) ||
            native_indexed_datum_gate_owner_detail::reference() ||
            std::endian::native != std::endian::little) return false;
        std::uint16_t control;
        asm volatile("fnstcw %0":"=m"(control));
        return (control & 63u) == 63u && (_mm_getcsr() & 0x1f80u) == 0x1f80u;
#else
        return false;
#endif
    }
    Result run(const SourcePhysicsContactMemory &bank, const Services &services,
               Word *cursor, Query q) const noexcept {
        auto *stats = metrics();
        constexpr Word maximum = 12;
        if (!admitted(bank, services, cursor, q.site) || q.stack < maximum ||
            q.stack - maximum < owner_.low || q.stack > owner_.high ||
            !owner_.unwatched(owner_.receipts, q.stack - maximum, maximum)) {
            if (stats) ++stats->policy;
            return {};
        }
        const auto position = std::as_bytes(std::span(cursor, 1));
        const auto scratch = owner_.bank.try_write_extent(q.stack - maximum, maximum);
        if (!scratch || scratch->size() != maximum || overlaps(*scratch, position)) {
            if (stats) ++stats->writes;
            return {};
        }
        Inputs view{owner_.bank, *scratch, position, q.datum, q.descriptor};
        const bool matched = native_indexed_datum_gate_detail::query(view);
        if (!view.valid) {
            if (stats) ++stats->inputs;
            return {};
        }

        // Ordinary unobserved stack storage only. Commit exactly the words
        // reached in source order. No saved word can change before POP/RET.
        const std::array ranges{SourceRuntimeNativeWriteRange{q.stack - view.bytes, view.bytes}};
        const std::array<const void *, 1> inert{owner_.receipts};
        SourceRuntimeNativeWriteWindow output(owner_.bank, ranges, owner_.serial, inert);
        if (!output) {
            if (stats) ++stats->writes;
            return {};
        }
        const auto push = [&](Word site, Word address, Word value) {
            *cursor = site;
            if (!output.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
        };
        push(q.site, q.stack - 4, q.site + 5);
        if (view.bytes >= 8) push(0x3eb21, q.stack - 8, q.saved_index);
        if (view.bytes == 12) push(0x3eb3d, q.stack - 12, q.saved_row);
        *cursor = 0x3eb5au;
        if (stats) {
            ++stats->calls;
            stats->matches += matched;
            stats->stores += output.writes();
            switch (q.site) {
            case 0x177152u: ++stats->elements; break;
            case 0x17756eu: ++stats->views; break;
            case 0x17b4bdu: ++stats->locations; break;
            case 0x17ba8eu: ++stats->basis; break;
            case 0x17c5ffu: ++stats->activity; break;
            }
        }
        return {true, matched, view.descriptor, view.row_count};
    }
};
} // namespace halo2::native_indexed_gate_transfer
