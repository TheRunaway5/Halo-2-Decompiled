#pragma once
#include "physics/runtime/native_tu15_sphere_flood_transfer.hpp"
#include "physics/runtime/native_tu15_bsp_cluster_flood.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/source_shadow_frame_tu15.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <span>
#include <thread>
#include <utility>

namespace halo2::native_frame_sphere_flood {
using Owner = native_frame_tick::Owner;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
using Range = SourceRuntimeNativeWriteRange;
using Lease = SourceRuntimeNativeWriteLease;
using Window = SourceRuntimeNativeWriteWindow;

inline bool reference() {
    static const bool disabled =
        std::getenv("HALO2_REFERENCE_FRAME_SPHERE_FLOOD") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
        std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS") ||
        native_bsp_cluster_detail::reference() || native_tu15_leaves::reference_mode() ||
        native_tu15_leaves::verify_mode();
    return disabled;
}

inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    struct Report : Counts {
        ~Report() {
            std::fprintf(stderr, "Native frame sphere flood: calls=%llu machine=%llu inputs=%llu stores=%llu visits=%llu "
                         "policy=%llu declined=%llu invalidated=%llu faults=%llu\n",
                         calls, machine, inputs, stores, visits, policy, declined, invalidated, faults);
        }
    };
    thread_local Report report;
    return &report;
}

class Scope final {
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    SourcePhysicsFactoryFloatingPoint fp_;
    const Provider *previous_ = Provider::current;
    const Provider provider_;
    Word machine_entry_;
    static constexpr Word active = 0x4f3ce1u;
    // 14D0E0 saves five words, then at most six outgoing PUSHes. Above
    // its RET are five inputs, BD080's locals and 512 output halfwords.
    static constexpr Word below = 20u + 24u, above = 24u + 0x30u + 0x400u;

    bool policy() const noexcept {
        const auto &c = services_.instruction_cursor;
        return world_ && validate_ && c.position == &owner_.cursor && c.executor == std::this_thread::get_id() &&
            services_.instruction && c.callback_type && services_.instruction.target_type() == *c.callback_type &&
            State::has_literal_service_sites(c) && !(c.first_trace && *c.first_trace) &&
            !(c.second_trace && *c.second_trace) && services_.immutable_instruction_cursor.identifies(services_) &&
            services_.required_owner && native_required_owner_policy_detail::preserves_instruction_policy(services_) &&
            validate_(world_, owner_, services_);
    }

    static bool overlaps(std::span<const std::byte> a, std::span<const std::byte> b) {
        const std::less<const std::byte *> before;
        return before(a.data(), b.data() + b.size()) && before(b.data(), a.data() + a.size());
    }
    bool permitted(Range r) const noexcept {
        return owner_.receipts && owner_.unwatched && owner_.unwatched(owner_.receipts, r.address, r.bytes);
    }
    bool frame(Word entry, const Inputs &words, bool start) const noexcept {
        // 1179C0 reserves C8 bytes, saves four nonvolatiles and pushes
        // BD080's seven arguments and RET. Authenticate both actual callers.
        const bool machine = start && provider_.caller == Caller::machine;
        const Word extra = machine ? 0x100u : 0u;
        if ((entry & 3u) || entry < below || entry - below < owner_.low ||
            std::uint64_t(entry) + above + extra > owner_.high ||
            (machine && machine_entry_ != entry + above + 0xf8u)) return false;
        const Range stack{entry - below, below + above + extra};
        const Range stamp{0x4f3ce8u + native_bsp_cluster_detail::signed_word(words.cluster)*4u, 4};
        const std::array ranges{stack, stamp, Range{active, 1}};
        const auto check = std::span(ranges).first(start ? 3u : 1u);
        for (const auto r : check) if (!permitted(r)) return false;
        const auto lease = Lease::for_guarded_stores(owner_.bank, check, owner_.serial, {&owner_.receipts, 1});
        if (!lease) return false;
        const auto extent = owner_.bank.try_write_extent(stack.address, stack.bytes);
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        if (!extent || overlaps(*extent, pc)) return false;
        if (machine) {
            Word query_return, machine_return;
            const auto *query = extent->data() + below + above;
            std::memcpy(&query_return, query, 4);
            std::memcpy(&machine_return, query + 0xf8u, 4);
            if (query_return != 0x117ce4u || machine_return != 0x10dd5du) return false;
        }
        if (!start) {
            // A predicate or descendant may have written through a different
            // mapping of the same storage. Never retain a span across either.
            return !std::memcmp(extent->data() + below + 4, &words, sizeof(words));
        }
        const auto visited = owner_.bank.try_write_extent(stamp.address, stamp.bytes);
        const auto flag = owner_.bank.try_write_extent(active, 1);
        return visited && flag && !overlaps(*visited, *extent) && !overlaps(*flag, *extent) &&
            !overlaps(*visited, pc) && !overlaps(*flag, pc);
    }

    static bool stage(const void *context, const State &s, Word *cursor, Word entry, const Inputs &words) {
        const auto &self = *static_cast<const Scope *>(context);
        const auto &owner = self.owner_;
        auto *stats = metrics();
        if (s.observe || s.active_mmx || s.fp.count || (s.other_flags & 0x400u) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || Pending::current ||
            &s.memory != &owner.bank || &s.services != &self.services_ || cursor != &owner.cursor ||
            *cursor != 0xbd0fau || !s.literal_service_sites ||
            s.instruction_cursor != &self.services_.instruction_cursor || !self.policy()) {
            if (stats) ++stats->policy;
            return false;
        }
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
        if (std::endian::native != std::endian::little || s.gp[4] != entry + above ||
            words.output != entry + 72u || words.capacity != 512u || !self.frame(entry, words, true))
            return decline();
        // No guest effect occurs on refusal. End the write window before
        // entering Shadow so every nested write sees its normal policy.
        const std::array ranges{Range{entry, 24}, Range{active, 1}};
        Window window(owner.bank, ranges, owner.serial, {&owner.receipts, 1});
        if (!window) return decline();
        const auto store = [&](Word pc, Word at, Word value, unsigned size = 4) {
            *cursor = pc;
            if (!window.store(at, std::as_bytes(std::span(&value, 1)).first(size)))
                throw std::logic_error("BD114 store outside admitted sphere frame");
        };
        store(0xbd104u, entry + 20u, words.output);
        store(0xbd105u, entry + 16u, words.capacity);
        store(0xbd10au, entry + 12u, words.radius);
        store(0xbd10bu, entry + 8u, words.center);
        store(0xbd10cu, entry + 4u, words.cluster);
        store(0xbd10du, active, 1u, 1);
        store(0xbd114u, entry, 0xbd119u);
        if (stats) {
            ++stats->calls;
            if (self.provider_.caller == Caller::machine) ++stats->machine;
            stats->inputs += 5;
            stats->stores += window.writes();
        }
        return true;
    }

    static bool resume(const void *context, Word entry, const Inputs &words) noexcept {
        const auto &self = *static_cast<const Scope *>(context);
        return self.policy() && self.frame(entry, words, false);
    }

    static void enter(const void *context, State &s, Word entry, const Inputs &words) {
        const auto &self = *static_cast<const Scope *>(context);
        auto abi = s.save();
        Pending pending{&s.memory, &s.services, &self.owner_.cursor, entry, words, metrics(), context, resume};
        struct Restore {
            Pending *previous;
            ~Restore() { Pending::current = previous; }
        } restore{std::exchange(Pending::current, &pending)};
        // Same public Shadow entry and exception packet as State::required.
        try {
            source_run_shadow_frame_tu15(s.memory, 0x14d0e0u, abi, self.fp_, s.services, s.observe);
        } catch (...) {
            if (pending.stats) ++pending.stats->faults;
            s.load(abi);
            throw;
        }
        if (!pending.claimed && pending.stats) ++pending.stats->invalidated;
        s.load(abi);
    }

public:
    Scope(Owner owner, const Services &services, const void *world, Validate validate, SourcePhysicsFactoryFloatingPoint fp,
          Caller caller = Caller::combat, Word machine_entry = 0)
        : owner_(owner), services_(services), world_(world), validate_(validate), fp_(fp),
          provider_{caller, this, stage, enter}, machine_entry_(machine_entry) {
        static const bool device_reference = std::getenv("HALO2_REFERENCE_DEVICE_UPDATE") ||
                                             std::getenv("HALO2_VERIFY_DEVICE_UPDATE");
        Provider::current = previous_ || reference() || (caller == Caller::machine && device_reference)
            ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_frame_sphere_flood
