#pragma once
// Boundary adapter for renderer target storage initializer, 1D750
// (native_tu15_renderer_target_storage_init_systems.hpp).
// ABI: void(void) -> AL = 1/0 (RET 0).
// Direct calls: run_1daf0, run_1df00.
// HALO2_REFERENCE_RENDERER_TARGET_STORAGE_INIT=1 restores the translated body.
// HALO2_VERIFY_RENDERER_TARGET_STORAGE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_renderer_target_storage_init_systems.hpp"

namespace halo2::native_renderer_target_storage_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_renderer_target_storage_init;
using Access = logic::renderer_target_storage_init::Access;
using Outcome = logic::renderer_target_storage_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_RENDERER_TARGET_STORAGE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_RENDERER_TARGET_STORAGE_INIT"); return v; }
enum Branch : unsigned {
    all_targets_initialized,
    failed_in_phase1,
    failed_in_phase2,
    branch_count,
};
static_assert(unsigned(Outcome::failed_in_phase2) == Branch::failed_in_phase2);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Renderer target storage init"}; return v; }

template<class State, class AllocChild, class ConfigChild>
struct Adapter : Port<State> {
    AllocChild &alloc_child;
    ConfigChild &config_child;
    std::uint32_t dynamic_pc = 0u;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, AllocChild &ac, ConfigChild &cc)
        : Port<State>(s, c, t, {}), alloc_child(ac), config_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const {
        if (a == Access::barrier_cursor_zero_write) return 0x1d9f1u;
        return dynamic_pc;
    }

    std::uint32_t pc_at(std::uint32_t pc, std::uint32_t addr) {
        dynamic_pc = pc;
        return addr;
    }

    void push_ebx() { this->push(0x1d750u, this->gp[ebx]); }

    bool call_alloc(std::uint32_t p0, std::uint32_t call_pc, std::uint32_t fmt, std::uint32_t lin,
                    std::uint32_t width, std::uint32_t slot, std::uint32_t height) {
        this->push(p0, fmt);
        this->push(p0 + 2u, lin);
        this->push(p0 + 4u, width);
        const std::uint32_t p_slot = (width >= 0x80u) ? (p0 + 9u) : (p0 + 6u);
        this->push(p_slot, slot);
        this->gp[ebx] = height;
        this->call(call_pc, call_pc + 5u, logic::backing_alloc_target, alloc_child);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    std::uint32_t sub_alloc_add_push(std::uint32_t push_base_pc, std::uint32_t base, std::uint32_t cur,
                                     std::uint32_t step, std::uint32_t h, std::uint32_t w, std::uint32_t lin) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(base, cur, 4);
        this->push(push_base_pc, gp[ecx]);
        this->push(push_base_pc + 1u, 1u);
        this->push(push_base_pc + 3u, lin);
        this->push(push_base_pc + 5u, 0u);
        this->push(push_base_pc + 7u, h);
        gp[eax] = this->flags.plus(cur, step, 4);
        const std::uint32_t p_w = (h >= 0x80u) ? (push_base_pc + 0x11u) : (push_base_pc + 0x0eu);
        this->push(p_w, w);
        return gp[eax];
    }

    std::uint32_t sub_alloc_lea_push(std::uint32_t push_base_pc, std::uint32_t base, std::uint32_t cur,
                                     std::uint32_t step, std::uint32_t h, std::uint32_t w, std::uint32_t lin, bool use_ebx_w) {
        auto &gp = this->gp;
        gp[ecx] = base + cur;
        this->push(push_base_pc, gp[ecx]);
        this->push(push_base_pc + 1u, 1u);
        this->push(push_base_pc + 3u, lin);
        this->push(push_base_pc + 5u, 0u);
        this->push(push_base_pc + 7u, h);
        gp[eax] = this->flags.plus(cur, step, 4);
        const std::uint32_t p_w = (h >= 0x80u) ? (push_base_pc + 0x11u) : (push_base_pc + 0x0eu);
        this->push(p_w, use_ebx_w ? gp[ebx] : w);
        return gp[eax];
    }

    bool call_config_finish(std::uint32_t p2_pc, std::uint32_t call_pc, std::uint32_t slot) {
        this->push(p2_pc, 2u);
        this->gp[eax] = slot;
        this->call(call_pc, call_pc + 5u, logic::slot_configure_target, config_child);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void base_reset_push(std::uint32_t p0, std::uint32_t base, std::uint32_t mips, std::uint32_t lin,
                         std::uint32_t h, std::uint32_t w, std::uint32_t slot, unsigned reg_kind) {
        this->push(p0, base);
        this->push(p0 + 1u, mips);
        this->push(p0 + 3u, lin);
        this->push(p0 + 5u, 0u);
        this->push(p0 + 7u, h);
        const std::uint32_t p_w = (h >= 0x80u) ? (p0 + 0x0cu) : (p0 + 9u);
        const bool use_ebx = (reg_kind == 1u);
        this->push(p_w, use_ebx ? this->gp[ebx] : w);
        const std::uint32_t p_2 = use_ebx ? (p_w + 1u) : (w >= 0x80u ? (p_w + 5u) : (p_w + 2u));
        this->push(p_2, 2u);
        this->gp[eax] = slot;
    }

    bool call_config_only(std::uint32_t call_pc) {
        this->call(call_pc, call_pc + 5u, logic::slot_configure_target, config_child);
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    bool barrier_set_al_and_test(bool phase1_ok) {
        if (phase1_ok) {
            set_low_byte(this->gp[eax], 1u);
        } else {
            const std::uint32_t z = this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1);
            set_low_byte(this->gp[eax], z);
        }
        const std::uint32_t al = this->gp[eax] & 0xffu;
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }

    void finish_ok() {
        set_low_byte(this->gp[eax], 1u);
        this->gp[ebx] = this->pop(0x1dae4u);
        this->ret(0x1dae5u, 0u);
        this->publish(0x1dae5u);
    }

    void finish_fail() {
        const std::uint32_t z = this->flags.logic((this->gp[eax] & 0xffu) ^ (this->gp[eax] & 0xffu), 1);
        set_low_byte(this->gp[eax], z);
        this->gp[ebx] = this->pop(0x1dae8u);
        this->ret(0x1dae9u, 0u);
        this->publish(0x1dae9u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::cursor_read) {
            this->gp[eax] = v;
        } else if (a == Access::base_read) {
            // Match exact register destination by PC.
            if (dynamic_pc == 0x1d773u || dynamic_pc == 0x1d809u || dynamic_pc == 0x1d882u ||
                dynamic_pc == 0x1d8f0u || dynamic_pc == 0x1d987u || dynamic_pc == 0x1da3au) {
                this->gp[ecx] = v;
            } else if (dynamic_pc == 0x1d961u || dynamic_pc == 0x1da01u || dynamic_pc == 0x1daa6u) {
                this->gp[eax] = v;
            } else {
                this->gp[edx] = v;
            }
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::renderer_target_storage_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class AllocChild, class ConfigChild>
bool bridge(State &s, Reference reference, AllocChild alloc_child, ConfigChild config_child) {
    return run_owner(s, 0x1d750u, 0x1dae9u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, AllocChild, ConfigChild>(v, c, t, alloc_child, config_child);
        });
}
} // namespace halo2::native_renderer_target_storage_init_detail
