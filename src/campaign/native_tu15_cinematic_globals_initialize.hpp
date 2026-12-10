#pragma once
// Boundary adapter for cinematic globals allocator & initializer, 13E9E0
// (native_tu15_cinematic_globals_initialize_systems.hpp).
// ABI: void -> void (RET 0).
// HALO2_REFERENCE_CINEMATIC_GLOBALS_INITIALIZE=1 restores the translated body.
// HALO2_VERIFY_CINEMATIC_GLOBALS_INITIALIZE=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_cinematic_globals_initialize_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_cinematic_globals_initialize_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cinematic_globals_initialize;
using Access = logic::cinematic_globals_initialize::Access;
using Outcome = logic::cinematic_globals_initialize::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CINEMATIC_GLOBALS_INITIALIZE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CINEMATIC_GLOBALS_INITIALIZE"); return v; }
enum Branch : unsigned { initialized, branch_count };
static_assert(unsigned(Outcome::initialized) == Branch::initialized);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cinematic globals initialize"}; return v; }

template<class State, class CrcUpdate> struct Adapter : Port<State> {
    CrcUpdate crc_update;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CrcUpdate u)
        : Port<State>(s, c, t, {}), crc_update(u) {}

    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t new_cursor() const { return this->gp[eax]; }

    std::uint32_t instruction(Access a, std::uint32_t) const {
        switch (a) {
        case Access::cursor_read: return 0x13e9e1u;
        case Access::base_read: return 0x13e9e6u;
        case Access::cursor_write: return 0x13e9f4u;
        case Access::size_spill_write: return 0x13ea07u;
        case Access::zero_00_write: return 0x13ea16u;
        case Access::zero_04_write: return 0x13ea18u;
        case Access::zero_08_write: return 0x13ea1bu;
        case Access::zero_0c_write: return 0x13ea1eu;
        case Access::zero_10_write: return 0x13ea21u;
        case Access::zero_14_write: return 0x13ea24u;
        case Access::zero_18_write: return 0x13ea27u;
        case Access::zero_1c_write: return 0x13ea2au;
        case Access::global_ptr_write: return 0x13ea2eu;
        case Access::zero_20_write: return 0x13ea34u;
        }
        return 0x13e9e0u;
    }

    void push_ecx() { this->push(0x13e9e0u, this->gp[ecx]); }

    std::uint32_t advance_cursor(std::uint32_t cursor, std::uint32_t base, std::uint32_t bytes) {
        this->push(0x13e9ecu, this->gp[esi]);
        this->gp[esi] = cursor + base;
        this->gp[eax] = this->flags.plus(cursor, bytes, 4);
        this->push(0x13e9f3u, this->gp[edi]);
        return this->gp[esi];
    }

    void push_crc_arg(std::uint32_t crc_global, std::uint32_t byte_count) {
        this->push(0x13e9f9u, crc_global);
        this->gp[edi] = byte_count;
        this->gp[eax] = this->gp[esp] + 0x0cu;
    }

    void call_crc_update() {
        this->call(0x13ea0fu, 0x13ea14u, logic::crc_update_target, crc_update);
    }

    std::uint32_t zero_edx() {
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        return this->gp[edx];
    }

    void pop_edi() { this->gp[edi] = this->pop(0x13ea2du); }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::cursor_read) this->gp[eax] = value;
        else if (a == Access::base_read) this->gp[ecx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void finish() {
        this->gp[esi] = this->pop(0x13ea37u);
        this->gp[ecx] = this->pop(0x13ea38u);
        this->ret(0x13ea39u, 0u);
        this->publish(0x13ea39u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cinematic_globals_initialize::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CrcUpdate>
bool bridge(State &s, Reference reference, CrcUpdate crc_update) {
    return run_owner(s, 0x13e9e0u, 0x13ea39u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, CrcUpdate>(v, c, t, crc_update);
        });
}
} // namespace halo2::native_cinematic_globals_initialize_detail
