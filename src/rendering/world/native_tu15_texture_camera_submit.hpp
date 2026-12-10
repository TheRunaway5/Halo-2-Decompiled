#pragma once
// Boundary adapter for texture-camera render-window submission, 2B9F0
// (native_tu15_texture_camera_submit_systems.hpp).
// EAX names the default camera pointer, EDX names the viewport target; 17 stack
// arguments [ESP+4..ESP+44] describe the window/render parameters (RET 68).
// HALO2_REFERENCE_TEXTURE_CAMERA_SUBMIT=1 restores the translated body.
// HALO2_VERIFY_TEXTURE_CAMERA_SUBMIT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_submit_systems.hpp"
#include <iterator>

namespace halo2::native_texture_camera_submit_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_submit;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_TEXTURE_CAMERA_SUBMIT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_TEXTURE_CAMERA_SUBMIT");
    return value;
}

enum Branch : unsigned {
    use_entry_camera,
    keep_override_camera,
    alternate_render,
    standard_render,
    extra_pass,
    skip_extra_pass,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Texture camera submit"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x2b9f0u, 0x2b9feu, 0x2ba09u, 0x2ba10u, 0x2ba17u,
    0x2ba1du, 0x2ba24u, 0x2ba2au, 0x2ba31u, 0x2ba37u,
    0x2ba3eu, 0x2ba44u, 0x2ba4bu, 0x2ba51u, 0x2ba58u,
    0x2ba5eu, 0x2ba66u, 0x2ba6cu, 0x2ba73u, 0x2ba79u,
    0x2ba7fu, 0x2ba85u, 0x2ba9au, 0x2bacbu, 0x2bad2u,
    0x2bb01u, 0x2bb08u, 0x2bb10u, 0x2bb18u, 0x2bb1fu,
    0x2bb23u, 0x2bb2du, 0x2bb32u, 0x2bb3au, 0x2bb3fu,
    0x2bb41u, 0x2bb46u, 0x2bb49u, 0x2bb4cu, 0x2bb50u,
    0x2bb54u, 0x2bb57u, 0x2bb5bu, 0x2bb6fu, 0x2bb73u,
    0x2bb7cu, 0x2bb7fu, 0x2bb86u, 0x2bb89u, 0x2bb90u,
    0x2bb93u, 0x2bb9au, 0x2bb9du, 0x2bba5u, 0x2bbacu,
    0x2bbb3u, 0x2bbbau, 0x2bbc1u, 0x2bbc8u, 0x2bbceu,
    0x2bbdfu, 0x2bbe8u, 0x2bc05u, 0x2bc28u, 0x2bc2du,
    0x2bc3cu, 0x2bc4bu, 0x2bc6au, 0x2bc7du, 0x2bc84u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}

template<class State, class Route, class Required, class Direct>
struct Adapter : Port<State> {
    Route &route;
    Required &required_child;
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            Route &route_in, Required &required_in, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}),
          route(route_in), required_child(required_in), direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case arg_window_index:
        case arg_window_flags:
        case arg_render_mode:
        case arg_source_view_reload:
        case view_bounds_2_load:
        case extra_2_load:
        case extra_5_load:
        case alternate_render_flag_load:
        case arg_camera_ptr_final:
            gp[ecx] = value;
            break;
        case arg_flag_4c6709:
        case arg_field_16:
            set_low_byte(gp[ecx], value);
            break;
        case submit_counter_load:
            gp[edi] = value;
            break;
        case arg_source_view:
        case arg_camera_ptr_reload:
            gp[esi] = value;
            break;
        case arg_flag_4c6708:
            set_low_byte(gp[edx], value);
            break;
        case arg_window_index_16:
            set_low_word(gp[edx], value);
            break;
        case arg_render_aux:
        case arg_param_4c670c:
        case arg_frustum_param_0:
        case arg_frustum_param_1:
        case view_bounds_0_load:
        case extra_0_load:
        case extra_3_load:
        case arg_field_2a0:
        case arg_render_aux_final:
            gp[edx] = value;
            break;
        case arg_field_12:
        case arg_field_14:
            set_low_word(gp[eax], value);
            break;
        case arg_field_2a4:
            set_low_byte(gp[eax], value);
            break;
        case view_bounds_1_load:
        case extra_1_load:
        case extra_4_load:
        case window_stack_depth_load:
        case arg_render_mode_reload:
            gp[eax] = value;
            break;
        case arg_window_flag_17:
            set_low_byte(gp[ebx], value);
            break;
        case global_render_mode_check:
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t entry_camera() const { return this->gp[eax]; }
    std::uint32_t entry_viewport() const { return this->gp[edx]; }
    std::uint32_t extra_params() const { return this->gp[ebp]; }
    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }

    std::uint32_t string_step() const {
        return (this->s.other_flags & 0x400u) ? 0xfffffffcu : 4u;
    }

    std::uint32_t open_frame() {
        auto &gp = this->gp;
        gp[ecx] = this->read(sites[unsigned(Access::arg_camera_override_entry)], gp[esp] + 0x08u, 4);
        gp[esp] = this->flags.minus(gp[esp], 0x298u, 4);
        this->flags.logic(gp[ecx] & gp[ecx], 4);
        this->push(0x2b9fcu, gp[ebx]);
        this->push(0x2b9fdu, gp[ebp]);
        gp[ebp] = this->read(sites[unsigned(Access::arg_extra_params_entry)], gp[esp] + 0x2e4u, 4);
        this->push(0x2ba05u, gp[esi]);
        this->push(0x2ba06u, gp[edi]);
        return gp[ecx];
    }

    void note_use_entry_camera() { this->reached(Branch::use_entry_camera); }
    void note_keep_override_camera() { this->reached(Branch::keep_override_camera); }

    std::uint32_t increment_counter(std::uint32_t value) {
        return this->gp[edi] = this->flags.increment(value, 4, false);
    }

    std::uint32_t increment_eax(std::uint32_t value) {
        return this->gp[eax] = this->flags.increment(value, 4, false);
    }

    std::uint32_t add_ecx(std::uint32_t value, std::uint32_t imm) {
        return this->gp[ecx] = this->flags.plus(value, imm, 4);
    }

    void set_esi(std::uint32_t value) { this->gp[esi] = value; }
    void set_edi(std::uint32_t value) { this->gp[edi] = value; }

    void copy_dwords_prepared(std::uint32_t pc) {
        auto &gp = this->gp;
        const std::uint32_t step = string_step();
        while (gp[ecx]) {
            const auto word = this->read(pc, gp[esi], 4);
            this->store(pc, gp[edi], 4, word);
            gp[esi] += step;
            gp[edi] += step;
            --gp[ecx];
        }
    }

    void copy_dwords(std::uint32_t pc, std::uint32_t src, std::uint32_t dst, std::uint32_t count) {
        auto &gp = this->gp;
        gp[ecx] = count;
        gp[esi] = src;
        gp[edi] = dst;
        copy_dwords_prepared(pc);
    }

    void zero_packet() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(0u, 4);
        gp[ecx] = logic::window_packet_dwords;
        gp[edi] = gp[esp] + logic::packet_offset::base;
        const std::uint32_t step = string_step();
        while (gp[ecx]) {
            this->store(0x2bae4u, gp[edi], 4, gp[eax]);
            gp[edi] += step;
            --gp[ecx];
        }
    }

    void prepare_view_copy_regs() {
        auto &gp = this->gp;
        gp[ecx] = logic::view_dwords;
        gp[esi] = logic::globals::view_block;
        gp[edi] = gp[esp] + logic::packet_offset::view_block;
    }

    std::uint32_t compute_window_slot(std::uint32_t depth) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(depth, logic::window_packet_bytes);
        return gp[eax] = logic::globals::window_stack_base + gp[eax];
    }

    void push_and_copy_window_packet(std::uint32_t slot_addr) {
        auto &gp = this->gp;
        gp[ecx] = logic::window_packet_dwords;
        gp[esi] = gp[esp] + logic::packet_offset::base;
        this->push(0x2bbf8u, slot_addr);
        copy_dwords_prepared(0x2bbf9u);
    }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void call_req_frustum(std::uint32_t pc, std::uint32_t next) {
        this->call(pc, next, 0x2fd70u, [&](State &v) { required_child(v, pc); });
    }

    void setup_global_frustum() {
        this->gp[ebx] = logic::globals::active_frustum;
        this->gp[esi] = logic::globals::active_camera_copy;
        call_req_frustum(0x2bab7u, 0x2babcu);
    }

    void call_first_person_unit() { call_direct(0x2babcu, 0x2bac1u, 0x3d2b0u); }
    void call_camera_setup() { call_direct(0x2bac1u, 0x2bac6u, 0x3ea50u); }
    void call_scene_pre_render() { this->call_routed(route, 0x2bac6u, 0x2bacbu, 0xc35d0u); }

    void setup_local_frustum() {
        this->gp[ebx] = this->gp[esp] + logic::packet_offset::frustum;
        this->gp[esi] = this->gp[esp] + logic::packet_offset::camera;
        call_req_frustum(0x2bafcu, 0x2bb01u);
    }

    void call_submit_window() { this->call_routed(route, 0x2bbfbu, 0x2bc00u, 0x132b0u); }
    void call_prepare_window() { this->call_routed(route, 0x2bc00u, 0x2bc05u, 0x1be90u); }

    bool check_alternate_render(std::uint32_t flag_value) {
        this->gp[eax] = this->flags.logic(0u, 4);
        this->flags.minus(flag_value, 0u, 4);
        if (!this->flags.zf) {
            this->reached(Branch::alternate_render);
            return true;
        }
        this->reached(Branch::standard_render);
        return false;
    }

    void call_alternate_render() { this->call_routed(route, 0x2bc11u, 0x2bc16u, 0x158b70u); }
    void call_pop_window_alternate() { call_direct(0x2bc16u, 0x2bc1bu, 0x13c00u); }

    void finish_alternate() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2bc1bu);
        gp[esi] = this->pop(0x2bc1cu);
        gp[ebp] = this->pop(0x2bc1du);
        gp[ebx] = this->pop(0x2bc1eu);
        gp[esp] = this->flags.plus(gp[esp], 0x298u, 4);
        this->ret(0x2bc25u, 68u);
        this->publish(0x2bc25u);
    }

    void call_render_begin() {
        this->gp[eax] = logic::globals::render_context_ptr;
        this->call_routed(route, 0x2bc37u, 0x2bc3cu, 0x2c390u);
    }
    void call_render_geometry_prep() { this->call_routed(route, 0x2bc46u, 0x2bc4bu, 0x3fd60u); }
    void call_render_mode_apply() { this->call_routed(route, 0x2bc52u, 0x2bc57u, 0x2b970u); }
    void call_render_stage_a() { this->call_routed(route, 0x2bc57u, 0x2bc5cu, 0x13660u); }
    void call_render_stage_b() {
        this->gp[ebx] = this->flags.logic(0u, 4);
        this->call_routed(route, 0x2bc5eu, 0x2bc63u, 0x15350u);
    }
    void call_render_stage_c() {
        this->gp[eax] = this->flags.logic(0u, 4);
        this->call_routed(route, 0x2bc65u, 0x2bc6au, 0x15660u);
    }

    bool check_extra_pass(std::uint32_t live_mode) {
        this->flags.minus(live_mode, 0xffffffffu, 4);
        if (!this->flags.zf) {
            this->reached(Branch::extra_pass);
            return true;
        }
        this->reached(Branch::skip_extra_pass);
        return false;
    }

    void call_extra_pass() { this->call_routed(route, 0x2bc73u, 0x2bc78u, 0x1977abu); }
    void call_render_stage_d() { this->call_routed(route, 0x2bc78u, 0x2bc7du, 0x40880u); }

    void call_render_finish(std::uint32_t camera_ptr, std::uint32_t aux) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(camera_ptr, logic::camera_tail_offset, 4);
        this->push(0x2bc8eu, gp[ecx]);
        this->push(0x2bc8fu, aux);
        gp[eax] = this->flags.logic(gp[eax] | 0xffffffffu, 4);
        this->call_routed(route, 0x2bc93u, 0x2bc98u, 0x14a62eu);
    }

    void call_pop_window_standard() { call_direct(0x2bc98u, 0x2bc9du, 0x13c00u); }

    void finish_standard() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2bc9du);
        gp[esi] = this->pop(0x2bc9eu);
        gp[ebp] = this->pop(0x2bc9fu);
        gp[ebx] = this->pop(0x2bca0u);
        gp[esp] = this->flags.plus(gp[esp], 0x298u, 4);
        this->ret(0x2bca7u, 68u);
        this->publish(0x2bca7u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Route, class Required, class Direct>
bool bridge(State &s, Reference reference, Route route, Required required_child, Direct direct_child) {
    return run_owner(s, 0x2b9f0u, 0x2bca7u, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Route, Required, Direct>{
                             v, cursor, trace, route, required_child, direct_child};
                     });
}

} // namespace halo2::native_texture_camera_submit_detail
