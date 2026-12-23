#pragma once
#include "physics/vehicles/native_tu15_frame_steering_power.hpp"

namespace halo2::native_frame_vehicle_contact {
using namespace native_frame_steering_power;
struct Request {
    Word site, object, descriptor, point, material, response;
};
using Run = bool (*)(State &, const Owner &, const Services &, const Request &);
bool run(State &, const Owner &, const Services &, const Request &);

// A wheel update enters a separately bound MotionState. Grant the two
// calls only to the actual child of this F2340 controller. A recursive
// wheel update, a replacement callback and the ordinary dispatch path
// must never inherit the outer activation.
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*active)(const void *, const State &, Word);
    bool (*transfer)(const void *, State &, const Request &);
};

class Wheel {
    friend class Motion;
    inline static thread_local Wheel *current_{};
    Wheel *previous_{current_};
    const Provider *provider_{Provider::current};
    const State &parent_;
    Word entry_, top_;
    bool entered_{};
public:
    Wheel(const State &s, Word entry)
        : parent_(s), entry_(entry), top_(s.gp[4]) {
        current_ = provider_ && Controller::bound_to(s) &&
            provider_->active(provider_->context, s, entry) ? this : nullptr;
    }
    Wheel(const Wheel &) = delete;
    Wheel &operator=(const Wheel &) = delete;
    ~Wheel() { current_ = previous_; }
};

class Motion {
    inline static thread_local const Motion *current_{};
    const Motion *previous_{current_};
    Wheel *wheel_{Wheel::current_};
    const State &child_;
    const std::type_info &callback_;
public:
    Motion(const State &s, Word entry)
        : child_(s), callback_(s.services.required_owner.target_type()) {
        current_ = nullptr;
        if (!wheel_ || wheel_->entered_ || wheel_->provider_ != Provider::current ||
            entry != wheel_->entry_ || s.gp[4] != wheel_->top_ ||
            &s.memory != &wheel_->parent_.memory || !s.services.required_owner ||
            !Controller::bound_to(wheel_->parent_)) return;
        wheel_->entered_ = true;
        current_ = this;
    }
    Motion(const Motion &) = delete;
    Motion &operator=(const Motion &) = delete;
    ~Motion() { current_ = previous_; }
    // Both contact queries and the earlier curve sample must still belong
    // to the exact vehicle child created by this controller.
    static bool bound_to(const physics_world_runtime_detail::WorldState &s) {
        const auto *bound = current_;
        if (!bound || &bound->child_ != &s || bound->wheel_ != Wheel::current_ ||
            s.services.required_owner.target_type() != bound->callback_) return false;
        const auto &wheel = *bound->wheel_;
        return wheel.provider_ == Provider::current && Controller::bound_to(wheel.parent_) &&
            s.gp[4] < wheel.top_;
    }
    static bool submit(State &s, Word site) {
        if (!bound_to(s)) return false;
        const auto *provider = current_->wheel_->provider_;
        // Both LEAs are relative to the partially pushed argument list.
        const Word top = s.gp[4];
        const Request args{site, s.gp[3], top + 0x11cu, top + 0x44u, s.gp[6], s.gp[0]};
        return provider->transfer(provider->context, s, args);
    }
};
} // namespace halo2::native_frame_vehicle_contact
