#pragma once
// Boundary adapter for CRC32 buffer checksum updater, 166A80
// (native_tu15_crc32_update_systems.hpp).
// ABI: EAX = buf, EDI = len, stack [ESP+4] = crc_ptr (RET 4); calls 0x166AE0.
// HALO2_REFERENCE_CRC32_UPDATE=1 restores the translated body.
// HALO2_VERIFY_CRC32_UPDATE=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/renderer/native_tu15_crc32_update_systems.hpp"

namespace halo2::native_crc32_update_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crc32_update;
using Access = logic::crc32_update::Access;
using Outcome = logic::crc32_update::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CRC32_UPDATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CRC32_UPDATE"); return v; }
enum Branch : unsigned {
    init_table_and_hash,
    init_table_empty,
    cached_table_and_hash,
    cached_table_empty,
    branch_count,
};
static_assert(unsigned(Outcome::cached_table_empty) == Branch::cached_table_empty);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRC32 update"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x166a81u, 0x166a88u, 0x166a9bu, 0x166aa4u, 0x166ab2u, 0x166abcu, 0x166acdu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::crc_out_write) + 1u);

template<class State, class InitChild> struct Adapter : Port<State> {
    InitChild &init_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, InitChild &ic)
        : Port<State>(s, c, t, {}), init_child(ic) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    void push_ebp() { this->push(0x166a80u, this->gp[ebp]); }
    std::uint32_t crc_ptr_arg_addr() const { return this->gp[esp] + 8u; }

    void save_esi(std::uint32_t buf_addr) {
        this->push(0x166a85u, this->gp[esi]);
        this->gp[esi] = buf_addr;
    }

    bool needs_table_init(std::uint32_t flag_byte) {
        const std::uint32_t lo = flag_byte & 0xffu;
        this->flags.logic(lo & lo, 1);
        return this->flags.zf;
    }

    void call_init_table() {
        this->gp[edx] = logic::crc_table_global;
        this->call(0x166a96u, 0x166a9bu, logic::crc_table_init_target, init_child);
    }

    bool test_len_positive(std::uint32_t len) {
        this->flags.logic(len & len, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }

    std::uint32_t begin_loop(std::uint32_t len) {
        this->gp[edx] = len;
        return len;
    }

    void zero_ecx() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
    }

    std::uint32_t compute_table_index(std::uint32_t byte_val, std::uint32_t crc) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], byte_val);
        gp[ecx] = this->flags.logic(gp[ecx] ^ crc, 4);
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffu, 4);
        return gp[ecx];
    }

    std::uint32_t step_crc(std::uint32_t crc, std::uint32_t tbl_val, std::uint32_t &cur, std::uint32_t &rem) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(crc, 8u, 4, false);
        gp[esi] = this->flags.increment(cur, 4, false);
        cur = gp[esi];
        gp[eax] = this->flags.logic(gp[eax] ^ tbl_val, 4);
        gp[edx] = this->flags.increment(rem, 4, true);
        rem = gp[edx];
        return gp[eax];
    }

    bool loop_more() const { return !this->flags.zf; }

    void pop_esi() { this->gp[esi] = this->pop(0x166accu); }

    void finish() {
        this->gp[ebp] = this->pop(0x166ad0u);
        this->ret(0x166ad1u, logic::stack_cleanup_bytes);
        this->publish(0x166ad1u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case crc_ptr_arg:
            gp[ebp] = v;
            break;
        case init_flag_read:
            set_low_byte(gp[eax], v);
            break;
        case crc_in_read:
            gp[eax] = v;
            break;
        case data_byte_read:
            set_low_byte(gp[ecx], v);
            break;
        case table_entry_read:
            gp[ecx] = v;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::crc32_update::run(memory, *this, this->gp[eax], this->gp[edi]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class InitChild>
bool bridge(State &s, Reference reference, InitChild init_child) {
    return run_owner(s, 0x166a80u, 0x166ad1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, InitChild>(v, c, t, init_child);
        });
}
} // namespace halo2::native_crc32_update_detail
