#pragma once

#include "physics/runtime/native_tu15_node_rebuild_transfer.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "physics/runtime/native_tu15_motion_transfer_policy.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <utility>

namespace halo2::native_node_rebuild_transfer {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Lease = SourceRuntimeNativeWriteLease;
using Arithmetic = NativeTu15PhysicsFrameFp;
using Abi = SourcePhysicsWorldRuntimeAbi;
inline constexpr Word site = 0xb959cu, resume = 0xb95a1u, target = 0xbf050u;

inline bool reference() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_NODE_REBUILD", "HALO2_REFERENCE_NATIVE_FRAME_TICK",
                "HALO2_REFERENCE_OBJECT_MOTION_UPDATE", "HALO2_VERIFY_OBJECT_MOTION_UPDATE",
                "HALO2_REFERENCE_OBJECT_SUBTREE", "HALO2_VERIFY_OBJECT_SUBTREE", "HALO2_REFERENCE_OBJECT_TICK",
                "HALO2_VERIFY_OBJECT_TICK", "HALO2_REFERENCE_OBJECT_NODE_REBUILD",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES", "HALO2_INSTRUCTION_CENSUS"})
            if (const auto *p = std::getenv(key); p && *p) return true;
        return false;
    }();
    return value;
}

struct Counts {
    unsigned long long calls{}, placement{}, motion{}, stores{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native node rebuild: calls=%llu placement=%llu motion=%llu stores=%llu declined=%llu faults=%llu\n",
            calls, placement, motion, stores, declined, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counters;
    return &counters;
}

inline bool caller_reference(Caller caller) {
    const auto set = [](const char *key) {
        const auto *value = std::getenv(key);
        return value && *value;
    };
    static const bool all = set("HALO2_REFERENCE_FRAME_NODE_CALLERS");
    static const bool devices = set("HALO2_REFERENCE_DEVICE_UPDATE") || set("HALO2_VERIFY_DEVICE_UPDATE");
    static const bool updates = set("HALO2_REFERENCE_UPDATE_COMMON") || set("HALO2_VERIFY_UPDATE_COMMON");
    return all || (devices && (caller == Caller::machine || caller == Caller::device)) ||
           (updates && (caller == Caller::scale || caller == Caller::attach));
}

struct CallerCounts {
    unsigned long long calls{}, machine{}, device{}, factory{}, scale{}, attach{}, stores{}, declined{}, faults{};
    ~CallerCounts() {
        std::fprintf(stderr, "Native node rebuild callers: calls=%llu machine=%llu device=%llu factory=%llu "
                     "scale=%llu attach=%llu stores=%llu declined=%llu faults=%llu\n",
                     calls, machine, device, factory, scale, attach, stores, declined, faults);
    }
    void completed(Caller caller) {
        ++calls;
        switch (caller) {
        case Caller::machine: ++machine; break;
        case Caller::device: ++device; break;
        case Caller::factory: ++factory; break;
        case Caller::scale: ++scale; break;
        case Caller::attach: ++attach; break;
        }
    }
};
inline CallerCounts *caller_metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local CallerCounts counters;
    return &counters;
}

template<class World>
class Scope final {
    Owner owner_;
    const Services &services_;
    World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word *cursor, Word object) {
        return static_cast<const Scope *>(p)->motion(s, cursor, object);
    }, [](const void *p, State &s, Word *cursor, const Registers &gp, const Flags &flags, Caller caller, Word object) {
        return static_cast<const Scope *>(p)->submit(s, cursor, gp, flags, caller, object);
    }};

    static bool declined() {
        if (auto *stats = metrics()) ++stats->declined;
        return false;
    }

    // 118091 writes the moved flag between the PUSH and CALL. Prove both
    // locations before changing either. Release the borrow before BF050 can
    // enter a resource request or a Havok service.
    bool machine_call(Word top, Word object) const {
        constexpr Word flag = 0x13u;
        if (std::uint64_t(top) + flag + 1u > owner_.high ||
            !owner_.unwatched(owner_.receipts, top + flag, 1u)) return false;
        const auto stack = owner_.bank.try_write_extent(top - 8u, 8u + flag + 1u);
        if (!stack) return false;
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        if (before(pc.data(), stack->data() + stack->size()) &&
            before(stack->data(), pc.data() + pc.size())) return false;
        using Range = SourceRuntimeNativeWriteRange;
        const std::array ranges{Range{top - 8u, 8u}, Range{top + flag, 1u}};
        SourceRuntimeNativeWriteWindow window(owner_.bank, ranges, owner_.serial, std::array{owner_.receipts});
        if (!window) return false;
        const auto store = [&](Word at, Word address, auto value) {
            owner_.cursor = at;
            if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
        };
        store(0x118090u, top - 4u, object);
        store(0x118091u, top + flag, std::uint8_t{1});
        store(0x118096u, top - 8u, 0x11809bu);
        return true;
    }

    // State::required imports the entry controls on failure. A completed
    // factory publishes its new status and MXCSR with the original x87 CW.
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static void publish(State &s, std::uint16_t control, const Arithmetic &fp) {
        s.fp.status = fp.status;
        s.fp.top = (fp.status >> 11u) & 7u;
        if ((fp.mxcsr & 0x1f80u) != 0x1f80u)
            throw std::runtime_error("Required original contact unmasked exception owner unavailable");
        asm volatile("fldcw %0" :: "m"(control) : "memory");
        _mm_setcsr(fp.mxcsr);
        std::uint16_t status;
        asm volatile("fnstsw %0" : "=m"(status) :: "memory");
        if ((status & 0xbfu) != (fp.status & 63u))
            physics_contact_runtime_detail::source_load_x87_exception_flags(fp.status);
    }
#endif

    bool submit(State &s, Word *cursor, const Registers &gp, const Flags &flags, Caller caller, Word object) const {
        if (caller_reference(caller)) return false;
        auto *stats = caller_metrics();
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto controls = native_motion_transfer::admit(world_, owner_, services_, s, cursor);
        const auto top = gp[4];
        if (!controls || std::endian::native != std::endian::little || (s.other_flags & 0x400u) ||
            world_.node_rebuild_bypass || world_.node_rebuild_mode(true) != World::NodeRebuildMode::native ||
            top < 8u || (top & 3u) || top - 8u < owner_.low || top > owner_.high ||
            !owner_.unwatched(owner_.receipts, top - 8u, 8u)) return decline();
        const Arithmetic entry{controls->x87_control_word, s.fp.word(), controls->mxcsr};
        const Word pc = Word(caller);
        switch (caller) {
        case Caller::machine:
            if constexpr (!requires { world_.node_rebuild_from_device(s, object, std::declval<Arithmetic &>()); })
                return decline();
            if (*cursor != 0x118081u || gp[6] != object || !machine_call(top, object)) return decline();
            break;
        case Caller::device:
        case Caller::factory:
        case Caller::scale:
        case Caller::attach: {
            const unsigned reg = caller == Caller::device ? 0u : caller == Caller::factory ? 3u : 6u;
            if (gp[reg] != object || (caller == Caller::device && *cursor != 0x10bdc2u) ||
                !Lease::try_push_call_pair(owner_.bank, top, *cursor, {pc - 1u, object}, {pc, pc + 5u},
                                           owner_.serial)) return decline();
            break;
        }
        default: return decline();
        }
        // DevicePort owns a register copy. The other callers use State's
        // live registers. In both cases a fault sees the entered CALL frame.
        s.gp = gp;
        s.gp[4] = top - 8u;
        s.flags = flags;
        struct Restore {
            const Provider *prior = std::exchange(Provider::current, nullptr);
            ~Restore() { Provider::current = prior; }
        } restore;
        if (stats) stats->stores += 2; // Count the two caller words only.
        auto result = entry;
        try {
            ++world_.node_rebuild_stats.sites[pc];
            *cursor = target;
            if (caller == Caller::machine) {
                if constexpr (requires { world_.node_rebuild_from_device(s, object, result); })
                    world_.node_rebuild_from_device(s, object, result);
            } else world_.node_rebuild_from_parent(s, object, result);
            ++world_.node_rebuild_stats.native;
        } catch (...) {
            if (stats) ++stats->faults;
            publish(s, entry.control_word, entry);
            throw;
        }
        s.gp[4] = top;
        try { publish(s, entry.control_word, result); }
        catch (...) { if (stats) ++stats->faults; throw; }
        if (stats) stats->completed(caller);
        return true;
#else
        return decline();
#endif
    }

    // Both callers have already issued the original B959B and B959C writes.
    // Inspect those bytes solely as an admission check. A remap or a callback
    // changing either word must return to the unchanged checked owner.
    bool ready(Word sp, Word object, const Arithmetic &entry) const {
        if (std::endian::native != std::endian::little || !owner_.receipts || !owner_.unwatched ||
            sp < owner_.low || (sp & 3u) || std::uint64_t(sp) + 8u > owner_.high ||
            (entry.control_word & 63u) != 63u || (entry.mxcsr & 0x1f80u) != 0x1f80u ||
            world_.execution_depth != 1 || world_.nested_caller_frame || !world_.vehicle_input_resets.empty() ||
            world_.node_rebuild_mode(true) != World::NodeRebuildMode::native ||
            !World::valid_frame_transfer(&world_, owner_, services_) || !services_.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(services_) ||
            services_.instruction_cursor.position != &owner_.cursor ||
            (services_.instruction_cursor.first_trace && *services_.instruction_cursor.first_trace) ||
            (services_.instruction_cursor.second_trace && *services_.instruction_cursor.second_trace) ||
            !owner_.unwatched(owner_.receipts, sp, 8u)) return false;
        const std::array expected{resume, object};
        const auto view = owner_.bank.try_read_view(sp, 8u);
        return view && std::memcmp(view->data(), expected.data(), 8u) == 0;
    }

    template<class Parent>
    void invoke(Parent &parent, Word object, Arithmetic &arithmetic) const {
        struct Restore {
            const Provider *prior = std::exchange(Provider::current, nullptr);
            ~Restore() { Provider::current = prior; }
        } restore;
        auto *stats = metrics();
        if (stats) stats->stores += 2;
        try {
            ++world_.node_rebuild_stats.sites[site];
            owner_.cursor = target;
            world_.node_rebuild_from_parent(parent, object, arithmetic);
            ++world_.node_rebuild_stats.native;
        } catch (...) {
            if (stats) ++stats->faults;
            throw;
        }
        parent.gp[4] += 8u;
        if (stats) {
            ++stats->calls;
            if constexpr (std::is_same_v<Parent, Abi>) ++stats->placement;
            else ++stats->motion;
        }
    }

    bool motion(State &s, Word *cursor, Word object) const {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        if (&s.memory != &owner_.bank || &s.services != &services_ || cursor != &owner_.cursor ||
            *cursor != site || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            s.observe || s.active_mmx || s.fp.count || (s.other_flags & 0x400u) ||
            s.gp[1] != object) return declined();
        const auto *pc = s.live_instruction_cursor();
        if (!pc || pc->position != cursor || !s.has_literal_service_sites(*pc)) return declined();
        std::uint16_t control;
        asm volatile("fnstcw %0" : "=m"(control));
        const Arithmetic entry{control, s.fp.word(), _mm_getcsr()};
        const auto sp = s.gp[4];
        if (!ready(sp, object, entry)) return declined();
        {
            const auto lease = Lease::for_call_boundary(owner_.bank,
                std::array{SourceRuntimeNativeWriteRange{sp, 8u}}, owner_.serial, std::array{owner_.receipts});
            if (!lease) return declined();
        }

        // The existing required owner reimports its packet on return or
        // exception. BF050 owns only RET 4, x87 status and MXCSR. Keep the
        // incoming control word, even after a nested animation request.
        auto result = entry;
        try {
            invoke(s, object, result);
        } catch (...) {
            publish(s, control, entry);
            throw;
        }
        publish(s, control, result);
        return true;
#else
        return declined();
#endif
    }

public:
    Scope(Owner owner, const Services &services, World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

    // run_presented_placement retains the stack-wide lease and both node
    // publication scopes. Its child already carries 1DC270's register residue.
    bool placement(Abi &child, Word object, Word stack, const Lease &lease, const void *journal) const {
        if (Provider::current != &provider_) return false;
        if (!lease || !journal || child.gp[4] != stack - 0x78u ||
            child.gp[1] != object || !child.floating_point || child.x87_depth || child.active_mmx ||
            (child.eflags & 0x400u)) return declined();
        Arithmetic result{child.floating_point->x87_control_word, child.x87_status, child.floating_point->mxcsr};
        if (!ready(child.gp[4], object, result)) return declined();
        invoke(child, object, result);
        child.x87_status = result.status;
        child.floating_point->mxcsr = result.mxcsr;
        return true;
    }
};
} // namespace halo2::native_node_rebuild_transfer
