#pragma once

#include "rendering/shadows/native_tu15_light_scalar_transfer.hpp"
#include "halo2/native_object_factory_attachments_tu15.hpp"
#include "halo2/source_effect_compiled_symbols_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <cstdio>

namespace halo2::native_light_scalar_transfer {
using Owner = native_frame_tick::Owner;

struct Counts {
    unsigned long long calls{}, active{}, policy{}, arguments{}, writes{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native light scalar: calls=%llu active=%llu policy=%llu arguments=%llu writes=%llu faults=%llu\n",
                     calls, active, policy, arguments, writes, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts total;
    return &total;
}

class Scope {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    template<class Stats>
    Scope(Owner owner, const Services &services, const void *world, Validate validate, Stats &light)
        : owner_(owner), services_(services), world_(world), validate_(validate), light_(&light),
          count_([](void *data, bool finished) {
              auto &counters = *static_cast<Stats *>(data);
              if (finished) ++counters.native;
              else ++counters.sites[site];
          }) { Provider::current = &provider_; }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    void *light_;
    void (*count_)(void *, bool);
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *self, State &state, Word *cursor,
                                      const Registers &gp, const Flags &flags, Function function, FP fp) {
        return static_cast<const Scope *>(self)->run(state, cursor, gp, flags, function, fp);
    }};

    bool run(State &state, Word *cursor, const Registers &gp, const Flags &flags, Function function, FP fp) const {
        auto *stats = metrics();
        auto &bank = owner_.bank;
        const auto &services = state.services;
        if (&state.memory != &bank || &services != &services_ || cursor != &owner_.cursor || *cursor != 0xc0748u ||
            !services.instruction || !services.required_owner || !owner_.receipts || !owner_.unwatched ||
            !world_ || !validate_ || !validate_(world_, owner_, services) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services)) {
            if (stats) ++stats->policy;
            return false;
        }
        const Word top = gp[4];
        if (top < 16u || (top & 3u) || top - 16u < owner_.low || std::uint64_t(top) + 12u > owner_.high ||
            !function.name || function.name != gp[0] || function.output != gp[1] || function.object != gp[2] ||
            function.output != top + 8u || !owner_.unwatched(owner_.receipts, top - 16u, 28u)) {
            if (stats) ++stats->arguments;
            return false;
        }
        // Prove the full contiguous frame, including the caller's output,
        // before the first PUSH. All four stores retain their original PC
        // and serial. The permit ends before any factory callback can run.
        using Lease = SourceRuntimeNativeWriteLease;
        if (!Lease::try_push_call_four(bank, top, *cursor,
                {{{0xc0753u, function.output}, {0xc0754u, function.name},
                  {0xc0755u, function.object}, {site, site + 5u}}}, owner_.serial)) {
            if (stats) ++stats->writes;
            return false;
        }
        // Port::enter publishes this exact child frame before dispatch.
        // On an exception it remains the live ABI. Never retry a committed call.
        state.gp = gp;
        state.gp[4] = top - 16u;
        state.flags = flags;
        count_(light_, false);
        *cursor = 0xbcb70u;
        namespace factory = native_object_factory_tu15;
        // State::required normally restores the saved caller FP status
        // on completion and on failure. The typed route needs no GP packet.
        struct Restore {
            FP fp;
            std::uint16_t status = physics_contact_runtime_detail::source_x87_exception_flags();
            ~Restore() {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
                asm volatile("fldcw %0"::"m"(fp.x87_control_word):"memory");
                _mm_setcsr(fp.mxcsr);
                if (physics_contact_runtime_detail::source_x87_exception_flags() != status)
                    physics_contact_runtime_detail::source_load_x87_exception_flags(status);
#endif
            }
        } restore{fp};
        try {
            const factory::ObjectFunctionNamespace names(
                source_object_function_compiled_symbol_tu15(bank, 0xbcbd9u, 0x30005a6u) != 0x30005a6u);
            factory::OriginalOutput value{function.output};
            const auto active = factory::object_function_value(bank, function.object, function.name,
                                                               value, fp.x87_control_word, fp.mxcsr);
            count_(light_, true);
            if (stats) { ++stats->calls; stats->active += active != 0; }
            state.gp[0] = (state.gp[0] & 0xffffff00u) | active;
            state.gp[4] = top;
            return true;
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
    }
};
} // namespace halo2::native_light_scalar_transfer
