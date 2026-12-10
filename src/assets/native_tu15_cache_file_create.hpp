#pragma once
// Boundary adapter for cache file or directory creator, 1392B0
// (native_tu15_cache_file_create_systems.hpp).
// ABI: EBX = file_ref_ptr -> AL = success (RET 0); dispatches 0x139FA0,
//      0x2DC640, 0x2DBE2A, 0x33BB15, 0x2DBC2E, 0x2DBC56.
// HALO2_REFERENCE_CACHE_FILE_CREATE=1 restores the translated body.
// HALO2_VERIFY_CACHE_FILE_CREATE=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_cache_file_create_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_cache_file_create_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cache_file_create;
using Access = logic::cache_file_create::Access;
using Outcome = logic::cache_file_create::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CACHE_FILE_CREATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CACHE_FILE_CREATE"); return v; }
enum Branch : unsigned {
    file_created_forward,
    file_created_backward,
    file_failed,
    dir_created,
    dir_failed,
    branch_count,
};
static_assert(unsigned(Outcome::dir_failed) == Branch::dir_failed);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cache file create"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1392beu, 0x1392ceu, 0x1392d0u, 0x1392d2u, 0x1392dfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::ref_flags_read) + 1u);

template<class State, class Dispatch> struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Dispatch &d)
        : Port<State>(s, c, t, {}), dispatch_child(d) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void enter_frame() {
        auto &gp = this->gp;
        this->push(0x1392b0u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.logic(gp[esp] & 0xfffffff8u, 4);
        gp[esp] = this->flags.minus(gp[esp], logic::stack_frame_bytes, 4);
        this->push(0x1392bcu, gp[esi]);
        this->push(0x1392bdu, gp[edi]);
    }

    std::uint32_t path_buf_addr() const { return this->gp[esp] + 8u; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_path_zero() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[ecx] = logic::clear_dwords;
        gp[edi] = gp[esp] + 9u;
        return gp[edi];
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void step_edi(std::uint32_t next_edi) { this->gp[edi] = next_edi; }

    void call_build_path(std::uint32_t ref_path) {
        this->gp[edi] = ref_path;
        this->gp[esi] = this->gp[esp] + 8u;
        this->call(0x1392dau, 0x1392dfu, logic::build_path_target,
                   [&](State &st) { dispatch_child(st, logic::build_path_target, 0x1392dau, false); });
    }

    bool test_create_file_and_push_null(std::uint32_t fl) {
        this->flags.logic((fl & 0xffu) & logic::flag_create_file_bit, 1);
        this->push(0x1392e3u, 0u);
        return !this->flags.zf;
    }

    std::uint32_t call_create_file() {
        auto &gp = this->gp;
        this->push(0x1392e7u, logic::file_attribute_normal);
        this->push(0x1392ecu, logic::create_always_disposition);
        this->push(0x1392eeu, 0u);
        this->push(0x1392f0u, 0u);
        this->push(0x1392f2u, logic::generic_write_access);
        gp[eax] = gp[esi];
        this->push(0x1392f9u, gp[eax]);
        this->call(0x1392fau, 0x1392ffu, logic::create_file_target,
                   [&](State &st) { dispatch_child(st, logic::create_file_target, 0x1392fau, false); });
        return gp[eax];
    }

    bool is_invalid_handle(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_handle_value, 4);
        return this->flags.zf;
    }

    void call_close_handle(std::uint32_t handle) {
        this->push(0x139304u, handle);
        this->call(0x139305u, 0x13930au, logic::close_handle_target,
                   [&](State &st) { dispatch_child(st, logic::close_handle_target, 0x139305u, false); });
    }

    std::uint32_t call_create_dir() {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + 0xcu;
        this->push(0x139316u, gp[ecx]);
        this->call(0x139317u, 0x13931cu, logic::create_dir_target,
                   [&](State &st) { dispatch_child(st, logic::create_dir_target, 0x139317u, false); });
        return gp[eax];
    }

    bool test_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }

    void call_error_handlers() {
        this->call(0x139320u, 0x139325u, logic::get_last_error_target,
                   [&](State &st) { dispatch_child(st, logic::get_last_error_target, 0x139320u, false); });
        this->push(0x139325u, 0u);
        this->call(0x139327u, 0x13932cu, logic::report_error_target,
                   [&](State &st) { dispatch_child(st, logic::report_error_target, 0x139327u, false); });
    }

    void finish_success() {
        auto &gp = this->gp;
        set_low_byte(gp[eax], 1u);
        gp[edi] = this->pop(0x13930cu);
        gp[esi] = this->pop(0x13930du);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x139310u);
        this->ret(0x139311u, 0u);
        this->publish(0x139311u);
    }

    void finish_failure() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x13932cu);
        set_low_byte(gp[eax], this->flags.logic((gp[eax] & 0xffu) ^ (gp[eax] & 0xffu), 1));
        gp[esi] = this->pop(0x13932fu);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x139332u);
        this->ret(0x139333u, 0u);
        this->publish(0x139333u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cache_file_create::run(memory, *this, this->gp[ebx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Dispatch>
bool bridge(State &s, Reference reference, Dispatch dispatch_child) {
    return run_owner(s, 0x1392b0u, 0x139333u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Dispatch>(v, c, t, dispatch_child);
        });
}
} // namespace halo2::native_cache_file_create_detail
