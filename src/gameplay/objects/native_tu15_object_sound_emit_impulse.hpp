#pragma once
// Boundary adapter for object sound impulse emitter, 18C000
// (native_tu15_object_sound_emit_impulse_systems.hpp).
// ABI: EAX = node_index, ESI = object_handle, EDI = impulse_desc_ptr -> void (RET 0).
// HALO2_REFERENCE_OBJECT_SOUND_EMIT_IMPULSE=1 restores the translated body.
// HALO2_VERIFY_OBJECT_SOUND_EMIT_IMPULSE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/objects/native_tu15_object_sound_emit_impulse_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_object_sound_emit_impulse_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_object_sound_emit_impulse;
using Access = logic::object_sound_emit_impulse::Access;
using Outcome = logic::object_sound_emit_impulse::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_OBJECT_SOUND_EMIT_IMPULSE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_OBJECT_SOUND_EMIT_IMPULSE"); return v; }
enum Branch : unsigned { emitted, branch_count };
static_assert(unsigned(Outcome::emitted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Object sound emit impulse"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x18c016u, // pos_z_read
    0x18c01du, // pos_x_read
    0x18c024u, // pos_y_read
    0x18c02bu, // pos_z_write
    0x18c033u, // pos_x_write
    0x18c037u, // pos_y_write
    0x18c040u, // default_vec3_ptr_read
    0x18c046u, // default_vec3_x_read
    0x18c048u, // origin_result_write
    0x18c04cu, // default_vec3_y_read
    0x18c04fu, // default_vec3_z_read
    0x18c052u, // default_vec3_y_write
    0x18c056u, // default_vec3_z_write
    0x18c060u, // default_vec3_x_write
    0x18c069u, // desc_scale_read
    0x18c06cu, // desc_tag_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::desc_tag_read) + 1u);

template<class State, class Route, class Spatial> struct Adapter : Port<State> {
    Route route;
    Spatial spatial;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route r, Spatial sp)
        : Port<State>(s, c, t, {}), route(r), spatial(sp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    std::uint32_t descriptor_ptr() const { return this->gp[edi]; }

    void prologue_and_call_transform(std::uint32_t target) {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x18c006u, this->gp[ebx]);
        this->push(0x18c007u, 1u);
        this->push(0x18c009u, this->gp[eax]);
        this->push(0x18c00au, this->gp[esi]);
        const std::uint32_t cl_zero = this->flags.logic((this->gp[ecx] & 0xffu) ^ (this->gp[ecx] & 0xffu), 1);
        this->gp[ecx] = (this->gp[ecx] & 0xffffff00u) | (cl_zero & 0xffu);
        this->gp[ebx] = this->gp[esp] + 0x34u;
        this->call_routed(route, 0x18c011u, 0x18c016u, target);
    }

    void set_eax_esp_off(std::uint32_t off) {
        this->gp[eax] = this->gp[esp] + off;
    }

    void call_origin_prepare(std::uint32_t target) {
        this->call_routed(route, 0x18c03bu, 0x18c040u, target);
    }

    void prepare_velocity_args() {
        this->gp[eax] = this->gp[esp] + 0x20u;
        this->gp[ecx] = this->gp[esi];
    }

    void call_object_velocity(std::uint32_t target) {
        this->call_routed(route, 0x18c064u, 0x18c069u, target);
    }

    void call_spatial_dispatch(std::uint32_t scale, std::uint32_t tag, std::uint32_t target) {
        this->push(0x18c06fu, scale);
        this->push(0x18c070u, tag);
        this->push(0x18c071u, this->gp[esi]);
        this->gp[ebx] = this->gp[esp] + 0x10u;
        this->call(0x18c076u, 0x18c07bu, target, spatial);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == pos_z_read || a == default_vec3_y_read || a == desc_tag_read)
            this->gp[eax] = value;
        else if (a == pos_x_read || a == default_vec3_ptr_read || a == default_vec3_z_read)
            this->gp[ecx] = value;
        else if (a == pos_y_read || a == default_vec3_x_read || a == desc_scale_read)
            this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[ebx] = this->pop(0x18c07bu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x18c082u, 0u);
        this->publish(0x18c082u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::object_sound_emit_impulse::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class Spatial>
bool bridge(State &s, Reference reference, Route route, Spatial spatial) {
    return run_owner(s, 0x18c000u, 0x18c082u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, Spatial>(v, c, t, route, spatial);
        });
}
} // namespace halo2::native_object_sound_emit_impulse_detail
