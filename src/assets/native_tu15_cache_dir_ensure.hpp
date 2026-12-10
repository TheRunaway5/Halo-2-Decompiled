#pragma once
// Boundary adapter for cache directory ensure-exists helper, 21CE50
// (native_tu15_cache_dir_ensure_systems.hpp).
// ABI: stdcall(path_ptr) -> AL = success (RET 4); dispatches 0x139E00, 0x1393D0,
//      and calls direct run_1392b0.
// HALO2_REFERENCE_CACHE_DIR_ENSURE=1 restores the translated body.
// HALO2_VERIFY_CACHE_DIR_ENSURE=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_cache_dir_ensure_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_cache_dir_ensure_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cache_dir_ensure;
using Access = logic::cache_dir_ensure::Access;
using Outcome = logic::cache_dir_ensure::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CACHE_DIR_ENSURE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CACHE_DIR_ENSURE"); return v; }
enum Branch : unsigned {
    already_exists_forward,
    already_exists_backward,
    created_ok,
    create_failed,
    branch_count,
};
static_assert(unsigned(Outcome::create_failed) == Branch::create_failed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cache dir ensure"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21ce6au, 0x21ce6cu, 0x21ce75u, 0x21ce79u, 0x21ce81u, 0x21ceb1u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_ok_read) + 1u);

template<class State, class Dispatch, class CreateChild> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    CreateChild &create_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d, CreateChild &cc)
        : Port<State>(s, c, t, {}), dispatch_child(d), create_child(cc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void enter_frame() {
        auto &gp = this->gp;
        this->push(0x21ce50u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.logic(gp[esp] & 0xfffffff8u, 4);
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x21ce5cu, gp[ebx]);
        this->push(0x21ce5du, gp[esi]);
        this->push(0x21ce5eu, gp[edi]);
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_ref_zero() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = logic::clear_dwords;
        gp[edi] = gp[esp] + 0x10u;
        return gp[edi];
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    std::uint32_t path_arg_addr() const { return this->gp[ebp] + 8u; }
    std::uint32_t local_ok_addr() const { return this->gp[esp] + 0xfu; }
    std::uint32_t filo_base_addr() const { return this->gp[esp] + 0x10u; }

    void setup_filo_regs() {
        set_low_byte(this->gp[ebx], 1u);
        this->gp[esi] = this->gp[esp] + 0x18u;
    }

    void call_init_path() {
        this->call(0x21ce88u, 0x21ce8du, logic::init_path_target,
                   [&](State &st) { dispatch_child(st, logic::init_path_target, 0x21ce88u, false); });
    }

    std::uint32_t call_file_exists() {
        this->gp[eax] = this->gp[esp] + 0x10u;
        this->push(0x21ce91u, this->gp[eax]);
        this->call(0x21ce92u, 0x21ce97u, logic::file_exists_target,
                   [&](State &st) { dispatch_child(st, logic::file_exists_target, 0x21ce92u, false); });
        return this->gp[eax];
    }

    bool test_al_nonzero(std::uint32_t v) {
        const std::uint32_t lo = v & 0xffu;
        this->flags.logic(lo & lo, 1);
        return !this->flags.zf;
    }

    std::uint32_t call_file_create() {
        this->gp[ebx] = this->gp[esp] + 0x10u;
        this->call(0x21ce9fu, 0x21cea4u, logic::file_create_target, create_child);
        return this->gp[eax];
    }

    void finish_failed() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x21cea8u);
        gp[esi] = this->pop(0x21cea9u);
        gp[ebx] = this->pop(0x21ceaau);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x21ceadu);
        this->ret(0x21ceaeu, logic::stack_cleanup_bytes);
        this->publish(0x21ceaeu);
    }

    void finish_created() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x21ceb5u);
        gp[esi] = this->pop(0x21ceb6u);
        gp[ebx] = this->pop(0x21ceb7u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x21cebau);
        this->ret(0x21cebbu, logic::stack_cleanup_bytes);
        this->publish(0x21cebbu);
    }

    void finish_exists() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x21cebeu);
        gp[esi] = this->pop(0x21cebfu);
        set_low_byte(gp[eax], gp[ebx] & 0xffu);
        gp[ebx] = this->pop(0x21cec2u);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x21cec5u);
        this->ret(0x21cec6u, logic::stack_cleanup_bytes);
        this->publish(0x21cec6u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::path_arg_read) this->gp[edi] = v;
        else if (a == Access::local_ok_read) set_low_byte(this->gp[eax], v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cache_dir_ensure::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch, class CreateChild>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, CreateChild create_child) {
    return run_owner(s, 0x21ce50u, 0x21cec6u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch, CreateChild>(v, c, t, dispatch_child, create_child);
        });
}
} // namespace halo2::native_cache_dir_ensure_detail
