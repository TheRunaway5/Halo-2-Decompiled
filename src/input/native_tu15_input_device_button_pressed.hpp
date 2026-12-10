#pragma once
// Boundary adapter for input device button state test, 23BC5B
// (native_tu15_input_device_button_pressed_systems.hpp).
// ABI: ECX = device_ptr, [ESP+4] = button_bit -> AL = 0 or 1, RET 4.
// HALO2_REFERENCE_INPUT_DEVICE_BUTTON_PRESSED=1 restores the translated body.
// HALO2_VERIFY_INPUT_DEVICE_BUTTON_PRESSED=1 records the native run and replays
// the unmodified translated body against it.
#include "input/native_tu15_input_device_button_pressed_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_input_device_button_pressed_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_input_device_button_pressed;
using Access = logic::input_device_button_pressed::Access;
using Outcome = logic::input_device_button_pressed::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_INPUT_DEVICE_BUTTON_PRESSED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_INPUT_DEVICE_BUTTON_PRESSED"); return v; }
enum Branch : unsigned {
    null_state,
    button_clear,
    button_pressed,
    branch_count,
};
static_assert(unsigned(Outcome::button_pressed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Input device button pressed"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x23bc5bu, // state_ptr_read
    0x23bc64u, // button_mask_read
    0x23bc68u, // arg_bit_read
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_bit_read) + 1u);

template<class State, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State, PublishInstructions>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    bool clear_al_and_is_null(std::uint32_t state) {
        this->gp[ecx] = state;
        this->at(0x23bc5eu);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint32_t z = this->flags.logic(al ^ al, 1);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (z & 0xffu);
        this->at(0x23bc60u);
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        this->at(0x23bc62u);
        return this->flags.zf;
    }
    bool test_button_bit(std::uint32_t bit) {
        this->gp[ecx] = bit;
        this->at(0x23bc6cu);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->at(0x23bc6eu);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->at(0x23bc6fu);
        this->gp[edx] = this->flags.shift(this->gp[edx], std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->at(0x23bc71u);
        this->flags.logic(this->gp[edx] & this->gp[eax], 4);
        this->at(0x23bc73u);
        const std::uint8_t res = !this->flags.zf ? 1u : 0u;
        this->gp[eax] = (this->gp[eax] & ~0xffu) | res;
        return res != 0u;
    }
    void finish(std::uint32_t pop_bytes) {
        this->ret(0x23bc76u, pop_bytes);
        this->publish(0x23bc76u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        if (a == Access::button_mask_read)
            this->gp[eax] = std::uint32_t(std::bit_cast<std::int16_t>(std::uint16_t(value)));
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::input_device_button_pressed::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State>
void run_native(State &s) {
    Adapter<State, true> owner(s, nullptr, nullptr);
    owner.run();
}

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x23bc5bu, 0x23bc76u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_input_device_button_pressed_detail
