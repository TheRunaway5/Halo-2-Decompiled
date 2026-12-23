#pragma once
#include "physics/vehicles/physics_vehicle_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"

namespace halo2::native_frame_steering_power {
using State = physics_vehicle_runtime_detail::VehicleState;
using Services = SourcePhysicsContactRuntimeServices;
using Owner = native_frame_tick::Owner;
using Word = std::uint32_t;
using Validate = bool (*)(const void *, const Owner &, const Services &) noexcept;
using Enter = bool (*)(State &, const Owner &, const Services &);
bool enter(State &, const Owner &, const Services &);

// These three siblings have the same F2340 owner, but different direct
// callees. Check the actual selected target and return at the handoff.
enum class Operation : Word { idle=0xf164du, suspension=0xf1733u, animation=0xf1c9bu };
struct Call {
    Operation operation;
    Word target, resume, handle, argument;
};
using Transfer = bool (*)(State &, const Owner &, const Services &, const Call &);
bool transfer(State &, const Owner &, const Services &, const Call &);

// The selected F2340 update calls F0B30, F02D0 and the steering helper
// on a single VehicleState. A nested controller on another state cannot
// inherit the outer update's permission.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*bind)(const void *, State &);
    bool (*apply)(const void *, State &);
    bool (*deliver)(const void *, State &, const Call &){};
};

class Controller {
    inline static thread_local const Controller *active_{};
    const Controller *previous_{active_};
    const Provider *provider_{Provider::current};
    const State *state_{};
    const std::type_info *child_type_{};
public:
    explicit Controller(State &s) {
        active_ = this;
        if (provider_ && provider_->bind(provider_->context, s)) {
            state_ = &s;
            child_type_ = &s.services.required_owner.target_type();
        }
    }
    Controller(const Controller &) = delete;
    Controller &operator=(const Controller &) = delete;
    ~Controller() { active_ = previous_; }
    static bool bound_to(const State &s) {
        const auto *scope = active_;
        return scope && scope->state_ == &s && scope->provider_ == Provider::current &&
            s.services.required_owner && s.services.required_owner.target_type() == *scope->child_type_;
    }
    static bool invoke(State &s) {
        const auto *scope = active_;
        return bound_to(s) && scope->provider_->apply(scope->provider_->context, s);
    }
    static bool invoke(State &s, const Call &call) {
        const auto *scope = active_;
        return bound_to(s) && scope->provider_->deliver &&
            scope->provider_->deliver(scope->provider_->context, s, call);
    }
};
} // namespace halo2::native_frame_steering_power
