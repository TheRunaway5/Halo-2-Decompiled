#pragma once
// Boundary adapter for texture camera resolve marker (256D0).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_resolve_marker_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_resolve_marker_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_resolve_marker;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_RESOLVE_MARKER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_RESOLVE_MARKER"); return v; }

enum Branch : unsigned {
    globals_null,
    camera_none,
    object_missing,
    model_missing,
    marker_single,
    marker_multi_warn,
    marker_multi_seen,
    fallback_warn,
    fallback_ok,
    fallback_reset,
    out_copied,
    out_null,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera resolve marker"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x256d6u, 0x256deu, 0x256e6u, 0x256f8u, 0x25703u, 0x25723u,
    0x25731u, 0x2576cu, 0x25772u, 0x2577bu, 0x25783u, 0x25790u,
    0x2579du, 0x257b0u, 0x257b6u, 0x257cbu, 0x257d8u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ok_final_read) + 1u);

template<class State, class ResetChild, class Dispatch>
struct Adapter : Port<State> {
    ResetChild &reset_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, ResetChild &r, Dispatch &d)
        : Port<State>(s, c, t, {}), reset_child(r), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::scenario_ptr_read: gp[Register::eax] = v; break;
        case Access::out_ptr_read: gp[Register::ebp] = v; break;
        case Access::identity_ptr_read:
        case Access::camera_object_read: gp[Register::esi] = v; break;
        case Access::marker_id_read:
        case Access::marker_id_reload: gp[Register::edi] = v; break;
        case Access::warn_multi_read: set_low_byte(gp[Register::eax], v); break;
        case Access::warn_missing_read: set_low_byte(gp[Register::ecx], v); break;
        case Access::node_count_read: gp[Register::ecx] = v; break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    void alloc_frame(std::uint32_t bytes) {
        this->gp[Register::esp] = this->flags.minus(this->gp[Register::esp], bytes, 4);
    }
    void test_scenario(std::uint32_t scen) { this->flags.logic(scen & scen, 4); }
    void push_ebp() { this->push(0x256ddu, this->gp[Register::ebp]); }
    void push_esi() { this->push(0x256e5u, this->gp[Register::esi]); }
    void rep_movsd(std::uint32_t pc, std::uint32_t src, std::uint32_t dst, std::uint32_t count) {
        auto &gp = this->gp;
        gp[Register::ecx] = count;
        gp[Register::esi] = src;
        gp[Register::edi] = dst;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 4294967292u : 4u;
        while (gp[Register::ecx]) {
            const auto x = this->read(pc, gp[Register::esi], 4);
            this->store(pc, gp[Register::edi], 4, x);
            gp[Register::esi] += delta;
            gp[Register::edi] += delta;
            --gp[Register::ecx];
        }
    }
    void push_edi_and_copy_identity(std::uint32_t ident_ptr) {
        this->push(0x256ecu, this->gp[Register::edi]);
        rep_movsd(0x256f6u, ident_ptr, this->gp[Register::esp] + 0x14u, logic::transform_dwords);
    }
    bool is_invalid_datum(std::uint32_t v) {
        this->flags.minus(v, 0xffffffffu, 4);
        return this->flags.zf;
    }
    std::uint32_t call_object_try_get(std::uint32_t obj_idx) {
        this->push(0x25712u, 0xffffffffu);
        this->gp[Register::eax] = obj_idx;
        this->call(0x25716u, 0x2571bu, logic::object_try_get_target,
                   [&](State &v) { dispatch(v, logic::object_try_get_target, 0x25716u, false); });
        this->flags.logic(this->gp[Register::eax] & this->gp[Register::eax], 4);
        return this->gp[Register::eax];
    }
    bool is_invalid_word(std::uint32_t w) {
        this->flags.minus(w, 0xffffffffu, 2);
        return this->flags.zf;
    }
    bool test_marker_id(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    std::uint32_t call_get_markers(std::uint32_t obj_idx, std::uint32_t marker_id) {
        auto &gp = this->gp;
        this->push(0x2573bu, gp[Register::ebx]);
        this->push(0x2573cu, 2u);
        this->push(0x2573eu, marker_id);
        this->push(0x2573fu, obj_idx);
        set_low_byte(gp[Register::ecx], this->flags.logic((gp[Register::ecx] & 0xffu) ^ (gp[Register::ecx] & 0xffu), 1));
        gp[Register::ebx] = gp[Register::esp] + 0x58u;
        this->call(0x25746u, 0x2574bu, logic::object_get_markers_target,
                   [&](State &v) { dispatch(v, logic::object_get_markers_target, 0x25746u, false); });
        gp[Register::eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(gp[Register::eax] & 0xffffu)));
        this->flags.logic(gp[Register::eax] & gp[Register::eax], 4);
        gp[Register::ebx] = this->pop(0x25750u);
        return gp[Register::eax];
    }
    bool count_positive() const { return !(this->flags.zf || (this->flags.sf != this->flags.of)); }
    void compare_marker_count_one(std::uint32_t count) {
        this->gp[Register::edx] = 1u;
        this->flags.minus(count, 1u, 4);
    }
    void copy_marker_transform() {
        rep_movsd(0x2576au, this->gp[Register::esp] + 0x80u, this->gp[Register::esp] + 0x14u, logic::transform_dwords);
    }
    bool count_gt_one() const { return !(this->flags.zf || (this->flags.sf != this->flags.of)); }
    bool byte_is_zero(std::uint32_t b) {
        this->flags.logic((b & 0xffu) & (b & 0xffu), 1);
        return this->flags.zf;
    }
    void prepare_node_matrices(std::uint32_t obj_idx) {
        auto &gp = this->gp;
        gp[Register::eax] = gp[Register::esp] + 0x10u;
        this->push(0x2578du, gp[Register::eax]);
        gp[Register::eax] = obj_idx;
    }
    std::uint32_t call_get_node_matrices() {
        this->call(0x25798u, 0x2579du, logic::object_get_node_matrices_target,
                   [&](State &v) { dispatch(v, logic::object_get_node_matrices_target, 0x25798u, false); });
        return this->gp[Register::eax];
    }
    void set_edx_one() { this->gp[Register::edx] = 1u; }
    bool test_count_positive(std::uint32_t count) {
        this->flags.logic(count & count, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    void copy_fallback_transform(std::uint32_t src) {
        rep_movsd(0x257c9u, src, this->gp[Register::esp] + 0x14u, logic::transform_dwords);
    }
    void call_reset_camera() {
        this->call(0x257d1u, 0x257d6u, logic::reset_camera_target, reset_child);
    }
    void test_out_ptr(std::uint32_t out_ptr) { this->flags.logic(out_ptr & out_ptr, 4); }
    void set_return_al(std::uint32_t b) { set_low_byte(this->gp[Register::eax], b); }
    void copy_to_output(std::uint32_t dst) {
        rep_movsd(0x257e9u, this->gp[Register::esp] + 0x14u, dst, logic::transform_dwords);
    }
    void epilogue_and_return() {
        auto &gp = this->gp;
        gp[Register::edi] = this->pop(0x257ebu);
        gp[Register::esi] = this->pop(0x257ecu);
        gp[Register::ebp] = this->pop(0x257edu);
        gp[Register::esp] = this->flags.plus(gp[Register::esp], logic::frame_bytes, 4);
        this->ret(0x257f4u, 4u);
        this->publish(0x257f4u);
    }
    void mark_globals_null() { this->reached(Branch::globals_null); }
    void mark_camera_none() { this->reached(Branch::camera_none); }
    void mark_object_missing() { this->reached(Branch::object_missing); }
    void mark_model_missing() { this->reached(Branch::model_missing); }
    void mark_marker_single() { this->reached(Branch::marker_single); }
    void mark_marker_multi_warn() { this->reached(Branch::marker_multi_warn); }
    void mark_marker_multi_seen() { this->reached(Branch::marker_multi_seen); }
    void mark_fallback_warn() { this->reached(Branch::fallback_warn); }
    void mark_fallback_ok() { this->reached(Branch::fallback_ok); }
    void mark_fallback_reset() { this->reached(Branch::fallback_reset); }
    void mark_out_copied() { this->reached(Branch::out_copied); }
    void mark_out_null() { this->reached(Branch::out_null); }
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

template<class State, class Reference, class ResetChild, class Dispatch>
bool bridge(State &s, Reference reference, ResetChild reset_child, Dispatch dispatch) {
    return run_owner(s, 0x256d0u, 0x257f4u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, ResetChild, Dispatch>(v, c, t, reset_child, dispatch);
                     });
}

} // namespace halo2::native_texture_camera_resolve_marker_detail
