#pragma once

#include "physics/runtime/native_tu15_frame_descriptor_nodes.hpp"
#include "physics/runtime/native_tu15_frame_animation_boundary.hpp"

namespace halo2::native_frame_animation {
inline __m128 scale_phase(__m128 frames, __m128 fraction) {
    return _mm_move_ss(frames, scalar(sse::multiply(bits(frames), bits(fraction))));
}
inline bool reference() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_ANIMATION");
        return p && *p;
    }();
    return enabled;
}
inline bool verifying() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_VERIFY_FRAME_ANIMATION");
        return p && *p;
    }();
    return enabled;
}

template<class State, class Services>
struct Request : Boundary<State, Services, 0x1d5320, 0x1d5788> {
    using Base = Boundary<State, Services, 0x1d5320, 0x1d5788>;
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

    // TU1.5's addressable locals and reused arguments. A child can change
    // any of these, so stack references are relative to the returned ESP.
    enum Slot : Word {
        cycles = 0x13, transition_handle = 0x14, selected_handle = 0x18,
        blend_handle = 0x1c, blend_key = 0x20, timed = 0x24,
        keys = 0x28, selected_keys = 0x38,
        mode_or_phase = 0x4c, class_or_blend = 0x50, item_or_answer = 0x54,
        options = 0x58, start_flags = 0x5c
    };
    Word manager() const { return gp[edi]; }
    void modify(Word site, Word address, Word mask, bool enable) {
        const auto value = read(site, address, 1);
        write(site, address, flags.logic(enable ? value | mask : value & ~mask, 1), 1);
    }
    // The generated scope enclosing this adapter has already read the
    // return address for the live animation symbol namespace.
    void begin() {
        gp[esp] = flags.minus(gp[esp], 0x38, 4);
        gp[edx] = read(0x1d5323, slot(0x40));
        push(0x1d5327, gp[ebx]);
        push(0x1d5328, gp[ebp]);
        gp[ebp] = read(0x1d5329, slot(0x4c));
        push(0x1d532d, gp[esi]);
        gp[esi] = gp[eax];
        gp[eax] = read(0x1d5330, slot(0x48));
        push(0x1d5334, gp[edi]);
        gp[edi] = gp[ecx];
        gp[ecx] = flags.logic(none, 4);
        write(0x1d533a, slot(keys + offsetof(Keys, mode)), gp[eax]);
        gp[eax] = read(0x1d533e, manager());
        flags.minus(gp[eax], none, 4);
        write(0x1d5342, slot(item_or_answer), 0, 1);
        write(0x1d5347, slot(selected_handle), 0xffff, 2);
        write(0x1d534c, slot(selected_handle + 2), 0xffff, 2);
        write(0x1d5351, slot(keys + offsetof(Keys, item_class)), gp[edx]);
        write(0x1d5355, slot(keys + offsetof(Keys, item)), gp[ebp]);
        write(0x1d5359, slot(keys + offsetof(Keys, activity)), gp[esi]);
        write(0x1d535d, slot(cycles), 1, 1);
        if (flags.zf) return;
        flags.minus(read(0x1d5364, manager() + offsetof(Channel, animation), 2), none, 2);
        if (flags.zf) return;
        gp[ecx] = read(0x1d536a, logic::tags);
        gp[edx] = read(0x1d5370, manager() + offsetof(Channel, child));
        const auto tag = flags.logic(native_object_update::handle_index(gp[eax]), 4);
        gp[eax] = flags.shift(tag, 4, 4);
        gp[eax] = read(0x1d537b, gp[eax] + gp[ecx] + 8);
        if (!native_frame_descriptor_nodes::lookup(*this, gp[eax], gp[edx], 0x1d5387)) {
            push(0x1d537f, gp[edx]);
            gp[edx] = gp[eax];
            call(0x1d5382, 0x1e3150);
        }
        const auto controls = read(0x1d5387, gp[eax] + logic::animation_flags, 1);
        byte(eax, flags.logic((~controls >> 1) & 1, 1));
        write(0x1d5390, slot(cycles), gp[eax] & 255, 1);
    }
    bool reset_requested() {
        gp[ebx] = read(0x1d5394, slot(options));
        return flags.logic(gp[ebx] & option::reset_before_selection, 1);
    }
    void reset_before_selection() {
        gp[eax] = manager();
        call(0x1d539f, 0x1d4e50);
    }
    bool select_animation() {
        {
            const Group arguments{s.memory, slot(mode_or_phase), 8};
            gp[ecx] = field(arguments, 0x1d53a4, 4);
            gp[edx] = field(arguments, 0x1d53a8);
        }
        modify(0x1d53ac, manager() + offsetof(Manager, transition_flags), 1, false);
        gp[eax] = slot(selected_handle);
        push(0x1d53b4, gp[eax]);
        push(0x1d53b5, gp[ebx]);
        push(0x1d53b6, gp[esi]);
        push(0x1d53b7, gp[ebp]);
        push(0x1d53b8, gp[ecx]);
        push(0x1d53b9, gp[edx]);
        gp[ecx] = slot(selected_keys + 24);
        gp[edx] = slot(keys + 24);
        gp[eax] = manager();
        call(0x1d53c4, 0x1d46a0);
        const bool chosen = result();
        gp[ebp] = read(0x1d53cb, slot(keys + offsetof(Keys, activity)));
        if (!chosen) return false;
        gp[esi] = flags.logic(none, 4);
        flags.minus(read(0x1d53d8, slot(selected_handle + 2), 2), gp[esi], 2);
        if (flags.zf) return false;
        return flags.logic(gp[ebx] & option::skip_start, 1) == 0;
    }

    void query_transition() {
        gp[ecx] = read(0x1d5400, slot(keys));
        gp[eax] = slot(class_or_blend);
        push(0x1d5408, gp[eax]);
        push(0x1d5409, gp[ebp]);
        push(0x1d540a, gp[ecx]);
        gp[edx] = slot(0x58);
        push(0x1d540f, gp[edx]);
        gp[ebx] = manager();
        call(0x1d5412, 0x1d5050);
        byte(ecx, read(0x1d5417, manager() + offsetof(Manager, flags), 1));
        gp[eax] = read(0x1d541a, gp[eax]);
        byte(edx, read(0x1d541c, slot(class_or_blend), 1));
        byte(ecx, flags.logic(~gp[ecx] & 1, 1));
        write(0x1d5425, slot(transition_handle), gp[eax]);
        gp[eax] = read(0x1d5429, manager());
        byte(edx, flags.logic(gp[edx] & gp[ecx] & 255, 1));
        flags.minus(gp[eax], gp[esi], 4);
        write(0x1d542f, slot(class_or_blend), gp[edx] & 255, 1);
        bool playing = false;
        if (!flags.zf) {
            flags.minus(read(0x1d5435, manager() + offsetof(Channel, animation), 2), gp[esi], 2);
            if (!flags.zf) {
                gp[eax] = manager();
                call(0x1d543d, 0xe8d50);
                playing = !result();
            }
        }
        gp[eax] = playing ? 1 : flags.logic(0, 4);
        {
            const Group controls{s.memory, slot(options), sizeof(Word)};
            gp[edx] = field(controls, 0x1d544f);
            gp[ebx] = field(controls, 0x1d5453);
        }
        gp[edx] = flags.right(gp[edx], 10, 4, false);
        byte(edx, flags.logic(gp[edx] & gp[eax] & 255, 1));
        byte(eax, read(0x1d545c, slot(class_or_blend), 1));
        byte(edx, flags.logic(gp[edx] & 1, 1));
        byte(eax, flags.logic(gp[eax] & gp[edx] & 255, 1));
        write(0x1d5465, slot(class_or_blend), gp[eax] & 255, 1);
    }
    bool select_transition() {
        const bool skip = flags.logic((gp[ebx] & option::skip_transition) >> 8, 1);
        write(0x1d53ef, slot(transition_handle), gp[esi] & 0xffff, 2);
        write(0x1d53f4, slot(transition_handle + 2), gp[esi] & 0xffff, 2);
        write(0x1d53f9, slot(class_or_blend), 0, 1);
        if (!skip) query_transition();
        const bool blend = !skip && !flags.zf;
        modify(blend ? 0x1d546b : 0x1d5471, manager() + offsetof(Manager, transition_flags), 1, blend);
        flags.minus(read(0x1d5475, slot(transition_handle + 2), 2), gp[esi], 2);
        if (!flags.zf) return true;
        byte(eax, read(0x1d547c, slot(class_or_blend), 1));
        return !result();
    }

    // Capture the old channel's clamped phase, optionally reversed.
    // The literal just below the frame count is loaded from the live bank.
    Word frames(Word site) {
        return native_object_update::widen16(read(site, gp[eax] + logic::frame_count, 2));
    }
    void capture_phase() {
        auto &x = s.xmm;
        x[0] = _mm_setzero_ps();
        gp[eax] = flags.logic(gp[ebx] & option::sync_phase, 4);
        write(0x1d5490, slot(mode_or_phase), 0);
        write(0x1d5496, slot(timed), gp[eax]);
        if (flags.zf && !flags.logic(gp[ebx] & option::reverse_phase, 1)) return;
        if (!active(manager(), 0x1d54a5, 0x1d54a9)) return;
        gp[ecx] = manager();
        call(0x1d54b1, 0xb8780);
        gp[eax] = frames(0x1d54b6);
        x[0] = scalar(read(0x1d54ba, manager() + offsetof(Channel, frame)));
        x[1] = _mm_cvtsi32_ss(x[1], std::int32_t(gp[eax]));
        {
            const Group constants{s.memory, logic::zero, 8};
            x[1] = _mm_sub_ss(x[1], scalar(field(constants, 0x1d54c3, 4)));
            if (!above(x[1], scalar(field(constants, 0x1d54cb)))) return;
        }
        x[2] = _mm_setzero_ps();
        if (above(x[2], x[0])) x[0] = x[2];
        else if (above(x[0], x[1])) x[0] = x[1];
        const bool reverse = flags.logic(gp[ebx] & option::reverse_phase, 1);
        x[0] = _mm_div_ss(x[0], x[1]);
        x[1] = scalar(read(0x1d54f0, logic::one));
        write(0x1d54f8, slot(mode_or_phase), bits(x[0]));
        if (reverse) {
            x[3] = _mm_sub_ss(x[1], x[0]);
            write(0x1d5507, slot(mode_or_phase), bits(x[3]));
            x[0] = x[3];
        }
        if (above(x[2], x[0])) write(0x1d5515, slot(mode_or_phase), bits(x[2]));
        else if (above(x[0], x[1])) write(0x1d5522, slot(mode_or_phase), bits(x[1]));
    }

    void select_blend() {
        const bool skip = flags.logic((gp[ebx] & option::skip_blend) >> 8, 1);
        write(0x1d552b, slot(blend_handle), gp[esi] & 0xffff, 2);
        write(0x1d5530, slot(blend_handle + 2), gp[esi] & 0xffff, 2);
        write(0x1d5535, slot(blend_key), gp[esi]);
        if (skip) return;
        {
            const Group item{s.memory, slot(keys + offsetof(Keys, item_class)), 8};
            gp[edx] = field(item, 0x1d553b, 4);
            gp[eax] = field(item, 0x1d553f);
        }
        gp[ecx] = slot(blend_key);
        push(0x1d5547, gp[ecx]);
        gp[ecx] = read(0x1d5548, slot(keys + 4));
        push(0x1d554c, gp[edx]);
        push(0x1d554d, gp[eax]);
        push(0x1d554e, gp[ecx]);
        push(0x1d554f, manager());
        gp[ecx] = gp[ebp];
        gp[ebx] = slot(class_or_blend + 20);
        call(0x1d5556, 0x1d4f80);
        gp[edx] = read(0x1d555b, gp[eax]);
        write(0x1d555d, slot(blend_handle), gp[edx]);
    }
    bool start_primary() {
        gp[eax] = manager();
        call(0x1d5563, 0x1d4e50);
        gp[eax] = read(0x1d5568, slot(selected_keys + offsetof(Keys, activity)));
        gp[ecx] = read(0x1d556c, slot(selected_handle));
        gp[ebx] = read(0x1d5570, slot(start_flags));
        push(0x1d5574, 0);
        push(0x1d5576, gp[esi]);
        push(0x1d5577, gp[esi]);
        push(0x1d5578, gp[eax]);
        push(0x1d5579, gp[ecx]);
        push(0x1d557a, manager());
        gp[eax] = manager();
        call(0x1d557d, 0x1d36c0);
        if (!result()) return false;
        gp[esi] = manager();
        write(0x1d558c, slot(item_or_answer), 1, 1);
        return true;
    }
    void start_transition() {
        call(0x1d5591, 0x1cf5b0);
        byte(eax, flags.logic(gp[eax] & read(0x1d5596, slot(cycles), 1), 1));
        write(0x1d559a, slot(class_or_blend), gp[eax] & 255, 1);
        gp[eax] = none;
        flags.minus(read(0x1d55a3, slot(transition_handle + 2), 2), none, 2);
        if (flags.zf) return;
        flags.minus(read(0x1d55aa, manager() + offsetof(Manager, graph)), none, 4);
        gp[ebx] = manager() + offsetof(Manager, transition);
        if (flags.zf) return;
        gp[edx] = read(0x1d55b2, slot(transition_handle));
        push(0x1d55b6, gp[edx]);
        gp[esi] = slot(start_flags + 4);
        call(0x1d55bb, 0x1d3660);
        gp[eax] = read(0x1d55c0, gp[eax]);
        gp[ecx] = read(0x1d55c2, manager() + offsetof(Manager, graph));
        push(0x1d55c5, 3);
        push(0x1d55c7, none);
        push(0x1d55c9, none);
        push(0x1d55cb, gp[ebp]);
        push(0x1d55cc, gp[eax]);
        gp[edx] = 0x15;
        gp[eax] = gp[ebx];
        call(0x1d55d4, 0x1ce720);
        if (!result()) return;
        push(0x1d55dd, 0);
        gp[eax] = gp[ebx];
        call(0x1d55e1, 0x1ce810);
        if (flags.logic(read(0x1d55e6, manager() + offsetof(Channel, controls), 1) & 1, 1))
            modify(0x1d55ec, manager() + offsetof(Channel, state), 1, true);
        gp[esi] = gp[ebx];
        call(0x1d55f2, 0x1cf5b0);
        const auto blend = flags.logic(read(0x1d55f7, slot(class_or_blend), 1) & gp[eax], 1);
        write(0x1d55f7, slot(class_or_blend), blend, 1);
        if (blend) {
            gp[ebx] = manager();
            call(0x1d55ff, 0x1d62c0);
        }
    }
    void restore_phase() {
        gp[eax] = manager() + offsetof(Manager, transition);
        call(0x1d5607, 0xb8760);
        if (result()) return;
        gp[eax] = read(0x1d5610, slot(timed));
        this->test32(gp[eax]);
        if (flags.zf && !flags.logic(read(0x1d5618, slot(options), 1) & option::reverse_phase, 1)) return;
        auto &phase = s.xmm[0];
        phase = scalar(read(0x1d561f, slot(mode_or_phase)));
        if (!above(phase, scalar(read(0x1d5625, logic::zero)))) return;
        gp[ecx] = manager();
        call(0x1d5630, 0xb8780);
        gp[eax] = frames(0x1d5635);
        phase = _mm_cvtsi32_ss(phase, std::int32_t(gp[eax]));
        phase = _mm_sub_ss(phase, scalar(read(0x1d563d, logic::frame_epsilon)));
        phase = scale_phase(phase, scalar(read(0x1d5645, slot(mode_or_phase))));
        push(0x1d564b, gp[ecx]);
        gp[eax] = manager();
        write(0x1d564e, gp[esp], bits(phase));
        call(0x1d5653, 0x1ce810);
    }
    void start_blend() {
        byte(eax, read(0x1d5658, slot(class_or_blend), 1));
        const bool blend = result();
        modify(blend ? 0x1d5666 : 0x1d5660, manager() + offsetof(Manager, flags), 0x10, !blend);
        flags.minus(read(0x1d566a, slot(blend_handle + 2), 2), none, 2);
        if (!flags.zf) {
            gp[ecx] = read(0x1d5672, manager() + offsetof(Manager, graph));
            flags.minus(gp[ecx], none, 4);
            if (!flags.zf) {
                {
                    const Group handle{s.memory, slot(blend_handle), 8};
                    gp[edx] = field(handle, 0x1d567a, 4);
                    gp[eax] = field(handle, 0x1d567e);
                }
                push(0x1d5682, 0);
                push(0x1d5684, none);
                push(0x1d5686, none);
                push(0x1d5688, gp[edx]);
                push(0x1d5689, gp[eax]);
                gp[eax] = manager() + offsetof(Manager, blend);
                gp[edx] = 0x3c0;
                call(0x1d5692, 0x1ce720);
                if (result()) {
                    s.xmm[0] = _mm_setzero_ps();
                    write(0x1d569e, manager() + offsetof(Manager, blend_weight), 0);
                }
            }
        }
        modify(0x1d56a6, manager() + offsetof(Manager, flags), 1, false);
    }

    void reload_options() { gp[ebx] = read(0x1d577a, slot(options)); }
    bool keep_keys_on_failure() { return flags.logic(gp[ebx] & option::keep_keys, 1); }
    void accept() { write(0x1d5783, slot(item_or_answer), 1, 1); }

    // Each of the three mode keys is compared, including the later ones
    // when the first differs. The activity key is stored unconditionally
    // and does not by itself trigger a prefetch.
    void compare_keys() {
        constexpr Word bytes = offsetof(Keys, activity);
        Group current{s.memory, manager() + Word(offsetof(Manager, keys)), bytes};
        Group proposed{s.memory, slot(keys), bytes};
        if (current.bytes.empty() || proposed.bytes.empty()) {
            current.bytes = {};
            proposed.bytes = {};
        }
        gp[ebp] = field(current, 0x1d56aa, offsetof(Keys, mode));
        gp[esi] = field(proposed, 0x1d56ad, offsetof(Keys, mode));
        gp[ebx] = field(current, 0x1d56b1, offsetof(Keys, item_class));
        gp[edx] = field(proposed, 0x1d56b4, offsetof(Keys, item_class));
        flags.minus(gp[ebp], gp[esi], 4);
        gp[ebp] = field(current, 0x1d56ba, offsetof(Keys, item));
        gp[eax] = current.base;
        byte(ecx, !flags.zf);
        flags.minus(gp[ebx], gp[edx], 4);
        gp[ebx] = field(proposed, 0x1d56c5, offsetof(Keys, item));
        byte(edx, !flags.zf);
        flags.minus(gp[ebp], gp[ebx], 4);
        gp[ebp] = gp[eax];
    }
    void prefetch() {
        gp[ecx] = read(0x1d56f7, manager() + offsetof(Manager, graph));
        gp[esi] = flags.logic(none, 4);
        flags.minus(gp[ecx], gp[esi], 4);
        if (flags.zf || flags.logic(read(0x1d5701, manager() + offsetof(Manager, flags), 1) & 1, 1)) return;
        {
            const Group current{s.memory, gp[eax], offsetof(Keys, activity)};
            gp[eax] = field(current, 0x1d5707, offsetof(Keys, mode));
            gp[edx] = field(current, 0x1d5709, offsetof(Keys, item));
            gp[ecx] = field(current, 0x1d570c, offsetof(Keys, item_class));
        }
        push(0x1d570f, 1);
        push(0x1d5711, 1);
        push(0x1d5713, gp[eax]);
        call(0x1d5714, 0x1d6430);
    }
    void release(Word channel, Word controls_pc, Word write_pc) {
        if (flags.logic(read(controls_pc, channel + offsetof(Channel, controls), 1) & 1, 1)) {
            const Word state = channel + offsetof(Channel, state);
            const Word next = flags.logic(read(write_pc, state, 1) & gp[eax], 1);
            write(write_pc, state, next, 1);
        }
    }
    void release_holds() {
        const auto transition = manager() + Word(offsetof(Manager, transition));
        if (active(transition, 0x1d5719, 0x1d571e)) return;
        // The graph and handle are tested again around the optional
        // update. An adapter can return a different channel on a later read.
        flags.minus(read(0x1d5724, transition), gp[esi], 4);
        byte(eax, 0xfe);
        if (!flags.zf) {
            flags.minus(read(0x1d572b, transition + offsetof(Channel, animation), 2), gp[esi], 2);
            if (!flags.zf) release(transition, 0x1d5731, 0x1d5737);
            if (active(transition, 0x1d573a, 0x1d573f)) return;
        }
        if (active(manager(), 0x1d5745, 0x1d5749)) release(manager(), 0x1d574f, 0x1d5755);
        const auto blend = manager() + Word(offsetof(Manager, blend));
        if (active(blend, 0x1d5758, 0x1d575d)) release(blend, 0x1d5763, 0x1d5769);
    }
    void publish_keys() {
        compare_keys();
        write(0x1d56d0, gp[ebp], gp[esi]);
        gp[esi] = read(0x1d56d3, slot(keys + offsetof(Keys, item_class)));
        write(0x1d56d7, gp[ebp] + offsetof(Keys, item_class), gp[esi]);
        gp[esi] = read(0x1d56da, slot(keys + offsetof(Keys, item)));
        write(0x1d56de, gp[ebp] + offsetof(Keys, item), gp[esi]);
        gp[esi] = read(0x1d56e1, slot(keys + offsetof(Keys, activity)));
        byte(ebx, !flags.zf);
        this->test8(gp[ecx]);
        write(0x1d56ea, gp[ebp] + offsetof(Keys, activity), gp[esi]);
        if (flags.zf) this->test8(gp[edx]);
        if (flags.zf) this->test8(gp[ebx]);
        if (flags.zf) return;
        prefetch();
        release_holds();
    }
    void finish() {
        byte(eax, read(0x1d576c, slot(item_or_answer), 1));
        gp[edi] = pop(0x1d5770);
        gp[esi] = pop(0x1d5771);
        gp[ebp] = pop(0x1d5772);
        gp[ebx] = pop(0x1d5773);
        gp[esp] = flags.plus(gp[esp], 0x38, 4);
        pop(0x1d5777);
        gp[esp] += 20;
    }
    void run() { logic::set_state(*this); }
};

struct Summary : tick::Tally {
    std::atomic<std::uint64_t> hits{}, calls{}, resumed{};
    ~Summary() {
        std::fprintf(stderr, "TU1.5 frame animation verified %llu calls, %llu accesses, %llu stores, "
            "%llu children, %llu retained continuations\n", (unsigned long long)calls.load(),
            (unsigned long long)accesses.load(), (unsigned long long)stores.load(),
            (unsigned long long)children.load(), (unsigned long long)resumed.load());
    }
};
inline Summary &summary() { static Summary value; return value; }

template<class State, class Replay, class Services>
Word set_state(State &s, Replay replay, Services services) {
    Word *cursor;
    if (reference() || !admissible(s, cursor, 0x1d5320, 0x1d5788)) return none;
    try {
        if (!verifying()) {
            Request<State, Services>{s, cursor, nullptr, services}.run();
        } else {
            auto &stats = summary();
            tick::execute(s, cursor, true, stats.hits, stats.calls, stats, replay,
                [&](State &v, Word *pc, tick::Trace<State> *trace) {
                    return Request<State, Services>{v, pc, trace, services};
                });
        }
        return 0;
    } catch (Resume resume) {
        if (verifying()) ++summary().resumed;
        return resume.pc;
    }
}
} // namespace halo2::native_frame_animation
