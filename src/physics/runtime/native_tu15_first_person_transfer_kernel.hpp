#pragma once

#include "physics/runtime/native_tu15_first_person_transfer.hpp"
#include "physics/runtime/native_tu15_node_rebuild_transfer_kernel.hpp"

namespace halo2::native_first_person_transfer {
using Owner = native_frame_tick::Owner;
using Services = SourcePhysicsWorldRuntimeServices;
using Arithmetic = NativeTu15PhysicsFrameFp;
using Lease = SourceRuntimeNativeWriteLease;

inline bool reference(Caller caller) {
    const auto set = [](const char *name) {
        const auto *p = std::getenv(name);
        return p && *p;
    };
    static const bool all = set("HALO2_REFERENCE_FRAME_FIRST_PERSON");
    static const bool sync = set("HALO2_REFERENCE_PLAYER_WEAPON_SYNC") || set("HALO2_VERIFY_PLAYER_WEAPON_SYNC");
    static const bool callbacks = set("HALO2_REFERENCE_FRAME_CALLBACKS");
    return all || (sync && caller == Caller::update) || (callbacks && caller == Caller::inventory);
}

struct Counts {
    unsigned long long calls{}, update{}, activity{}, inventory{}, stores{}, declined{}, faults{};
    ~Counts() {
        std::fprintf(stderr, "Native first person callers: calls=%llu update=%llu activity=%llu inventory=%llu "
                     "stores=%llu declined=%llu faults=%llu\n", calls, update, activity, inventory,
                     stores, declined, faults);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts counters;
    return &counters;
}

template<class World>
class Scope final {
    Owner owner_;
    const Services &services_;
    World &world_;
    const Provider *previous_ = Provider::current;
    const Provider provider_{this, [](const void *p, State &s, Word *cursor, const Registers &gp,
                                      const Flags &flags, Caller caller, Word index) {
        return static_cast<const Scope *>(p)->enter(s, cursor, gp, flags, caller, index);
    }};

    // 16B7EC, 16B7EF, 16B7F2 push [EBP+C], [EBP+10], [EBP+8].
    // The full first word still carries the weapon's upper three bytes.
    // Read ahead only in a single ordinary extent disjoint from every
    // destination. A partial mapping or an observer keeps ordered PUSHes.
    bool push_state(Word top, Arguments &args) const {
        const auto frame = owner_.bank.try_write_extent(top - 16u, 40u);
        if (!frame) return false;
        const auto pc = std::as_bytes(std::span(&owner_.cursor, 1));
        const std::less<const std::byte *> before;
        if (before(pc.data(), frame->data() + 40u) && before(frame->data() + 28u, pc.data() + 4u)) return false;
        std::array<Word, 3> inputs;
        std::memcpy(inputs.data(), frame->data() + 28u, sizeof(inputs));
        args.user = inputs[0];
        args.stop = inputs[1];
        args.slot = inputs[2];
        using Store = Lease::CallWord;
        return Lease::try_push_call_four(owner_.bank, top, owner_.cursor,
            {Store{0x16b7ecu, args.stop}, Store{0x16b7efu, args.slot}, Store{0x16b7f2u, args.user},
             Store{0x16b7f5u, 0x16b7fau}}, owner_.serial);
    }

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // Like State::required, retain the original x87 control word across
    // resource requests. A throwing factory republishes the entry packet.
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

    bool enter(State &s, Word *cursor, const Registers &gp, const Flags &flags, Caller caller, Word index) const {
        if (reference(caller)) return false;
        auto *stats = metrics();
        const auto decline = [&] { if (stats) ++stats->declined; return false; };
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
        const auto controls = native_motion_transfer::admit(world_, owner_, services_, s, cursor);
        const bool sync = caller == Caller::update;
        const Word top = gp[4], bytes = sync ? 8u : 16u;
        if (!controls || std::endian::native != std::endian::little || (s.other_flags & 0x400u) ||
            world_.node_rebuild_bypass || world_.node_rebuild_mode(true) != World::NodeRebuildMode::native ||
            top < bytes || (top & 3u) || top - bytes < owner_.low || std::uint64_t(top) + 24u > owner_.high ||
            gp[5] != top + (sync ? 24u : 4u) || !owner_.unwatched(owner_.receipts, top - bytes, bytes))
            return decline();
        Arguments args{caller, index};
        const Arithmetic entry{controls->x87_control_word, s.fp.word(), controls->mxcsr};
        if (sync) {
            if (*cursor != 0x168d52u || !Lease::try_push_call_pair(owner_.bank, top, *cursor,
                    {0x168d52u, index}, {0x168d55u, 0x168d5au}, owner_.serial)) return decline();
            // Player weapon sync retains its own registers across slot calls.
            s.gp = gp;
            s.flags = flags;
            if (stats) ++stats->update;
        } else {
            if ((caller != Caller::activity && caller != Caller::inventory) || gp[0] == 0xffffffffu ||
                *cursor != (caller == Caller::activity ? 0x16b7eau : 0x16b7e4u) ||
                !push_state(top, args)) return decline();
            if (stats) ++(caller == Caller::activity ? stats->activity : stats->inventory);
        }
        s.gp[4] = top - bytes;
        if (stats) {
            ++stats->calls;
            stats->stores += bytes / 4u;
        }
        struct Restore {
            const Provider *prior = std::exchange(Provider::current, nullptr);
            ~Restore() { Provider::current = prior; }
        } restore;
        auto result = entry;
        try {
            ++world_.node_rebuild_stats.sites[sync ? 0x168d55u : 0x16b7f5u];
            *cursor = sync ? 0x169c46u : 0x169863u;
            world_.first_person_from_parent(s, args, result);
            ++world_.node_rebuild_stats.native;
        } catch (...) {
            if (stats) ++stats->faults;
            publish(s, entry.control_word, entry);
            throw;
        }
        s.gp[4] = top;
        try { publish(s, entry.control_word, result); }
        catch (...) { if (stats) ++stats->faults; throw; }
        return true;
#else
        return decline();
#endif
    }

public:
    Scope(Owner owner, const Services &services, World &world)
        : owner_(owner), services_(services), world_(world) {
        Provider::current = previous_ || native_node_rebuild_transfer::reference() ||
            world.first_person_update_reference() ? nullptr : &provider_;
    }
    ~Scope() { Provider::current = previous_; }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
};
} // namespace halo2::native_first_person_transfer
