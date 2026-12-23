#pragma once

#include "physics/runtime/native_tu15_frame_attachment.hpp"
#include "rendering/shadows/native_tu15_function_scale.hpp"
#include "rendering/shadows/native_tu15_light_scalar_transfer_kernel.hpp"
#include "audio/native_tu15_object_sound_transfer.hpp"
#include "gameplay/weapons/native_tu15_frame_marker_kernel.hpp"
#include "physics/runtime/native_tu15_attachment_schedule_systems.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "halo2/detail/physics_scalar_memory.hpp"
#include "halo2/native_tu15_stack_probe_kernel.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <functional>
#include <optional>
#include <span>

namespace halo2::native_frame_attachment {
using Owner = native_frame_tick::Owner;
using Phase = NativeTu15StackProbePhase;
using Probe = NativeTu15StackProbe;

struct Counts {
    std::uint64_t reservations{}, probes{}, stores{}, declined{}, caller_stores{};
    std::uint64_t lens_pairs{}, lens_reads{}, lens_declined{};
    ~Counts() {
        if (reservations || declined || caller_stores) std::fprintf(stderr,
            "Native frame attachments: reservations=%llu probes=%llu stores=%llu declined=%llu caller_stores=%llu\n",
            (unsigned long long)reservations, (unsigned long long)probes,
            (unsigned long long)stores, (unsigned long long)declined, (unsigned long long)caller_stores);
        if (lens_pairs || lens_declined) std::fprintf(stderr,
            "Native frame attachment lens: pairs=%llu reads=%llu declined=%llu\n",
            (unsigned long long)lens_pairs, (unsigned long long)lens_reads, (unsigned long long)lens_declined);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counts;
    return &counts;
}

inline bool lens_reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_ATTACHMENT_LENS", "HALO2_REFERENCE_LENS_REQUEST",
                                "HALO2_VERIFY_LENS_REQUEST"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return enabled;
}

inline bool marker_reference() {
    static const bool disabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_ATTACHMENT_MARKER", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                                "HALO2_REFERENCE_FRAME_MARKERS", "HALO2_REFERENCE_MARKER_OWNER",
                                "HALO2_REFERENCE_OBJECT_PARENT_MODE", "HALO2_REFERENCE_WEAPON_MARKER_MATRIX",
                                "HALO2_REFERENCE_FRAME_MARKER_LOOKUP", "HALO2_REFERENCE_MODEL_MARKER_LOOKUP",
                                "HALO2_REFERENCE_FRAME_MARKER_EMISSION", "HALO2_REFERENCE_WEAPON_MARKER_EMISSION"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return disabled;
}

struct ScaleCounts {
    unsigned long long calls{}, named{}, declined{}, faults{};
    ~ScaleCounts() {
        if (calls || declined) std::fprintf(stderr,
            "Native attachment scale: calls=%llu named=%llu declined=%llu faults=%llu\n",
            calls, named, declined, faults);
    }
};
inline ScaleCounts *scale_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local ScaleCounts counts;
    return &counts;
}
inline bool scale_reference() {
    static const bool enabled = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_ATTACHMENT_SCALE", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                                "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_CENSUS_NATIVE_BRIDGES",
                                "HALO2_LIVE_DISPATCH_STATS", "HALO2_REFERENCE_LIGHT_CALLERS_TU15",
                                "HALO2_LIGHT_CALLERS_DIFFERENTIAL_TU15"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return native_function_scale_detail::reference_mode() || native_function_scale_detail::verify_mode() ||
               native_object_scalar_transfer::reference();
    }();
    return enabled;
}

struct MarkerCounts {
    unsigned long long calls{}, inputs{}, stores{}, declined{}, faults{};
    ~MarkerCounts() {
        std::fprintf(stderr, "Native attachment marker: calls=%llu inputs=%llu stores=%llu declined=%llu faults=%llu\n",
                     calls, inputs, stores, declined, faults);
    }
};
inline MarkerCounts *marker_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local MarkerCounts counts;
    return &counts;
}

// Keep the scalar save/load contract of State::required, including faults.
// The render root already owns transform gathering. Its product admission
// takes precedence over this temporary World marker provider.
inline void submit_marker(LensState &state, const MarkerWindow &window) {
    physics_contact_runtime_detail::State &s = state;
    auto abi = s.save();
    native_frame_marker::Batch batch(window.owner, s.services, native_frame_marker::Caller::world_root,
                                     {window.world, window.valid});
    try { native_object_sound_transfer::marker_locations(s.memory, abi, s.services, window.input); }
    catch (...) { s.load(abi); throw; }
    s.load(abi);
}

// 41975 always takes the large path of 32A660. Both page probes are
// genuine four-byte reads in source order. The private caller frame has
// no intervening reader or writer, so the saved ECX and continuation
// travel as values. Keep their stores, including the overwritten RET slot.
struct Stack {
    const Owner &owner;
    SourceRuntimeNativeWriteWindow &window;
    Word counter;
    unsigned probes{};
    void put(Word pc, Word at, Word value) {
        owner.cursor = pc;
        if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
    }
    void prepare(Phase phase, const Probe &probe) {
        if (phase == Phase::large_begin) put(0x32a679u, probe.saved_cursor, counter);
    }
    Word read(Phase phase, const Probe &, Word at) {
        switch (phase) {
        case Phase::saved_counter: return counter;
        case Phase::return_word: return resume;
        case Phase::page_probe: owner.cursor = 0x32a689u; break;
        case Phase::tail_probe: owner.cursor = 0x32a696u; break;
        default: std::terminate();
        }
        // Even on an inlined direct page, keep the first touch when the
        // later TEST overwrites its flags and the probe's scratch value.
        const volatile Word sample = physics_step_detail::r(owner.bank, at, 4);
        ++probes;
        return sample;
    }
    void write(Phase, const Probe &, Word at, Word value) { put(0x32a69fu, at, value); }
    void complete(Phase, const Probe &) { owner.cursor = 0x32a6a0u; }
};

class Scope {
public:
    using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
    Scope(Owner owner, const Services &services, const void *world, Validate validate,
          LensChildren lens = {}, MarkerWindow::Enter marker = {})
        : owner_(owner), services_(services), world_(world), validate_(validate), lens_(lens), marker_(marker) {
        Provider::current = nullptr;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

    // Bind the light caller only for the private 41970 reservation. Install
    // the C0756 provider inside each actual call, never across BAD60 or a lens.
    template<class Stats> void bind_scale(Stats &stats) {
        if (!native_function_scale_detail::backend || scale_reference()) return;
        light_ = &stats;
        scale_ = {this, [](const void *opaque, LensState &state, Word *cursor) {
            const auto &self = *static_cast<const Scope *>(opaque);
            return self.scale(state, cursor, *static_cast<Stats *>(self.light_));
        }};
    }

    // This method and the immediate run_actual are a single private World
    // call. No mutable borrow, service or foreign executor can intervene.
    // Refusal must leave all three caller stores to prepare_source_call.
    bool prepare(const Abi &abi, Arguments arguments) {
        if (reference() || backing_ || !abi.floating_point || abi.active_mmx ||
            abi.x87_depth || (abi.eflags & 0x400u)) return false;
        top_ = abi.gp[4];
        if (!valid()) return decline();
        const auto backing = extent();
        if (!backing) return decline();
        const std::array words{0x60300000u, arguments.mode, arguments.object};
        if (!source_runtime_try_write_words(owner_.bank, top_, words, owner_.serial,
                                             std::array{owner_.receipts})) return decline();
        writes_ = owner_.serial.load();
        backing_ = backing;
        arguments_ = arguments;
        Provider::current = &provider_;
        if (auto *stats = metrics()) stats->caller_stores += words.size();
        return true;
    }
private:
    static constexpr Word frame = sizeof(native_object_attachments::Locals);
    static_assert(frame == 0x1ca0u);
    // Include the ESI save before the initial object argument is used.
    static constexpr Word depth = frame + 8u;
    Owner owner_;
    const Services &services_;
    const void *world_;
    Validate validate_;
    LensChildren lens_;
    MarkerWindow::Enter marker_;
    void *light_{};
    ScaleBinding scale_{};
    Word top_{};
    Arguments arguments_{};
    std::uint64_t writes_{};
    std::uintptr_t backing_{};
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](void *self, const SourcePhysicsContactMemory &bank,
                                     const Services &services, Word *cursor,
                                     Word sp, Word bytes, Word counter, Word edi) {
        return static_cast<Scope *>(self)->run(bank, services, cursor, sp, bytes, counter, edi);
    }};
    static bool decline() {
        if (auto *stats = metrics()) ++stats->declined;
        return false;
    }
    bool valid() const {
        const auto &pc = services_.instruction_cursor;
        return std::endian::native == std::endian::little && world_ && validate_ &&
            services_.instruction && services_.required_owner && owner_.receipts && owner_.unwatched &&
            validate_(world_, owner_, services_) &&
            native_required_owner_policy_detail::preserves_instruction_policy(services_) &&
            pc.position == &owner_.cursor && pc.literal_service_sites &&
            !(pc.first_trace && *pc.first_trace) && !(pc.second_trace && *pc.second_trace) &&
            !(top_ & 4095u) && top_ >= depth && top_ - depth >= owner_.low &&
            std::uint64_t(top_) + 12u <= owner_.high &&
            owner_.unwatched(owner_.receipts, top_ - depth, depth + 12u);
    }
    std::uintptr_t extent(Word bytes = depth) const {
        const auto scratch = owner_.bank.try_write_extent(top_ - bytes, bytes + 12u);
        if (!scratch) return 0;
        const auto position = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        if (before(position.data(), scratch->data() + scratch->size()) &&
            before(scratch->data(), position.data() + position.size())) return 0;
        // No pointer or span survives the caller write. Re-resolve storage
        // on entry and independently require the same write serial.
        return reinterpret_cast<std::uintptr_t>(scratch->data());
    }
    // 41A17..41A21 push three arguments and a return. BAD60 allocates
    // eight bytes and saves EBP/ESI before the single admitted input read.
    // No lease or earlier stack mapping is used beyond that read.
    bool find(const LensState &s, Word *cursor, Word sp, Word object, Word output,
              void *context, MarkerBinding::Invoke invoke) const {
        auto *stats = marker_metrics();
        const auto decline = [stats] {
            if (stats) ++stats->declined;
            return false;
        };
        constexpr Word saves = 4u * sizeof(Word), bytes = 32u;
        constexpr Word total = frame + saves + bytes;
        const auto &pc = services_.instruction_cursor;
        if (&s.memory != &owner_.bank || &s.services != &services_ || cursor != &owner_.cursor ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || s.observe || s.active_mmx ||
            s.fp.count || (s.fp.status & 0x8080u) || (s.other_flags & 0x400u) || (_mm_getcsr() & 0x1f80u) != 0x1f80u ||
            native_frame_marker::Provider::current || !valid() ||
            !services_.immutable_instruction_cursor.identifies(services_) ||
            s.live_instruction_cursor() != &pc || !s.has_literal_service_sites(pc) || !pc.callback_type ||
            pc.executor != std::this_thread::get_id() || services_.instruction.target_type() != *pc.callback_type ||
            top_ < total || sp != top_ - frame - saves || sp - bytes < owner_.low ||
            output != top_ - frame + offsetof(native_object_attachments::Locals, markers) ||
            !owner_.unwatched(owner_.receipts, sp - bytes, bytes) || !extent(total)) return decline();
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        if ((control & 63u) != 63u) return decline();
#else
        return decline();
#endif
        struct Prefix {
            SourceRuntimeNativeWriteLease lease;
            Prefix(const Owner &owner, SourceRuntimeNativeWriteRange range)
                : lease(SourceRuntimeNativeWriteLease::for_call_boundary(owner.bank, std::array{range},
                        owner.serial, std::array{owner.receipts})) {}
        };
        std::optional<Prefix> prefix(std::in_place, owner_, SourceRuntimeNativeWriteRange{sp - bytes, bytes});
        if (!prefix->lease) return decline();
        const native_object_sound_transfer::MarkerInput initial{object, &prefix, [](void *p) noexcept {
            static_cast<std::optional<Prefix> *>(p)->reset();
        }, stats ? &stats->inputs : nullptr};
        if (stats) { ++stats->calls; stats->stores += 4u; }
        try { invoke(context, {marker_, owner_, initial, world_, validate_}); }
        catch (...) { if (stats) ++stats->faults; throw; }
        return true;
    }
    // The CALL and its exact return word are already published. Recheck
    // policy after BAD60 and the CALL write. No permission or operand is
    // retained while Scale reads the object or invokes its function.
    template<class Stats> bool scale(LensState &s, Word *cursor, Stats &light) const {
        namespace scale = native_function_scale_detail;
        namespace scalar = native_light_scalar_transfer;
        auto *stats = scale_metrics();
        const auto refuse = [stats] {
            if (stats) ++stats->declined;
            return false;
        };
        constexpr Word saves = 4u * sizeof(Word);
        // Caller return, scale, ESI, EDI, then C0756's four words.
        constexpr Word bytes = 8u * sizeof(Word), total = frame + saves + bytes;
        const Word sp = s.gp[4];
        const auto &pc = services_.instruction_cursor;
        Word *admitted{};
        if (&s.memory != &owner_.bank || &s.services != &services_ || cursor != &owner_.cursor ||
            *cursor != 0x41a31u || s.observe || s.active_mmx || s.fp.count || s.fp.top > 7 ||
            (s.fp.status & 0x8080u) || (s.other_flags & (0x8d5u | 0x400u)) || scalar::Provider::current ||
            !valid() || !services_.immutable_instruction_cursor.identifies(services_) ||
            s.live_instruction_cursor() != &pc || !s.has_literal_service_sites(pc) || !pc.callback_type ||
            pc.executor != std::this_thread::get_id() || services_.instruction.target_type() != *pc.callback_type ||
            !native_object_tick_detail::admitted(s, 0xc0700u, 0xc0785u, admitted, false) || admitted != cursor ||
            top_ < total || sp != top_ - frame - saves - 4u || top_ - total < owner_.low ||
            !owner_.unwatched(owner_.receipts, top_ - total, bytes) || !extent(total)) return refuse();
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        if ((control & 63u) != 63u || (_mm_getcsr() & 0x1f80u) != 0x1f80u) return refuse();
#else
        return refuse();
#endif
        {
            constexpr Word return_site = 0x41a36u;
            const auto address = owner_.bank.try_read_view(sp, sizeof(Word));
            const std::array ranges{SourceRuntimeNativeWriteRange{top_ - total, bytes}};
            if (!address || std::memcmp(address->data(), &return_site, sizeof(Word)) ||
                !SourceRuntimeNativeWriteLease::for_call_boundary(
                    owner_.bank, ranges, owner_.serial, std::array{owner_.receipts})) return refuse();
        }
        scalar::Scope inner(owner_, services_, world_, validate_, light);
        // Shadow's BCB70 is a required child on any refusal at C0756.
        auto route = [](LensState &v, Word target, Word site) { v.required(site, target, false); };
        scale::Scale<LensState, decltype(route)> child(s, cursor, nullptr, route);
        child.load();
        if (stats) ++stats->calls;
        // The removed World ABI save/load published the live status word
        // on success and exception. Preserve the last completed child.
        try { child.run(); }
        catch (...) {
            s.fp.status = s.fp.word();
            if (stats) ++stats->faults;
            throw;
        }
        s.fp.status = s.fp.word();
        scale::coverage().fetch_or(child.hit, std::memory_order_relaxed);
        if (stats) stats->named += (child.hit >> scale::evaluated) & 1u;
        return true;
    }
    // Recheck after BAD60, C0700 and BCD80. None of their permissions or
    // memory spans survive. From the first PUSH through the last input
    // read there are only private stores and the direct priority owner.
    bool submit(const LensState &s, Word *cursor, Word sp, void *context, LensBinding::Invoke invoke) const {
        auto *stats = metrics();
        const auto refuse = [stats] {
            if (stats) ++stats->lens_declined;
            return false;
        };
        constexpr Word saves = 4u * sizeof(Word);
        // 9 arguments, 1 return address, 2DB80's locals and EBP/EBX/ESI,
        // then scale and opacity before the last argument read at 2DCAD.
        constexpr Word bytes = 10u * sizeof(Word) + 0x2cu + 5u * sizeof(Word);
        constexpr Word total = frame + saves + bytes;
        if (lens_reference() || &s.memory != &owner_.bank || &s.services != &services_ ||
            cursor != &owner_.cursor || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            s.observe || s.active_mmx || s.fp.count || (s.other_flags & 0x400u) ||
            !valid() || s.live_instruction_cursor() != &services_.instruction_cursor ||
            !s.has_literal_service_sites(services_.instruction_cursor) ||
            top_ < total || sp != top_ - frame - saves || sp - bytes < owner_.low ||
            !owner_.unwatched(owner_.receipts, sp - bytes, bytes) || !extent(total)) return refuse();
        struct Permission {
            SourceRuntimeNativeWriteLease lease;
            Permission(const Owner &owner, SourceRuntimeNativeWriteRange range)
                : lease(SourceRuntimeNativeWriteLease::for_call_boundary(owner.bank, std::array{range},
                        owner.serial, std::array{owner.receipts})) {}
        };
        std::optional<Permission> permission(std::in_place, owner_, SourceRuntimeNativeWriteRange{sp - bytes, bytes});
        if (!permission->lease) return refuse();
        // No raw stores. Finish the policy exclusion before entering the
        // projection/queue children, or on immediate rejection or unwind.
        const LensWindow window{lens_, stats ? &stats->lens_reads : nullptr, &permission,
            [](void *p) { static_cast<std::optional<Permission> *>(p)->reset(); }};
        invoke(context, window);
        if (stats) ++stats->lens_pairs;
        return true;
    }
    Reservation run(const SourcePhysicsContactMemory &bank, const Services &services, Word *cursor,
                    Word top, Word bytes, Word counter, Word edi) {
        if (&bank != &owner_.bank || &services != &services_ || cursor != &owner_.cursor ||
            top != top_ || bytes != frame || !valid() || owner_.serial.load() != writes_ ||
            extent() != backing_) {
            decline();
            return {};
        }
        // The aligned stack spans exactly the two pages written below.
        // Release exclusion and publish all four stores before any service.
        const std::array ranges{SourceRuntimeNativeWriteRange{top - depth, depth}};
        SourceRuntimeNativeWriteWindow writes(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
        if (!writes) {
            decline();
            return {};
        }
        Stack stack{owner_, writes, counter};
        Probe probe{frame, top - 4u};
        stack.put(0x41975u, probe.entry_sp, resume);
        native_tu15_probe_stack(stack, probe);
        stack.put(resume, probe.cursor - 4u, edi);
        if (auto *stats = metrics()) {
            ++stats->reservations;
            stats->probes += stack.probes;
            stats->stores += writes.writes();
        }
        Reservation result{true, arguments_, probe.probe_word & probe.saved_cursor};
        result.scale = scale_;
        if (marker_ && !marker_reference())
            result.marker = {this, [](const void *self, const LensState &s, Word *cursor,
                                     Word sp, Word object, Word output, void *context, MarkerBinding::Invoke invoke) {
                return static_cast<const Scope *>(self)->find(s, cursor, sp, object, output, context, invoke);
            }};
        if (lens_.priority && lens_.request)
            result.lens = {this, [](void *self, const LensState &s, Word *cursor, Word sp,
                                    void *context, LensBinding::Invoke invoke) {
                return static_cast<Scope *>(self)->submit(s, cursor, sp, context, invoke);
            }};
        return result;
    }
};
} // namespace halo2::native_frame_attachment
