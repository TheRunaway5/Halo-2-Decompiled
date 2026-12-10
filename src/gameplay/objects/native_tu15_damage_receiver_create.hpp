#pragma once
// Boundary adapter for damage receiver actor creation, 1E9290
// (native_tu15_damage_receiver_create_systems.hpp).
// ABI: EAX = pos_vec3_ptr, [ESP+4] = object_datum, [ESP+8] = receiver_tag,
// [ESP+12] = int16 team_param (RET 12); returns actor datum or -1 in EAX.
// HALO2_REFERENCE_DAMAGE_RECEIVER_CREATE=1 restores the translated body.
// HALO2_VERIFY_DAMAGE_RECEIVER_CREATE=1 records the native run and replays the
// unmodified translated body against it.
#include "gameplay/objects/native_tu15_damage_receiver_create_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_damage_receiver_create_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_damage_receiver_create;
using Access = logic::damage_receiver_create::Access;
using Outcome = logic::damage_receiver_create::Outcome;
using Kept = logic::damage_receiver_create::Kept;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_DAMAGE_RECEIVER_CREATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_DAMAGE_RECEIVER_CREATE"); return v; }
enum Branch : unsigned {
    create_failed,
    inactive_actor,
    invalid_prop,
    non_biped_object,
    biped_ineligible,
    seat_query_failed,
    attached_prop,
    team_kept,
    team_defaulted,
    has_owner_actor,
    no_owner_actor,
    actor_activated,
    actor_already_assigned,
    branch_count
};
static_assert(unsigned(Outcome::attached_prop) == Branch::attached_prop);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Damage receiver create"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}

inline constexpr std::uint32_t sites[]{
    0x1e9293u, 0x1e9299u, 0x1e929eu, 0x1e92a9u, 0x1e92b8u,
    0x1e92bdu, 0x1e92d2u, 0x1e92d4u, 0x1e92d7u, 0x1e92ddu,
    0x1e92e1u, 0x1e92e5u, 0x1e92e9u, 0x1e92f0u, 0x1e92f6u,
    0x1e92fcu, 0x1e9304u, 0x1e930bu, 0x1e9312u, 0x1e9316u,
    0x1e9321u, 0x1e9327u, 0x1e9335u, 0x1e9339u, 0x1e933fu,
    0x1e935fu, 0x1e9365u, 0x1e9376u, 0x1e9383u, 0x1e9388u,
    0x1e938cu, 0x1e9394u, 0x1e939du, 0x1e93a2u, 0x1e93a7u,
    0x1e93acu, 0x1e93b0u, 0x1e93c2u, 0x1e93e5u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::actor_prop_attach_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_team_kept() { this->reached(Branch::team_kept); }
    void mark_team_defaulted() { this->reached(Branch::team_defaulted); }
    void mark_has_owner_actor() { this->reached(Branch::has_owner_actor); }
    void mark_no_owner_actor() { this->reached(Branch::no_owner_actor); }
    void mark_actor_activated() { this->reached(Branch::actor_activated); }
    void mark_actor_already_assigned() { this->reached(Branch::actor_already_assigned); }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    void push_ebx_ebp() {
        this->push(0x1e929cu, this->gp[ebx]);
        this->push(0x1e929du, this->gp[ebp]);
    }

    void push_esi_set_pos(std::uint32_t pos_ptr) {
        this->push(0x1e92a6u, this->gp[esi]);
        this->gp[esi] = pos_ptr;
    }

    void push_edi() { this->push(0x1e92bcu, this->gp[edi]); }
    std::uint32_t esp_offset(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t slot_triple_index(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    void init_desc_defaults_and_call(Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x20u;
        gp[edi] = this->flags.logic(gp[edi] | logic::invalid_datum, 4);
        set_low_byte(gp[ebx], this->flags.logic(0u, 1));
        auto child = [&](State &v) { dispatch(v, logic::desc_init_target, 0x1e92cau, false); };
        this->call(0x1e92cau, 0x1e92cfu, logic::desc_init_target, child);
        kept = {gp[ebx], gp[ebp], gp[esi], gp[edi]};
    }

    bool test_team_positive(std::uint32_t team_reg) {
        const std::uint32_t w = team_reg & 0xffffu;
        this->flags.logic(w & w, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0]));
    }

    bool is_invalid_datum(std::uint32_t d) {
        this->flags.minus(d, logic::invalid_datum, 4);
        return this->flags.zf != 0;
    }

    bool cmp_equal(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf != 0;
    }

    std::uint32_t actor_offset_eax(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::actor_entry_stride);
        return gp[eax];
    }

    void add_actor_eax_base(std::uint32_t off, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(off, base, 4);
    }

    std::uint32_t call_actor_create(std::uint32_t recv_tag, Kept &kept) {
        auto &gp = this->gp;
        this->push(0x1e9346u, 0u);
        gp[eax] = gp[esp] + 0x24u;
        this->push(0x1e934cu, gp[eax]);
        this->push(0x1e934du, kept.squad_or_new_actor);
        this->push(0x1e934eu, recv_tag);
        auto child = [&](State &v) { dispatch(v, logic::actor_create_target, 0x1e934fu, false); };
        this->call(0x1e934fu, 0x1e9354u, logic::actor_create_target, child);
        gp[edi] = gp[eax];
        kept = {gp[ebx], gp[ebp], gp[esi], gp[edi]};
        return gp[edi];
    }

    std::uint32_t actor_offset_esi(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(datum & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::actor_entry_stride);
        return gp[esi];
    }

    std::uint32_t add_actor_esi_base(std::uint32_t off, std::uint32_t base) {
        this->gp[esi] = this->flags.plus(off, base, 4);
        return this->gp[esi];
    }

    std::uint32_t set_ebp_invalid() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | logic::invalid_datum, 4);
        return this->gp[ebp];
    }

    void prepare_activate_regs(std::uint32_t new_actor) {
        set_low_byte(this->gp[ecx], 1u);
        this->gp[eax] = new_actor;
    }

    void call_actor_activate(Kept &kept) {
        auto child = [&](State &v) { dispatch(v, logic::actor_activate_target, 0x1e9398u, false); };
        this->call(0x1e9398u, 0x1e939du, logic::actor_activate_target, child);
        kept = {this->gp[ebx], this->gp[ebp], this->gp[esi], this->gp[edi]};
    }

    bool test_byte_nonzero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return !this->flags.zf;
    }

    bool is_biped_object_type(std::uint32_t obj_type) {
        auto &gp = this->gp;
        gp[edx] = 1u;
        gp[edx] = this->flags.shift(gp[edx], obj_type & 0xffu, 4);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }

    bool call_biped_eligible(std::uint32_t obj_d, Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = obj_d;
        auto child = [&](State &v) { dispatch(v, logic::biped_eligible_target, 0x1e93cbu, false); };
        this->call(0x1e93cbu, 0x1e93d0u, logic::biped_eligible_target, child);
        kept = {gp[ebx], gp[ebp], gp[esi], gp[edi]};
        this->flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    bool call_seat_query(Kept &kept) {
        auto &gp = this->gp;
        this->push(0x1e93d4u, 1u);
        gp[ecx] = gp[esp] + 0x18u;
        this->push(0x1e93dau, gp[ecx]);
        this->push(0x1e93dbu, kept.parent_flag_reg);
        auto child = [&](State &v) { dispatch(v, logic::seat_query_target, 0x1e93dcu, false); };
        this->call(0x1e93dcu, 0x1e93e1u, logic::seat_query_target, child);
        kept = {gp[ebx], gp[ebp], gp[esi], gp[edi]};
        this->flags.logic((gp[eax] & 0xffu) & (gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    void call_prop_attach(Kept &kept) {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + 0x14u;
        auto child = [&](State &v) { dispatch(v, logic::prop_attach_target, 0x1e93ecu, false); };
        this->call(0x1e93ecu, 0x1e93f1u, logic::prop_attach_target, child);
        kept = {gp[ebx], gp[ebp], gp[esi], gp[edi]};
    }

    void close_frame(std::uint32_t ret_actor) {
        auto &gp = this->gp;
        gp[eax] = ret_actor;
        gp[edi] = this->pop(0x1e93f3u);
        gp[esi] = this->pop(0x1e93f4u);
        gp[ebp] = this->pop(0x1e93f5u);
        gp[ebx] = this->pop(0x1e93f6u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x1e93fau, 12u);
        this->publish(0x1e93fau);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case object_array_ptr:
        case pos_x_read:
        case local_obj_ptr_reload0:
        case actors_data_ptr0:
        case receiver_tag_arg:
        case actors_data_ptr1:
            gp[ecx] = v;
            break;
        case object_headers_ptr:
        case pos_y_read:
        case actors_array_ptr0:
        case actors_array_ptr1:
            gp[edx] = v;
            break;
        case team_param_arg:
            set_low_word(gp[ebp], v);
            break;
        case object_datum_arg:
        case object_ptr_read:
        case pos_z_read:
        case object_actor_datum_read:
        case new_actor_squad_read:
        case game_time_ptr:
        case local_obj_ptr_reload1:
        case actor_prop_attach_read:
            gp[eax] = v;
            break;
        case owner_actor_squad_read:
            gp[edi] = v;
            break;
        case owner_actor_flag_read:
            set_low_byte(gp[ebx], v);
            break;
        case game_tick_word_read:
            set_low_word(gp[ecx], v);
            break;
        case actor_active_flag_read:
            set_low_byte(gp[eax], v);
            break;
        case object_type_byte_read:
            set_low_byte(gp[ecx], v);
            break;
        case object_datum_reload:
            gp[ebx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::damage_receiver_create::create(memory, *this, this->gp[eax]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x1e9290u, 0x1e93fau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}
} // namespace halo2::native_damage_receiver_create_detail
