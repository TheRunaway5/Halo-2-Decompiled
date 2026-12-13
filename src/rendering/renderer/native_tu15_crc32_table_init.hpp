#pragma once
// Boundary adapter for CRC32 lookup table generator, 166AE0
// (native_tu15_crc32_table_init_systems.hpp).
// ABI: EDX = table_ptr (RET 0).
// HALO2_REFERENCE_CRC32_TABLE_INIT=1 restores the translated body.
// HALO2_VERIFY_CRC32_TABLE_INIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_arena_crc32_table.hpp"
#include "rendering/renderer/native_tu15_crc32_table_init_systems.hpp"

namespace halo2::native_crc32_table_init_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crc32_table_init;
using Access = logic::crc32_table_init::Access;
using Outcome = logic::crc32_table_init::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CRC32_TABLE_INIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CRC32_TABLE_INIT"); return v; }
enum Branch : unsigned { table_initialized, branch_count };
static_assert(unsigned(Outcome::table_initialized) == Branch::table_initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRC32 table init"}; return v; }

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access, std::uint32_t) const { return 0x166b09u; }

    void enter_frame() {
        auto &gp = this->gp;
        this->push(0x166ae0u, gp[esi]);
        this->push(0x166ae1u, gp[edi]);
        gp[ecx] = this->flags.logic(gp[ecx] ^ gp[ecx], 4);
        gp[edi] = logic::table_entries;
    }

    std::uint32_t begin_entry(std::uint32_t idx) {
        this->gp[eax] = idx;
        this->gp[esi] = logic::bits_per_byte;
        return idx;
    }

    std::uint32_t step_crc_bit(std::uint32_t val, std::uint32_t poly) {
        auto &gp = this->gp;
        this->flags.logic((val & 0xffu) & 1u, 1);
        if (!this->flags.zf) {
            gp[eax] = this->flags.right(val, 1u, 4, false);
            gp[eax] = this->flags.logic(gp[eax] ^ poly, 4);
        } else {
            gp[eax] = this->flags.right(val, 1u, 4, false);
        }
#if defined(__GNUC__) && !defined(__clang__)
        // Prevent GCC 16 tree-crc pass from corrupting the loop CFG when inlined into execute().
        asm("" : "+r"(gp[eax]));
#endif
        gp[esi] = this->flags.increment(gp[esi], 4, true);
        return gp[eax];
    }

    bool advance_outer(std::uint32_t &idx, std::uint32_t &dst, std::uint32_t &remaining) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.increment(idx, 4, false);
        idx = gp[ecx];
        gp[edx] = this->flags.plus(dst, 4u, 4);
        dst = gp[edx];
        gp[edi] = this->flags.increment(remaining, 4, true);
        remaining = gp[edi];
        return !this->flags.zf;
    }

    void finish() {
        this->gp[edi] = this->pop(0x166b12u);
        this->gp[esi] = this->pop(0x166b13u);
        this->ret(0x166b14u, 0u);
        this->publish(0x166b14u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::crc32_table_init::run(memory, *this, this->gp[edx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x166ae0u, 0x166b14u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

template<bool Literal, class State>
void run(State& state) {
    if constexpr (Literal) {
        std::uint32_t* cursor;
        const auto stack = state.gp[esp];
        const auto table = state.gp[edx];
        const bool aliases_stack = table - (stack - 8u) < 12u || (stack - 8u) - table < 1024u;
        if (!state.observe && !aliases_stack &&
            native_object_tick_detail::admitted(state, 0x166ae0u, 0x166b14u, cursor, false) &&
            state.memory.try_write_extent(stack - 8u, 8u) && state.memory.try_read_view(stack - 8u, 12u) &&
            state.memory.try_write_extent(table, 1024u)) {
            Adapter<State> adapter{state, cursor, nullptr};
            adapter.load();
            adapter.run();
            return;
        }
    }
    native_arena_crc32_table::run<Literal, State, 0x13e0u>(state);
}
} // namespace halo2::native_crc32_table_init_detail
