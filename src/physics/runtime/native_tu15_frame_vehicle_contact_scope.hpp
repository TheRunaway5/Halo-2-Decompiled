#pragma once
#include "physics/vehicles/native_tu15_frame_vehicle_contact.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_vehicle_contact {
struct FirstMember;
using Member = void (*)(physics_world_runtime_detail::WorldState &, const FirstMember &);
void enter_member(physics_world_runtime_detail::WorldState &, const FirstMember &);

struct Counts {
    unsigned long long calls{}, first{}, second{}, policy{}, refused{}, faults{}, stores{}, inputs{}, restored{}, empty{}, missing{}, members{};
    unsigned long long children{}, candidates{}, visits{}, skipped{}, declines{}, lists{}, selected{}, child_inputs{}, child_stores{};
    unsigned long long distance_calls{}, distance_direct{}, distance_rows{}, distance_stores{};
    ~Counts() {
        if (calls) std::fprintf(stderr,
            "Native wheel contacts: calls=%llu first=%llu second=%llu policy=%llu refused=%llu "
            "faults=%llu stores=%llu inputs=%llu restored=%llu empty=%llu missing=%llu members=%llu "
            "children=%llu candidates=%llu visits=%llu skipped=%llu declines=%llu lists=%llu "
            "selected=%llu child_inputs=%llu child_stores=%llu "
            "distance_calls=%llu distance_direct=%llu distance_rows=%llu distance_stores=%llu\n",
            calls,first,second,policy,refused,faults,stores,inputs,restored,empty,missing,members,
            children,candidates,visits,skipped,declines,lists,selected,child_inputs,child_stores,
            distance_calls,distance_direct,distance_rows,distance_stores);
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts totals;
    return &totals;
}

inline bool disabled() {
    static const bool value = [] {
        for (const auto *key : {"HALO2_REFERENCE_FRAME_VEHICLE_CONTACT", "HALO2_REFERENCE_FRAME_VEHICLE_CALLS",
                "HALO2_REFERENCE_NATIVE_FRAME_TICK", "HALO2_REFERENCE_VEHICLE_CONTROLLER",
                "HALO2_REFERENCE_VEHICLE_CONTACT_FORCE_20F631",
                "HALO2_REFERENCE_VEHICLE_EXPLICIT_CALLS", "HALO2_REFERENCE_PHANTOM_REMAP",
                "HALO2_REFERENCE_INSTRUCTION_CALLBACKS", "HALO2_REFERENCE_LITERAL_INSTRUCTIONS",
                "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SOURCE_CALL_WORD_STORES",
                "HALO2_REFERENCE_SCOPED_ACCESS", "HALO2_REFERENCE_HAVOK_CONTACT_EFFECT",
                "HALO2_VERIFY_HAVOK_CONTACT_EFFECT", "HALO2_INSTRUCTION_CENSUS",
                "HALO2_CENSUS_NATIVE_BRIDGES", "HALO2_REFERENCE_WRITE_DISPATCH"})
            if (std::getenv(key)) return true;
        return false;
    }();
    return value;
}

class Scope {
    Owner owner_;
    const Services &live_;
    const void *world_;
    Validate validate_;
    Run execute_;
    Member member_;
    Word entry_;
    const Provider *previous_{Provider::current};
    Provider provider_{this,active,transfer};

    const PhysicsInstructionRemapTu15 *authority(const State &s) const {
        if (!execute_ || !validate_ || !validate_(world_, owner_, live_) ||
            &s.memory != &owner_.bank || s.observe || s.active_mmx || (s.other_flags & 0x400u) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 || !s.services.required_owner ||
            !live_.required_owner || !native_required_owner_policy_detail::preserves_instruction_policy(live_))
            return nullptr;
        const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        const auto *pc = map && map->source == &live_ ? map->live_cursor() : nullptr;
        return pc && pc->position == &owner_.cursor &&
            !(pc->first_trace && *pc->first_trace) && !(pc->second_trace && *pc->second_trace) ? map : nullptr;
    }

    static bool active(const void *context, const State &s, Word entry) {
        const auto &self = *static_cast<const Scope *>(context);
        const auto *map = self.authority(s);
        const auto &owner = self.owner_;
        const Word top = s.gp[4];
        if (!map || top < owner.low || top >= self.entry_ || self.entry_ > owner.high ||
            std::uint64_t(top) + 4 > owner.high) return false;
        const Word site = entry == 0xf35c0u ? 0xf16d9u : entry == 0xf4650u ? 0xf16feu : 0;
        if (!site || !map->covers(std::span(&site, 1), 0xf20u) || owner.cursor != site+0xf20u)
            return false;
        const auto ret = owner.bank.try_read_view(top,4);
        return ret && native_frame_inputs::load<Word>(*ret) == site+0xf25u;
    }

    static bool transfer(const void *context, State &s, const Request &args) {
        const auto &self = *static_cast<const Scope *>(context);
        auto *stats = metrics();
        if (stats) ++stats->calls;
        const auto *map = self.authority(s);
        if (!map || (args.site != 0x20ad4cu && args.site != 0x20ad85u) ||
            !map->covers(std::span(&args.site, 1),0x4900u) || s.gp[4] >= self.entry_) {
            if (stats) ++stats->policy;
            return false;
        }
        if (!self.execute_(s,self.owner_,self.live_,args)) {
            if (stats) ++stats->refused;
            return false;
        }
        return true;
    }
public:
    // After energy evaluation the live child has the World's selected
    // services, not the MotionState remap that entered this scope.
    template<class Live>
    static const Owner *child_owner(const Live &state) {
        const auto *p = Provider::current;
        if (!p || p->transfer != transfer) return nullptr;
        const auto &scope = *static_cast<const Scope *>(p->context);
        if (p != &scope.provider_ || &scope.live_ != &state.services ||
            !scope.execute_ || !scope.validate_ ||
            !scope.validate_(scope.world_,scope.owner_,scope.live_) ||
            &state.memory != &scope.owner_.bank || !state.services.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(state.services)) return nullptr;
        return &scope.owner_;
    }

    template<class Live>
    static Member member(const Live &state, const Owner &owner) {
        static const bool reference = std::getenv("HALO2_REFERENCE_FRAME_WHEEL_MEMBER") != nullptr;
        if (reference || child_owner(state) != &owner) return nullptr;
        return static_cast<const Scope *>(Provider::current->context)->member_;
    }

    Scope(Owner owner, const Services &live, const void *world, Validate validate, Word entry,
          Run execute, Member member = nullptr)
        : owner_(owner), live_(live), world_(world), validate_(validate), execute_(execute),
          member_(member), entry_(entry) {
        Provider::current = disabled() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_vehicle_contact
