#pragma once

#include "physics/runtime/native_tu15_frame_component_velocities.hpp"
#include "physics/runtime/native_tu15_phantom_island.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_component_velocities {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, active{}, inputs{}, writes{};
    unsigned long long no_component{}, asleep_empty{}, asleep_bodies{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame component velocities: calls=%llu direct=%llu policy=%llu active=%llu inputs=%llu writes=%llu "
            "no_component=%llu asleep_empty=%llu asleep_bodies=%llu stores=%llu\n",
            calls, direct, policy, active, inputs, writes, no_component, asleep_empty, asleep_bodies, stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool disabled = [] {
        for (const auto *key : {
                "HALO2_REFERENCE_FRAME_COMPONENT_VELOCITIES", "HALO2_REFERENCE_COMPONENT_UPDATES",
                "HALO2_REFERENCE_PHANTOM_ISLAND", "HALO2_REFERENCE_OBJECT_MOTION_TAIL",
                "HALO2_VERIFY_OBJECT_MOTION_TAIL", "HALO2_REFERENCE_UPDATE_COMMON",
                "HALO2_VERIFY_UPDATE_COMMON", "HALO2_REFERENCE_FRAME_WORDS",
                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCALAR_STACK_POPS", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_EMPTY_FP_TRANSFER",
                "HALO2_REFERENCE_SCALAR_VECTOR_READS", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_CENSUS_NATIVE_BRIDGES",
                "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

enum class Result { completed, active, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    constexpr Word kNone = 0xffffffffu;
    constexpr Word kMaxStack = 40u;
    const auto top = r.gp[4];
    if (r.handle != r.gp[0] || top < kMaxStack || (top & 3u) || top - kMaxStack < o.low ||
        std::uint64_t(top) + 8ull > o.high || std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack_span = o.bank.try_write_extent(top - kMaxStack, kMaxStack + 8u);
    if (!stack_span) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack_span)) return Result::inputs;

    bool valid = true;
    const auto read = [&](Word address, unsigned width) -> Word {
        if (!valid || address > 0u - width) {
            valid = false;
            return 0u;
        }
        Bytes field{};
        if (const auto *p = o.bank.direct_page(address, width))
            field = {p->bytes + (address & 4095u), width};
        else
            field = o.bank.try_read_view(address, width).value_or(Bytes{});
        if (field.size() != width || !separate(field) || overlaps(field, *stack_span)) {
            valid = false;
            return 0u;
        }
        Word value{};
        std::memcpy(&value, field.data(), width);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank, address, width);
#endif
        return value;
    };

    const Word table = read(0x4ecbd0u, 4u);
    if (!valid || table > 0xffffffbbu) return Result::inputs;
    const Word datums = read(table + 0x44u, 4u);
    const Word slot = (r.handle & 0xffffu) * 12u;
    if (!valid || std::uint64_t(datums) + slot + 12ull > 0x100000000ull) return Result::inputs;
    const Word obj = read(datums + slot + 8u, 4u);
    if (!valid || obj > 0xffffff4bu) return Result::inputs;
    const Word comp_h = read(obj + 0xb4u, 4u);
    if (!valid) return Result::inputs;

    // Fast path A: object has no Havok component.
    if (comp_h == kNone) {
        if (!o.unwatched(o.receipts, top - 8u, 8u)) return Result::writes;
        {
            using Window = SourceRuntimeNativeWriteWindow;
            const SourceRuntimeNativeWriteRange range{top - 8u, 8u};
            Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
            if (!window) return Result::writes;
            o.cursor = r.site;
            if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
            o.cursor = 0x1cd6a5u;
            if (!window.store(top - 8u, std::as_bytes(std::span(&r.gp[7], 1)))) std::terminate();
        }
        s.gp = r.gp;
        s.gp[0] = kNone;
        s.gp[1] = datums;
        s.gp[4] = top + 8u;
        s.flags.minus(kNone, kNone, 4);
        s.fp.status = s.fp.word();
        o.cursor = 0x1cd7e2u;
        if (stats) {
            ++stats->no_component;
            stats->stores += 2u;
        }
        return Result::completed;
    }

    // Fast path B: force_wake == 0 and all component bodies asleep in 0x1d9ec0.
    const std::uint8_t force_wake = std::to_integer<std::uint8_t>((*stack_span)[kMaxStack + 4u]);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(o.bank, top + 4u, 1u);
#endif
    if (force_wake != 0u) return Result::active;

    const Word comp_table = read(0x52be5cu, 4u);
    if (!valid || comp_table > 0xffffffbbu) return Result::inputs;
    const Word comp_datums = read(comp_table + 0x44u, 4u);
    const Word comp_off = ((comp_h & 0xffffu) * 5u) << 5u;
    if (!valid || std::uint64_t(comp_datums) + comp_off + 0x80ull > 0x100000000ull) return Result::inputs;
    const Word component = comp_datums + comp_off;

    namespace field = native_phantom_island_detail;
    const Word count = read(component + field::component_count, 4u);
    if (!valid) return Result::inputs;
    const bool positive = std::bit_cast<std::int32_t>(count) > 0;
    if (positive) {
        if (count > 32u) return Result::active;
        const Word entries = read(component + field::component_entries, 4u);
        if (!valid) return Result::inputs;
        for (Word row = 0u; row < count; ++row) {
            const std::uint64_t entry_addr = std::uint64_t(entries) + std::uint64_t(row) * field::entry_stride + field::entry_body;
            if (entry_addr + 4ull > 0x100000000ull) return Result::inputs;
            const Word body = read(Word(entry_addr), 4u);
            if (!valid || body > 0u - (field::body_island + 4u)) return Result::inputs;
            const Word island = read(body + field::body_island, 4u);
            if (!valid) return Result::inputs;
            if (island != 0u) {
                if (island > 0u - (field::island_active + 1u)) return Result::inputs;
                const Word active = read(island + field::island_active, 1u);
                if (!valid) return Result::inputs;
                if (active != 0u) return Result::active;
            }
        }
    }

    const Word stack_bytes = positive ? 40u : 28u;
    if (!o.unwatched(o.receipts, top - stack_bytes, stack_bytes)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - stack_bytes, stack_bytes};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        const Word output = top - 17u; // (top - 12) - 5
        const Word ecx_word = positive ? (comp_datums & 0x00ffffffu) : comp_datums;
        const std::array<Word, 10> sw{
            r.resume, r.gp[7], r.gp[6], 0x1cd6ebu, ecx_word, r.gp[3], r.gp[5], slot, output, 0x1d9ee2u
        };
        const unsigned words = stack_bytes / 4u;
        for (unsigned k = 0u; k < words; ++k) {
            o.cursor = k == 0u ? r.site : 0x1cd6a5u;
            if (!window.store(top - 4u * (k + 1u), std::as_bytes(std::span(&sw[k], 1)))) std::terminate();
        }
    }

    s.gp = r.gp;
    s.gp[0] = count & 0xffffff00u;
    s.gp[1] = positive ? (comp_datums & 0x00ffffffu) : comp_datums;
    s.gp[2] = positive ? (top - 17u) : comp_table;
    s.gp[4] = top + 8u;
    s.flags.logic(0u, 1);
    s.fp.status = s.fp.word();
    o.cursor = 0x1cd7e2u;
    if (stats) {
        stats->asleep_empty += !positive;
        stats->asleep_bodies += positive;
        stats->stores += stack_bytes / 4u;
    }
    return Result::completed;
}

template<class World> class Scope {
    const Owner owner_;
    const Services &live_;
    const World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Request r) {
        return static_cast<const Scope *>(p)->invoke(s, r);
    }};
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, r, stats);
        if (stats) {
            stats->direct += result == Result::completed;
            stats->active += result == Result::active;
            stats->inputs += result == Result::inputs;
            stats->writes += result == Result::writes;
        }
        return result == Result::completed;
#else
        return false;
#endif
    }
public:
    Scope(Owner owner, const Services &live, const World &world)
        : owner_(owner), live_(live), world_(world) {
        Provider::current = previous_ ? previous_ : (reference() ? nullptr : &provider_);
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_component_velocities
