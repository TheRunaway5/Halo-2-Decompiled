#pragma once

#include "physics/runtime/native_tu15_frame_object_position.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_object_position {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, attached{}, inputs{}, writes{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame object position: calls=%llu direct=%llu policy=%llu attached=%llu "
            "inputs=%llu writes=%llu stores=%llu\n",
            calls, direct, policy, attached, inputs, writes, stores);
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
                "HALO2_REFERENCE_FRAME_OBJECT_POSITION", "HALO2_REFERENCE_UNIT_CAMERA_POSITION",
                "HALO2_VERIFY_UNIT_CAMERA_POSITION", "HALO2_REFERENCE_PLAYERS_FACING",
                "HALO2_VERIFY_PLAYERS_FACING", "HALO2_REFERENCE_ROOT_POINT",
                "HALO2_VERIFY_ROOT_POINT", "HALO2_REFERENCE_FRAME_WORDS",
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

enum class Result { completed, attached, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    const auto top = r.gp[4];
    if (top < 4u || (top & 3u) || top - 4u < o.low || top > o.high ||
        r.handle != r.gp[0] || r.dst != r.gp[6] || r.dst > 0xfffffff4u ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack = o.bank.try_write_extent(top - 4u, 4u);
    const auto out_view = o.bank.try_write_extent(r.dst, 12u);
    if (!stack || !out_view) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack) || !separate(*out_view) || overlaps(*stack, *out_view))
        return Result::inputs;

    bool valid = true;
    const auto read32 = [&](Word address) -> Word {
        if (!valid || address > 0xfffffffcu) {
            valid = false;
            return 0u;
        }
        Bytes field{};
        if (const auto *p = o.bank.direct_page(address, 4u))
            field = {p->bytes + (address & 4095u), 4u};
        else
            field = o.bank.try_read_view(address, 4u).value_or(Bytes{});
        if (field.size() != 4u || !separate(field) ||
            overlaps(field, *stack) || overlaps(field, *out_view)) {
            valid = false;
            return 0u;
        }
        Word value{};
        std::memcpy(&value, field.data(), 4u);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank, address, 4u);
#endif
        return value;
    };

    const Word table = read32(0x4ecbd0u);
    if (!valid || table > 0xffffffbbu) return Result::inputs;
    const Word datums = read32(table + 0x44u);
    const Word slot_off = (r.handle & 0xffffu) * 12u + 8u;
    if (!valid || std::uint64_t(datums) + slot_off + 4ull > 0x100000000ull) return Result::inputs;
    const Word obj = read32(datums + slot_off);
    if (!valid || obj > 0xffffff90u) return Result::inputs;
    const Word parent = read32(obj + 0x14u);
    if (!valid) return Result::inputs;
    if (parent != 0xffffffffu) return Result::attached;

    const Word pos_base = obj + 0x64u;
    const Word px = read32(pos_base);
    const Word py = read32(pos_base + 4u);
    const Word pz = read32(pos_base + 8u);
    if (!valid) return Result::inputs;

    if (!o.unwatched(o.receipts, top - 4u, 4u) || !o.unwatched(o.receipts, r.dst, 12u))
        return Result::writes;

    {
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{
            {top - 4u, 4u},
            {r.dst, 12u},
        }};
        Window window(o.bank, ranges, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
        o.cursor = 0xbbe24u;
        if (!window.store(r.dst, std::as_bytes(std::span(&px, 1)))) std::terminate();
        o.cursor = 0xbbe29u;
        if (!window.store(r.dst + 4u, std::as_bytes(std::span(&py, 1)))) std::terminate();
        o.cursor = 0xbbe2fu;
        if (!window.store(r.dst + 8u, std::as_bytes(std::span(&pz, 1)))) std::terminate();
    }

    s.gp = r.gp;
    s.gp[0] = r.dst;
    s.gp[1] = r.dst;
    s.gp[2] = py;
    (void)s.flags.plus(obj, 0x64u, 4);
    s.fp.status = s.fp.word();
    o.cursor = 0xbbe34u;
    if (stats) stats->stores += 4u;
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
            stats->attached += result == Result::attached;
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
} // namespace halo2::native_frame_object_position
