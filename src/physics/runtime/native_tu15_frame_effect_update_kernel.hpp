#pragma once

#include "physics/runtime/native_tu15_frame_effect_update_state.hpp"
#include "physics/runtime/native_tu15_frame_effect_body_kernel.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "gameplay/objects/native_tu15_indexed_gate_transfer_kernel.hpp"
#include "gameplay/objects/native_tu15_object_scalar_transfer_kernel.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <optional>
#include <thread>

namespace halo2::native_frame_effect_update {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts : Reads {
    std::uint64_t calls{}, direct{}, declined{}, follow{}, activity{}, advance{}, arguments{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native effect update: calls=%llu direct=%llu declined=%llu follow=%llu activity=%llu "
            "advance=%llu arguments=%llu stores=%llu handles=%llu steps=%llu\n",
            (unsigned long long)calls, (unsigned long long)direct, (unsigned long long)declined,
            (unsigned long long)follow, (unsigned long long)activity, (unsigned long long)advance,
            (unsigned long long)arguments, (unsigned long long)stores,
            (unsigned long long)handles, (unsigned long long)steps);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}
inline bool reference() {
    static const bool enabled = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_FRAME_EFFECT_UPDATE");
        return value && *value;
    }();
    return enabled;
}

class Scope {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    Scope(Owner owner, const Services &services, const void *world, Validate validate, Word stack,
          Binding attachments, Binding visibility, Binding event,
          native_object_scalar_transfer::Authored authored = nullptr)
        : owner_(owner), services_(services), world_(world), validate_(validate), stack_(stack),
          routes_{enabled(attachments), enabled(visibility), enabled(event)}, authored_(authored) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
private:
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    Word stack_;
    std::array<Run, 3> routes_;
    native_object_scalar_transfer::Authored authored_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *context, const SharedState &s, Word *pc, const std::array<Word, 8> &gp,
           Route route, void *caller, Provider::Invoke invoke) {
            return static_cast<const Scope *>(context)->call(s, pc, gp, route, caller, invoke);
        }};

    static Run enabled(Binding binding) {
        return binding.enabled && binding.enabled() ? binding.run : nullptr;
    }
    bool permitted(const SharedState &s, Word *pc) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto &cursor = services_.instruction_cursor;
        if (cursor.executor != std::this_thread::get_id() || !world_ || !validate_ ||
            &s.services != &services_ || &s.memory != &owner_.bank ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            s.partial_valid || s.effect_input || s.fp.count || (s.other_flags & 0x400u) ||
            !services_.instruction || !services_.required_owner ||
            !validate_(world_, owner_, services_) ||
            !services_.immutable_instruction_cursor.identifies(services_) ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services_) ||
            pc != &owner_.cursor || cursor.position != pc || !cursor.callback_type ||
            services_.instruction.target_type() != *cursor.callback_type ||
            !s.literal_service_sites || !s.has_literal_service_sites(cursor) ||
            s.live_instruction_cursor() != &cursor || (cursor.first_trace && *cursor.first_trace) ||
            (cursor.second_trace && *cursor.second_trace)) return false;
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        return (control & 63u) == 63u && (_mm_getcsr() & 0x1f80u) == 0x1f80u;
#else
        return false;
#endif
    }
    bool call(const SharedState &s, Word *pc, const std::array<Word, 8> &gp, Route route,
              void *caller, Provider::Invoke invoke) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        // 179CD0 saves its time step, EBX, ESI, EBP and EDI above the calls.
        // Check every caller push plus the initial callee saves and locals.
        const Word top = gp[4];
        const Word words = route == Route::follow ? 2u : route == Route::activity ? 1u : 3u;
        const Word bytes = route == Route::follow ? 28u : route == Route::activity ? 12u : 36u;
        const auto run = routes_[static_cast<unsigned>(route)];
        if (!run || std::endian::native != std::endian::little || !permitted(s, pc) ||
            !owner_.receipts || !owner_.unwatched || stack_ < 20u || top != stack_ - 20u ||
            (top & 3u) || top < bytes || top - bytes < owner_.low || stack_ > owner_.high ||
            !owner_.unwatched(owner_.receipts, top - bytes, bytes)) return decline();
        {
            const auto stack = owner_.bank.try_write_extent(top - bytes, bytes);
            if (!stack) return decline();
            const auto position = std::as_bytes(std::span(pc, 1));
            const std::less<const std::byte *> before;
            if (before(position.data(), stack->data() + stack->size()) &&
                before(stack->data(), position.data() + position.size())) return decline();
        }

        // The ordinary bank still performs all writes. Hold policy steady
        // through the first argument reads only, never into a descendant.
        struct Permission {
            SourceRuntimeNativeWriteLease lease;
            Permission(const Owner &owner, SourceRuntimeNativeWriteRange range)
                : lease(SourceRuntimeNativeWriteLease::for_call_boundary(owner.bank, std::array{range},
                        owner.serial, std::array{owner.receipts})) {}
        };
        std::optional<Permission> permission(std::in_place, owner_, SourceRuntimeNativeWriteRange{top - bytes, bytes});
        if (!permission->lease) return decline();
        const Inputs input{gp[3], gp[2], top - 4u * words, stats, &permission,
                           [](void *p) { static_cast<std::optional<Permission> *>(p)->reset(); }};
        if (stats) {
            ++stats->direct;
            stats->follow += route == Route::follow;
            stats->activity += route == Route::activity;
            stats->advance += route == Route::advance;
            stats->arguments += route == Route::advance ? 2u : 1u;
            stats->stores += words;
        }
        if (route == Route::advance) {
            invoke(caller, run, input);
        } else {
            // Match required_entry_original's two DeathCycle bindings.
            native_indexed_gate_transfer::Scope gate(owner_, services_, world_, validate_,
                                                    native_indexed_gate_transfer::Unit::death_cycle);
            std::optional<native_object_scalar_transfer::Scope> scalar;
            std::optional<native_frame_effect_transfer::BodyScope> body;
            if (route == Route::follow) {
                scalar.emplace(owner_, services_, world_, validate_,
                               native_object_scalar_transfer::Unit::effect, stack_, authored_);
                body.emplace(owner_, services_, world_, validate_, stack_);
            }
            invoke(caller, run, input);
        }
        return true;
    }
};
} // namespace halo2::native_frame_effect_update
