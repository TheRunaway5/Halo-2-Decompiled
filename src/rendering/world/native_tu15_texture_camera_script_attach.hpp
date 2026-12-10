#pragma once
// Boundary adapter for texture camera script attach (2ACC20).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/world/native_tu15_texture_camera_script_attach_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_texture_camera_script_attach_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_texture_camera_script_attach;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_TEXTURE_CAMERA_SCRIPT_ATTACH"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_TEXTURE_CAMERA_SCRIPT_ATTACH"); return v; }

enum Branch : unsigned { args_missing, args_attached, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Texture camera script attach"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2acc20u, 0x2acc25u, 0x2acc2cu, 0x2acc31u, 0x2acc39u, 0x2acc49u, 0x2acc4cu, 0x2acc50u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::eval_object_read) + 1u);

template<class State, class SetObjChild, class Dispatch>
struct Adapter : Port<State> {
    SetObjChild &set_obj_child;
    Dispatch &dispatch;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, SetObjChild &sc, Dispatch &d)
        : Port<State>(s, c, t, {}), set_obj_child(sc), dispatch(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        auto &gp = this->gp;
        switch (a) {
        case Access::func_desc_ptr_read: gp[Register::eax] = v; break;
        case Access::arg2_read:
        case Access::eval_fov_read: gp[Register::ecx] = v; break;
        case Access::thread_id_read: gp[Register::edi] = v; break;
        case Access::eval_marker_read: gp[Register::edx] = v; break;
        case Access::eval_object_read: gp[Register::esi] = v; break;
        default: break;
        }
    }

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    std::uint32_t sign_extend_eax(std::uint32_t w) {
        this->gp[Register::eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(w & 0xffffu)));
        return this->gp[Register::eax];
    }
    void push_edi() { this->push(0x2acc30u, this->gp[Register::edi]); }
    void push_arg2_and_types(std::uint32_t arg2, std::uint32_t desc) {
        this->push(0x2acc35u, arg2);
        this->gp[Register::edx] = desc + 0xeu;
    }
    std::uint32_t call_eval_args(std::uint32_t argc_raw, std::uint32_t thread_id) {
        auto &gp = this->gp;
        gp[Register::eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(argc_raw & 0xffffu)));
        this->push(0x2acc3du, gp[Register::edx]);
        this->push(0x2acc3eu, gp[Register::eax]);
        this->push(0x2acc3fu, thread_id);
        this->call(0x2acc40u, 0x2acc45u, logic::hs_eval_args_target,
                   [&](State &v) { dispatch(v, logic::hs_eval_args_target, 0x2acc40u, false); });
        this->flags.logic(gp[Register::eax] & gp[Register::eax], 4);
        return gp[Register::eax];
    }
    void push_esi() { this->push(0x2acc4fu, this->gp[Register::esi]); }
    void call_attach_and_return(std::uint32_t fov, std::uint32_t marker, std::uint32_t thread_id) {
        auto &gp = this->gp;
        this->push(0x2acc52u, fov);
        this->push(0x2acc53u, marker);
        this->call(0x2acc54u, 0x2acc59u, logic::set_object_target, set_obj_child);
        gp[Register::eax] = this->flags.logic(gp[Register::eax] ^ gp[Register::eax], 4);
        gp[Register::ecx] = thread_id;
        this->call(0x2acc5du, 0x2acc62u, logic::hs_return_target,
                   [&](State &v) { dispatch(v, logic::hs_return_target, 0x2acc5du, false); });
    }
    void pop_esi() { this->gp[Register::esi] = this->pop(0x2acc62u); }
    void epilogue_and_return() {
        this->gp[Register::edi] = this->pop(0x2acc63u);
        this->ret(0x2acc64u, 12u);
        this->publish(0x2acc64u);
    }
    void mark_args_missing() { this->reached(Branch::args_missing); }
    void mark_args_attached() { this->reached(Branch::args_attached); }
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

template<class State, class Reference, class SetObjChild, class Dispatch>
bool bridge(State &s, Reference reference, SetObjChild set_obj_child, Dispatch dispatch) {
    return run_owner(s, 0x2acc20u, 0x2acc64u, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) {
                         return Adapter<State, SetObjChild, Dispatch>(v, c, t, set_obj_child, dispatch);
                     });
}

} // namespace halo2::native_texture_camera_script_attach_detail
