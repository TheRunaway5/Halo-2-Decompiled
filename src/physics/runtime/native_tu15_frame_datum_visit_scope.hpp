#pragma once

#include "physics/runtime/native_tu15_frame_datum_visit.hpp"
#include "gameplay/native_tu15_datum_visit.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "rendering/models/source_model_inline_cpu_bitmap_tu15.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>

namespace halo2::native_frame_datum_visit {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, walked{}, inputs{}, writes{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame datum visit: calls=%llu direct=%llu policy=%llu walked=%llu "
            "inputs=%llu writes=%llu stores=%llu\n",
            calls, direct, policy, walked, inputs, writes, stores);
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
                "HALO2_REFERENCE_FRAME_DATUM_VISIT", "HALO2_REFERENCE_DATUM_VISIT",
                "HALO2_VERIFY_DATUM_VISIT", "HALO2_REFERENCE_ATTACHMENT_UPDATE",
                "HALO2_VERIFY_ATTACHMENT_UPDATE", "HALO2_REFERENCE_FRAME_WORDS",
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

enum class Result { completed, walked, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Word high_limit, Counts *stats) {
    const auto top = r.gp[4];
    if (top < 4u || (top & 3u) || top - 4u < o.low || std::uint64_t(top) + 8ull > high_limit ||
        std::endian::native != std::endian::little)
        return Result::inputs;

    const auto stack = o.bank.try_write_extent(top - 4u, 4u);
    if (!stack) return Result::inputs;

    const auto overlaps = [](Bytes a, Bytes b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    };
    const auto separate = [&, state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        return !overlaps(bytes, state) && !overlaps(bytes, caller) && !overlaps(bytes, pc);
    };
    if (!separate(*stack)) return Result::inputs;

    Bytes qview{};
    if (const auto *p = o.bank.direct_page(top, 2u))
        qview = {p->bytes + (top & 4095u), 2u};
    else
        qview = o.bank.try_read_view(top, 2u).value_or(Bytes{});
    if (qview.size() != 2u || !separate(qview) || overlaps(qview, *stack))
        return Result::inputs;

    std::uint16_t quiet_word{};
    std::memcpy(&quiet_word, qview.data(), 2u);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    execution_accounting::RequiredCall::copied(o.bank, top, 2u);
#endif
    if (quiet_word == 0u) return Result::walked;

    if (!o.unwatched(o.receipts, top - 4u, 4u)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - 4u, 4u};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1}, Window::PinPhysicalPages{});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
    }

    s.gp = r.gp;
    s.gp[4] = top + 8u;
    s.flags.minus(quiet_word, 0u, 2);
    s.fp.status = s.fp.word();
    o.cursor = 0x11879au;
    native_datum_visit_detail::coverage().fetch_or(
        std::uint64_t{1} << unsigned(native_datum_visit_detail::Branch::quiet), std::memory_order_relaxed);
    if (stats) ++stats->stores;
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
    bool admit_routed_or_nested(const State &s, Word *cursor, Word &high_limit) const {
        const auto *pc = s.live_instruction_cursor();
        const bool same_bank = (&s.memory == &owner_.bank && &s.services == &live_ &&
                                s.immutable_cursor.cursor == &live_.instruction_cursor);
        const bool routed = !same_bank &&
            private_cpu_bitmap::BitmapInstructions::routes_probe(s.memory, s.services, owner_.bank, live_);
        if (!same_bank && !routed) return false;
        if (s.observe || s.active_mmx || s.fp.count != 0 ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            cursor != &owner_.cursor || !pc || pc->position != cursor ||
            !s.has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            !live_.instruction || !live_.instruction_cursor.callback_type ||
            live_.instruction_cursor.executor != std::this_thread::get_id() ||
            live_.instruction.target_type() != *live_.instruction_cursor.callback_type ||
            !live_.required_owner || !owner_.receipts || !owner_.unwatched ||
            !world_.vehicle_input_resets.empty() ||
            !World::valid_frame_transfer(&world_, owner_, live_) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_))
            return false;
        if (world_.execution_depth == 1 && !world_.nested_caller_frame) {
            high_limit = owner_.high;
        } else if (world_.execution_depth == 2 && world_.nested_caller_frame) {
            high_limit = std::min(owner_.high, world_.nested_caller_frame->first);
        } else {
            return false;
        }
        const auto entry = native_motion_transfer::controls();
        std::uint16_t status{};
        asm volatile("fnstsw %0" : "=m"(status) :: "memory");
        return (entry.x87_control_word & 63u) == 63u && (entry.mxcsr & 0x1f80u) == 0x1f80u && !(status & 0x80u);
    }
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        Word high_limit = owner_.high;
        if (!native_motion_transfer::admit(world_, owner_, live_, s, r.cursor)) {
            if (!admit_routed_or_nested(s, r.cursor, high_limit)) {
                if (stats) ++stats->policy;
                return false;
            }
        }
        if (s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, r, high_limit, stats);
        if (stats) {
            stats->direct += result == Result::completed;
            stats->walked += result == Result::walked;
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
} // namespace halo2::native_frame_datum_visit
