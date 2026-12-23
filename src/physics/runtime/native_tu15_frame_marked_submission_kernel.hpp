#pragma once

#include "physics/runtime/native_tu15_frame_marked_submission.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <optional>

namespace halo2::native_frame_marked_submission {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;

struct Counts : HandleReads {
    std::uint64_t calls{}, direct{}, declined{}, arguments{}, stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native marked submission: calls=%llu direct=%llu declined=%llu arguments=%llu "
            "handle_reads=%llu handle_fallback=%llu stores=%llu\n",
            (unsigned long long)calls, (unsigned long long)direct, (unsigned long long)declined,
            (unsigned long long)arguments, (unsigned long long)reads, (unsigned long long)fallback,
            (unsigned long long)stores);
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
        const auto *p = std::getenv("HALO2_REFERENCE_MARKED_SUBMISSION");
        return p && *p;
    }();
    return enabled;
}

class Scope {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    Scope(Owner owner, const Services &services, const void *world, Validate validate,
          Word stack, Binding lens)
        : owner_(owner), services_(services), world_(world), validate_(validate),
          stack_(stack), lens_(lens) {
        Provider::current = !reference() && lens.enabled && lens.enabled() && lens.run ? &provider_ : nullptr;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
private:
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    Word stack_;
    Binding lens_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this,
        [](const void *context, const State &s, Word *pc, const std::array<Word, 8> &gp,
           void *caller, Provider::Invoke invoke) {
            return static_cast<const Scope *>(context)->call(s, pc, gp, caller, invoke);
        }};

    bool permitted(const State &s, Word *pc) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto &cursor = services_.instruction_cursor;
        if (cursor.executor != std::this_thread::get_id() || !world_ || !validate_ ||
            &s.services != &services_ || &s.memory != &owner_.bank ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            s.fp.count || (s.other_flags & 0x400u) || !services_.instruction || !services_.required_owner ||
            !validate_(world_, owner_, services_) ||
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
    bool call(const State &s, Word *pc, const std::array<Word, 8> &gp,
              void *caller, Provider::Invoke invoke) const {
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        // The four saved registers of 179A40 precede the two arguments,
        // return address, 17C710 locals and its first saved register.
        constexpr Word bytes = 12u + 0x94u + 4u;
        const Word top = gp[4];
        if (std::endian::native != std::endian::little || !permitted(s, pc) ||
            !owner_.receipts || !owner_.unwatched || stack_ < 16u || top != stack_ - 16u ||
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
        // The literal pushes and save still execute in order. Exclude a
        // policy change only through the first argument read, then release
        // before any descendant, memory remap or other callback can run.
        struct Permission {
            SourceRuntimeNativeWriteLease lease;
            Permission(const Owner &owner, SourceRuntimeNativeWriteRange range)
                : lease(SourceRuntimeNativeWriteLease::for_call_boundary(owner.bank, std::array{range},
                        owner.serial, std::array{owner.receipts})) {}
        };
        std::optional<Permission> permission(std::in_place, owner_, SourceRuntimeNativeWriteRange{top - bytes, bytes});
        if (!permission->lease) return decline();
        const Inputs input{gp[6], gp[5], top - 12u, stats, &permission,
                           [](void *p) { static_cast<std::optional<Permission> *>(p)->reset(); }};
        if (stats) {
            ++stats->direct;
            stats->arguments += 2;
            stats->stores += 3;
        }
        invoke(caller, lens_.run, input);
        return true;
    }
};
} // namespace halo2::native_frame_marked_submission
