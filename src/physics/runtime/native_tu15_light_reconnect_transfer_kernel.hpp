#pragma once

#include "physics/runtime/native_tu15_light_reconnect_transfer.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/native_object_factory_attachments_tu15.hpp"
#include "halo2/native_object_factory_placement_tu15.hpp"
#include "halo2/source_effect_compiled_symbols_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <utility>

namespace halo2::native_light_reconnect_transfer {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsContactRuntimeServices;
using Lease = SourceRuntimeNativeWriteLease;
using Arithmetic = NativeTu15PhysicsFrameFp;

inline constexpr Word site = 0xc100fu;
inline constexpr Word resume = 0xc1014u;
inline constexpr Word target = 0xc4d30u;

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_LIGHT_RECONNECT", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_OBJECT_SUBTREE", "HALO2_VERIFY_OBJECT_SUBTREE", "HALO2_REFERENCE_OBJECT_TICK",
                "HALO2_VERIFY_OBJECT_TICK", "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_INSTRUCTION_CENSUS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return value;
}

struct Counts {
    unsigned long long calls{}, tick{}, placement{}, stores{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr,
            "Native frame light reconnect: calls=%llu tick=%llu placement=%llu stores=%llu declined=%llu faults=%llu\n",
            calls, tick, placement, stores, declined, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

class Scope {
public:
    // The tick owns ordinary scratch. BA630 runs under the presentation
    // placement's lease, which excludes that same scratch from its journal.
    template<class World>
    Scope(Owner owner, const Services &services, World &world,
          const Lease *placement = nullptr, const void *journal = nullptr)
        : owner_(owner), services_(services), world_(&world), placement_(placement), journal_(journal),
          validate_([](const void *context, const Owner &permit, const Services &active) noexcept {
              const auto &w = *static_cast<const World *>(context);
              return w.execution_depth == 1 && !w.nested_caller_frame &&
                     World::valid_frame_transfer(context, permit, active);
          }),
          count_([](void *context, bool completed) {
              auto &stats = static_cast<World *>(context)->light_caller_stats;
              if (completed) ++stats.native;
              else ++stats.sites[site];
          }) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

private:
    Owner owner_;
    const Services &services_;
    void *world_;
    const Lease *placement_;
    const void *journal_;
    bool (*validate_)(const void *, const Owner &, const Services &) noexcept;
    void (*count_)(void *, bool);
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *context, State &s, Word *cursor,
                                     const Registers &gp, const Flags &flags, Word light) {
        return static_cast<const Scope *>(context)->call(s, cursor, gp, flags, light);
    }};

    bool admits(const State &s, Word *cursor, Word sp) const {
        if (&s.memory != &owner_.bank || &s.services != &services_ || cursor != &owner_.cursor ||
            !owner_.receipts || !owner_.unwatched || !services_.required_owner ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            s.fp.count || (s.other_flags & 0x400u) || std::endian::native != std::endian::little ||
            !validate_(world_, owner_, services_) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services_) ||
            bool(placement_) != bool(journal_) || (placement_ && !*placement_)) return false;
        const auto *pc = s.live_instruction_cursor();
        if (!pc || cursor != pc->position || !s.has_literal_service_sites(*pc) ||
            (pc->first_trace && *pc->first_trace) || (pc->second_trace && *pc->second_trace) ||
            *cursor != 0xc100cu || sp < 8u || (sp & 3u) || sp - 8u < owner_.low || sp > owner_.high ||
            !owner_.unwatched(owner_.receipts, sp - 8u, 8u)) return false;
        return true;
    }

    // Both stores still occur in source order. The child consumes the
    // original reload directly, without rereading either private word.
    bool prepare(Word sp, Word light) const {
        return Lease::try_push_call_pair(owner_.bank, sp, owner_.cursor, {0xc100eu, light},
                                         {site, resume}, owner_.serial, placement_);
    }

    bool call(State &s, Word *cursor, const Registers &gp, const Flags &flags, Word light) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        auto *stats = metrics();
        const auto decline = [stats] {
            if (stats) ++stats->declined;
            return false;
        };
        const Word sp = gp[4];
        if (!admits(s, cursor, sp)) return decline();
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        const Arithmetic entry{control, s.fp.word(), _mm_getcsr()};
        if ((entry.control_word & 63u) != 63u || (entry.mxcsr & 0x1f80u) != 0x1f80u ||
            !prepare(sp, light)) return decline();

        // The required owner publishes the entry state even on exceptions.
        // Its native C4D30 contract changes only ESP and arithmetic status.
        // The unobserved caller's local register bank already has final ESP.
        s.gp = gp;
        s.gp[4] = sp - 8u;
        s.flags = flags;
        if (stats) stats->stores += 2;
        struct Restore {
            const Provider *prior = std::exchange(Provider::current, nullptr);
            ~Restore() { Provider::current = prior; }
        } restore;
        const auto publish = [&](const Arithmetic &fp) {
            s.fp.status = fp.status;
            s.fp.top = (fp.status >> 11u) & 7u;
            // State::required normally reimports the entry control word
            // and the returned logical x87 status, including sticky bits.
            asm volatile("fldcw %0" :: "m"(control) : "memory");
            _mm_setcsr(fp.mxcsr);
            std::uint16_t status;
            asm volatile("fnstsw %0" : "=m"(status) :: "memory");
            if ((status & 0xbfu) != (fp.status & 63u))
                physics_contact_runtime_detail::source_load_x87_exception_flags(fp.status);
        };
        auto arithmetic = entry;
        try {
            count_(world_, false);
            *cursor = target;
            namespace factory = native_object_factory_tu15;
            const factory::ObjectFunctionNamespace names(
                source_object_function_compiled_symbol_tu15(owner_.bank, 0xbcbd9u, 0x30005a6u) != 0x30005a6u);
            factory::light_reconnect(owner_.bank, light, arithmetic);
            count_(world_, true);
        } catch (...) {
            publish(entry);
            if (stats) ++stats->faults;
            throw;
        }
        publish(arithmetic);
        s.gp[4] = sp;
        if (stats) {
            ++stats->calls;
            if (placement_) ++stats->placement;
            else ++stats->tick;
        }
        return true;
#else
        return false;
#endif
    }
};
} // namespace halo2::native_light_reconnect_transfer
