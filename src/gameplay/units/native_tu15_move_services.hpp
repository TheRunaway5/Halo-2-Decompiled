#pragma once

// TU1.5 movement services in Death Cycle. These are the external owners
// reached by cluster contacts and character ground contact. Keep the same
// direct views, scalar operands and child record/replay as Live Support.
#include "physics/runtime/native_tu15_move_queries.hpp"

namespace halo2::native_move_services {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
using native_move_queries::mul_ss;
using native_move_queries::add_ss;
namespace tick = native_object_tick_detail;
namespace object = native_object_update;
namespace fp = physics_step_detail;
constexpr Word none = object::none, game_time = 0x51df54;

struct Component {
    Word unused, flags, owner, reserved, tick;
    std::byte padding[0x74];
    Word contacts;
    std::byte tail[0x14];
};
struct Contact {
    std::byte padding[18];
    std::uint16_t material;
    std::byte tail[52];
};
struct Ground {
    std::uint16_t material, reserved;
    Word normal[3];
};
struct Point { Word x, y, z; };
struct ImpactRange { Word minimum, maximum, low, high; };
static_assert(sizeof(Component) == sizeof(object::ClusterRecord) && offsetof(Component, contacts) == 0x88);
static_assert(sizeof(Contact) == 72 && offsetof(Contact, material) == 18);
static_assert(sizeof(Ground) == 16 && sizeof(Point) == 12 && sizeof(ImpactRange) == 16);

enum Outcome : unsigned {
    unset, earlier, recent, future, default_material, contact_material,
    no_unit, flagged, matched, unmatched, no_component, expired, below_threshold,
    small_span, rejected, lower_limit, upper_limit, proportional, peer, owner, finalized
};

template<Word Entry, class State> bool admitted(const State &s, Word *&cursor) {
    static_assert(Entry == 0x1ce4d0 || Entry == 0x1fa0b0 || Entry == 0xe7e30 || Entry == 0x1e2c90);
    constexpr Word last = Entry == 0x1ce4d0 ? 0x1ce4ff : Entry == 0x1fa0b0 ? 0x1fa100 :
                          Entry == 0xe7e30 ? 0xe7e78 : 0x1e2eaa;
    cursor = nullptr;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, Entry, last);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) &&
           tick::admitted(s, Entry, last, cursor, false);
}

template<class State>
struct Frame : native_move_queries::Frame<State> {
    using Base = native_move_queries::Frame<State>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::read;
    using Base::field;
    using Base::store;
    using Base::scalar;
    using Base::write_scalar;
    using Base::push;
    using Base::pop;
    using Base::reached;

    Word take(Word pc) {
        const auto value = read(pc, gp[esp]);
        gp[esp] += 4;
        return value;
    }

    // 1CE4D0. Suppress contacts from a timestamp between the current
    // tick minus three and the current tick, inclusive. Subtract before
    // the signed comparisons. The clamped tick also supplies upper EAX.
    Word suppression() {
        auto &stamp = gp[ecx], &current = gp[eax], &first = gp[edx];
        stamp = read(0x1ce4d0, 0x48b86c);
        s.set(eax, 0, 1);
        flags.minus(stamp, none, 4);
        if (stamp == none) {
            reached(unset);
        } else {
            current = read(0x1ce4dd, game_time);
            current = read(0x1ce4e2, current + 8);
            first = current - 3;
            const bool before = object::signed_value(stamp) < object::signed_value(first);
            if (before) {
                reached(earlier);
                current = first;
            } else if (object::signed_value(stamp) <= object::signed_value(current)) {
                reached(recent);
                current = stamp;
            } else reached(future);
            flags.minus(current, stamp, 4);
            s.set(eax, flags.zf, 1);
            if (before) {
                take(0x1ce4f3);
                return 0;
            }
        }
        take(0x1ce4ff);
        return 0;
    }

    // 1FA0B0. Keep the three normal transfers interleaved. A shifted
    // source alias must consume an earlier component's committed value.
    Word ground_contact() {
        auto &component = gp[eax], &normal = gp[ecx], &index = gp[edx];
        push(0x1fa0b0, gp[ebx]);
        push(0x1fa0b1, gp[edi]);
        gp[edi] = read(0x1fa0b2, object::globals::clusters);
        gp[ebx] = read(0x1fa0b8, gp[edi] + offsetof(object::DataArray, data));
        component = object::element(gp[ebx], object::handle_index(component), sizeof(Component));
        flags.minus(index, none, 4);
        gp[ebx] = read(0x1fa0cb, normal);
        gp[edi] = gp[esi] + 0x60 + offsetof(Ground, normal);
        store(0x1fa0d0, gp[edi], gp[ebx]);
        gp[ebx] = read(0x1fa0d2, normal + 4);
        store(0x1fa0d5, gp[edi] + 4, gp[ebx]);
        normal = read(0x1fa0d8, normal + 8);
        store(0x1fa0db, gp[edi] + 8, normal);
        {
            const Fields stack(s.memory, gp[esp], 8);
            gp[edi] = pop(0x1fa0de, stack);
            gp[ebx] = pop(0x1fa0df, stack);
        }
        if (index == none) {
            reached(default_material);
            s.set(ecx, read(0x1fa0f5, 0x55d728, 2), 2);
            store(0x1fa0fc, gp[esi] + 0x60, normal, 2);
            take(0x1fa100);
        } else {
            reached(contact_material);
            component = read(0x1fa0e2, component + offsetof(Component, contacts));
            index *= sizeof(Contact) / 8;
            s.set(eax, read(0x1fa0eb, component + index * 8 + offsetof(Contact, material), 2), 2);
            store(0x1fa0f0, gp[esi] + 0x60, component, 2);
            take(0x1fa0f4);
        }
        return 0;
    }

    // E7E30. A biped with a live handle is exempt if either update bit
    // is set or both handle fields match. Only the second bit test shifts
    // DL. The first path retains the original low 16-bit update pair.
    Word exempt() {
        this->object_table(0xe7e30);
        gp[eax] = flags.logic(object::handle_index(gp[eax]), 4) * 3;
        gp[ecx] = this->body(0xe7e41, gp[edx], gp[eax]);
        push(0xe7e45, gp[esi]);
        gp[esi] = read(0xe7e46, gp[ecx] + 0x3e8);
        s.set(eax, 0, 1);
        flags.minus(gp[esi], none, 4);
        if (gp[esi] == none) {
            reached(no_unit);
        } else {
            s.set(edx, read(0xe7e53, gp[ecx] + offsetof(object::ObjectData, update_flags), 2), 2);
            push(0xe7e5a, gp[ebx]);
            s.set(ebx, (gp[edx] & 0xff) >> 1, 1);
            flags.logic(gp[ebx] & 1, 1);
            gp[ebx] = take(0xe7e62);
            if (flags.zf) {
                s.set(edx, (gp[edx] & 0xff) >> 2, 1);
                flags.logic(gp[edx] & 1, 1);
            }
            if (!flags.zf) {
                reached(flagged);
                s.set(eax, 1, 1);
            } else {
                flags.minus(gp[esi], read(0xe7e6d, gp[ecx] + 0x3e4), 4);
                reached(flags.zf ? matched : unmatched);
                s.set(eax, flags.zf, 1);
            }
        }
        const Fields stack(s.memory, gp[esp], 8);
        gp[esi] = pop(0xe7e77, stack);
        pop(0xe7e78, stack);
        return 0;
    }

    // 1E2C90. The collision notifier takes the greater of the two
    // incoming scalar velocities. COMISS leaves an unordered pair on the
    // second operand, including its upper lanes.
    bool component_for_impact() {
        gp[edx] = read(0x1e2c90, object::globals::object_headers);
        gp[edx] = read(0x1e2c96, gp[edx] + offsetof(object::DataArray, data));
        gp[ecx] = object::handle_index(gp[eax]);
        gp[esp] = flags.minus(gp[esp], 0x90, 4);
        push(0x1e2ca7, gp[ebx]);
        gp[ecx] *= 3;
        gp[ecx] = this->body(0x1e2cab, gp[edx], gp[ecx]);
        gp[edx] = read(0x1e2caf, gp[ecx] + offsetof(object::ObjectData, definition));
        push(0x1e2cb1, gp[ebp]);
        gp[ebp] = read(0x1e2cb2, gp[esp] + 0x9c);
        gp[edx] = flags.logic(object::handle_index(gp[edx]), 4);
        push(0x1e2cbf, gp[esi]);
        gp[esi] = read(0x1e2cc0, 0x4f0414);
        gp[edx] *= 16;
        s.set(ebx, 0, 1);
        auto &x = s.xmm;
        flags.scalar_compare(x[0], x[1], false);
        push(0x1e2cce, gp[edi]);
        gp[edi] = read(0x1e2ccf, gp[esi] + gp[edx] + 8);
        if (!flags.cf && !flags.zf) x[1] = x[0];
        gp[ecx] = read(0x1e2cd8, gp[ecx] + offsetof(object::ObjectData, cluster));
        flags.minus(gp[ecx], none, 4);
        if (flags.zf) {
            reached(no_component);
            return false;
        }
        x[0] = scalar(0x1e2ce7, gp[esp] + 0xa8);
        gp[ecx] = flags.logic(object::handle_index(gp[ecx]), 4);
        gp[esi] = gp[ecx] * 5;
        gp[ecx] = read(0x1e2cf9, object::globals::clusters);
        gp[edx] = read(0x1e2cff, gp[ecx] + offsetof(object::DataArray, data));
        gp[esi] = flags.plus(gp[esi] * 32, gp[edx], 4);
        return true;
    }

    bool within_time_limit() {
        auto &value = s.xmm[0];
        flags.scalar_compare(value, scalar(0x1e2d07, 0x46a120), false);
        if (!flags.cf && !flags.zf) return true;
        gp[edx] = read(0x1e2d10, game_time);
        {
            const Fields clock(s.memory, gp[edx], 12);
            gp[ecx] = field(0x1e2d16, clock, 8);
            gp[edx] = object::widen16(this->template field<2>(0x1e2d19, clock, 2));
        }
        value = _mm_cvtsi32_ss(value, fp::si(gp[edx]));
        value = mul_ss(value, scalar(0x1e2d21, 0x46a238));
        write_scalar(0x1e2d29, gp[esp] + 0x14, value);
        s.fp.push(fp::ext(fp::f(read(0x1e2d2f, gp[esp] + 0x14))));
        const auto limit = physics_contact_runtime_detail::integer_spill(s.fp.st(0), s.fp.status);
        store(0x1e2d33, gp[esp] + 0x10, limit);
        s.fp.pop();
        gp[ecx] = flags.minus(gp[ecx], read(0x1e2d37, gp[esi] + offsetof(Component, tick)), 4);
        flags.minus(gp[ecx], read(0x1e2d3a, gp[esp] + 0x10), 4);
        if (flags.sf != flags.of) return true;
        reached(expired);
        return false;
    }

    __m128 operand(Word pc, const Fields &fields, Word offset) {
        return _mm_set_ss(fp::f(field(pc, fields, offset)));
    }
    bool above_threshold() {
        auto &x = s.xmm;
        {
            const Fields range(s.memory, gp[edi] + 0x80, 8);
            flags.scalar_compare(x[1], operand(0x1e2d44, range, offsetof(ImpactRange, minimum)), false);
            if (flags.cf || flags.zf) {
                reached(below_threshold);
                return false;
            }
            x[0] = operand(0x1e2d51, range, offsetof(ImpactRange, maximum));
            x[0] = _mm_sub_ss(x[0], operand(0x1e2d59, range, offsetof(ImpactRange, minimum)));
        }
        flags.scalar_compare(x[0], scalar(0x1e2d61, 0x46a180), false);
        if (flags.cf) reached(small_span);
        return !flags.cf;
    }

    // Reacquire the definition after the initializer. It can alter both
    // range values and the scalar registers. Preserve the upper-limit
    // store even when the following instruction overwrites it.
    void magnitude() {
        auto &x = s.xmm;
        {
            const Fields range(s.memory, gp[edi] + 0x80, 8);
            x[1] = _mm_sub_ss(x[1], operand(0x1e2dad, range, offsetof(ImpactRange, minimum)));
            x[0] = _mm_sub_ss(x[3], x[2]);
            x[1] = mul_ss(x[1], x[0]);
            x[0] = operand(0x1e2dc0, range, offsetof(ImpactRange, maximum));
            x[0] = _mm_sub_ss(x[0], operand(0x1e2dc8, range, offsetof(ImpactRange, minimum)));
        }
        x[1] = add_ss(_mm_div_ss(x[1], x[0]), x[2]);
        flags.scalar_compare(x[2], x[1], false);
        store(0x1e2ddb, gp[esp] + 0x9c, 2, 1);
        if (!flags.cf && !flags.zf) {
            reached(lower_limit);
            write_scalar(0x1e2de5, gp[esp] + 0x6c, x[2]);
        } else {
            flags.scalar_compare(x[1], x[3], false);
            write_scalar(0x1e2df0, gp[esp] + 0x6c, x[3]);
            if (flags.cf || flags.zf) {
                reached(proportional);
                write_scalar(0x1e2df8, gp[esp] + 0x6c, x[1]);
            } else reached(upper_limit);
        }
    }

    void impact_points() {
        auto &stack = gp[esp];
        gp[eax] = gp[ebp];
        {
            const Fields point(s.memory, gp[eax], sizeof(Point));
            gp[ecx] = field(0x1e2e00, point, offsetof(Point, x));
            gp[edx] = field(0x1e2e02, point, offsetof(Point, y));
            gp[eax] = field(0x1e2e05, point, offsetof(Point, z));
        }
        store(0x1e2e08, stack + 0x50, gp[eax]);
        gp[eax] = read(0x1e2e0c, gp[ebp] + offsetof(Point, z));
        store(0x1e2e0f, stack + 0x44, gp[eax]);
        s.set(eax, read(0x1e2e13, stack + 0xac, 1), 1);
        this->test8(gp[eax]);
        store(0x1e2e1c, stack + 0x48, gp[ecx]);
        gp[ecx] = read(0x1e2e20, gp[ebp] + offsetof(Point, x));
        store(0x1e2e23, stack + 0x4c, gp[edx]);
        gp[edx] = read(0x1e2e27, gp[ebp] + offsetof(Point, y));
        store(0x1e2e2a, stack + 0x3c, gp[ecx]);
        store(0x1e2e2e, stack + 0x40, gp[edx]);
    }

    Word finish_impact(bool success) {
        const Fields stack(s.memory, gp[esp], 0xa4);
        gp[edi] = pop(success ? 0x1e2e8f : 0x1e2e9e, stack);
        gp[esi] = pop(success ? 0x1e2e90 : 0x1e2e9f, stack);
        gp[ebp] = pop(success ? 0x1e2e91 : 0x1e2ea0, stack);
        s.set(eax, success ? 1 : gp[ebx], 1);
        gp[ebx] = pop(success ? 0x1e2e94 : 0x1e2ea3, stack);
        return this->finish(success ? 0x1e2e9b : 0x1e2eaa, 0x90, 16, stack);
    }

    template<class Dispatch> Word impact(Dispatch dispatch) {
        if (!component_for_impact() || !within_time_limit() || !above_threshold())
            return finish_impact(false);
        const auto call = [&](Word site, Word target) {
            push(site, site + 5);
            this->enter(target, [&](State &state) { dispatch(state, target, site); });
            return admitted<0x1e2c90>(s, cursor);
        };
        if (!call(0x1e2d6e, 0x1e2eb0)) return 0x1e2d73;
        this->test8(gp[eax]);
        if (flags.zf) {
            reached(rejected);
            return finish_impact(false);
        }
        auto &stack = gp[esp];
        gp[eax] = read(0x1e2d7b, 0x4ecc1c);
        gp[ecx] = read(0x1e2d80, gp[eax] + 0xbc);
        {
            const Fields scale(s.memory, gp[edi] + 0x80, sizeof(ImpactRange));
            s.xmm[2] = operand(0x1e2d86, scale, offsetof(ImpactRange, low));
            s.xmm[3] = operand(0x1e2d8e, scale, offsetof(ImpactRange, high));
        }
        store(0x1e2d96, stack + 0x94, 0xffff, 2);
        gp[edx] = read(0x1e2da0, gp[ecx] + 4);
        push(0x1e2da3, gp[edx]);
        gp[edx] = stack + 0x1c;
        if (!call(0x1e2da8, 0xd8bb0)) return 0x1e2dad;
        magnitude();
        impact_points();
        if (!flags.zf) {
            reached(peer);
            gp[edi] = read(0x1e2e34, stack + 0xb0);
            gp[ecx] = stack + 0x20;
            push(0x1e2e3f, gp[ecx]);
            push(0x1e2e40, gp[edi]);
            if (!call(0x1e2e41, 0xd8c20)) return 0x1e2e46;
            store(0x1e2e46, stack + 0x2c, gp[edi]);
        } else {
            reached(owner);
            gp[eax] = read(0x1e2e4c, gp[esi] + offsetof(Component, owner));
            gp[edx] = stack + 0x20;
            push(0x1e2e53, gp[edx]);
            push(0x1e2e54, gp[eax]);
            if (!call(0x1e2e55, 0xd8c20)) return 0x1e2e5a;
        }
        gp[edi] = read(0x1e2e5a, stack + 0x1c);
        gp[ecx] = read(0x1e2e5e, gp[esi] + offsetof(Component, owner));
        push(0x1e2e61, 0);
        push(0x1e2e63, none);
        push(0x1e2e65, none);
        push(0x1e2e67, none);
        push(0x1e2e69, gp[ecx]);
        gp[edx] = stack + 0x2c;
        gp[edi] = flags.logic(gp[edi] | 0x100, 4);
        push(0x1e2e74, gp[edx]);
        store(0x1e2e75, stack + 0x34, gp[edi]);
        if (!call(0x1e2e79, 0xda0d0)) return 0x1e2e7e;
        gp[edx] = gp[esi];
        if (!call(0x1e2e80, 0x1d80a0)) return 0x1e2e85;
        this->test8(gp[eax]);
        if (!flags.zf) {
            push(0x1e2e89, gp[esi]);
            if (!call(0x1e2e8a, 0x1d80e0)) return 0x1e2e8f;
        }
        reached(finalized);
        return finish_impact(true);
    }
};

template<class State, class Operation>
struct Recording : Frame<State> {
    Operation execute;
    void run() { if (const auto pc = execute(*this)) throw native_move_queries::Resume{pc}; }
};

template<Word Entry, class State, class Reference, class... Children>
Word bridge(State &s, Reference reference, Children... children) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_MOVE_SERVICES");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_MOVE_SERVICES");
    Word *cursor;
    if (disabled || !admitted<Entry>(s, cursor)) return none;
    const auto operation = [&](Frame<State> &frame) {
        if constexpr (Entry == 0x1ce4d0) return frame.suppression();
        if constexpr (Entry == 0x1fa0b0) return frame.ground_contact();
        if constexpr (Entry == 0xe7e30) return frame.exempt();
        if constexpr (Entry == 0x1e2c90) return frame.impact(children...);
    };
    if (!verify) {
        Frame<State> frame(s, cursor, nullptr);
        return operation(frame);
    }
    static native_small_queries_detail::VerifySummary total(
        Entry == 0x1ce4d0 ? "Contact suppression" : Entry == 0x1fa0b0 ? "Ground normal and material" :
        Entry == 0xe7e30 ? "Biped exemption" : "Impact notification");
    try {
        tick::execute(s, cursor, true, total.hit, total.calls, total, reference,
            [&](State &state, Word *pc, tick::Trace<State> *record) {
                return Recording<State, decltype(operation)>{{state, pc, record}, operation};
            });
    } catch (native_move_queries::Resume continuation) {
        return continuation.pc;
    }
    return 0;
}
} // namespace halo2::native_move_services
