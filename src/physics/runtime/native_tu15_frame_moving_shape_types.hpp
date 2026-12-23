#pragma once
#include "physics/runtime/native_tu15_frame_contact_key.hpp"
#include "physics/runtime/native_tu15_required_owner_policy.hpp"
#include <cstdint>
#include <type_traits>

namespace halo2::physics_world_runtime_detail { struct WorldState; }

namespace halo2::native_frame_moving_shape_types {
using Word = std::uint32_t;
using State = physics_world_runtime_detail::WorldState;
struct Provider {
    inline static thread_local const Provider *current{};
    const void *context;
    bool (*invoke)(const void *, State &, Word);
    bool (*contact)(const void *, const State &, State &, Word *);
};

// The moving agent's convex child calls 30CD00 at 2F8E04. Publish only
// this synchronous interval to the contact matcher. A nested root or a
// second confirmation cannot inherit this call's permit.
class Confirmation {
    using Key = native_frame_contact_key::Provider;
    const Provider &root_;
    const State &caller_;
    mutable const State *child_{};
    const Key *previous_ = Key::current;
    inline static const Key blocked_{nullptr, [](const void *, State &, Word *) { return false; }};
    const Key key_{this, [](const void *self, State &s, Word *cursor) {
        const auto &entry = *static_cast<const Confirmation *>(self);
        const auto &p = entry.root_;
        // A checked child, interruption or re-entry must not inherit the
        // grant. Only the same successful 1DD77A scan may try another row.
        Key::current = &blocked_;
        if (Provider::current != &p || (entry.child_ && entry.child_ != &s) ||
            !p.contact(p.context, entry.caller_, s, cursor)) return false;
        entry.child_ = &s;
        Key::current = &entry.key_;
        return true;
    }};
public:
    Confirmation(const Provider &root, const State &caller) : root_(root), caller_(caller) {
        // The PUSH can replace the service or start tracing. A substituted
        // callback cannot earn the original call by restoring it on entry.
        Key::current = &blocked_;
        const auto *cursor = caller.immutable_cursor.cursor;
        if (!previous_ && !caller.observe && cursor &&
            !(cursor->first_trace && *cursor->first_trace) &&
            !(cursor->second_trace && *cursor->second_trace) && caller.services.required_owner &&
            native_required_owner_policy_detail::preserves_instruction_policy(caller.services))
            Key::current = &key_;
    }
    ~Confirmation() { Key::current = previous_; }
    Confirmation(const Confirmation &) = delete;
    Confirmation &operator=(const Confirmation &) = delete;
};

template<class Caller, class Dispatch>
void confirm(Caller &s, Dispatch &dispatch) {
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        if (const auto *p = Provider::current) {
            Confirmation grant(*p, s);
            return dispatch(s, 0x30cd00u, 0x2f8e04u, false);
        }
    }
    dispatch(s, 0x30cd00u, 0x2f8e04u, false);
}

// The lookup and real CALL store have already happened. A store observer
// can replace the table but this CALL keeps the method it already selected.
template<Word Site, class Caller>
bool complete(Caller &s, Word target) {
    static_assert(Site == 0x2e537bu || Site == 0x2e5497u || Site == 0x2e55ffu);
    if constexpr (std::is_convertible_v<Caller *, State *>) {
        if (target != 0xa9520u) return false;
        const auto *p = Provider::current;
        return p && p->invoke(p->context, s, Site);
    }
    return false;
}
} // namespace halo2::native_frame_moving_shape_types
