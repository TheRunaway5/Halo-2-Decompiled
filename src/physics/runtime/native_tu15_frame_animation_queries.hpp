#pragma once

#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "physics/runtime/native_tu15_frame_animation_boundary.hpp"
#include "physics/runtime/native_tu15_frame_animation_queries_systems.hpp"

namespace halo2::native_frame_animation_queries {
using logic::Word;
using logic::Channel;
using logic::Manager;
using logic::Keys;
using logic::Animation;
using logic::Selector;
using logic::Event;
using logic::none;
using enum native_object_tick_detail::boundary::Register;
using native_frame_animation::Group;
using native_frame_animation::scalar;
using native_frame_animation::bits;
using native_object_update::widen16;
namespace tick = native_object_tick_detail;
namespace sse = native_aim_clusters::sse;
namespace animation = native_frame_animation::logic;
namespace fp = physics_step_detail;

inline __m128 add_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::add(bits(a), bits(b))));
}
inline __m128 mul_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::multiply(bits(a), bits(b))));
}
inline bool reference() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_ANIMATION_QUERIES");
        return p && *p;
    }();
    return enabled;
}
inline bool verifying() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_VERIFY_FRAME_ANIMATION_QUERIES");
        return p && *p;
    }();
    return enabled;
}
template<Word entry> constexpr Word last = entry == 0x1d3660 ? 0x1d36af :
    entry == 0x1d4f80 ? 0x1d5042 : entry == 0x1d5050 ? 0x1d531d : 0x1e5a43;

template<Word entry, class State, class Services>
struct Queries : native_frame_animation::Boundary<State, Services, entry, last<entry>> {
    using Base = native_frame_animation::Boundary<State, Services, entry, last<entry>>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::slot;
    using Base::byte;
    using Base::read;
    using Base::field;
    using Base::write;
    using Base::push;
    using Base::pop;
    using Base::call;
    using Base::result;
    using Base::active;
    using Base::above;

    void word(unsigned reg, Word value) { s.set(reg, value, 2, 0); }
    void finish(Word pc, Word args, Word locals = 0) {
        if (locals) gp[esp] = flags.plus(gp[esp], locals, 4);
        pop(pc);
        gp[esp] += args;
    }

    // 1D3660. Resolve the manager's active graph, preserving the original
    // handle if no tag data exists or the high half is NONE.
    bool has_graph() {
        gp[ecx] = read(0x1d3660, slot(4));
        gp[eax] = flags.right(gp[ecx], 16, 4, false);
        flags.minus(gp[eax], 0xffff, 2);
        if (flags.zf) return false;
        gp[eax] = read(0x1d366f, gp[edi] + offsetof(Manager, graph));
        gp[edx] = read(0x1d3672, animation::tags);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[eax] = read(0x1d3680, gp[eax] + gp[edx] + 8);
        this->test32(gp[eax]);
        return !flags.zf;
    }
    void keep_handle() {
        write(0x1d36ab, gp[esi], gp[ecx]);
        gp[eax] = gp[esi];
        finish(0x1d36af, 4);
    }
    void choose_variant() {
        gp[edx] = flags.logic(0, 4);
        byte(edx, read(0x1d368a, gp[edi] + offsetof(Manager, flags), 1));
        gp[edx] = flags.right(gp[edx], 1, 4, false);
        gp[edx] = flags.logic(gp[edx] & 0xffffff01, 4);
        push(0x1d3695, gp[edx]);
        push(0x1d3696, gp[ecx]);
        gp[ecx] = slot(12);
        push(0x1d369b, gp[ecx]);
        push(0x1d369c, gp[eax]);
        call(0x1d369d, 0x1e58e0);
        gp[eax] = read(0x1d36a2, gp[eax]);
        write(0x1d36a4, gp[esi], gp[eax]);
        gp[eax] = gp[esi];
        finish(0x1d36a8, 4);
    }

    // 1E58E0. Select among graph-local or inherited animation variants.
    bool begin_variant() {
        push(0x1e58e0, gp[ecx]);
        push(0x1e58e1, gp[ebx]);
        push(0x1e58e2, gp[ebp]);
        gp[ebp] = read(0x1e58e3, slot(0x10));
        push(0x1e58e7, gp[edi]);
        gp[edi] = read(0x1e58e8, slot(0x1c));
        gp[edi] = flags.right(gp[edi], 16, 4, false);
        gp[ebx] = flags.logic(none, 4);
        flags.minus(gp[edi], gp[ebx], 2);
        if (flags.zf) return false;
        push(0x1e58fb, gp[esi]);
        gp[esi] = read(0x1e58fc, slot(0x20));
        if (!native_frame_descriptor_nodes::lookup(*this, gp[ebp], gp[esi], 0x1e5908)) {
            push(0x1e5900, gp[esi]);
            gp[edx] = gp[ebp];
            call(0x1e5903, 0x1e3150);
        }
        return true;
    }
    void return_missing() {
        {
            const Group pair{s.memory, slot(0x18), 8};
            gp[ecx] = field(pair, 0x1e5a35, 4);
            gp[eax] = field(pair, 0x1e5a39);
        }
        gp[edi] = pop(0x1e5a3d);
        gp[ebp] = pop(0x1e5a3e);
        write(0x1e5a3f, gp[eax], gp[ecx]);
        gp[ebx] = pop(0x1e5a41);
        gp[ecx] = pop(0x1e5a42);
        finish(0x1e5a43, 16);
    }
    bool has_alternates() {
        const Group pair{s.memory, gp[eax] + Word(offsetof(Animation, alias)), 4};
        flags.minus(field(pair, 0x1e5908, 0, 2), gp[ebx], 2);
        if (!flags.zf) return true;
        flags.minus(field(pair, 0x1e590e, 2, 2), gp[ebx], 2);
        return !flags.zf;
    }
    void find_owner() {
        word(eax, read(0x1e5918, slot(0x20), 2));
        flags.minus(gp[eax], gp[ebx], 2);
        write(0x1e5920, slot(0x18), gp[ebp]);
        if (!flags.zf) {
            gp[ecx] = widen16(gp[eax]);
            gp[edx] = gp[ebp];
            call(0x1e592b, 0x1e3270);
            write(0x1e5930, slot(0x18), gp[eax]);
        }
    }
    void resolve_alias() {
        push(0x1e5934, gp[esi]);
        gp[edi] = slot(0x14);
        gp[ebx] = gp[ebp];
        call(0x1e593b, 0x1e5880);
        gp[esi] = read(0x1e5940, gp[eax]);
        gp[edi] = flags.right(gp[esi], 16, 4, false);
        gp[eax] = widen16(gp[edi]);
        gp[ecx] = flags.logic(0, 4);
        flags.minus(gp[eax], none, 4);
        write(0x1e594f, slot(0x20), gp[esi]);
        if (!flags.zf) {
            gp[ecx] = read(0x1e5955, slot(0x18));
            gp[eax] = flags.product(gp[eax], sizeof(Animation));
            gp[eax] = flags.plus(gp[eax], read(0x1e595c, gp[ecx] + logic::graph_animations), 4);
            gp[ecx] = gp[eax];
        }
    }
    bool needs_draw() {
        s.xmm[0] = scalar(read(0x1e5961, animation::one));
        const bool draw = above(s.xmm[0], scalar(read(0x1e5969, gp[ecx] + offsetof(Animation, weight))));
        gp[eax] = gp[ecx];
        return draw;
    }
    bool draw_variant() {
        byte(edx, read(0x1e5975, slot(0x24), 1));
        this->test8(gp[edx]);
        gp[ebx] = read(0x1e597b, logic::seeds);
        const bool primary = !flags.zf;
        const Word seed = gp[ebx] + (primary ? 0 : 4);
        gp[edx] = read(primary ? 0x1e5983 : 0x1e59a0, seed);
        gp[edx] = flags.product(gp[edx], logic::multiplier);
        gp[edx] = flags.plus(gp[edx], logic::increment, 4);
        write(primary ? 0x1e5991 : 0x1e59af, seed, gp[edx]);
        gp[edx] = flags.right(gp[edx], 16, 4, false);
        write(primary ? 0x1e5996 : 0x1e59b5, slot(0x24), gp[edx]);

        // Preserve the x87 stack and status at every possible failure.
        // The single-precision spill happens before testing the next link.
        s.fp.push(static_cast<long double>(fp::si(read(primary ? 0x1e599a : 0x1e59b9, slot(0x24)))));
        this->test32(gp[edx]);
        if (flags.sf != flags.of)
            s.fp.st(0) = fp::add(s.fp.st(0), fp::ext(fp::f(read(0x1e59c1, logic::unsigned_correction))));
        flags.minus(read(0x1e59c7, gp[ecx] + offsetof(Animation, next), 2), none, 2);
        s.fp.st(0) = fp::mul(s.fp.st(0), fp::ext(fp::f(read(0x1e59cc, logic::random_unit))));
        write(0x1e59d2, slot(0x24), fp::u(fp::spill(s.fp.st(0))));
        s.fp.pop();
        if (flags.zf) return false;
        s.xmm[0] = scalar(read(0x1e59d8, slot(0x24)));
        return true;
    }
    bool below_draw() {
        s.xmm[1] = scalar(read(0x1e59e0, gp[eax] + offsetof(Animation, weight)));
        flags.scalar_compare(s.xmm[1], s.xmm[0], false);
        return flags.cf;
    }
    bool advance_variant() {
        word(eax, read(0x1e59ea, gp[eax] + offsetof(Animation, next), 2));
        word(edi, gp[eax]);
        gp[eax] = widen16(gp[eax]);
        gp[ecx] = flags.logic(0, 4);
        flags.minus(gp[eax], none, 4);
        write(0x1e59f9, slot(0x22), gp[edi], 2);
        if (!flags.zf) {
            gp[edx] = read(0x1e5a00, slot(0x18));
            gp[eax] = flags.product(gp[eax], sizeof(Animation));
            gp[eax] = flags.plus(gp[eax], read(0x1e5a07, gp[edx] + logic::graph_animations), 4);
            gp[ecx] = gp[eax];
        }
        flags.minus(read(0x1e5a0c, gp[ecx] + offsetof(Animation, next), 2), none, 2);
        gp[esi] = read(0x1e5a11, slot(0x20));
        gp[eax] = gp[ecx];
        return !flags.zf;
    }
    void require_resident() {
        flags.minus(gp[edi], none, 2);
        if (!flags.zf) {
            push(0x1e5a1f, gp[esi]);
            gp[edx] = gp[ebp];
            call(0x1e5a22, 0x1e5c80);
        }
    }
    void finish_variant() {
        gp[eax] = read(0x1e5a27, slot(0x1c));
        write(0x1e5a2b, gp[eax], gp[esi]);
        gp[esi] = pop(0x1e5a2d);
        gp[edi] = pop(0x1e5a2e);
        gp[ebp] = pop(0x1e5a2f);
        gp[ebx] = pop(0x1e5a30);
        gp[ecx] = pop(0x1e5a31);
        finish(0x1e5a32, 16);
    }

    // 1D4F80 and 1D5050 use the same four activity -> blend pairs.
    bool lookup_selector(Word compare_pc, Word match_pc, unsigned output) {
        const Group table{s.memory, logic::selectors, logic::selector_count * sizeof(Selector)};
        gp[eax] = flags.logic(0, 4);
        do {
            const Word row = gp[eax] * sizeof(Selector);
            flags.minus(gp[ecx], field(table, compare_pc, row), 4);
            if (flags.zf) {
                gp[output] = field(table, match_pc, row + offsetof(Selector, blend));
                return true;
            }
            gp[eax] = flags.increment(gp[eax], 4, false);
            flags.minus(gp[eax], logic::selector_count, 4);
        } while (flags.sf != flags.of);
        return false;
    }
    void begin_blend() {
        gp[esp] = flags.minus(gp[esp], 0x20, 4);
        push(0x1d4f83, gp[ebp]);
        gp[ebp] = read(0x1d4f84, slot(0x38));
        push(0x1d4f88, gp[esi]);
        push(0x1d4f89, gp[edi]);
        gp[edi] = flags.logic(none, 4);
        write(0x1d4f8d, slot(0x40), gp[edi], 2);
        write(0x1d4f92, slot(0x42), gp[edi], 2);
    }
    void find_selector() {
        if (!lookup_selector(0x1d4fa0, 0x1d5001, esi)) gp[esi] = gp[edi];
    }
    // Keep each branch's pop and output store order. The mapped-key
    // pointer can alias the argument reused for the selected handle.
    Word blend_return{};
    bool enable_selector() {
        byte(eax, read(0x1d4fb1, logic::policy, 1));
        this->test8(gp[eax]);
        write(0x1d4fb8, gp[ebp], gp[edi]);
        if (flags.zf) {
            gp[ecx] = read(0x1d5034, slot(0x40));
            gp[edi] = pop(0x1d5038);
            gp[esi] = pop(0x1d5039);
            gp[eax] = gp[ebx];
            write(0x1d503c, gp[ebx], gp[ecx]);
            blend_return = 0x1d5042;
            return false;
        }
        flags.minus(gp[esi], gp[edi], 4);
        if (!flags.zf) return true;
        gp[eax] = read(0x1d5023, slot(0x40));
        gp[edi] = pop(0x1d5027);
        gp[esi] = pop(0x1d5028);
        write(0x1d5029, gp[ebx], gp[eax]);
        gp[eax] = gp[ebx];
        blend_return = 0x1d5031;
        return false;
    }
    bool select_blend() {
        {
            const Group keys{s.memory, slot(0x38), 8};
            gp[ecx] = field(keys, 0x1d4fc1, 4);
            gp[edx] = field(keys, 0x1d4fc5);
        }
        gp[eax] = slot(0x40);
        push(0x1d4fcd, gp[eax]);
        gp[eax] = read(0x1d4fce, slot(0x38));
        push(0x1d4fd2, 0);
        push(0x1d4fd4, gp[esi]);
        push(0x1d4fd5, gp[ecx]);
        push(0x1d4fd6, gp[edx]);
        push(0x1d4fd7, gp[eax]);
        gp[eax] = read(0x1d4fd8, slot(0x48));
        gp[ecx] = slot(0x24);
        gp[edx] = slot(0x34);
        call(0x1d4fe4, 0x1d46a0);
        const bool found = result();
        gp[eax] = gp[ebx];
        return found;
    }
    void publish_blend() {
        gp[ecx] = read(0x1d4fef, slot(0x40));
        write(0x1d4ff3, gp[ebp], gp[esi]);
        gp[edi] = pop(0x1d4ff6);
        gp[esi] = pop(0x1d4ff7);
        write(0x1d4ff8, gp[ebx], gp[ecx]);
        blend_return = 0x1d4ffe;
    }
    void reject_blend() {
        write(0x1d500a, slot(0x40), gp[edi], 2);
        write(0x1d500f, slot(0x42), gp[edi], 2);
        gp[edx] = read(0x1d5014, slot(0x40));
        gp[edi] = pop(0x1d5018);
        gp[esi] = pop(0x1d5019);
        write(0x1d501a, gp[ebx], gp[edx]);
        blend_return = 0x1d5020;
    }
    void finish_blend() {
        gp[ebp] = pop(blend_return - 4);
        finish(blend_return, 20, 0x20);
    }

    // 1D5050. Initial lookup uses a possibly chained activity. The four
    // searches after it use the current activity loaded again each time.
    static constexpr Word manager_key(Word offset) { return offsetof(Manager, keys) + offset; }
    bool begin_transition() {
        gp[esp] = flags.minus(gp[esp], 0x24, 4);
        gp[eax] = read(0x1d5053, slot(0x34));
        write(0x1d5057, gp[eax], 0, 1);
        byte(eax, read(0x1d505a, logic::policy + 1, 1));
        push(0x1d505f, gp[esi]);
        gp[esi] = flags.logic(none, 4);
        this->test8(gp[eax]);
        write(0x1d5065, slot(0x14), gp[esi], 2);
        write(0x1d506a, slot(0x16), gp[esi], 2);
        return !flags.zf;
    }
    void disabled_transition() {
        gp[edx] = read(0x1d530f, slot(0x14));
        gp[eax] = read(0x1d5313, slot(0x2c));
        write(0x1d5317, gp[eax], gp[edx]);
        gp[esi] = pop(0x1d5319);
        finish(0x1d531d, 16, 0x24);
    }
    void choose_activity() {
        auto &x = s.xmm;
        x[0] = scalar(read(0x1d5075, gp[ebx] + offsetof(Manager, blend_weight)));
        x[0] = add_ss(x[0], scalar(read(0x1d507d, animation::frame_epsilon)));
        x[1] = _mm_setzero_ps();
        const auto negative = above(x[1], x[0]);
        gp[ecx] = read(0x1d508b, gp[ebx] + manager_key(offsetof(Keys, activity)));
        if (negative) x[0] = x[1];
        else {
            x[2] = scalar(read(0x1d5095, logic::blend_limit));
            if (above(x[0], x[2])) x[0] = x[2];
        }
        x[0] = mul_ss(x[0], scalar(read(0x1d50a5, logic::blend_scale)));
        if (above(x[1], x[0])) x[0] = x[1];
        else {
            x[1] = scalar(read(0x1d50b2, animation::one));
            if (above(x[0], x[1])) x[0] = x[1];
        }
        byte(eax, read(0x1d50c2, logic::policy, 1));
        if (result() && active(gp[ebx] + offsetof(Manager, blend), 0x1d50cb, 0x1d50d0) &&
            above(x[0], scalar(read(0x1d50d6, logic::blend_threshold))) &&
            lookup_selector(0x1d50e1, 0x1d50f2, eax)) {
            flags.minus(gp[eax], gp[esi], 4);
            if (!flags.zf) gp[ecx] = gp[eax];
        }
    }
    template<bool initial> void transition_search() {
        gp[ecx] = read(initial ? 0x1d5118 : 0x1d51ca, gp[ebx] + offsetof(Manager, graph));
        push(initial ? 0x1d511b : 0x1d51cd, gp[edx]);
        gp[edx] = read(initial ? 0x1d511c : 0x1d51ce, animation::tags);
        gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
        gp[eax] = slot(initial ? 0x4c : 0x48);
        push(initial ? 0x1d512c : 0x1d51de, gp[eax]);
        gp[ecx] = flags.shift(gp[ecx], 4, 4);
        gp[eax] = read(initial ? 0x1d5130 : 0x1d51e2, gp[ecx] + gp[edx] + 8);
        push(initial ? 0x1d5134 : 0x1d51e6, gp[eax]);
        gp[eax] = read(initial ? 0x1d5135 : 0x1d51e7, gp[ebx] + manager_key(offsetof(Keys, item_class)));
        call(initial ? 0x1d5138 : 0x1d51ea, 0x1e4b70);
    }
    void base_transition() {
        {
            const Group args{s.memory, slot(0x30), 8};
            gp[edx] = field(args, 0x1d50ff, 4);
            gp[eax] = field(args, 0x1d5103);
        }
        push(0x1d5107, gp[edi]);
        push(0x1d5108, 0);
        push(0x1d510a, gp[esi]);
        push(0x1d510b, gp[esi]);
        push(0x1d510c, gp[edx]);
        gp[edx] = read(0x1d510d, gp[ebx] + manager_key(offsetof(Keys, mode)));
        push(0x1d5110, gp[eax]);
        push(0x1d5111, gp[esi]);
        push(0x1d5112, gp[esi]);
        push(0x1d5113, gp[ecx]);
        gp[ecx] = read(0x1d5114, gp[ebx] + manager_key(offsetof(Keys, item)));
        push(0x1d5117, gp[ecx]);
        transition_search<true>();
    }
    bool has_channel() {
        flags.minus(read(0x1d513d, gp[ebx] + offsetof(Channel, animation), 2), gp[esi], 2);
        word(edi, gp[esi]);
        write(0x1d5144, slot(0x10), gp[esi], 2);
        write(0x1d5149, slot(0x12), gp[edi], 2);
        write(0x1d514e, slot(0x14), 0);
        if (!flags.zf) {
            gp[ecx] = read(0x1d5158, gp[ebx]);
            gp[edx] = read(0x1d515a, animation::tags);
            gp[eax] = read(0x1d5160, gp[ebx] + offsetof(Channel, child));
            gp[ecx] = flags.logic(gp[ecx] & 0xffff, 4);
            gp[ecx] = flags.shift(gp[ecx], 4, 4);
            gp[edx] = read(0x1d516c, gp[ecx] + gp[edx] + 8);
            if (!native_frame_descriptor_nodes::lookup(*this, gp[edx], gp[eax], 0x1d5176)) {
                push(0x1d5170, gp[eax]);
                call(0x1d5171, 0x1e3150);
            }
            write(0x1d5176, slot(0x14), gp[eax]);
        }
        gp[eax] = read(0x1d517a, slot(0x14));
        this->test32(gp[eax]);
        write(0x1d5180, slot(0xb), 0, 1);
        return !flags.zf;
    }
    // Once EBP is saved, this is the addressable search frame until
    // every requested pass has run. The child may rewrite any output.
    enum Search : Word {
        blocked = 0x0f, event_type = 0x10, selected = 0x14, descriptor = 0x18,
        candidate = 0x20, pass = 0x24, current_frame = 0x2c
    };
    void begin_passes() {
        s.xmm[0] = scalar(read(0x1d518b, gp[ebx] + offsetof(Channel, frame)));
        push(0x1d5190, gp[ebp]);
        write(0x1d5191, slot(pass), bits(s.xmm[0]));
        s.xmm[0] = scalar(read(0x1d5197, slot(pass)));
        gp[eax] = Word(_mm_cvttss_si32(s.xmm[0]));
        gp[ebp] = 1;
        write(0x1d51a6, slot(current_frame), gp[eax]);
        write(0x1d51aa, slot(pass), gp[ebp]);
    }
    bool pass_transition() {
        {
            const Group args{s.memory, slot(0x38), 8};
            gp[ecx] = field(args, 0x1d51b0, 4);
            gp[edx] = field(args, 0x1d51b4);
        }
        gp[eax] = read(0x1d51b8, gp[ebx] + manager_key(offsetof(Keys, activity)));
        push(0x1d51bb, gp[ebp]);
        push(0x1d51bc, gp[esi]);
        push(0x1d51bd, gp[esi]);
        push(0x1d51be, gp[ecx]);
        gp[ecx] = read(0x1d51bf, gp[ebx] + manager_key(offsetof(Keys, item)));
        push(0x1d51c2, gp[edx]);
        gp[edx] = read(0x1d51c3, gp[ebx] + manager_key(offsetof(Keys, mode)));
        push(0x1d51c6, gp[esi]);
        push(0x1d51c7, gp[esi]);
        push(0x1d51c8, gp[eax]);
        push(0x1d51c9, gp[ecx]);
        transition_search<false>();
        flags.minus(read(0x1d51ef, slot(candidate + 2), 2), gp[esi], 2);
        return !flags.zf;
    }
    void find_event() {
        flags.minus(gp[ebp], 1, 4);
        gp[edi] = 5;
        write(0x1d5202, slot(event_type), gp[edi]);
        if (!flags.zf) {
            for (Word index = 2; index <= 4; ++index) {
                flags.minus(gp[ebp], index, 4);
                if (flags.zf) {
                    gp[edi] = index + 4;
                    break;
                }
            }
        }
        if (flags.zf) write(0x1d522c, slot(event_type), gp[edi]);
        gp[eax] = read(0x1d5230, slot(descriptor));
        call(0x1d5234, 0x1e3090);
        gp[ebp] = widen16(gp[eax]);
        flags.minus(gp[ebp], gp[esi], 4);
        if (!flags.zf) gp[edi] = read(0x1d5240, slot(candidate));
    }
    bool unselected_event() {
        flags.minus(gp[ebp], gp[esi], 4);
        if (flags.zf) return false;
        flags.minus(read(0x1d5244, slot(selected + 2), 2), gp[esi], 2);
        return flags.zf;
    }
    bool in_window() {
        gp[eax] = read(0x1d524b, slot(current_frame));
        gp[eax] = flags.minus(gp[eax], gp[ebp], 4);
        flags.minus(gp[eax], 1, 4);
        write(0x1d5254, slot(blocked), 1, 1);
        if (flags.sf == flags.of) return false;
        flags.minus(gp[eax], Word(-3), 4);
        return !flags.zf && flags.sf == flags.of;
    }
    void select_event() { write(0x1d5260, slot(selected), gp[edi]); }
    void next_event() {
        gp[eax] = read(0x1d5266, slot(descriptor));
        gp[edx] = read(0x1d526a, gp[eax] + offsetof(Animation, event_count));
        gp[ecx] = flags.logic(0, 4);
        this->test32(gp[edx]);
        if (!flags.zf && flags.sf == flags.of) {
            gp[eax] = read(0x1d5273, gp[eax] + offsetof(Animation, events));
            do {
                gp[esi] = widen16(read(0x1d5276, gp[eax], 2));
                flags.minus(gp[esi], read(0x1d5279, slot(event_type)), 4);
                if (flags.zf) {
                    const Word address = gp[eax] + offsetof(Event, frame);
                    const Group event{s.memory, address, 2};
                    gp[esi] = widen16(field(event, 0x1d527f, 0, 2));
                    flags.minus(gp[esi], gp[ebp], 4);
                    if (!flags.zf && flags.sf == flags.of) {
                        word(eax, field(event, 0x1d52d3, 0, 2));
                        gp[esi] = flags.logic(none, 4);
                        gp[ebp] = widen16(gp[eax]);
                        return;
                    }
                }
                gp[ecx] = flags.increment(gp[ecx], 4, false);
                gp[eax] = flags.plus(gp[eax], sizeof(Event), 4);
                flags.minus(gp[ecx], gp[edx], 4);
            } while (flags.sf != flags.of);
            gp[esi] = flags.logic(none, 4);
        }
        gp[eax] = gp[esi];
        gp[ebp] = widen16(gp[eax]);
    }
    void restore_pass() { gp[ebp] = read(0x1d529b, slot(pass)); }
    bool next_pass() {
        gp[ebp] = flags.increment(gp[ebp], 4, false);
        flags.minus(gp[ebp], 4, 4);
        write(0x1d52a3, slot(pass), gp[ebp]);
        return flags.zf || flags.sf != flags.of;
    }
    void finish_passes() {
        word(edi, read(0x1d52ad, slot(selected + 2), 2));
        gp[ebp] = pop(0x1d52b2);
    }
    void publish_transition() {
        flags.minus(read(0x1d52b3, slot(0x26), 2), gp[esi], 2);
        const bool has_base = !flags.zf;
        flags.minus(gp[edi], gp[esi], 2);
        if (!flags.zf) {
            gp[ecx] = read(0x1d52e1, slot(0x10));
            gp[eax] = read(0x1d52e5, slot(0x30));
            gp[edi] = pop(0x1d52e9);
            write(0x1d52ea, gp[eax], gp[ecx]);
            gp[esi] = pop(0x1d52ec);
            finish(0x1d52f0, 16, 0x24);
        } else if (has_base) {
            gp[eax] = read(0x1d52bf, slot(0x24));
            gp[ecx] = read(0x1d52c3, slot(0x30));
            gp[edi] = pop(0x1d52c7);
            write(0x1d52c8, gp[ecx], gp[eax]);
            gp[eax] = gp[ecx];
            gp[esi] = pop(0x1d52cc);
            finish(0x1d52d0, 16, 0x24);
        } else {
            gp[eax] = read(0x1d52f3, slot(0x3c));
            byte(edx, read(0x1d52f7, slot(0xb), 1));
            gp[ecx] = read(0x1d52fb, slot(0x18));
            write(0x1d52ff, gp[eax], gp[edx], 1);
            gp[eax] = read(0x1d5301, slot(0x30));
            gp[edi] = pop(0x1d5305);
            write(0x1d5306, gp[eax], gp[ecx]);
            gp[esi] = pop(0x1d5308);
            finish(0x1d530c, 16, 0x24);
        }
    }
    void run() {
        if constexpr (entry == 0x1d3660) logic::manager_variant(*this);
        else if constexpr (entry == 0x1d4f80) logic::blend(*this);
        else if constexpr (entry == 0x1d5050) logic::transition(*this);
        else {
            static_assert(entry == 0x1e58e0);
            logic::random_variant(*this);
        }
    }
};

struct Summary : tick::Tally {
    std::atomic<std::uint64_t> hits{}, calls{}, resumed{};
    ~Summary() {
        std::fprintf(stderr, "TU1.5 animation queries verified %llu calls, %llu accesses, %llu stores, "
            "%llu children, %llu retained continuations\n", (unsigned long long)calls.load(),
            (unsigned long long)accesses.load(), (unsigned long long)stores.load(),
            (unsigned long long)children.load(), (unsigned long long)resumed.load());
    }
};
inline Summary &summary() { static Summary value; return value; }

template<Word entry, class State, class Replay, class Services>
Word query(State &s, Replay replay, Services services) {
    Word *cursor;
    if (reference() || !native_frame_animation::admissible(s, cursor, entry, last<entry>)) return none;
    using Query = Queries<entry, State, Services>;
    try {
        if (!verifying()) Query{s, cursor, nullptr, services}.run();
        else {
            auto &stats = summary();
            tick::execute(s, cursor, true, stats.hits, stats.calls, stats, replay,
                [&](State &v, Word *pc, tick::Trace<State> *trace) {
                    return Query{v, pc, trace, services};
                });
        }
        return 0;
    } catch (native_frame_animation::Resume resume) {
        if (verifying()) ++summary().resumed;
        return resume.pc;
    }
}
} // namespace halo2::native_frame_animation_queries
