#pragma once
#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "physics/runtime/native_tu15_update_service.hpp"

namespace halo2::native_update_common::actions {
// LiveSupport unit action inputs. A child may invalidate the object or its definition.
template<Word Entry, class State, class Route>
struct CommandSlot : Service<Entry, State, Route> {
    using Base = Service<Entry, State, Route>;
    using Base::f; using Base::s; using Base::g; using Base::flags; using Base::call;
    using Base::pop; using Base::leave; using Base::tag; using Base::tag_offset; using Base::object_offset;
    static constexpr Word tags = moves::animation::globals::tag_instances;
    static constexpr Word item_slots = 0x218, active_slot = 0x212, action_offset = 0x346;
    static Word widen(Word value) {
        return Word(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(value))));
    }

    Word active_mode() {
        s.set(eax, 0, 1);
        if (flags.minus(g[ecx], none, 4)) {
            g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
            g[eax] = g[ecx] * 3;
            f.object_table(0x106520);
            g[ecx] = f.body(0x106529, g[edx], g[eax]);
            g[eax] = f.read(0x10652d, g[ecx]);
            // The global tag-table adapter can rebind the unit page.
            g[edx] = f.read(0x10652f, tags);
            g[ecx] = f.read(0x106535, g[ecx] + 0x178);
            g[eax] = tag_offset(g[eax]);
            g[eax] = tag(0x106543, g[edx], g[eax]);
            g[eax] = f.read(0x106547, g[eax] + 0x12c) >> 6;
            s.set(eax, g[eax] & 1, 1);
            flags.minus(g[ecx], 5, 4);
            if (flags.sf == flags.of) {
                flags.minus(g[ecx], 10, 4);
                if (flags.zf || flags.sf != flags.of) s.set(eax, 1, 1);
            }
        }
        f.reached(g[eax] & 1);
        return leave(0x10655e, 0);
    }

    Word secondary_flags() {
        g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0xf0e06, g[esi]);
        g[esi] = f.read(0xf0e07, moves::object::globals::object_headers);
        g[edx] = f.read(0xf0e0d, g[esi] + 0x44);
        g[ecx] *= 3;
        g[ecx] = f.body(0xf0e13, g[edx], g[ecx]);
        g[edx] = f.read(0xf0e17, g[esp] + 8);
        s.set(edx, widen(f.read(0xf0e1b, g[ecx] + active_slot + g[edx], 1)), 2);
        s.set(eax, 0, 1);
        if (flags.minus(g[edx], none, 2)) {
            g[edx] = signed_word(g[edx]);
            g[ecx] = f.read(0xf0e2f, g[ecx] + item_slots + 4 * g[edx]);
            if (flags.minus(g[ecx], none, 4)) {
                g[ecx] = flags.logic(g[ecx] & 0xffff, 4);
                g[eax] = g[ecx] * 3;
                g[ecx] = f.read(0xf0e44, g[esi] + 0x44);
                g[eax] = f.body(0xf0e47, g[ecx], g[eax]);
                s.set(eax, f.read(0xf0e4b, g[eax] + 0x16c, 2), 2);
                s.set(edx, (g[eax] & 0xff) >> 1, 1);
                if (g[edx] & 1) {
                    s.set(eax, (g[eax] & 0xff) >> 2, 1);
                    if (!flags.logic(g[eax] & 1, 1)) {
                        s.set(eax, 1, 1);
                        f.reached(1);
                        return leave(0xf0e64, 4, esi);
                    }
                }
                s.set(eax, flags.logic(0, 1), 1);
            }
        }
        f.reached(0);
        return leave(0xf0e6a, 4, esi);
    }

    Word selected_item() {
        {
            const Fields args(s.memory, g[esp] + 4, 8);
            flags.minus(f.field(0xe9910, args, 4), 1, 4);
            g[eax] = f.field(0xe9915, args, 0);
        }
        const bool alternate = !flags.zf && flags.sf == flags.of;
        if (alternate) {
            f.object_table(0xe991b);
            g[eax] = object_offset(g[eax]);
            g[eax] = f.body(0xe992c, g[edx], g[eax]);
        } else {
            g[eax] = flags.logic(g[eax] & 0xffff, 4);
            g[edx] = g[eax] * 3;
            g[eax] = f.read(0xe9955, moves::object::globals::object_headers);
            g[ecx] = f.read(0xe995a, g[eax] + 0x44);
            g[eax] = f.body(0xe995d, g[ecx], g[edx]);
        }
        const Fields slots(s.memory, g[eax] + active_slot, 0x16);
        s.set(ecx, widen(f.template field<1>(alternate ? 0xe9930 : 0xe9961, slots, alternate)), 2);
        g[edx] = flags.logic(none, 4);
        if (flags.minus(g[ecx], none, 2)) {
            auto &index = g[alternate ? ecx : edx];
            index = signed_word(g[ecx]);
            g[edx] = f.field(alternate ? 0xe9944 : 0xe9975, slots, item_slots - active_slot + index * 4);
        }
        f.reached(alternate);
        if (flags.minus(g[edx], none, 4)) {
            g[eax] = g[edx];
            call(0xe9983, 0x106670);
        }
        return leave(0xe9988, 8);
    }

    Word release_action() {
        g[ecx] = f.read(0xea970, g[esp] + 4);
        g[edx] = f.read(0xea974, moves::object::globals::object_headers);
        g[edx] = f.read(0xea97a, g[edx] + 0x44);
        f.push(0xea97d, g[esi]);
        g[eax] = flags.logic(g[ecx] & 0xffff, 4);
        f.push(0xea985, 0);
        g[eax] *= 3;
        g[eax] = f.body(0xea98a, g[edx], g[eax]);
        g[esi] = signed_word(f.read(0xea98e, g[eax] + action_offset, 2));
        f.push(0xea995, 0);
        f.push(0xea997, 1);
        f.push(0xea999, g[ecx]);
        g[esi] = flags.plus(g[esi], g[eax], 4);
        call(0xea99c, 0xe9e50);
        f.store(0xea9a1, g[esi] + 12, 0, 1);
        f.reached(0);
        return leave(0xea9a5, 8, esi);
    }

    Word resources() {
        s.set(eax, 1, 1);
        f.reached(g[ecx] != none);
        if (flags.minus(g[ecx], none, 4)) {
            g[eax] = f.read(0xbdec7, tags);
            g[ecx] = tag_offset(g[ecx]);
            g[ecx] = tag(0xbded5, g[eax], g[ecx]);
            f.push(0xbded9, g[edi]);
            g[ecx] = flags.plus(g[ecx], 0xb4, 4);
            f.push(0xbdee0, g[ecx]);
            g[edi] = 1;
            call(0xbdee6, 0x171440);
            g[edi] = pop(0xbdeeb);
        }
        return leave(0xbdeec, 0);
    }

    Word set_basis() {
        g[edx] = f.read(0xd23b0, moves::object::globals::object_headers);
        g[edx] = f.read(0xd23b6, g[edx] + 0x44);
        g[eax] = object_offset(g[eax]);
        g[eax] = f.body(0xd23c1, g[edx], g[eax]);
        f.reached(0);
        if (!flags.minus(f.read(0xd23c5, g[eax] + 0x14), none, 4)) {
            const Fields xy(s.memory, g[ecx], sizeof(Planar));
            s.xmm[0] = _mm_set_ss(fp::f(f.field(0xd23cb, xy, offsetof(Planar, y))));
            g[ecx] = f.field(0xd23d0, xy, offsetof(Planar, x));
            g[edx] = f.read(0xd23d2, 0x474d10);
            f.write_scalar(0xd23d8, g[eax] + 0x74, s.xmm[0]);
            s.xmm[0] = _mm_setzero_ps();
            f.store(0xd23e0, g[eax] + 0x70, g[ecx]);
            f.store(0xd23e3, g[eax] + 0x78, 0);
            // The live up vector may alias its destination.
            g[ecx] = f.read(0xd23e8, g[edx]);
            g[eax] = flags.plus(g[eax], 0x7c, 4);
            f.store(0xd23ed, g[eax], g[ecx]);
            g[ecx] = f.read(0xd23ef, g[edx] + 4);
            f.store(0xd23f2, g[eax] + 4, g[ecx]);
            g[edx] = f.read(0xd23f5, g[edx] + 8);
            f.store(0xd23f8, g[eax] + 8, g[edx]);
            f.reached(1);
        }
        return leave(0xd23fb, 0);
    }

    Word planar_direction() {
        g[esp] = flags.minus(g[esp], 12, 4);
        g[edx] = f.read(0xf0553, moves::object::globals::object_headers);
        g[edx] = f.read(0xf0559, g[edx] + 0x44);
        g[ecx] = object_offset(g[eax]);
        g[ecx] = f.body(0xf0567, g[edx], g[ecx]);
        {
            const Fields xy(s.memory, g[ecx] + 0x168, sizeof(Planar));
            g[edx] = f.field(0xf056b, xy, offsetof(Planar, x));
            g[ecx] = f.field(0xf0571, xy, offsetof(Planar, y));
        }
        // The threshold uses the extended length. The reciprocal uses
        // the single-precision value stored at the bottom of the frame.
        auto &st = s.fp;
        const auto square = [&](Word offset, Word bits, Word write, Word load, Word multiply) {
            const auto at = g[esp] + offset;
            f.store(write, at, bits);
            const Fields scalar(s.memory, at, 4);
            st.push(fp::ext(fp::f(f.field(load, scalar, 0))));
            st.st(0) = fp::mul(st.st(0), fp::ext(fp::f(f.field(multiply, scalar, 0))));
        };
        square(8, g[ecx], 0xf0577, 0xf057b, 0xf057f);
        square(4, g[edx], 0xf0583, 0xf0587, 0xf058b);
        st.st(1) = fp::add(st.st(1), st.st(0));
        st.pop();
        st.st(0) = physics_solver_detail::root(st.st(0));
        f.store(0xf0593, g[esp], fp::u(fp::spill(st.st(0))));
        st.st(0) = std::fabs(st.st(0));
        st.push(fp::ext(fp::f(f.read(0xf0598, 0x46a0ec))));
        s.compare_and_pop(st.st(1));
        st.pop();
        f.reached(0);
        if (flags.cf || flags.zf) {
            auto &x = s.xmm;
            x[1] = f.scalar(0xf05a4, g[esp]);
            flags.scalar_compare(x[1], f.scalar(0xf05a9, 0x46a0e8), false);
            x[0] = f.scalar(0xf05b0, 0x46a0d0);
            x[0] = _mm_div_ss(x[0], x[1]);
            x[2] = x[0];
            x[2] = mul_ss(x[2], f.scalar(0xf05bf, g[esp] + 4));
            f.write_scalar(0xf05c5, g[esp] + 4, x[2]);
            x[2] = f.scalar(0xf05cb, g[esp] + 8);
            x[2] = mul_ss(x[2], x[0]);
            f.write_scalar(0xf05d5, g[esp] + 8, x[2]);
            f.reached(1);
            if (!flags.cf && !flags.zf) {
                g[ecx] = g[esp] + 4;
                call(0xf05e1, 0xd23b0);
                f.reached(2);
            }
        }
        g[esp] = flags.plus(g[esp], 12, 4);
        return leave(0xf05e9, 0);
    }

    Word duration() {
        f.push(0x1cf190, g[ecx]);
        flags.minus(f.read(0x1cf191, g[eax] + 6, 2), none, 2);
        s.xmm[0] = f.scalar(0x1cf196, 0x46a0dc);
        f.write_scalar(0x1cf19e, g[esp], s.xmm[0]);
        if (!flags.zf) {
            g[ecx] = f.read(0x1cf1a5, g[eax]);
            g[edx] = f.read(0x1cf1a7, tags);
            g[eax] = f.read(0x1cf1ad, g[eax] + 4);
            g[ecx] = tag_offset(g[ecx]);
            g[edx] = tag(0x1cf1b9, g[edx], g[ecx]);
            if (!native_frame_descriptor_nodes::lookup(f, g[edx], g[eax], 0x1cf1c3)) {
                f.push(0x1cf1bd, g[eax]);
                call(0x1cf1be, 0x1e3150);
            }
            const Fields block(s.memory, g[eax] + 0x4c, 8);
            g[edx] = f.field(0x1cf1c3, block, 0);
            g[ecx] = 0;
            flags.logic(g[edx], 4);
            Word frame = none;
            if (!flags.zf && flags.sf == flags.of) {
                g[eax] = f.field(0x1cf1cc, block, 4);
                do {
                    const Fields row(s.memory, g[eax], 4);
                    if (!flags.minus(f.template field<2>(0x1cf1d0, row, 0), 0, 2)) {
                        frame = signed_word(f.template field<2>(0x1cf1f7, row, 2));
                        break;
                    }
                    ++g[ecx];
                    g[eax] += 4;
                    flags.minus(g[ecx], g[edx], 4);
                } while (flags.sf != flags.of);
            }
            g[eax] = frame;
            if (flags.minus(frame, none, 4)) {
                s.xmm[0] = _mm_cvtsi32_ss(s.xmm[0], std::bit_cast<std::int32_t>(frame));
                s.xmm[0] = mul_ss(s.xmm[0], f.scalar(0x1cf1ed, 0x46a17c));
                f.reached(1);
                return leave(0x1cf1f5, 0, ecx);
            }
            s.xmm[0] = f.scalar(0x1cf1fd, g[esp]);
        }
        f.reached(0);
        return leave(0x1cf202, 0, ecx);
    }

    Word run() {
        if constexpr (Entry == 0x106510) return active_mode();
        if constexpr (Entry == 0xf0e00) return secondary_flags();
        if constexpr (Entry == 0xe9910) return selected_item();
        if constexpr (Entry == 0xea970) return release_action();
        if constexpr (Entry == 0xbdec0) return resources();
        if constexpr (Entry == 0xd23b0) return set_basis();
        if constexpr (Entry == 0xf0550) return planar_direction();
        if constexpr (Entry == 0x1cf190) return duration();
    }
};
} // namespace halo2::native_update_common::actions
