#pragma once
#include "physics/runtime/native_tu15_frame_steering_power_scope.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "campaign/native_tu15_crt_x87_pow_core.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include <limits>

namespace halo2::native_frame_steering_power {
namespace crt = native_crt_x87_pow_core_detail;
namespace logic = native_crt_x87_pow_core;
using namespace native_object_tick_detail::boundary;

// F0554 and F055E extend two binary32 values. Inspect the x87 encoding
// without raising an exception or changing sticky flags on a refusal.
inline bool exact_input(const long double &lane, bool nonnegative) {
    if constexpr (std::endian::native != std::endian::little ||
                  std::numeric_limits<long double>::digits != 64 || sizeof(long double) < 10) return false;
    const auto bytes = std::as_bytes(std::span(&lane, 1));
    const auto significand = native_frame_inputs::load<std::uint64_t>(bytes);
    const auto field = native_frame_inputs::load<std::uint16_t>(bytes, 8);
    if (nonnegative && (field & 0x8000u)) return false;
    const int exponent = (field & 0x7fff) - 16383;
    if (!significand) return exponent == -16383;
    if (!(significand >> 63) || exponent < -149 || exponent > 127) return false;
    const unsigned zeros = 40 + (exponent < -126 ? -126 - exponent : 0);
    return (significand & ((std::uint64_t{1} << zeros) - 1)) == 0;
}

struct Arguments {
    std::uint64_t base, power;
    Word high_base() const { return Word(base >> 32); }
    Word high_power() const { return Word(power >> 32); }
};

template<class Store>
void emit(Word top, const Arguments &a, Store store) {
    store(top - 4, Word{0xf1487u});
    store(top - 24, a.base);
    store(top - 16, a.power);
    store(top - 28, Word{0x37cdffu});
    store(top - 32, a.high_power());
    store(top - 32, logic::kDefaultControlWord);
    store(top - 36, Word{0x37ce3bu});
}

// Between F1482 and 3320DA the finite, default-control route has no
// callbacks. Keep its seven writes in original order including the short
// write into the saved high word. No caller reads them back as arguments.
inline bool prepare(const Owner &owner, Word top, const Arguments &a) {
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    if (top < 36 || top - 36 < owner.low || top > owner.high || !owner.receipts || !owner.unwatched)
        return false;
    const std::array ranges{Range{top - 36, 28}, Range{top - 4, 4}};
    for (const auto &r : ranges)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return false;
    Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return false;
    const auto store = [&](Word at, auto value) {
        if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    emit(top, a, store);
    return true;
}

// Reuse the selected pow algorithm and its normal children. Only replace
// reads of inputs known before the first possible callback. For example,
// the classification after 37CFD1 must read the potentially changed stack.
template<class Selected, class Route>
struct Prepared final : crt::Adapter<Selected, Route> {
    const Arguments &a;
    Prepared(Selected &s, Word *cursor, Route &route, const Arguments &args)
        : crt::Adapter<Selected, Route>(s, cursor, nullptr, route), a(args) {}
    void save_control_word_and_maybe_init() {
        this->gp[ecx] = this->gp[eax];
        this->gp[esp] -= 4;
        this->flags.minus(logic::kDefaultControlWord, logic::kDefaultControlWord, 2);
    }
    bool load_base_and_check_nonfinite() {
        auto &value = this->gp[eax];
        value = this->flags.logic(a.high_base() & logic::kDoubleExponentMask, 4);
        this->flags.minus(value, logic::kDoubleExponentMask, 4);
        this->s.fp.push(physics_vehicle_runtime_detail::extended_double(a.base));
        this->at(0x3320dau);
        return false;
    }
    bool base_is_exact_zero() {
        auto &value = this->gp[eax];
        value = this->flags.logic(a.high_base() & logic::kDoubleMantissaMask, 4);
        value = this->flags.logic(value | Word(a.base), 4);
        return this->flags.zf;
    }
    bool exp_is_exact_zero() {
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        auto &value = this->gp[eax];
        value = this->flags.logic(a.high_power() & logic::kDoubleAbsMask, 4);
        value = this->flags.logic(value | Word(a.power), 4);
        return this->flags.zf;
    }
    bool check_base_sign_negative() {
        set_low_byte(this->gp[ecx], this->flags.logic((a.high_base() >> 24) & 0x80u, 1));
        return !this->flags.zf;
    }
};

template<class Selected, class Route>
bool run(State &parent, const Owner &owner, const Services &live, Route route) {
    if (parent.fp.count != 2 || !exact_input(parent.fp.lanes[0], false) ||
        !exact_input(parent.fp.lanes[1], true) || (_mm_getcsr() & 0x1f80u) != 0x1f80u ||
        crt::read_control_word() != logic::kDefaultControlWord)
        return refuse(&Counts::values);
    Selected child{parent.memory, parent.observe, live, parent.image};
    Word *pc{};
    if (!native_object_tick_detail::admitted(child, 0x37ce0cu, 0x37cfccu, pc, false) ||
        pc != &owner.cursor || crt::reference_mode() || crt::verify_mode())
        return refuse(&Counts::policy);
    const auto top = parent.gp[esp];
    const Arguments a{physics_vehicle_runtime_detail::double_word(parent.fp.lanes[1]),
                      physics_vehicle_runtime_detail::double_word(parent.fp.lanes[0])};
    if (!prepare(owner, top, a)) return refuse(&Counts::layout);
    native_frame_tick::copy_live_state(child, parent);
    std::swap(child.fp.lanes[0], child.fp.lanes[1]);
    child.fp.pop();
    child.fp.status = child.fp.word();
    child.gp[esp] = child.flags.minus(top - 4, 0x14u, 4) - 4;
    child.gp[eax] = a.high_power();
    Prepared<Selected, Route> port{child, pc, route, a};
    port.load();
    try {
        const auto outcome = logic::crt_x87_pow_core::run(port);
        crt::coverage().fetch_or(std::uint64_t{1} << unsigned(outcome), std::memory_order_relaxed);
    } catch (...) {
        native_frame_tick::copy_live_state(parent, child);
        if (auto *c = metrics()) ++c->faults;
        throw;
    }
    native_frame_tick::copy_live_state(parent, child);
    if (auto *c = metrics()) ++c->calls;
    return true;
}
} // namespace halo2::native_frame_steering_power
