#pragma once

#include "physics/runtime/native_tu15_frame_countdown_step.hpp"
#include "physics/runtime/native_tu15_countdown_step.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_countdown_step {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, stepped{}, inputs{}, writes{};
    unsigned long long counted{}, disabled{}, blocked{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame countdown step: calls=%llu direct=%llu policy=%llu stepped=%llu inputs=%llu writes=%llu "
            "counted=%llu disabled=%llu blocked=%llu stores=%llu\n",
            calls, direct, policy, stepped, inputs, writes, counted, disabled, blocked, stores);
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
                "HALO2_REFERENCE_FRAME_COUNTDOWN_STEP", "HALO2_REFERENCE_COUNTDOWN_STEP",
                "HALO2_VERIFY_COUNTDOWN_STEP", "HALO2_REFERENCE_ANIMATION_STEP",
                "HALO2_VERIFY_ANIMATION_STEP", "HALO2_REFERENCE_ANIMATION_REQUEST",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference();
    }();
    return disabled;
}

namespace logic = native_countdown_step;
enum class Result { completed, stepped, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    const auto top = r.gp[4];
    if (r.record != r.gp[0] || r.record > 0xffffffe0u ||
        top < 4u || (top & 3u) || top - 4u < o.low || std::uint64_t(top) + 12ull > o.high ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack = o.bank.try_write_extent(top - 4u, 4u);
    const auto rec_view = o.bank.try_write_extent(r.record + 0x10u, 8u);
    if (!stack || !rec_view) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack) || !separate(*rec_view) || overlaps(*stack, *rec_view))
        return Result::inputs;

    const std::uint8_t count = std::to_integer<std::uint8_t>((*rec_view)[0]);
    const std::uint8_t blocking = std::to_integer<std::uint8_t>((*rec_view)[1]);
    const std::uint8_t enabled = std::to_integer<std::uint8_t>((*rec_view)[2]);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(o.bank, r.record + 0x10u, 1u);
#endif

    native_countdown_step_detail::Branch branch;
    auto fl = s.flags;
    fl.logic(0u, 4);
    fl.minus(count, 0u, 1);
    Word out_ecx = (r.gp[1] & 0xffffff00u) | count;
    Word exit_pc = 0x1cebcdu;

    if (count != 0u) {
        const Word dec = fl.increment(count, 1, true) & 0xffu;
        out_ecx = (r.gp[1] & 0xffffff00u) | dec;
        exit_pc = 0x1ceb86u;
        branch = native_countdown_step_detail::Branch::counted;
    } else {
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank, r.record + 0x12u, 1u);
#endif
        fl.logic(enabled & logic::enabled_bit, 1);
        if (fl.zf) {
            branch = native_countdown_step_detail::Branch::disabled;
        } else {
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
            execution_accounting::RequiredCall::copied(o.bank, r.record + 0x11u, 1u);
#endif
            fl.logic(blocking & logic::blocking_bits, 1);
            if (!fl.zf) {
                branch = native_countdown_step_detail::Branch::blocked;
            } else {
                return Result::stepped;
            }
        }
    }

    const Word rec_write_addr = (count != 0u) ? (r.record + 0x10u) : (r.record + 0x14u);
    const Word rec_write_len = (count != 0u) ? 8u : 4u;
    if (!o.unwatched(o.receipts, top - 4u, 4u) ||
        !o.unwatched(o.receipts, rec_write_addr, rec_write_len))
        return Result::writes;

    const std::uint16_t zero16 = 0u;
    const std::uint8_t next_count = std::uint8_t(out_ecx & 0xffu);
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{
            {top - 4u, 4u},
            {rec_write_addr, rec_write_len},
        }};
        Window window(o.bank, ranges, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
        o.cursor = 0x1ceb77u;
        if (!window.store(r.record + 0x14u, std::as_bytes(std::span(&zero16, 1)))) std::terminate();
        o.cursor = 0x1ceb7bu;
        if (!window.store(r.record + 0x16u, std::as_bytes(std::span(&zero16, 1)))) std::terminate();
        if (count != 0u) {
            o.cursor = 0x1ceb83u;
            if (!window.store(r.record + 0x10u, std::as_bytes(std::span(&next_count, 1)))) std::terminate();
        }
    }

    s.gp = r.gp;
    s.gp[1] = out_ecx;
    s.gp[2] = 0u;
    s.gp[4] = top + 12u;
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = exit_pc;
    native_countdown_step_detail::coverage().fetch_or(
        std::uint64_t{1} << unsigned(branch), std::memory_order_relaxed);
    if (stats) {
        stats->counted += branch == native_countdown_step_detail::Branch::counted;
        stats->disabled += branch == native_countdown_step_detail::Branch::disabled;
        stats->blocked += branch == native_countdown_step_detail::Branch::blocked;
        stats->stores += count != 0u ? 4u : 3u;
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
            stats->stepped += result == Result::stepped;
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
} // namespace halo2::native_frame_countdown_step
