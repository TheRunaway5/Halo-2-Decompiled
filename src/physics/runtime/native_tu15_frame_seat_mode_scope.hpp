#pragma once

#include "physics/runtime/native_tu15_frame_seat_mode.hpp"
#include "gameplay/units/native_tu15_seat_mode.hpp"
#include "physics/runtime/native_tu15_frame_effect_body_kernel.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_seat_mode {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, seated{}, inputs{}, writes{};
    unsigned long long no_record{}, no_vehicle{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame seat mode: calls=%llu direct=%llu policy=%llu seated=%llu inputs=%llu writes=%llu "
            "no_record=%llu no_vehicle=%llu stores=%llu\n",
            calls, direct, policy, seated, inputs, writes, no_record, no_vehicle, stores);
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
                "HALO2_REFERENCE_FRAME_SEAT_MODE", "HALO2_REFERENCE_SEAT_MODE",
                "HALO2_VERIFY_SEAT_MODE", "HALO2_REFERENCE_MODE_ACTION",
                "HALO2_VERIFY_MODE_ACTION", "HALO2_REFERENCE_SEAT_CAMERA_MODE",
                "HALO2_VERIFY_SEAT_CAMERA_MODE", "HALO2_REFERENCE_FRAME_BODY_QUERY",
                "HALO2_REFERENCE_FRAME_WORDS", "HALO2_REFERENCE_WRITE_DISPATCH",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_REFERENCE_SCALAR_STACK_POPS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCOPED_ACCESS",
                "HALO2_REFERENCE_EMPTY_FP_TRANSFER", "HALO2_REFERENCE_SCALAR_VECTOR_READS",
                "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_LIVE_DISPATCH_STATS"})
            if (std::getenv(key)) return true;
        return native_motion_transfer::reference() || native_object_body_owner_detail::reference();
    }();
    return disabled;
}

enum class Result { completed, seated, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    constexpr Word kStackBytes = 32u;
    const auto top = r.gp[4];
    if (r.gp[3] != r.unit || top < kStackBytes || (top & 3u) || top - kStackBytes < o.low ||
        std::uint64_t(top) + 4ull > o.high || std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack_span = o.bank.try_write_extent(top - kStackBytes, kStackBytes + 4u);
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

    const Bytes stack_write_view = stack_span->subspan(0u, kStackBytes);
    Word mode_addr{};
    std::memcpy(&mode_addr, stack_span->data() + kStackBytes, 4u);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(o.bank, top, 4u);
#endif
    if (mode_addr > 0xfffffffeu) return Result::inputs;
    const auto mode_view = o.bank.try_write_extent(mode_addr, 2u);
    if (!mode_view || !separate(*mode_view) || overlaps(*mode_view, *stack_span))
        return Result::inputs;

    // Inline 0xbcdf0(EAX = unit, mask = 3u). Before CALL 0xbcdf0, ECX/EDX are
    // still the caller's entry values; ESI was zeroed and EDI is r.gp[7].
    native_frame_effect_transfer::BodyQuery q{false, r.unit, 3u, r.gp, r.gp[1], r.gp[2]};
    native_frame_effect_transfer::BodyView view{{o.bank, stack_write_view,
                                                 std::as_bytes(std::span(&s, 1)),
                                                 std::as_bytes(std::span(&o.cursor, 1))}, q};
    const Word record = native_object_body_detail::lookup(view);
    if (!view.fields.valid) return Result::inputs;

    Word vehicle = native_seat_mode::none;
    if (record != 0u) {
        if (record > 0xffffffe8u) return Result::inputs;
        const Word veh_addr = record + native_seat_mode::record::vehicle;
        Bytes veh_view{};
        if (const auto *p = o.bank.direct_page(veh_addr, 4u))
            veh_view = {p->bytes + (veh_addr & 4095u), 4u};
        else
            veh_view = o.bank.try_read_view(veh_addr, 4u).value_or(Bytes{});
        if (veh_view.size() != 4u || !separate(veh_view) ||
            overlaps(veh_view, *stack_span) || overlaps(veh_view, *mode_view))
            return Result::inputs;
        std::memcpy(&vehicle, veh_view.data(), 4u);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        execution_accounting::RequiredCall::copied(o.bank, veh_addr, 4u);
#endif
        if (vehicle != native_seat_mode::none) return Result::seated;
    }

    if (!o.unwatched(o.receipts, top - kStackBytes, kStackBytes) ||
        !o.unwatched(o.receipts, mode_addr, 2u))
        return Result::writes;

    // Exact final stack image below top (top - 4*(k+1)):
    //   1: resume        (CALL 158340)
    //   2: 0             (PUSH ECX, then local_clear = 0 at 158349)
    //   3: r.gp[6]       (PUSH ESI at 158341)
    //   4: r.gp[7]       (PUSH EDI at 158342)
    //   5: 3             (PUSH 3 at 158345)
    //   6: 0x158352      (CALL bcdf0 at 15834d)
    //   7: 0             (PUSH ESI=0 at bcdf0)
    //   8: r.gp[7]       (PUSH EDI at bcdf1)
    const std::array<Word, 8> sw{
        r.resume, 0u, r.gp[6], r.gp[7], 3u, 0x158352u, 0u, r.gp[7]};
    const std::uint16_t zero_mode = 0u;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const std::array<SourceRuntimeNativeWriteRange, 2> ranges{{
            {top - kStackBytes, kStackBytes},
            {mode_addr, 2u},
        }};
        Window window(o.bank, ranges, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        for (unsigned k = 0u; k < 8u; ++k) {
            o.cursor = k == 0u ? r.site : 0x158340u;
            if (!window.store(top - 4u * (k + 1u), std::as_bytes(std::span(&sw[k], 1))))
                std::terminate();
        }
        o.cursor = 0x15835au;
        if (!window.store(mode_addr, std::as_bytes(std::span(&zero_mode, 1))))
            std::terminate();
    }

    s.gp = r.gp;
    s.gp[0] = record == 0u ? (mode_addr & 0xffff0000u) : 0xffff0000u;
    s.gp[1] = 0u;
    s.gp[2] = q.edx;
    s.gp[4] = top + 4u;
    if (record == 0u)
        s.flags.logic(0u, 4);
    else
        s.flags.minus(native_seat_mode::none, native_seat_mode::none, 4);
    s.fp.status = s.fp.word();
    o.cursor = 0x158442u;

    native_seat_mode_detail::coverage().fetch_or(
        std::uint64_t{1} << unsigned(native_seat_mode_detail::Branch::unseated),
        std::memory_order_relaxed);
    if (stats) {
        stats->no_record += record == 0u;
        stats->no_vehicle += record != 0u;
        stats->stores += 9u;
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
            stats->seated += result == Result::seated;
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
} // namespace halo2::native_frame_seat_mode
