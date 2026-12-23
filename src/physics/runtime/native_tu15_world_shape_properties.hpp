#pragma once

#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include <cstdlib>

namespace halo2::native_world_shape_properties {

using native_tu15_contact::Word;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
template<class State> using Frame = native_tu15_contact::Frame<State, 0x3a70u>;

template<class State>
bool enabled(const State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WORLD_SHAPE_PROPERTIES");
        return value && *value && *value != '0';
    }();
    return !reference && state.image == SourcePhysicsContactImage::TitleUpdate15;
}

struct ScanSites {
    std::uint32_t compare_key;
    std::uint32_t branch_to_hit;
    std::uint32_t increment_index;
    std::uint32_t advance_record;
    std::uint32_t compare_count;
    std::uint32_t branch_to_next;
};

template<class State>
bool find(Frame<State> &frame, const ScanSites &site,
          unsigned index, unsigned count, std::uint32_t key) {
    using physics_step_detail::r;
    auto &g = frame.gp;
    auto &flags = frame.flags;
    do {
        frame.at(site.compare_key);
        flags.minus(r(frame.s.memory,g[edx]),key,4u);
        frame.at(site.branch_to_hit);
        if (flags.zf) return true;
        frame.at(site.increment_index);
        g[index] = flags.increment(g[index],4u,false);
        frame.at(site.advance_record);
        g[edx] = flags.plus(g[edx],8u,4u);
        frame.at(site.compare_count);
        flags.minus(g[index],g[count],4u);
        frame.at(site.branch_to_next);
    } while (flags.sf != flags.of);
    return false;
}

template<class State>
void scan(State &state) {
    using physics_step_detail::r;
    using physics_step_detail::w;

    Frame<State> frame{state};
    auto &g = frame.gp;
    auto &flags = frame.flags;
    auto &memory = state.memory;
    const auto has_records = [&] { return !flags.zf && flags.sf == flags.of; };

    frame.at(0x281890u);
    g[esp] = flags.minus(g[esp],0x68u,4u);
    frame.push(0x281893u,g[ebx]);
    frame.push(0x281894u,g[ebp]);
    frame.push(0x281895u,g[esi]);
    frame.at(0x281896u);
    g[esi] = r(memory,g[esp]+0x94u);
    frame.at(0x28189du);
    g[eax] = r(memory,g[esi]+0x34u);
    frame.at(0x2818a0u);
    g[ebp] = flags.logic(0u,4u);
    frame.at(0x2818a2u);
    g[ecx] = flags.logic(0u,4u);
    frame.at(0x2818a4u);
    flags.minus(g[eax],g[ebp],4u);
    frame.push(0x2818a6u,g[edi]);
    frame.at(0x2818a7u);
    bool found = false;
    if (has_records()) {
        frame.at(0x2818a9u);
        g[edi] = r(memory,g[esi]+0x30u);
        frame.at(0x2818acu);
        g[edx] = g[edi];
        frame.at(0x2818aeu);
        found = find(frame,{0x2818b0u,0x2818b6u,0x2818bcu,0x2818bdu,0x2818c0u,0x2818c2u},ecx,eax,0x2001u);
    }
    if (found) {
        frame.at(0x281b70u);
        g[ecx] = r(memory,g[edi]+g[ecx]*8u+4u);
        frame.at(0x281b74u);
        w(memory,state.observe,frame.pc(0x281b74u),g[esp]+0x10u,4u,g[ecx]);
        frame.at(0x281b78u);
    } else {
        frame.at(0x2818c4u);
        w(memory,state.observe,frame.pc(0x2818c4u),g[esp]+0x10u,4u,g[ebp]);
    }

    frame.at(0x2818c8u);
    g[ecx] = flags.logic(0u,4u);
    frame.at(0x2818cau);
    flags.minus(g[eax],g[ebp],4u);
    frame.at(0x2818ccu);
    found = false;
    if (has_records()) {
        frame.at(0x2818ceu);
        g[esi] = r(memory,g[esi]+0x30u);
        frame.at(0x2818d1u);
        g[edx] = g[esi];
        found = find(frame,{0x2818d3u,0x2818d9u,0x2818dfu,0x2818e0u,0x2818e3u,0x2818e5u},ecx,eax,0x2002u);
    }
    if (found) {
        frame.at(0x281b7du);
        g[edx] = r(memory,g[esi]+g[ecx]*8u+4u);
        frame.at(0x281b81u);
        w(memory,state.observe,frame.pc(0x281b81u),g[esp]+0x34u,4u,g[edx]);
        frame.at(0x281b85u);
    } else {
        frame.at(0x2818e7u);
        w(memory,state.observe,frame.pc(0x2818e7u),g[esp]+0x34u,4u,g[ebp]);
    }

    frame.at(0x2818ebu);
    g[edi] = r(memory,g[esp]+0x9cu);
    frame.at(0x2818f2u);
    g[ecx] = r(memory,g[edi]+0x34u);
    frame.at(0x2818f5u);
    g[eax] = flags.logic(0u,4u);
    frame.at(0x2818f7u);
    flags.minus(g[ecx],g[ebp],4u);
    frame.at(0x2818f9u);
    found = false;
    if (has_records()) {
        frame.at(0x2818fbu);
        g[esi] = r(memory,g[edi]+0x30u);
        frame.at(0x2818feu);
        g[edx] = g[esi];
        found = find(frame,{0x281900u,0x281906u,0x28190cu,0x28190du,0x281910u,0x281912u},eax,ecx,0x2001u);
    }
    if (found) {
        frame.at(0x281b8au);
        g[ebx] = r(memory,g[esi]+g[eax]*8u+4u);
        frame.at(0x281b8eu);
    } else {
        frame.at(0x281914u);
        g[ebx] = flags.logic(0u,4u);
    }

    frame.at(0x281916u);
    g[eax] = flags.logic(0u,4u);
    frame.at(0x281918u);
    flags.minus(g[ecx],g[ebp],4u);
    frame.at(0x28191au);
    found = false;
    if (has_records()) {
        frame.at(0x28191cu);
        g[esi] = r(memory,g[edi]+0x30u);
        frame.at(0x28191fu);
        g[edx] = g[esi];
        found = find(frame,{0x281921u,0x281927u,0x28192du,0x28192eu,0x281931u,0x281933u},eax,ecx,0x2002u);
    }
    if (found) {
        frame.at(0x281b93u);
        g[eax] = r(memory,g[esi]+g[eax]*8u+4u);
        frame.at(0x281b97u);
        w(memory,state.observe,frame.pc(0x281b97u),g[esp]+0x30u,4u,g[eax]);
        frame.at(0x281b9bu);
    } else {
        frame.at(0x281935u);
        w(memory,state.observe,frame.pc(0x281935u),g[esp]+0x30u,4u,g[ebp]);
    }
}

// Contact material creation is a continuation of scan(). Its child calls
// still use the original World entry points and stack conventions.
template<class State> struct Children {
    using Child = void (*)(State &);
    Child pair;
    void (*dispatch)(State &, Word, Word, bool);
    Child material, allocate, surface, initialize, build, search;
    Child eligible, reserve, admit, insert, release;
};

template<class State> struct Material : Frame<State> {
    using Frame<State>::s;
    using Frame<State>::gp;
    using Frame<State>::flags;
    using Frame<State>::at;
    using Frame<State>::pc;
    using Frame<State>::read;
    using Frame<State>::store;
    using Frame<State>::push;
    using Frame<State>::pop;
    using Frame<State>::finish;
    const Children<State> &child;
    Word &a = gp[eax], &c = gp[ecx], &d = gp[edx], &b = gp[ebx];
    Word &sp = gp[esp], &bp = gp[ebp], &si = gp[esi], &di = gp[edi];

    bool resolve() {
        si = read(0x281939, sp + 0x10);
        c = read(0x28193d, 0x52be5c);
        c = read(0x281943, c + 0x44);
        at(0x281946); si = flags.logic(si & 0xffff, 4);
        at(0x28194c); si *= 5;
        at(0x28194f); si = flags.shift(si, 5, 4);
        d = read(0x281952, si + c + 4);
        at(0x281956); si = flags.plus(si, c, 4);
        at(0x281958); d = flags.right(d, 12, 4, false);
        at(0x28195b); a = flags.logic(~0u, 4);
        at(0x28195e); flags.logic(d & 1u, 1);
        at(0x281961); if (!flags.zf) return false;
        at(0x281967); bp = flags.logic(~0u, 4);
        at(0x28196a); flags.minus(b, bp, 4);
        at(0x28196c);
        if (!flags.zf) {
            at(0x281ba0); a = b;
            at(0x281ba2); a = flags.logic(a & 0xffff, 4);
            at(0x281ba7); a *= 5;
            at(0x281baa); a = flags.shift(a, 5, 4);
            at(0x281bad); a = flags.plus(a, c, 4);
            store(0x281baf, sp + 0x1c, 4, a);
            at(0x281bb3);
            if (!flags.zf) {
                c = read(0x281bb9, a + 8);
                store(0x281bbc, sp + 0x2c, 4, c);
                at(0x281bc0);
                return true;
            }
        } else {
            store(0x281972, sp + 0x1c, 4, 0);
        }
        store(0x28197a, sp + 0x2c, 4, bp);
        return true;
    }

    void evaluate() {
        using namespace physics_world_runtime_detail;
        s.set(eax, read(0x28197e, 0x55d728, 2), 2, 0);
        d = read(0x281984, sp + 0x10);
        s.xmm[0] = _mm_set_ss(f(read(0x281988, 0x46a0d0)));
        push(0x281990, b);
        push(0x281991, d);
        store(0x281992, sp + 0x20, 2, a & 0xffff);
        store(0x281997, sp + 0x1c, 2, a & 0xffff);
        a = read(0x28199c, sp + 0x9c);
        push(0x2819a3, a);
        at(0x2819a4); c = sp + 0x2c;
        push(0x2819a8, c);
        at(0x2819a9); d = sp + 0x34;
        store(0x2819ad, sp + 0x34, 4, u(_mm_cvtss_f32(s.xmm[0])));
        at(0x2819b3); s.xmm[0] = _mm_setzero_ps();
        push(0x2819b6, d);
        d = read(0x2819b7, sp + 0xa4);
        at(0x2819be); c = sp + 0x28;
        at(0x2819c2); a = sp + 0x2c;
        store(0x2819c6, sp + 0x3c, 1, 0);
        at(0x2819cb); di = bp;
        store(0x2819cd, sp + 0x34, 4, u(_mm_cvtss_f32(s.xmm[0])));
        push(0x2819d3, 0x2819d8); child.pair(s);
        a = read(0x2819d8, sp + 0xa0);
        c = read(0x2819df, a);
        d = read(0x2819e1, c);
        this->indirect(0x2819e3, 0x2819e6, d + 0x14, child.dispatch);
        at(0x2819e6); flags.minus(a, 0x18, 4);
        at(0x2819e9);
        if (flags.zf) {
            a = read(0x2819eb, sp + 0xa0);
            a = read(0x2819f2, a);
            s.set(ecx, read(0x2819f4, a + 0x1a, 1), 1, 0);
            di = read(0x2819f7, a + 0x10);
            store(0x2819fa, sp + 0x28, 1, c & 255u);
        }
        d = read(0x2819fe, sp + 0x94);
        push(0x281a05, 0x281a0a); child.material(s);
    }

    // The caller consumes both the return word and the stable argument
    // slots immediately after each callee. Keep the original push order.
    void allocate() {
        flags.logic(read(0x281a0a, si + 4, 1) & 1u, 1);
        at(0x281a0e); if (flags.zf) return;
        d = read(0x281a10, sp + 0x14);
        c = read(0x281a14, sp + 0x18);
        push(0x281a18, d);
        d = read(0x281a19, sp + 0x24);
        push(0x281a1d, c);
        c = read(0x281a1e, sp + 0x2c);
        push(0x281a22, d);
        d = read(0x281a23, sp + 0xa8);
        push(0x281a2a, c);
        c = read(0x281a2b, sp + 0xa8);
        push(0x281a32, d);
        d = read(0x281a33, sp + 0x3c);
        push(0x281a37, c);
        c = read(0x281a38, sp + 0x44);
        push(0x281a3c, d);
        d = read(0x281a3d, sp + 0xa0);
        push(0x281a44, c);
        push(0x281a45, di);
        push(0x281a46, a);
        a = read(0x281a47, sp + 0xb4);
        push(0x281a4e, d);
        push(0x281a4f, a);
        push(0x281a50, si);
        push(0x281a51, 0x281a56); child.allocate(s);
        at(0x281a56); bp = a;
    }

    void initialize() {
        d = read(0x281a61, si + 0x88);
        at(0x281a67); c = bp * 9;
        at(0x281a6b); di = d + c * 8;
        c = read(0x281a6e, sp + 0x98);
        push(0x281a75, 0x281a7a); child.surface(s);
        c = read(0x281a7a, sp + 0x80);
        push(0x281a81, a);
        a = read(0x281a82, sp + 0x14);
        push(0x281a86, a);
        a = read(0x281a87, sp + 0x90);
        push(0x281a8e, c);
        push(0x281a8f, 1);
        at(0x281a91); c = di;
        push(0x281a93, 0x281a98); child.initialize(s);
        push(0x281a98, 0);
        at(0x281a9a); a = flags.logic(~0u, 4);
        push(0x281a9d, a);
        store(0x281a9e, sp + 0x4c, 2, a & 0xffff);
        store(0x281aa3, sp + 0x58, 2, a & 0xffff);
        a = read(0x281aa8, sp + 0x1c);
        at(0x281aac); d = di + 0x1c;
        push(0x281aaf, d);
        d = read(0x281ab0, sp + 0x3c);
        push(0x281ab4, a);
        a = read(0x281ab5, sp + 0x28);
        push(0x281ab9, d);
        d = read(0x281aba, sp + 0x48);
        push(0x281abe, b);
        push(0x281abf, a);
        a = read(0x281ac0, sp + 0x2c);
        push(0x281ac4, d);
        push(0x281ac5, a);
        at(0x281ac6); c = di + 0x28;
        at(0x281ac9); s.set(edx, 1, 1, 0);
        at(0x281acb); a = sp + 0x5c;
        push(0x281acf, 0x281ad4); child.build(s);
    }

    bool select_entry() {
        push(0x281ad4, 1);
        at(0x281ad6); c = sp + 0x3c;
        at(0x281ada); a = si;
        push(0x281adc, 0x281ae1); child.search(s);
        at(0x281ae1); b = a;
        at(0x281ae3); flags.minus(b, ~0u, 4);
        at(0x281ae6); if (!flags.zf) return true;

        a = read(0x281ae8, sp + 0x1c);
        at(0x281aec); flags.logic(a, 4);
        at(0x281aee);
        if (!flags.zf) {
            push(0x281af0, 0);
            at(0x281af2); c = sp + 0x3c;
            push(0x281af6, 0x281afb); child.search(s);
            at(0x281afb); flags.minus(a, b, 4);
            at(0x281afd); if (!flags.zf) return false;
        }
        c = read(0x281aff, sp + 0x48);
        a = read(0x281b03, sp + 0x3c);
        push(0x281b07, c);
        push(0x281b08, 0x281b0d); child.eligible(s);
        at(0x281b0d); flags.logic(a & 255u, 1);
        at(0x281b0f); if (flags.zf) return false;
        push(0x281b11, 1);
        at(0x281b13); b = sp + 0x58;
        push(0x281b17, 0x281b1c); child.reserve(s);
        c = read(0x281b1c, sp + 0x40);
        push(0x281b20, si);
        push(0x281b21, 0x281b26); child.admit(s);
        at(0x281b26); flags.logic(a & 255u, 1);
        at(0x281b28); if (flags.zf) return false;
        push(0x281b2a, 1);
        at(0x281b2c); d = sp + 0x3c;
        push(0x281b30, d);
        push(0x281b31, 0x281b36); child.insert(s);
        at(0x281b36); b = a;
        push(0x281b38, b);
        at(0x281b39); a = si;
        push(0x281b3b, 0x281b40); child.release(s);
        at(0x281b40); flags.minus(b, ~0u, 4);
        at(0x281b43); return !flags.zf;
    }

    void link() {
        using physics_step_detail::r;
        using physics_step_detail::w;
        c = read(0x281b45, 0x52d68c);
        d = read(0x281b4b, c + 0x44);
        at(0x281b4e); a = b;
        at(0x281b50); a = flags.logic(a & 0xffff, 4);
        at(0x281b55); a *= 5;
        at(0x281b58); a = flags.shift(a, 5, 4);
        at(0x281b5b); a = flags.plus(a, d, 4);
        store(0x281b5d, di + 8, 4, b);
        at(0x281b60);
        w(s.memory, s.observe, pc(0x281b60), a + 8, 2, flags.increment(r(s.memory, a + 8, 2), 2, false));
    }

    void complete() {
        if (resolve()) {
            evaluate();
            allocate();
            at(0x281a58); flags.minus(bp, ~0u, 4);
            at(0x281a5b);
            if (!flags.zf) {
                initialize();
                if (select_entry()) link();
            }
            at(0x281b64); a = bp;
        }
        pop(0x281b66, edi);
        pop(0x281b67, esi);
        pop(0x281b68, ebp);
        pop(0x281b69, ebx);
        at(0x281b6a); sp = flags.plus(sp, 0x68, 4);
        finish(0x281b6d, 40);
    }
};

template<class State> void run(State &state, const Children<State> &child) {
    scan(state);
    Material<State>{{state}, child}.complete();
}
} // namespace halo2::native_world_shape_properties
