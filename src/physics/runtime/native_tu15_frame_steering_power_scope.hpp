#pragma once
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
#include "halo2/detail/native_frame_accounting.hpp"
#endif
#include "physics/vehicles/native_tu15_frame_steering_power.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_vehicle_calls.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include <cstdio>
#include <cstdlib>

namespace halo2::native_frame_steering_power {
struct Counts {
    unsigned long long updates{}, bound{}, calls{}, faults{}, policy{}, remap{}, layout{}, values{};
    ~Counts() {
        if (updates) std::fprintf(stderr,
            "Native steering power: updates=%llu bound=%llu calls=%llu faults=%llu policy=%llu "
            "remap=%llu layout=%llu values=%llu inputs=%llu stores=%llu\n",
            updates, bound, calls, faults, policy, remap, layout, values,
            2 * (calls + faults), 7 * (calls + faults));
    }
};
inline Counts *metrics() {
    static const bool enabled = std::getenv("HALO2_NATIVE_FRAME_TICK_STATS") != nullptr;
    if (!enabled) return nullptr;
    thread_local Counts c;
    return &c;
}
inline bool refuse(unsigned long long Counts::*reason) {
    if (auto *c = metrics()) ++(c->*reason);
    return false;
}

inline bool reference() {
    static const bool enabled =
        std::getenv("HALO2_REFERENCE_FRAME_STEERING_POWER") ||
        std::getenv("HALO2_REFERENCE_VEHICLE_CONTROLLER") ||
        std::getenv("HALO2_REFERENCE_PHANTOM_REMAP") ||
        std::getenv("HALO2_REFERENCE_NATIVE_FRAME_TICK") ||
        std::getenv("HALO2_REFERENCE_SOURCE_CALL_WORD_STORES") ||
        std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
        std::getenv("HALO2_REFERENCE_INSTRUCTION_CALLBACKS") ||
        std::getenv("HALO2_REFERENCE_LITERAL_INSTRUCTIONS") ||
        std::getenv("HALO2_REFERENCE_CRT_X87_POW_CORE") ||
        std::getenv("HALO2_VERIFY_CRT_X87_POW_CORE") ||
        std::getenv("HALO2_INSTRUCTION_CENSUS");
    return enabled;
}

// Only the F2340 update at the actual 10DD5B caller can bind a controller.
// Services from the phantom composition carry canonical PCs. The power
// core and all of its children execute in the selected image's namespace.
class Scope {
    Owner owner_;
    const Services &live_;
    const void *world_;
    Validate validate_;
    Word entry_;
    Enter enter_;
    Transfer transfer_;
    const Provider *previous_{Provider::current};
    Provider provider_{this, bind, apply, deliver};

    bool authority(const State &s) const {
        if (!validate_ || !enter_ || !validate_(world_, owner_, live_) ||
            &s.memory != &owner_.bank || s.observe || s.active_mmx || (s.other_flags & 0x400u) ||
            s.image != SourcePhysicsContactImage::TitleUpdate15 ||
            !s.services.required_owner || !live_.required_owner ||
            !native_required_owner_policy_detail::preserves_instruction_policy(live_))
            return false;
        const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        const auto *pc = map && map->source == &live_ ? map->live_cursor() : nullptr;
        return pc && pc->position == &owner_.cursor &&
            !(pc->first_trace && *pc->first_trace) && !(pc->second_trace && *pc->second_trace);
    }
    bool admitted(const State &s) const {
        if (!authority(s)) return refuse(&Counts::policy);
        const auto *map = s.services.instruction.target<PhysicsInstructionRemapTu15>();
        static constexpr Word vehicle[]{0xf0562u, 0xf0567u, 0xf1420u};
        static constexpr Word power[]{0x379338u, 0x37933au, 0x37933du, 0x37933fu, 0x379342u,
                                      0x379346u, 0x37934au, 0x37934fu, 0x379352u};
        if (!map->covers(vehicle, 0xf20u) || !map->covers(power, 0x3ab0u))
            return refuse(&Counts::remap);
        return true;
    }
    static bool bind(const void *context, State &s) {
        const auto &self = *static_cast<const Scope *>(context);
        if (auto *c = metrics()) ++c->updates;
        if (!self.admitted(s)) return false;
        const auto entry = self.entry_;
        const auto &owner = self.owner_;
        if (s.gp[4] != entry || entry < owner.low || entry >= owner.high || owner.high - entry < 4)
            return refuse(&Counts::layout);
        const auto ret = owner.bank.try_read_view(entry, 4);
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
        if (ret) execution_accounting::RequiredCall::copied(owner.bank, entry, 4);
#endif
        if (!ret || native_frame_inputs::load<Word>(*ret) != 0x10dd5du)
            return refuse(&Counts::layout);
        if (auto *c = metrics()) ++c->bound;
        return true;
    }
    static bool apply(const void *context, State &s) {
        const auto &self = *static_cast<const Scope *>(context);
        if (!self.admitted(s)) return false;
        if (s.gp[4] > self.entry_) return refuse(&Counts::layout);
        return self.enter_(s, self.owner_, self.live_);
    }
    static bool deliver(const void *context, State &s, const Call &call) {
        namespace vehicle = native_frame_vehicle_calls;
        const auto &self = *static_cast<const Scope *>(context);
        if (!self.transfer_) return false;
        if (!self.authority(s)) return vehicle::decline(&vehicle::Totals::policy);
        return vehicle::matches(s, call, self.entry_) && self.transfer_(s, self.owner_, self.live_, call);
    }
public:
    Scope(Owner owner, const Services &live, const void *world, Validate validate, Word entry, Enter call,
          Transfer transfer = nullptr)
        : owner_(owner), live_(live), world_(world), validate_(validate), entry_(entry), enter_(call),
          transfer_(transfer) {
        Provider::current = reference() ? nullptr : &provider_;
    }
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;
    ~Scope() { Provider::current = previous_; }
};
} // namespace halo2::native_frame_steering_power
