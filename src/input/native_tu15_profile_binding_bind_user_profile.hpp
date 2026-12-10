#pragma once
// Boundary adapter for user profile binder, 192931
// (native_tu15_profile_binding_bind_user_profile_systems.hpp).
// ABI: stdcall (user_idx, settings_src*, new_id) -> void, RET 12.
// Direct children: 14DF40, 65690, 21DCB0, 193CD1, 53840, 54FB0. Routed: 193A4C.
// HALO2_REFERENCE_PROFILE_BINDING_BIND_USER_PROFILE=1 restores the translated body.
// HALO2_VERIFY_PROFILE_BINDING_BIND_USER_PROFILE=1 records and replays against reference.
#include "input/native_tu15_profile_binding_bind_user_profile_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "input/native_tu15_profile_binding_port.hpp"

namespace halo2::native_profile_binding_bind_user_profile_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_profile_binding_bind_user_profile;
using Access = logic::profile_binding_bind_user_profile::Access;
using Outcome = logic::profile_binding_bind_user_profile::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PROFILE_BINDING_BIND_USER_PROFILE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PROFILE_BINDING_BIND_USER_PROFILE"); return v; }
enum Branch : unsigned {
    unchanged_existing,
    rebound_existing_removed_old,
    fresh_bind_invalid_id,
    fresh_bind_appended,
    branch_count,
};
static_assert(unsigned(Outcome::fresh_bind_appended) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Profile binding bind user profile"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x192936u, 0x192945u, 0x19294eu, 0x192951u, 0x192957u,
    0x19295du, 0x192965u, 0x192978u, 0x192978u, 0x19297fu,
    0x192982u, 0x192988u, 0x192998u, 0x19299bu, 0x1929a4u,
    0x1929a4u, 0x1929a6u, 0x1929a6u, 0x1929a9u, 0x1929b2u,
    0x1929c1u, 0x1929c7u, 0x1929ceu, 0x1929d4u, 0x1929dcu,
    0x1929e2u, 0x1929e5u, 0x1929f1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::src_slot_val_read) + 1u);

template<class State, class XuidChild, class AllocCacheChild, class RemoveChild,
         class RefreshChild, class DispatchSlotChild, class SetSlotChild, class Route, bool PublishInstructions = false>
struct Adapter : native_profile_binding_detail::Port<State, PublishInstructions> {
    XuidChild &xuid_child;
    AllocCacheChild &alloc_cache_child;
    RemoveChild &remove_child;
    RefreshChild &refresh_child;
    DispatchSlotChild &dispatch_slot_child;
    SetSlotChild &set_slot_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            XuidChild &xc, AllocCacheChild &ac, RemoveChild &rc,
            RefreshChild &rfc, DispatchSlotChild &dsc, SetSlotChild &ssc, Route &rt)
        : native_profile_binding_detail::Port<State, PublishInstructions>(s, c, t, {}), xuid_child(xc), alloc_cache_child(ac), remove_child(rc),
          refresh_child(rfc), dispatch_slot_child(dsc), set_slot_child(ssc), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    bool df_set() const { return (this->s.other_flags & 0x400u) != 0u; }

    std::uint32_t enter_frame() {
        this->push(0x192931u, this->gp[ebp]);
        this->at(0x192932u);
        this->gp[ebp] = this->gp[esp];
        this->push(0x192934u, this->gp[ecx]);
        this->push(0x192935u, this->gp[ebx]);
        return this->gp[ebp];
    }
    std::uint32_t compute_profile_ptr(std::uint32_t idx, std::uint32_t stride, std::uint32_t base) {
        this->at(0x192939u);
        this->gp[ebx] = this->flags.product(idx, stride);
        this->at(0x19293fu);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], base, 4);
        return this->gp[ebx];
    }
    std::uint32_t mask_bound_bit_and_push(std::uint32_t flags) {
        this->at(0x192947u);
        this->gp[eax] = this->flags.logic(flags & 0x10u, 4);
        this->push(0x19294au, this->gp[esi]);
        this->push(0x19294bu, this->gp[edi]);
        return this->gp[eax];
    }
    bool is_zf_clear() {
        this->at(0x19294cu);
        return !this->flags.zf;
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b, std::uint32_t site = 0, std::uint32_t branch = 0) {
        if (site) this->at(site);
        this->flags.minus(a, b, 4);
        if (branch) this->at(branch);
        return this->flags.zf;
    }
    bool is_nonzero32(std::uint32_t v) {
        this->at(0x192961u);
        this->flags.logic(v & v, 4);
        this->at(0x192963u);
        return !this->flags.zf;
    }
    void call_build_xuid(std::uint32_t user_idx, std::uint32_t xuid_ptr, std::uint32_t target) {
        this->push_after_read(0x192965u, user_idx);
        this->at(0x192968u);
        this->gp[esi] = xuid_ptr;
        this->at(0x19296bu);
        this->gp[ecx] = xuid_ptr;
        this->call(0x19296du, 0x192972u, target, xuid_child);
    }
    std::uint32_t call_alloc_cache(std::uint32_t xuid_ptr, std::uint32_t target) {
        this->push(0x192972u, xuid_ptr);
        this->call(0x192973u, 0x192978u, target, alloc_cache_child);
        return this->gp[eax];
    }
    std::uint32_t or32(std::uint32_t a, std::uint32_t b) { return this->flags.logic(a | b, 4); }
    bool is_nonzero_cmp0_byte(std::uint8_t v, std::uint32_t branch) {
        this->flags.minus(std::uint32_t(v), 0u, 1);
        this->at(branch);
        return !this->flags.zf;
    }
    void call_remove_user(std::uint32_t, std::uint32_t target) {
        this->call(0x192993u, 0x192998u, target, remove_child);
    }
    std::uint32_t setup_movsd(std::uint32_t dst, std::uint32_t dwords) {
        this->push(0x19299eu, dwords);
        this->at(0x1929a0u);
        this->gp[edi] = dst;
        this->gp[ecx] = this->pop(0x1929a3u);
        return this->gp[edi];
    }
    void step_movsd(std::uint32_t &src, std::uint32_t &dst, std::uint32_t step) {
        src += step;
        dst += step;
        this->gp[esi] = src;
        this->gp[edi] = dst;
        --this->gp[ecx];
    }
    std::uint32_t advance_ebx_to_bound_id(std::uint32_t profile, std::uint32_t off) {
        this->at(0x1929acu);
        this->gp[ebx] = this->flags.plus(profile, off, 4);
        return this->gp[ebx];
    }
    void call_notify_and_refresh(std::uint32_t user_idx, std::uint32_t notify_target, std::uint32_t refresh_target) {
        this->at(0x1929b4u);
        this->gp[eax] = user_idx;
        this->call_routed(route, 0x1929b6u, 0x1929bbu, notify_target);
        this->push(0x1929bbu, user_idx);
        this->call(0x1929bcu, 0x1929c1u, refresh_target, refresh_child);
    }
    std::uint32_t inc_eax(std::uint32_t v) {
        this->at(0x1929d3u);
        this->gp[eax] = this->flags.increment(v, 4, false);
        return this->gp[eax];
    }
    std::uint32_t mul_entry_stride(std::uint32_t v, std::uint32_t stride) {
        this->at(0x1929d9u);
        this->gp[eax] = this->flags.product(v, stride);
        return this->gp[eax];
    }
    void call_dispatch_slot(std::uint32_t, std::uint32_t user_idx, std::uint32_t target) {
        this->push(0x1929ebu, user_idx);
        this->call(0x1929ecu, 0x1929f1u, target, dispatch_slot_child);
    }
    void call_set_slot(std::uint32_t slot_val, std::uint32_t user_idx, std::uint32_t target) {
        this->push_after_read(0x1929f1u, slot_val);
        this->at(0x1929f7u);
        this->gp[ecx] = user_idx;
        this->call(0x1929f9u, 0x1929feu, target, set_slot_child);
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        if (pc == 0x192978u || pc == 0x1929a4u || pc == 0x1929a6u)
            this->store_after_read(pc, address, width, value);
        else
            native_profile_binding_detail::Port<State, PublishInstructions>::store(pc, address, width, value);
    }
    void finish(std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x1929feu);
        this->gp[esi] = this->pop(0x1929ffu);
        this->gp[ebx] = this->pop(0x192a00u);
        this->leave(0x192a01u);
        this->ret(0x192a02u, pop_bytes);
        this->publish(0x192a02u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_user_init_read:
        case bound_id_append_read: this->gp[ebx] = v; break;
        case profile_flags_read:
        case old_bound_id_remove_read:
        case arg_new_id_store_read:
        case active_count_read: this->gp[eax] = v; break;
        case arg_new_id_cmp_read:
        case src_preset_read: this->gp[ecx] = v; break;
        case arg_src_copy_read:
        case arg_src_tail_read: this->gp[esi] = v; break;
        case arg_user_notify_read: this->gp[edi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::profile_binding_bind_user_profile::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class XuidChild, class AllocCacheChild, class RemoveChild,
         class RefreshChild, class DispatchSlotChild, class SetSlotChild, class Route>
void run_native(State &s, XuidChild xuid_child, AllocCacheChild alloc_cache_child,
            RemoveChild remove_child, RefreshChild refresh_child,
            DispatchSlotChild dispatch_slot_child, SetSlotChild set_slot_child, Route route) {
    Adapter<State, XuidChild, AllocCacheChild, RemoveChild,
                           RefreshChild, DispatchSlotChild, SetSlotChild, Route, true> owner(s, nullptr, nullptr, xuid_child, alloc_cache_child, remove_child,
                refresh_child, dispatch_slot_child, set_slot_child, route);
    owner.run();
}

template<class State, class Reference, class XuidChild, class AllocCacheChild, class RemoveChild,
         class RefreshChild, class DispatchSlotChild, class SetSlotChild, class Route>
bool bridge(State &s, Reference reference, XuidChild xuid_child, AllocCacheChild alloc_cache_child,
            RemoveChild remove_child, RefreshChild refresh_child,
            DispatchSlotChild dispatch_slot_child, SetSlotChild set_slot_child, Route route) {
    return run_owner(s, 0x192931u, 0x192a02u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, XuidChild, AllocCacheChild, RemoveChild,
                           RefreshChild, DispatchSlotChild, SetSlotChild, Route>(
                v, c, t, xuid_child, alloc_cache_child, remove_child,
                refresh_child, dispatch_slot_child, set_slot_child, route);
        });
}
} // namespace halo2::native_profile_binding_bind_user_profile_detail
