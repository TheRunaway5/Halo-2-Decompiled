#pragma once
#include "halo2/source_object_attachment_tu15.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
using moves::add_ss;

template<Word Entry, class State, class Route>
struct MarkerLinkService : Service<Entry, State, Route> {
    static_assert(Entry == 0xbaf10);
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    decltype((s.xmm)) x = s.xmm;
    struct Point { float x, y, z; };
    struct Basis { float scale; Point forward, left, up, position; };
    static_assert(sizeof(Basis) == 52);
    static constexpr Word matrix = 16, forward = 68, up = 80, position = 92;
    static constexpr Word parent_result = 104, child_result = 216;
    struct Inputs : Fields {
        explicit Inputs(State &state) : Fields(state.memory, state.gp[esp] + matrix, child_result - matrix) {}
    };
    __m128 scalar(Word pc, const Inputs &pose, Word offset) {
        return _mm_set_ss(fp::f(f.field(pc, pose, offset - matrix)));
    }
    // These are three independent products. Their operand and addition
    // order differs even between axes. A stack write can rebind the view.
    void origin() {
        x[1] = f.scalar(0xbafb0, g[esp] + matrix);
        flags.scalar_compare(x[1], f.scalar(0xbafb6, 0x46a0d0), true);
        {
            const Inputs m(s);
            x[2] = scalar(0xbafbd, m, 200);
            x[5] = scalar(0xbafc6, m, 204);
            x[4] = scalar(0xbafcf, m, 208);
            s.set(eax, flags.bits() | 2, 1, 8);
            flags.logic((g[eax] >> 8) & 0x44, 1);
            x[0] = x[2]; x[3] = x[5];
            if (flags.pf) {
                x[0] = mul_ss(x[1], x[2]);
                x[3] = mul_ss(x[1], x[5]);
                x[4] = mul_ss(x[4], x[1]);
            }
            x[5] = scalar(0xbaff6, m, 44);
            x[1] = scalar(0xbaffc, m, 32);
            x[2] = mul_ss(x[5], x[4]);
            x[1] = mul_ss(x[1], x[3]);
            x[2] = add_ss(x[2], x[1]);
            x[1] = scalar(0xbb011, m, 20);
            x[6] = mul_ss(x[1], x[0]);
            x[2] = add_ss(x[2], x[6]);
            x[2] = add_ss(x[2], scalar(0xbb022, m, 56));
            x[6] = scalar(0xbb028, m, 48);
            x[6] = mul_ss(x[6], x[4]);
        }
        f.write_scalar(0xbb032, g[esp] + position, x[2]);
        {
            const Inputs m(s);
            x[2] = scalar(0xbb038, m, 36);
            x[2] = mul_ss(x[2], x[3]);
            x[6] = add_ss(x[6], x[2]);
            x[2] = scalar(0xbb046, m, 24);
            x[7] = mul_ss(x[2], x[0]);
            x[6] = add_ss(x[6], x[7]);
            x[6] = add_ss(x[6], scalar(0xbb057, m, 60));
        }
        f.write_scalar(0xbb05d, g[esp] + position + 4, x[6]);
        {
            const Inputs m(s);
            x[6] = scalar(0xbb063, m, 40);
            x[6] = mul_ss(x[6], x[3]);
            x[3] = scalar(0xbb06d, m, 28);
            x[7] = mul_ss(x[3], x[0]);
            x[0] = scalar(0xbb07a, m, 52);
            x[6] = add_ss(x[6], x[7]);
            x[0] = mul_ss(x[0], x[4]);
            x[4] = scalar(0xbb088, m, 172);
            x[6] = add_ss(x[6], x[0]);
            x[6] = add_ss(x[6], scalar(0xbb095, m, 64));
            x[0] = scalar(0xbb09b, m, 168);
        }
        f.write_scalar(0xbb0a4, g[esp] + position + 8, x[6]);
    }
    void rotate_forward() {
        {
            const Inputs m(s);
            x[6] = mul_ss(x[4], x[5]);
            x[5] = x[0];
            x[5] = mul_ss(x[5], scalar(0xbb0b4, m, 32));
            x[6] = add_ss(x[6], x[5]);
            x[5] = x[1];
            x[5] = mul_ss(x[5], scalar(0xbb0c1, m, 164));
            x[6] = add_ss(x[6], x[5]);
        }
        f.write_scalar(0xbb0ce, g[esp] + forward, x[6]);
        {
            const Inputs m(s);
            x[6] = x[4];
            x[6] = mul_ss(x[6], scalar(0xbb0d7, m, 48));
            x[4] = mul_ss(x[4], scalar(0xbb0dd, m, 52));
            x[5] = x[0];
            x[5] = mul_ss(x[5], scalar(0xbb0e6, m, 36));
            x[6] = add_ss(x[6], x[5]);
            x[5] = scalar(0xbb0f0, m, 164);
            x[7] = mul_ss(x[2], x[5]);
            x[6] = add_ss(x[6], x[7]);
        }
        f.write_scalar(0xbb104, g[esp] + forward + 4, x[6]);
        {
            const Inputs m(s);
            x[6] = scalar(0xbb10a, m, 40);
            x[0] = mul_ss(x[0], x[6]);
            x[0] = add_ss(x[0], x[4]);
            x[4] = mul_ss(x[3], x[5]);
            x[0] = add_ss(x[0], x[4]);
            x[4] = scalar(0xbb123, m, 196);
        }
        f.write_scalar(0xbb12c, g[esp] + forward + 8, x[0]);
    }
    void rotate_up() {
        {
            const Inputs m(s);
            x[0] = scalar(0xbb132, m, 192);
            x[7] = x[4];
            x[7] = mul_ss(x[7], scalar(0xbb13e, m, 44));
            x[5] = x[0];
            x[5] = mul_ss(x[5], scalar(0xbb147, m, 32));
            x[7] = add_ss(x[7], x[5]);
            x[5] = scalar(0xbb151, m, 188);
            x[1] = mul_ss(x[1], x[5]);
            x[7] = add_ss(x[7], x[1]);
        }
        f.write_scalar(0xbb162, g[esp] + up, x[7]);
        {
            const Inputs m(s);
            x[1] = x[4];
            x[1] = mul_ss(x[1], scalar(0xbb16b, m, 48));
            x[7] = x[0];
            x[7] = mul_ss(x[7], scalar(0xbb174, m, 36));
            x[1] = add_ss(x[1], x[7]);
            x[2] = mul_ss(x[2], x[5]);
            x[1] = add_ss(x[1], x[2]);
            x[4] = mul_ss(x[4], scalar(0xbb186, m, 52));
            x[0] = mul_ss(x[0], x[6]);
            x[0] = add_ss(x[0], x[4]);
            x[3] = mul_ss(x[3], x[5]);
            x[0] = add_ss(x[0], x[3]);
        }
        g[edi] = g[esp] + up;
        g[esi] = g[esp] + forward;
        g[eax] = g[ebp];
        f.write_scalar(0xbb1a6, g[esp] + up + 4, x[1]);
        f.write_scalar(0xbb1ac, g[esp] + up + 8, x[0]);
    }
    void position_child() {
        g[eax] = g[esp] + matrix;
        g[ecx] = g[esp] + child_result + 4;
        call(0xbafab, 0x144090);
        origin();
        rotate_forward();
        rotate_up();
        call(0xbb1b2, 0xbb200);
        f.push(0xbb1b7, 0); f.push(0xbb1b9, 0); f.push(0xbb1bb, 1);
        f.push(0xbb1bd, 1); f.push(0xbb1bf, 0);
        g[edx] = g[edi]; f.push(0xbb1c3, g[edx]);
        g[eax] = g[esi]; f.push(0xbb1c6, g[eax]);
        g[ecx] = g[esp] + position + 28;
        f.push(0xbb1cb, g[ecx]); f.push(0xbb1cc, g[ebp]);
        call(0xbb1cd, 0xb9460);
    }
    void markers(SourceObjectAttachmentScopeTu15 &scope) {
        {
            const Fields args(s.memory, g[esp] + 332, 8);
            g[ecx] = f.field(0xbaf51, args, 4);
            g[edx] = f.field(0xbaf58, args, 0);
        }
        scope.inputs(g[edx], g[ecx], g[ebp], g[edi]);
        f.push(0xbaf5f, 1); f.push(0xbaf61, g[ecx]); f.push(0xbaf62, g[edx]);
        s.set(ecx, flags.logic(0, 1), 1);
        g[ebx] = g[esp] + parent_result + 12;
        call(0xbaf69, 0xbad60);
        f.push(0xbaf6e, 1); f.push(0xbaf70, g[edi]); f.push(0xbaf71, g[ebp]);
        s.set(ecx, flags.logic(0, 1), 1);
        g[ebx] = g[esp] + child_result + 12;
        call(0xbaf7b, 0xbad60);
        if (flags.minus(g[edi], none, 4) && flags.logic(g[edi], 4)) {
            g[eax] = g[esp] + parent_result + 56;
            g[ecx] = g[ebx];
            f.push(0xbaf92, g[eax]); f.push(0xbaf93, g[ecx]);
            g[ebx] = g[ebp];
            call(0xbaf96, 0xbb300);
        } else position_child();
    }
    Word run(SourceObjectAttachmentScopeTu15 &scope) {
        f.object_table(0xbaf10);
        g[esp] = flags.minus(g[esp], 0x138, 4);
        f.push(0xbaf1f, g[ebx]); f.push(0xbaf20, g[ebp]);
        g[ebp] = f.read(0xbaf21, g[esp] + 332);
        f.push(0xbaf28, g[esi]); f.push(0xbaf29, g[edi]);
        g[edi] = g[eax];
        g[eax] = this->object_offset(g[ebp]);
        g[esi] = f.body(0xbaf36, g[edx], g[eax]);
        g[edx] = g[ebp];
        call(0xbaf3c, 0xb9330);
        g[eax] = flags.right(f.read(0xbaf41, g[esi] + 4), 8, 4, false);
        if (flags.logic(g[eax] & 1, 1)) {
            f.push(0xbaf4b, g[ebp]);
            call(0xbaf4c, 0xba7e0);
        }
        markers(scope);
        {
            const Fields args(s.memory, g[esp] + parent_result, 232);
            g[edx] = f.field(0xbb1d2, args, 0);
            g[eax] = f.field(0xbb1d6, args, 332 - parent_result);
        }
        f.push(0xbb1dd, g[edx]); f.push(0xbb1de, g[ebp]); f.push(0xbb1df, g[eax]);
        call(0xbb1e0, 0xbb3e0);
        Word caller;
        {
            const Fields saved(s.memory, g[esp], 332);
            g[edi] = f.pop(0xbb1e5, saved); g[esi] = f.pop(0xbb1e6, saved);
            g[ebp] = f.pop(0xbb1e7, saved); g[ebx] = f.pop(0xbb1e8, saved);
            g[esp] = flags.plus(g[esp], 0x138, 4);
            caller = f.pop(0xbb1ef, saved);
        }
        scope.complete(caller);
        g[esp] += 12;
        return 0;
    }
};

// Keep the same observation object as the translated continuation. A
// listener sees the actual caller return once and only after a valid pop.
template<class State, class Reference, class Route>
Word link_markers(State &s, Reference reference, Route route, SourceObjectAttachmentScopeTu15 &scope) {
    return execute<0xbaf10>(s, reference, [&](moves::Frame<State> &frame) {
        return MarkerLinkService<0xbaf10, State, Route>{{{frame, route}}}.run(scope);
    });
}
} // namespace halo2::native_update_common::actions
