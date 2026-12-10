#pragma once
// Boundary adapter for cache files startup initialization, 21C0A0
// (native_tu15_cache_startup_init_systems.hpp).
// ABI: void(void) (RET 0); calls direct run_21ce50, run_33a4a6, run_11f440.
// HALO2_REFERENCE_CACHE_STARTUP_INIT=1 restores the translated body.
// HALO2_VERIFY_CACHE_STARTUP_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "assets/native_tu15_cache_startup_init_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_cache_startup_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cache_startup_init;
using Access = logic::cache_startup_init::Access;
using Outcome = logic::cache_startup_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CACHE_STARTUP_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CACHE_STARTUP_INIT"); return v; }
enum Branch : unsigned { language_cached_forward, language_cached_backward, language_queried, branch_count };
static_assert(unsigned(Outcome::language_queried) == Branch::language_queried);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cache startup init"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x21c0b9u, 0x21c0bdu, 0x21c0c3u, 0x21c0cbu, 0x21c0d0u, 0x21c0d5u, 0x21c0dau,
    0x21c0dfu, 0x21c0e7u, 0x21c0edu, 0x21c0f7u, 0x21c101u, 0x21c10bu, 0x21c11eu,
    0x21c123u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::active_language_write) + 1u);

template<class State, class EnsureChild, class GetLangChild, class MapLangChild>
struct Adapter : Port<State> {
    EnsureChild &ensure_child;
    GetLangChild &get_lang_child;
    MapLangChild &map_lang_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            EnsureChild &ec, GetLangChild &gc, MapLangChild &mc)
        : Port<State>(s, c, t, {}), ensure_child(ec), get_lang_child(gc), map_lang_child(mc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void call_ensure_dir() {
        this->push(0x21c0a0u, this->gp[edi]);
        this->push(0x21c0a1u, logic::cache_root_path_addr);
        this->call(0x21c0a6u, 0x21c0abu, logic::ensure_dir_target, ensure_child);
    }

    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }

    std::uint32_t begin_state_zero() {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] ^ gp[eax], 4);
        gp[edx] = this->flags.logic(gp[edx] ^ gp[edx], 4);
        gp[ecx] = logic::cache_state_dwords;
        gp[edi] = logic::cache_state_base;
        return gp[edi];
    }

    void step_stosd(std::uint32_t next_edi, std::uint32_t next_ecx) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = next_ecx;
    }

    void set_al_one() { set_low_byte(this->gp[eax], 1u); }

    void clear_cl() {
        set_low_byte(this->gp[ecx], this->flags.logic((this->gp[ecx] & 0xffu) ^ (this->gp[ecx] & 0xffu), 1));
    }

    bool cmp_invalid_language(std::uint32_t lang) {
        this->flags.minus(lang, logic::invalid_language, 4);
        return this->flags.zf;
    }

    void pop_edi() { this->gp[edi] = this->pop(0x21c111u); }

    std::uint32_t query_and_map_language() {
        this->call(0x21c114u, 0x21c119u, logic::xbox_get_language_target, get_lang_child);
        this->call(0x21c119u, 0x21c11eu, logic::xbox_language_map_target, map_lang_child);
        return this->gp[eax];
    }

    void finish() {
        this->ret(0x21c128u, 0u);
        this->publish(0x21c128u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::cached_language_read) this->gp[eax] = v;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cache_startup_init::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class EnsureChild, class GetLangChild, class MapLangChild>
bool bridge(State &s, Reference reference,
            EnsureChild ensure_child, GetLangChild get_lang_child, MapLangChild map_lang_child) {
    return run_owner(s, 0x21c0a0u, 0x21c128u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, EnsureChild, GetLangChild, MapLangChild>(
                v, c, t, ensure_child, get_lang_child, map_lang_child);
        });
}
} // namespace halo2::native_cache_startup_init_detail
