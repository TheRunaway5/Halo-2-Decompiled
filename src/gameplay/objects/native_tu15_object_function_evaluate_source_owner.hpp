#pragma once

#include <cstdlib>

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "native_tu15_object_function_scalar_frame.hpp"

namespace halo2::native_object_function_evaluate_detail {
using namespace physics_world_runtime_detail;

enum class Input { unchanged, mapped, periodic };
enum class Register : unsigned { ax, cx, dx, bx, sp, bp, si, di };

// Keep the guest frame live across each child. The type and scale callbacks may
// resolve authored functions recursively and publish directly into this frame.
template<bool Literal, class State, class Io, class Routes> class Evaluator {
    using enum Register;
    State& state;
    Io& io;
    Routes& children;

    std::uint32_t& g(Register index) { return state.gp[static_cast<unsigned>(index)]; }
    std::uint32_t byte(Register index) { return state.reg(static_cast<unsigned>(index), 1, 0); }
    void set_byte(Register index, std::uint32_t value) { state.set(static_cast<unsigned>(index), value, 1, 0); }
    void at(std::uint32_t pc) { io.at(state, pc); }
    std::uint32_t read(std::uint32_t address, unsigned width = 4) { return io.read(state, address, width); }
    std::uint32_t slot(unsigned offset, unsigned width = 4) { return read(g(sp) + offset, width); }
    void write(std::uint32_t pc, unsigned offset, std::uint32_t value, unsigned width = 4) {
        io.write(state, pc, g(sp) + offset, value, width);
    }
    void push(std::uint32_t pc, std::uint32_t value) { at(pc); io.push(state, pc, value); }
    void push(std::uint32_t pc, Register index) { at(pc); io.push(state, pc, g(index)); }
    void pop(std::uint32_t pc, Register index) { at(pc); g(index) = io.pop(state); }
    template<Register... Registers> bool pop_group(std::uint32_t last_pc) {
        if constexpr (Literal) return state.template try_pop_registers<static_cast<unsigned>(Registers)...>(last_pc);
        return false;
    }
    void finish(std::uint32_t adjust, std::uint32_t returned) {
        at(adjust); g(sp) = state.flags.plus(g(sp), 0x10u, 4);
        at(returned); (void)io.pop(state); g(sp) += 8u;
    }
    void call(std::uint32_t pc, std::uint32_t returned, auto& child) {
        push(pc, returned);
        child(state);
    }
    void test(std::uint32_t pc, Register index) { at(pc); state.flags.logic(byte(index), 1); }
    bool zero(std::uint32_t pc) { at(pc); return state.flags.zf; }
    bool below_or_equal(std::uint32_t pc) { at(pc); return state.flags.cf || state.flags.zf; }
    void active(std::uint32_t pc) { at(pc); set_byte(ax, 1u); }
    void inactive(std::uint32_t pc) { at(pc); set_byte(ax, state.flags.logic(0u, 1)); }
    void output(std::uint32_t pc) {
        at(pc); io.write(state, pc, g(cx), u(_mm_cvtss_f32(state.xmm[0])), 4);
    }
    __m128 scalar(std::uint32_t address) { return _mm_set_ss(f(read(address))); }
    void spill_scalar(std::uint32_t pc, unsigned offset) {
        at(pc); write(pc, offset, u(_mm_cvtss_f32(state.xmm[0])));
    }

public:
    Evaluator(State& state_, Io& io_, Routes& children_) : state(state_), io(io_), children(children_) {}

    bool use_cached_import() {
        at(0xbc8f0u); g(sp) = state.flags.minus(g(sp), 0x10u, 4);
        at(0xbc8f3u); state.xmm[0] = _mm_xor_ps(state.xmm[0], state.xmm[0]);
        push(0xbc8f6u, bx); push(0xbc8f7u, bp);
        at(0xbc8f8u); g(bp) = slot(0x1cu);
        push(0xbc8fcu, si);
        at(0xbc8fdu); g(si) = g(ax);
        at(0xbc8ffu); g(ax) = read(g(si));
        at(0xbc901u); g(ax) = state.flags.right(g(ax), 1u, 4, false);
        at(0xbc903u); set_byte(ax, ~byte(ax));
        at(0xbc905u); set_byte(ax, state.flags.logic(byte(ax) & 1u, 1));
        at(0xbc907u); write(0xbc907u, 0xeu, byte(ax), 1);
        at(0xbc90bu); g(ax) = read(g(si) + 0x18u);
        at(0xbc90eu); write(0xbc90eu, 0x20u, 0u, 1);
        spill_scalar(0xbc913u, 0x10u);
        at(0xbc919u); state.flags.minus(read(g(ax), 1), 3u, 1);
        at(0xbc91cu); g(cx) = read(g(si) + 4u);
        at(0xbc91fu); write(0xbc91fu, 0xfu, state.flags.zf, 1);
        at(0xbc924u); g(ax) = g(bp);
        at(0xbc926u); g(ax) = state.flags.logic(g(ax) & 0xffffu, 4);
        at(0xbc92bu); g(dx) = g(ax) * 3u;
        at(0xbc92eu); g(ax) = read(0x4ecbd0u);
        at(0xbc933u); g(ax) = read(g(ax) + 0x44u);
        at(0xbc936u); g(dx) = read(g(ax) + g(dx) * 4u + 8u);
        at(0xbc93au); g(ax) = state.flags.logic(0u, 4);
        at(0xbc93cu); state.set(0, read(g(dx) + 0xc0u, 2), 2, 0);
        at(0xbc943u); g(ax) = state.flags.right(g(ax), 9u, 4, false);
        at(0xbc946u); state.flags.logic(byte(ax) & 1u, 1);
        if (zero(0xbc948u)) return false;

        at(0xbc94au); g(ax) = slot(0x24u);
        at(0xbc94eu); g(dx) = g(sp) + 0x14u;
        push(0xbc952u, dx); push(0xbc953u, ax); push(0xbc954u, cx);
        at(0xbc955u); g(bx) = g(bp);
        call(0xbc957u, 0xbc95cu, children.cache);
        test(0xbc95cu, ax);
        return !zero(0xbc95eu);
    }

    void finish_cached_import() {
        if (!pop_group<si, bp>(0xbc961u)) {
            pop(0xbc960u, si); pop(0xbc961u, bp);
        }
        active(0xbc962u); pop(0xbc964u, bx);
        finish(0xbc965u, 0xbc968u);
    }

    Input resolve_import() {
        at(0xbc96bu); g(cx) = read(g(si) + 4u);
        push(0xbc96eu, di); push(0xbc96fu, cx); push(0xbc970u, bp);
        at(0xbc971u); g(di) = g(sp) + 0x2cu;
        at(0xbc975u); g(bx) = g(sp) + 0x1cu;
        call(0xbc979u, 0xbc97eu, children.type);
        at(0xbc97eu); set_byte(ax, slot(0x24u, 1));
        test(0xbc982u, ax);
        if (zero(0xbc984u)) {
            at(0xbc986u); set_byte(cx, slot(0x12u, 1));
            test(0xbc98au, cx);
            if (zero(0xbc98cu)) {
                at(0xbc9efu); set_byte(cx, slot(0x13u, 1));
                test(0xbc9f3u, cx);
                return zero(0xbc9f5u) ? Input::unchanged : Input::periodic;
            }
        }
        at(0xbc98eu); set_byte(ax, slot(0x13u, 1));
        test(0xbc992u, ax);
        return zero(0xbc994u) ? Input::mapped : Input::periodic;
    }

    void map_import() {
        at(0xbc996u); state.flags.logic(read(g(si), 1) & 1u, 1);
        if (!zero(0xbc999u)) {
            at(0xbc99bu); state.xmm[0] = scalar(0x46a0d0u);
            at(0xbc9a3u); state.xmm[0] = _mm_sub_ss(state.xmm[0], scalar(g(sp) + 0x14u));
            spill_scalar(0xbc9a9u, 0x14u);
        }
        at(0xbc9afu); g(dx) = slot(0x14u);
        push(0xbc9b3u, 0x3f800000u); push(0xbc9b8u, dx);
        at(0xbc9b9u); g(ax) = g(si) + 0x14u;
        call(0xbc9bcu, 0xbc9c1u, children.curve);
        at(0xbc9c1u); set_byte(ax, slot(0x12u, 1));
        test(0xbc9c5u, ax);
        spill_scalar(0xbc9c7u, 0x14u);
        if (zero(0xbc9cdu)) {
            reload_active();
            return;
        }
        at(0xbc9d3u); state.flags.scalar_compare(state.xmm[0], scalar(0x46a0e8u), false);
        if (below_or_equal(0xbc9dau)) {
            inactive(0xbc9e7u);
            at(0xbc9e9u); write(0xbc9e9u, 0x24u, byte(ax), 1);
            at(0xbc9edu);
        } else {
            active(0xbc9dcu);
            at(0xbc9deu); write(0xbc9deu, 0x24u, byte(ax), 1);
            at(0xbc9e2u);
        }
    }

    void apply_periodic_input() {
        at(0xbc9fbu); g(ax) = read(0x51df54u);
        at(0xbca00u); state.xmm[0] = _mm_cvtsi32_ss(state.xmm[0], physics_step_detail::si(read(g(ax) + 8u)));
        at(0xbca05u); state.xmm[0] = _mm_mul_ss(state.xmm[0], scalar(g(ax) + 4u));
        at(0xbca0au); state.flags.logic(read(g(si), 1) & 8u, 1);
        spill_scalar(0xbca0du, 0x18u);
        if (!zero(0xbca13u)) {
            at(0xbca15u); g(ax) = g(bp);
            at(0xbca17u); g(ax) = state.flags.product(g(ax), 0x19660du);
            at(0xbca1du); g(ax) = state.flags.plus(g(ax), 0x3c6ef35fu, 4);
            at(0xbca22u); g(ax) = state.flags.right(g(ax), 0x10u, 4, false);
            at(0xbca25u); state.flags.logic(g(ax), 4);
            at(0xbca27u); write(0xbca27u, 0x1cu, g(ax));
            at(0xbca2bu); state.fp.push(static_cast<long double>(physics_step_detail::si(slot(0x1cu))));
            at(0xbca2fu);
            if (state.flags.sf != state.flags.of) {
                at(0xbca31u); state.fp.st(0) = add(state.fp.st(0), ext(f(read(0x46a0c8u))));
            }
            at(0xbca37u); state.fp.st(0) = mul(state.fp.st(0), ext(f(read(0x46a160u))));
            at(0xbca3du); state.fp.st(0) = add(state.fp.st(0), ext(f(slot(0x18u))));
            at(0xbca41u); write(0xbca41u, 0x18u, u(spill(state.fp.st(0)))); state.fp.pop();
        }
        at(0xbca45u); g(cx) = slot(0x18u);
        push(0xbca49u, 0x3f800000u); push(0xbca4eu, cx);
        at(0xbca4fu); g(ax) = g(si) + 0x14u;
        call(0xbca52u, 0xbca57u, children.curve);
        at(0xbca57u); state.xmm[0] = _mm_mul_ss(state.xmm[0], scalar(g(sp) + 0x14u));
        spill_scalar(0xbca5du, 0x14u);
        reload_active();
    }

    void keep_import() {
        at(0xbcaa0u); state.xmm[0] = scalar(g(sp) + 0x14u);
        at(0xbcaa6u);
    }

    void apply_scale_and_minimum() {
        at(0xbca67u); g(cx) = read(g(si) + 0x1cu);
        at(0xbca6au); state.flags.logic(g(cx), 4);
        if (zero(0xbca6cu)) {
            test(0xbcaa8u, ax);
            if (zero(0xbcaaau)) return;
        } else {
            at(0xbca6eu); g(dx) = g(sp) + 0x18u;
            push(0xbca72u, dx); push(0xbca73u, cx); push(0xbca74u, bp);
            call(0xbca75u, 0xbca7au, children.scale);
            at(0xbca7au); set_byte(cx, slot(0x24u, 1));
            test(0xbca7eu, cx);
            at(0xbca80u); state.xmm[0] = scalar(g(sp) + 0x18u);
            at(0xbca86u); state.xmm[0] = _mm_mul_ss(state.xmm[0], scalar(g(sp) + 0x14u));
            spill_scalar(0xbca8cu, 0x14u);
            if (zero(0xbca92u)) {
                clear_activity();
                return;
            }
            test(0xbca94u, ax);
            if (zero(0xbca96u)) {
                clear_activity();
                return;
            }
            active(0xbca98u);
            at(0xbca9au); write(0xbca9au, 0x24u, byte(ax), 1);
            at(0xbca9eu);
        }

        at(0xbcaacu); state.xmm[1] = scalar(g(si) + 0x10u);
        at(0xbcab1u); state.flags.scalar_compare(state.xmm[1], scalar(0x46a0e8u), false);
        if (below_or_equal(0xbcab8u)) return;
        at(0xbcabau); state.flags.scalar_compare(state.xmm[0], state.xmm[1], false);
        if (below_or_equal(0xbcabdu)) {
            clear_activity();
            return;
        }
        active(0xbcabfu);
        at(0xbcac1u);
        store_activity();
    }

    void publish() {
        at(0xbcac9u); state.flags.logic(read(g(si), 1) & 4u, 1);
        if (!zero(0xbcaccu)) {
            active(0xbcaceu);
            at(0xbcad0u); write(0xbcad0u, 0x24u, byte(ax), 1);
        }
        at(0xbcad4u); g(si) = read(g(si) + 0xcu);
        at(0xbcad7u); state.flags.logic(g(si), 4);
        if (!zero(0xbcad9u)) {
            test(0xbcadbu, ax);
            if (zero(0xbcaddu)) {
                finish_inactive();
                return;
            }
            at(0xbcadfu); state.xmm[0] = _mm_xor_ps(state.xmm[0], state.xmm[0]);
            push(0xbcae2u, si); push(0xbcae3u, bp);
            at(0xbcae4u); g(di) = g(sp) + 0x1bu;
            at(0xbcae8u); g(bx) = g(sp) + 0x20u;
            spill_scalar(0xbcaecu, 0x20u);
            at(0xbcaf2u); write(0xbcaf2u, 0x1bu, 0u, 1);
            call(0xbcaf7u, 0xbcafcu, children.type);
            at(0xbcafcu); set_byte(ax, slot(0x13u, 1));
            test(0xbcb00u, ax);
            if (zero(0xbcb02u)) {
                finish_disabled();
                return;
            }
            at(0xbcb1bu); set_byte(ax, slot(0x24u, 1));
            at(0xbcb1fu); state.xmm[0] = scalar(g(sp) + 0x14u);
        }
        test(0xbcb25u, ax);
        if (zero(0xbcb27u)) finish_inactive();
        else finish_clamped();
    }

private:
    void reload_active() { at(0xbca63u); set_byte(ax, slot(0x24u, 1)); }
    void store_activity() { at(0xbcac5u); write(0xbcac5u, 0x24u, byte(ax), 1); }
    void clear_activity() { inactive(0xbcac3u); store_activity(); }

    void finish_disabled() {
        at(0xbcb04u); g(cx) = slot(0x28u);
        at(0xbcb08u); state.xmm[0] = _mm_xor_ps(state.xmm[0], state.xmm[0]);
        if (!pop_group<di, si, bp>(0xbcb0du)) {
            pop(0xbcb0bu, di); pop(0xbcb0cu, si); pop(0xbcb0du, bp);
        }
        inactive(0xbcb0eu); output(0xbcb10u); pop(0xbcb14u, bx);
        finish(0xbcb15u, 0xbcb18u);
    }
    void finish_inactive() {
        at(0xbcb29u); g(cx) = slot(0x28u);
        at(0xbcb2du); state.xmm[0] = _mm_xor_ps(state.xmm[0], state.xmm[0]);
        if (!pop_group<di, si, bp>(0xbcb32u)) {
            pop(0xbcb30u, di); pop(0xbcb31u, si); pop(0xbcb32u, bp);
        }
        output(0xbcb33u); pop(0xbcb37u, bx);
        finish(0xbcb38u, 0xbcb3bu);
    }
    void finish_clamped() {
        at(0xbcb3eu); state.xmm[1] = _mm_xor_ps(state.xmm[1], state.xmm[1]);
        at(0xbcb41u); state.flags.scalar_compare(state.xmm[1], state.xmm[0], false);
        if (below_or_equal(0xbcb44u)) {
            at(0xbcb46u); state.xmm[1] = scalar(0x46a0d0u);
            at(0xbcb4eu); state.flags.scalar_compare(state.xmm[0], state.xmm[1], false);
            if (!below_or_equal(0xbcb51u)) replace_with_bound();
        } else {
            replace_with_bound();
        }
        at(0xbcb56u); g(cx) = slot(0x28u);
        if (!pop_group<di, si, bp>(0xbcb5cu)) {
            pop(0xbcb5au, di); pop(0xbcb5bu, si); pop(0xbcb5cu, bp);
        }
        output(0xbcb5du); pop(0xbcb61u, bx);
        finish(0xbcb62u, 0xbcb65u);
    }
    void replace_with_bound() { at(0xbcb53u); state.xmm[0] = state.xmm[1]; }
};

template<bool Literal, class State, class Routes> void run(State& state, Routes children) {
    native_object_function_scalar_detail::SourceIo<Literal, false> io;
    Evaluator<Literal, State, decltype(io), Routes> frame{state, io, children};
    if (frame.use_cached_import()) {
        frame.finish_cached_import();
        return;
    }
    switch (frame.resolve_import()) {
    case Input::unchanged: frame.keep_import(); break;
    case Input::mapped: frame.map_import(); break;
    case Input::periodic: frame.apply_periodic_input(); break;
    }
    frame.apply_scale_and_minimum();
    frame.publish();
}
} // namespace halo2::native_object_function_evaluate_detail
#endif

namespace halo2::native_object_function_evaluate_owner_detail {
template<class Cache, class Type, class Curve, class Scale> struct Children {
    Cache cache;
    Type type;
    Curve curve;
    Scale scale;
};

template<bool Literal, class State, class Routes> bool bridge(State& state, Routes children) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    static const bool reference = [] {
        const auto* value = std::getenv("HALO2_REFERENCE_OBJECT_FUNCTION_EVALUATE");
        return value && *value;
    }();
    if (reference || state.image != decltype(state.image)::TitleUpdate15) return false;
    native_object_function_evaluate_detail::run<Literal>(state, children);
    return true;
#else
    (void)state;
    (void)children;
    return false;
#endif
}
} // namespace halo2::native_object_function_evaluate_owner_detail
