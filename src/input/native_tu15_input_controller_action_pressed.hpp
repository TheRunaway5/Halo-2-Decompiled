#pragma once
// Boundary adapter for input controller action pressed query, 14BB3C
// (native_tu15_input_controller_action_pressed_systems.hpp).
// ABI: [ESP+4] = controller_or_action_arg -> AL = pressed (0/1), RET 4.
// HALO2_REFERENCE_INPUT_CONTROLLER_ACTION_PRESSED=1 restores the translated body.
// HALO2_VERIFY_INPUT_CONTROLLER_ACTION_PRESSED=1 records the native run and replays
// the unmodified translated body against it.
#include "input/native_tu15_input_controller_action_pressed_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_input_controller_action_pressed_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_input_controller_action_pressed;
using Access = logic::input_controller_action_pressed::Access;
using Outcome = logic::input_controller_action_pressed::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_INPUT_CONTROLLER_ACTION_PRESSED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_INPUT_CONTROLLER_ACTION_PRESSED"); return v; }
enum Branch : unsigned {
    global_primary_hit,
    global_secondary_hit,
    global_tertiary_hit,
    slot_primary_hit,
    slot_secondary_hit,
    slot_tertiary_hit,
    none_active,
    branch_count,
};
static_assert(unsigned(Outcome::none_active) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Input controller action pressed"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x14bb3cu, 0x14bb5au, 0x14bb67u, 0x14bb93u, 0x14bb9cu,
    0x14bbbbu, 0x14bbc4u, 0x14bbe5u, 0x14bc15u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_global_button_read) + 1u);

template<class State, class SlotClamp, class BindingActive, class ButtonPressed, bool PublishInstructions = false>
struct Adapter : Port<State, PublishInstructions> {
    SlotClamp &slot_clamp;
    BindingActive &binding_active;
    ButtonPressed &button_pressed;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, SlotClamp &sc, BindingActive &ba, ButtonPressed &bp)
        : Port<State, PublishInstructions>(s, c, t, {}), slot_clamp(sc), binding_active(ba), button_pressed(bp) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void prologue_and_call_slot_clamp(std::uint32_t arg, std::uint32_t inv, std::uint32_t fb) {
        this->gp[eax] = arg;
        this->push(0x14bb40u, this->gp[ebx]);
        this->push(0x14bb41u, this->gp[ebp]);
        this->push(0x14bb42u, this->gp[esi]);
        this->push(0x14bb43u, this->gp[edi]);
        this->at(0x14bb44u);
        const std::uint8_t bl = std::uint8_t(this->gp[ebx] & 0xffu);
        const std::uint32_t z = this->flags.logic(bl ^ bl, 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (z & 0xffu);
        this->call(0x14bb46u, 0x14bb4bu, 0x193ed6u, slot_clamp);
        this->at(0x14bb4bu);
        this->gp[edi] = this->gp[eax];
        this->at(0x14bb4du);
        this->flags.minus(this->gp[edi], inv, 4);
        this->at(0x14bb50u);
        if (this->flags.zf) {
            this->push(0x14bb52u, fb);
            this->gp[edi] = this->pop(0x14bb54u);
        }
    }
    bool is_edi_fallback(std::uint32_t fb, std::uint32_t site) {
        this->at(site);
        this->flags.minus(this->gp[edi], fb, 4);
        this->at(site + 3);
        return this->flags.zf;
    }
    bool is_nonzero(std::uint32_t v, std::uint32_t branch) {
        this->flags.minus(v, 0u, 4);
        this->at(branch);
        return !this->flags.zf;
    }
    bool call_primary_binding_active(std::uint32_t stride, std::uint32_t base) {
        this->at(0x14bb74u);
        this->gp[esi] = this->gp[edi];
        this->at(0x14bb76u);
        this->gp[esi] = this->flags.product(this->gp[esi], stride);
        this->at(0x14bb79u);
        this->gp[ebp] = base + this->gp[esi];
        this->at(0x14bb7fu);
        this->gp[eax] = this->gp[ebp];
        this->call(0x14bb81u, 0x14bb86u, 0x149e96u, binding_active);
        this->at(0x14bb86u);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->at(0x14bb88u);
        return !this->flags.zf;
    }
    void select_primary_device() {
        this->at(0x14bb8au);
        this->gp[ecx] = this->gp[ebp];
        this->at(0x14bb8cu);
    }
    bool call_secondary_binding_active(std::uint32_t base) {
        this->at(0x14bba5u);
        this->gp[esi] = base + this->gp[esi];
        this->at(0x14bbabu);
        this->gp[eax] = this->gp[esi];
        this->call(0x14bbadu, 0x14bbb2u, 0x149e96u, binding_active);
        this->at(0x14bbb2u);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->at(0x14bbb4u);
        return !this->flags.zf;
    }
    bool call_tertiary_binding_active(std::uint32_t shift, std::uint32_t base) {
        this->at(0x14bbcdu);
        this->gp[eax] = this->gp[edi];
        this->at(0x14bbcfu);
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        this->at(0x14bbd2u);
        this->gp[esi] = base + this->gp[eax];
        this->at(0x14bbd8u);
        this->gp[eax] = this->gp[esi];
        this->call(0x14bbdau, 0x14bbdfu, 0x149e96u, binding_active);
        this->at(0x14bbdfu);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->at(0x14bbe1u);
        return !this->flags.zf;
    }
    void select_esi_device() {
        this->at(0x14bbe3u);
        this->gp[ecx] = this->gp[esi];
    }
    void push_read_button(std::uint32_t site, std::uint32_t button) {
        if constexpr (PublishInstructions)
            this->s.push(site, button);
        else
            this->push(site, button);
    }
    void call_slot_button_test(std::uint32_t btn) {
        push_read_button(0x14bbe5u, btn);
        this->call(0x14bbe9u, 0x14bbeeu, 0x23bc5bu, button_pressed);
        this->at(0x14bbeeu);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[eax] & 0xffu);
    }
    void select_global_device(std::uint32_t dev, std::uint32_t site) {
        this->at(site);
        this->gp[ecx] = dev;
        if (site != 0x14bc10u)
            this->at(site + 5);
    }
    void call_global_button_test(std::uint32_t btn) {
        push_read_button(0x14bc15u, btn);
        this->call(0x14bc19u, 0x14bc1eu, 0x23bc5bu, button_pressed);
        this->at(0x14bc1eu);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[eax] & 0xffu);
    }
    bool should_retry_fallback(std::uint32_t fb) {
        this->at(0x14bbf0u);
        this->flags.minus(this->gp[edi], fb, 4);
        this->at(0x14bbf3u);
        if (this->flags.zf) return false;
        this->at(0x14bbf5u);
        const std::uint8_t bl = std::uint8_t(this->gp[ebx] & 0xffu);
        this->flags.logic(bl & bl, 1);
        this->push(0x14bbf7u, fb);
        this->gp[edi] = this->pop(0x14bbf9u);
        this->at(0x14bbfau);
        if (this->flags.zf) return true;
        this->at(0x14bc00u);
        return false;
    }
    void finish(std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x14bc20u);
        this->gp[esi] = this->pop(0x14bc21u);
        this->gp[ebp] = this->pop(0x14bc22u);
        this->at(0x14bc23u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x14bc25u);
        this->ret(0x14bc26u, pop_bytes);
        this->publish(0x14bc26u);
    }

    void loaded(Access, std::uint32_t, std::uint32_t) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::input_controller_action_pressed::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class SlotClamp, class BindingActive, class ButtonPressed>
void run_native(State &s, SlotClamp slot_clamp, BindingActive binding_active, ButtonPressed button_pressed) {
    Adapter<State, SlotClamp, BindingActive, ButtonPressed, true> owner(s, nullptr, nullptr, slot_clamp, binding_active, button_pressed);
    owner.run();
}

template<class State, class Reference, class SlotClamp, class BindingActive, class ButtonPressed>
bool bridge(State &s, Reference reference, SlotClamp slot_clamp, BindingActive binding_active, ButtonPressed button_pressed) {
    return run_owner(s, 0x14bb3cu, 0x14bc26u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, SlotClamp, BindingActive, ButtonPressed>(v, c, t, slot_clamp, binding_active, button_pressed);
        });
}
} // namespace halo2::native_input_controller_action_pressed_detail
