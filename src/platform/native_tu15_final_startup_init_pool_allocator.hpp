#pragma once
// Boundary adapter for final startup init pool allocator (149680).
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "platform/native_tu15_final_startup_init_pool_allocator_systems.hpp"
#include <atomic>
#include <cstdint>

namespace halo2::native_final_startup_init_pool_allocator_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_final_startup_init_pool_allocator;
using Access = logic::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_FINAL_STARTUP_INIT_POOL_ALLOCATOR"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_FINAL_STARTUP_INIT_POOL_ALLOCATOR"); return v; }

enum Branch : unsigned { aligned, unaligned, desc_null, desc_written, branch_count };

inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Final startup init pool allocator"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x149680u, 0x14968eu, 0x1496a2u, 0x1496b3u, 0x1496bau, 0x1496bdu, 0x1496c0u,
    0x1496c3u, 0x1496d0u, 0x1496d3u, 0x1496d6u, 0x1496d9u, 0x1496dfu, 0x1496e6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::alloc_null_write) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, unsigned, std::uint32_t v) {
        if (a == Access::buffer_base_read) this->gp[Register::edx] = v;
        else if (a == Access::pool_memory_read) this->gp[Register::eax] = v;
    }

    bool test_low_nibble_and_init_size(std::uint32_t buf) {
        this->flags.logic((buf & 0xffu) & 0xfu, 1);
        this->gp[Register::ecx] = logic::raw_capacity;
        return !this->flags.zf;
    }
    void align_buffer_16(std::uint32_t &buf, std::uint32_t &cap) {
        auto &gp = this->gp;
        gp[Register::eax] = this->flags.minus(0u, buf, 4);
        gp[Register::eax] = this->flags.logic(gp[Register::eax] & 0xfu, 4);
        gp[Register::edx] = this->flags.plus(buf, gp[Register::eax], 4);
        gp[Register::ecx] = this->flags.minus(cap, gp[Register::eax], 4);
        buf = gp[Register::edx];
        cap = gp[Register::ecx];
    }
    std::uint32_t push_esi_compute_descriptor(std::uint32_t pool) {
        auto &gp = this->gp;
        this->push(0x1496a7u, gp[Register::esi]);
        gp[Register::eax] = this->flags.plus(pool, logic::descriptor_offset, 4);
        gp[Register::esi] = this->flags.logic(gp[Register::esi] ^ gp[Register::esi], 4);
        this->flags.minus(gp[Register::eax], gp[Register::esi], 4);
        return gp[Register::eax];
    }
    std::uint32_t mask_capacity(std::uint32_t cap) {
        this->gp[Register::ecx] = this->flags.logic(cap & 0xffffffcu, 4);
        return this->gp[Register::ecx];
    }
    void return_written() {
        this->gp[Register::esi] = this->pop(0x1496e4u);
        this->ret(0x1496e5u, 0u);
        this->publish(0x1496e5u);
    }
    void return_null() {
        this->gp[Register::esi] = this->pop(0x1496ecu);
        this->ret(0x1496edu, 0u);
        this->publish(0x1496edu);
    }
    void mark_aligned() { this->reached(Branch::aligned); }
    void mark_unaligned() { this->reached(Branch::unaligned); }
    void mark_desc_null() { this->reached(Branch::desc_null); }
    void mark_desc_written() { this->reached(Branch::desc_written); }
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

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x149680u, 0x1496edu, reference_mode(), verify_mode(), coverage(), summary(), reference,
                     [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}

} // namespace halo2::native_final_startup_init_pool_allocator_detail
