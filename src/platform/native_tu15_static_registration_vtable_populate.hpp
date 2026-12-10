#pragma once
// Boundary adapter for static registration vtable populator, 85E70
// (native_tu15_static_registration_vtable_populate_systems.hpp).
// ABI: void (EAX = table_base, ECX = out_secondary_count_ptr, [ESP+4] = out_primary_count_ptr) -> RET 4.
// HALO2_REFERENCE_STATIC_REGISTRATION_VTABLE_POPULATE=1 restores the translated body.
// HALO2_VERIFY_STATIC_REGISTRATION_VTABLE_POPULATE=1 records the native run and replays
// the unmodified translated body against it.
#include "platform/native_tu15_static_registration_vtable_populate_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstddef>
#include <cstdint>

namespace halo2::native_static_registration_vtable_populate_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_static_registration_vtable_populate;
using Access = logic::static_registration_vtable_populate::Access;
using Outcome = logic::static_registration_vtable_populate::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_STATIC_REGISTRATION_VTABLE_POPULATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_STATIC_REGISTRATION_VTABLE_POPULATE"); return v; }
enum Branch : unsigned { populated, branch_count };
static_assert(unsigned(Outcome::populated) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Static registration vtable populate"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x85febu, // arg_primary_count_ptr_read
    0x85fefu, // primary_count_write
    0x85ff5u, // secondary_count_write
};

inline constexpr std::uint32_t slot_site(std::size_t index) {
    return index < 17u
        ? 0x85e70u + static_cast<std::uint32_t>(index) * 7u
        : 0x85ee7u + static_cast<std::uint32_t>(index - 17u) * 10u;
}
static_assert(slot_site(0) == 0x85e70u);
static_assert(slot_site(16) == 0x85ee0u);
static_assert(slot_site(17) == 0x85ee7u);
static_assert(slot_site(42) == 0x85fe1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t table_base() const { return this->gp[eax]; }
    std::uint32_t secondary_count_ptr() const { return this->gp[ecx]; }
    std::uint32_t arg_primary_count_ptr_address() const { return this->gp[esp] + 4u; }

    void store_registration_slot(std::size_t index, std::uint32_t address, std::uint32_t value) {
        this->store(slot_site(index), address, 4, value);
    }

    void finish() {
        this->ret(0x85ffbu, 4u);
        this->publish(0x85ffbu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::arg_primary_count_ptr_read) this->gp[eax] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::static_registration_vtable_populate::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x85e70u, 0x85ffbu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_static_registration_vtable_populate_detail
