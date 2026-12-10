#pragma once
// Boundary adapter for texture camera bind water geometry (3EA50).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_bind_water_geometry_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_bind_water_geometry_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_bind_water_geometry;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_BIND_WATER_GEOMETRY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_BIND_WATER_GEOMETRY"); return v; }

enum Branch : unsigned {
    disabled,
    bsp_none,
    bsp_negative,
    bsp_oob,
    bsp_resolved,
    bsp_tag_null,
    bsp_tag_loaded,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera bind water geometry"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x3ea5au, 0x3ea67u, 0x3ea79u, 0x3ea87u, 0x3ea91u, 0x3ea94u,
    0x3ea98u, 0x3eaadu, 0x3eab1u, 0x3eabdu, 0x3eac1u, 0x3eacau,
    0x3ead3u, 0x3eaddu, 0x3eae3u, 0x3eaeau, 0x3eaf2u, 0x3eaf8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::forward_vec_read) + 1u);

template<class State, class Dispatch>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::water_enabled_read: set_low_byte(gp[Register::eax], v); break;
        case Access::bsp_index_read:
        case Access::tag_table_read:
        case Access::node_count_read:
        case Access::zero_vec_read: gp[Register::edx] = v; break;
        case Access::scenario_ptr_read:
        case Access::bsp_tag_data_read:
        case Access::water_tag_datum_read:
        case Access::node_count_reload:
        case Access::forward_vec_read: gp[Register::ecx] = v; break;
        case Access::bsp_count_read:
        case Access::water_tag_data_read: gp[Register::esi] = v; break;
        case Access::bsp_entries_read:
        case Access::bsp_tag_datum_read:
        case Access::up_vec_read: gp[Register::eax] = v; break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t signed_bsp_idx() const { return this->gp[Register::edx]; }

    void probe_stack_frame(std::uint32_t bytes) {
        this->gp[Register::eax] = bytes;
        this->call(0x3ea55u, 0x3ea5au, logic::alloca_probe_target,
                   [&](State &v) { dispatch(v, logic::alloca_probe_target, 0x3ea55u, false); });
    }
    bool byte_is_zero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return this->flags.zf;
    }
    bool is_invalid_datum(std::uint32_t v) {
        this->flags.minus(v, 0xffffffffu, 4);
        return this->flags.zf;
    }
    void test_bsp_word(std::uint32_t v) { this->flags.logic((v & 0xffffu) & (v & 0xffffu), 2); }
    void push_esi_init_datum() {
        this->push(0x3ea7fu, this->gp[Register::esi]);
        this->gp[Register::eax] = 0xffffffffu;
    }
    bool bsp_nonnegative() const { return this->flags.sf == this->flags.of; }
    bool bsp_in_bounds(std::uint32_t idx, std::uint32_t cnt) {
        this->gp[Register::edx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(idx & 0xffffu)));
        this->flags.minus(this->gp[Register::edx], cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    bool zero_ecx_and_check_datum_none(std::uint32_t d) {
        this->gp[Register::ecx] = this->flags.logic(this->gp[Register::ecx] ^ this->gp[Register::ecx], 4);
        this->flags.minus(d, 0xffffffffu, 4);
        return this->flags.zf;
    }
    std::uint32_t tag_offset_eax(std::uint32_t d) {
        this->gp[Register::eax] = this->flags.logic(d & 0xffffu, 4);
        this->gp[Register::eax] = this->flags.shift(this->gp[Register::eax], 4u, 4);
        return this->gp[Register::eax];
    }
    std::uint32_t tag_offset_ecx(std::uint32_t d) {
        this->gp[Register::ecx] = this->flags.logic(d & 0xffffu, 4);
        this->gp[Register::ecx] = this->flags.shift(this->gp[Register::ecx], 4u, 4);
        return this->gp[Register::ecx];
    }
    void push_orient_args(std::uint32_t water_data) {
        this->gp[Register::eax] = this->gp[Register::esp] + 8u;
        this->push(0x3eac8u, this->gp[Register::eax]);
        this->push(0x3eac9u, water_data);
    }
    void call_build_orientations() {
        this->call(0x3eaceu, 0x3ead3u, logic::build_orientations_target,
                   [&](State &v) { dispatch(v, logic::build_orientations_target, 0x3eaceu, false); });
    }
    void push_orient_out_ptr() {
        this->gp[Register::edx] = this->gp[Register::esp] + 8u;
        this->push(0x3eadcu, this->gp[Register::edx]);
    }
    void push_matrix_buf() { this->push(0x3eaedu, logic::water_matrix_buf_addr); }
    void push_water_and_call_matrices(std::uint32_t water_data) {
        this->push(0x3eafeu, water_data);
        this->call(0x3eaffu, 0x3eb04u, logic::compute_matrices_target,
                   [&](State &v) { dispatch(v, logic::compute_matrices_target, 0x3eaffu, false); });
    }
    void pop_esi() { this->gp[Register::esi] = this->pop(0x3eb04u); }
    void free_frame_and_return() {
        this->gp[Register::esp] = this->flags.plus(this->gp[Register::esp], logic::stack_probe_bytes, 4);
        this->ret(0x3eb0bu, 0u);
        this->publish(0x3eb0bu);
    }
    void mark_disabled() { this->reached(Branch::disabled); }
    void mark_bsp_none() { this->reached(Branch::bsp_none); }
    void mark_bsp_negative() { this->reached(Branch::bsp_negative); }
    void mark_bsp_oob() { this->reached(Branch::bsp_oob); }
    void mark_bsp_resolved() { this->reached(Branch::bsp_resolved); }
    void mark_bsp_tag_null() { this->reached(Branch::bsp_tag_null); }
    void mark_bsp_tag_loaded() { this->reached(Branch::bsp_tag_loaded); }
    using Port<State>::read;
    template<unsigned N, class A>
    std::uint32_t read(A a, std::uint32_t addr) {
        const auto v = Port<State>::read(this->instruction(a, addr), addr, N);
        if constexpr (requires(Adapter &self) { self.loaded(a, addr, N, v); }) this->loaded(a, addr, N, v);
        return v;
    }
    template<unsigned N, class A>
    void write(A a, std::uint32_t addr, std::uint32_t val) {
        Port<State>::store(this->instruction(a, addr), addr, N, val);
    }
    void run() {
        logic::Runtime::run(*this);
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch) {
    return run_owner(s, 0x3ea50u, 0x3eb0bu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Dispatch>(v, c, t, dispatch); });
}

} // namespace halo2::native_texture_camera_bind_water_geometry_detail
