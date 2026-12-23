#pragma once

#include "physics/runtime/native_tu15_frame_motion_kind.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "physics/runtime/native_tu15_object_queries_frame.hpp"
#include "halo2/detail/source_runtime_render_fields.hpp"
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include <bit>
#include <cstdio>

namespace halo2::native_frame_motion_kind {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Bytes = std::span<const std::byte>;

struct Counts {
    unsigned long long calls{}, direct{}, policy{}, inputs{}, writes{};
    unsigned long long kind_six{}, other_kind{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native frame motion kind: calls=%llu direct=%llu policy=%llu inputs=%llu writes=%llu "
            "kind_six=%llu other_kind=%llu stores=%llu\n",
            calls, direct, policy, inputs, writes, kind_six, other_kind, stores);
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
                "HALO2_REFERENCE_FRAME_MOTION_KIND", "HALO2_REFERENCE_FRAME_FIXED_QUERIES",
                "HALO2_REFERENCE_OBJECT_QUERIES", "HALO2_REFERENCE_UPDATE_MOTION",
                "HALO2_VERIFY_UPDATE_MOTION", "HALO2_REFERENCE_COMPONENT_UPDATES",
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

enum class Result { completed, inputs, writes };

inline Result deliver(const Owner &o, State &s, Request r, Counts *stats) {
    const auto top = r.gp[4];
    if (top < 8u || (top & 3u) || top - 8u < o.low || top > o.high ||
        std::endian::native != std::endian::little)
        return Result::inputs;
    const auto stack = o.bank.try_write_extent(top - 8u, 8u);
    if (!stack) return Result::inputs;
    const auto separate = [state = std::as_bytes(std::span(&s, 1)),
                           caller = std::as_bytes(std::span(&r.gp, 1)),
                           pc = std::as_bytes(std::span(&o.cursor, 1))](Bytes bytes) {
        const std::less<const std::byte *> before;
        const auto disjoint = [&](Bytes v) {
            return !before(bytes.data(), v.data() + v.size()) || !before(v.data(), bytes.data() + bytes.size());
        };
        return disjoint(state) && disjoint(caller) && disjoint(pc);
    };
    if (!separate(*stack)) return Result::inputs;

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
        const std::less<const std::byte *> before;
        if (field.size() != 4u || !separate(field) ||
            (before(field.data(), stack->data() + 8) && before(stack->data(), field.data() + 4))) {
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

    Registers gp = r.gp;
    auto fl = s.flags;
    using namespace native_object_tick_detail::boundary;

    gp[edx] = read32(gp[ecx] + 0x70u);
    gp[eax] = fl.shift(3u * gp[eax], 5u, 4);
    gp[eax] = read32(gp[edx] + gp[eax] + 0x40u);
    gp[ecx] = read32(gp[eax] + 0x3cu);
    gp[edx] = read32(gp[ecx]);
    const Word target = read32(gp[edx] + 0x18u);
    if (!valid || (target != 0x2e8cf0u && target != 0x31dd70u))
        return Result::inputs;
    const Word kind_val = native_object_queries::result_for(target);
    if (!kind_val) return Result::inputs;

    gp[eax] = kind_val;
    gp[eax] = fl.minus(gp[eax], 6u, 4);
    gp[eax] = fl.minus(0u, gp[eax], 4);
    gp[eax] = fl.borrow(gp[eax], gp[eax], 4);
    gp[eax] = fl.increment(gp[eax], 4, false);

    if (!o.unwatched(o.receipts, top - 8u, 8u)) return Result::writes;
    {
        using Window = SourceRuntimeNativeWriteWindow;
        const SourceRuntimeNativeWriteRange range{top - 8u, 8u};
        Window window(o.bank, {&range, 1}, o.serial, {&o.receipts, 1});
        if (!window) return Result::writes;
        o.cursor = r.site;
        if (!window.store(top - 4u, std::as_bytes(std::span(&r.resume, 1)))) std::terminate();
        const Word inner_resume = 0x1d8ec5u;
        o.cursor = 0x1d8ec2u;
        if (!window.store(top - 8u, std::as_bytes(std::span(&inner_resume, 1)))) std::terminate();
    }
    s.gp = gp;
    s.flags = fl;
    s.fp.status = s.fp.word();
    o.cursor = 0x1d8ecdu;
    if (stats) {
        stats->kind_six += gp[eax] != 0u;
        stats->other_kind += gp[eax] == 0u;
        stats->stores += 2u;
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
    bool admit_remapped(const State &s, const Request &r) const {
        static const bool ref_remap = [] {
            const auto *p = std::getenv("HALO2_REFERENCE_PHANTOM_REMAP");
            return p && *p;
        }();
        if (ref_remap || r.site < r.observed_site) return false;
        const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        const auto *pc = map && map->source == &live_ ? map->live_cursor() : nullptr;
        const std::array<Word, 1> sites{r.observed_site};
        if (!pc || pc->position != &owner_.cursor || !map->covers(sites, r.site - r.observed_site) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            &s.memory != &owner_.bank || s.observe || s.active_mmx || s.fp.count != 0 ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            !s.services.required_owner || !live_.required_owner || !owner_.receipts || !owner_.unwatched ||
            world_.execution_depth != 1 || world_.nested_caller_frame || !world_.vehicle_input_resets.empty() ||
            !World::valid_frame_transfer(&world_, owner_, live_) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_))
            return false;
        const auto entry = native_motion_transfer::controls();
        std::uint16_t status{};
        asm volatile("fnstsw %0" : "=m"(status) :: "memory");
        return (entry.x87_control_word & 63u) == 63u && (entry.mxcsr & 0x1f80u) == 0x1f80u && !(status & 0x80u);
    }
    bool invoke(State &s, Request r) const {
#if defined(__x86_64__) && !defined(_MSC_VER)
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const bool direct_ok = r.cursor && r.site == r.observed_site &&
            native_motion_transfer::admit(world_, owner_, live_, s, r.cursor);
        if ((!direct_ok && !admit_remapped(s, r)) ||
            s.fp.top > 7 || (s.other_flags & 0xcd5u)) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto result = deliver(owner_, s, r, stats);
        if (stats) {
            stats->direct += result == Result::completed;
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
} // namespace halo2::native_frame_motion_kind
