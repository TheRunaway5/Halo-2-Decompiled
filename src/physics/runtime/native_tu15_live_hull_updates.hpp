#pragma once
#include "physics/runtime/native_tu15_observed_contact_frame.hpp"
#include "physics/runtime/native_tu15_frame_bound_sweep.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/native_tu15_solver_hull_barycentric_source_frame.hpp"

namespace halo2::native_live_hull {
using namespace native_tu15_contact;
using native_tu15_leaves::ordered_add_ps;
using native_tu15_leaves::ordered_add_ss;
using native_tu15_leaves::ordered_mul_ps;
enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };

// The caller owns the retained registers and the contact memory. A method
// can relocate an array, modify a result slot or fault after a partial store.
// Keep the original call boundaries and the observation PCs for every path.
template<class State> struct Update : Frame<State, 0> {
    using Base = Frame<State, 0>;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::at;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::finish;
    using Base::indirect;

    void load_vector(Word site, unsigned lane, Word address) {
        at(site);
        s.xmm[lane] = v(s.memory, address);
    }
    void put_vector(Word site, Word address, unsigned lane) {
        at(site);
        vw(s.memory, s.observe, site, address, s.xmm[lane]);
    }
    void timestamp(Word site) {
        at(site);
        if (!s.services.timestamp_counter)
            throw std::runtime_error("Required original contact RDTSC owner unavailable");
        const auto value = s.services.timestamp_counter();
        gp[eax] = Word(value);
        gp[edx] = Word(value >> 32);
    }
    void enter(Word site, Word bytes) {
        push(site, gp[ebp]);
        at(site + 1); gp[ebp] = gp[esp];
        at(site + 3); gp[esp] = flags.logic(gp[esp] & ~15u, 4);
        at(site + 6); gp[esp] = flags.minus(gp[esp], bytes, 4);
    }
    void leave(Word site, Word arguments) {
        at(site); gp[esp] = gp[ebp];
        pop(site + 2, ebp);
        finish(site + 3, arguments);
    }

    // 314ED0. Append the seed edge, reserve the facet indices in a local
    // array of 100 words, link the ring, then reread the capacity. Either
    // child can cause the array to move out of the inline allocation.
    template<class Reserve, class Link, class Dispatch>
    void insert_edge(Reserve reserve, Link link, Dispatch dispatch) {
        at(0x314ed0); gp[esp] = flags.minus(gp[esp], 0x1a0, 4);
        gp[eax] = read(0x314ed6, gp[ecx] + 0x2104);
        at(0x314edc); gp[edx] = gp[eax] + 1;
        store(0x314edf, gp[ecx] + 0x2104, 4, gp[edx]);
        gp[edx] = read(0x314ee5, gp[esp] + 0x1ac);
        load_vector(0x314eec, 0, gp[edx]);
        push(0x314eef, gp[esi]);
        gp[esi] = read(0x314ef0, gp[ecx] + 0x2100);
        at(0x314ef6); gp[eax] = flags.shift(gp[eax], 5, 4);
        at(0x314ef9); gp[eax] = flags.plus(gp[eax], gp[esi], 4);
        gp[esi] = read(0x314efb, gp[esp] + 0x1a8);
        at(0x314f02); gp[edx] = flags.logic(0, 4);
        store(0x314f04, gp[eax] + 16, 4, gp[edx]);
        put_vector(0x314f07, gp[eax], 0);
        store(0x314f0a, gp[esp] + 12, 4, gp[edx]);
        store(0x314f0e, gp[esp] + 4, 4, gp[eax]);
        push(0x314f12, gp[esi]);
        at(0x314f13); gp[edx] = gp[esp] + 12;
        at(0x314f17); gp[eax] = gp[esp] + 24;
        push(0x314f1b, gp[edx]);
        store(0x314f1c, gp[esp] + 16, 4, gp[eax]);
        store(0x314f20, gp[esp] + 24, 4, 0x80000064u);
        push(0x314f28, 0x314f2d); reserve(s);
        gp[edx] = read(0x314f2d, gp[esp] + 0x1ac);
        at(0x314f34); gp[eax] = gp[esp] + 4;
        push(0x314f38, gp[eax]);
        push(0x314f39, gp[edx]);
        push(0x314f3a, gp[esi]);
        at(0x314f3b); gp[eax] = gp[esp] + 20;
        push(0x314f3f, gp[eax]);
        push(0x314f40, 0x314f45); link(s);
        at(0x314f45); gp[esi] = gp[eax];
        gp[eax] = read(0x314f47, gp[esp] + 16);
        at(0x314f4b); flags.logic(gp[eax], 4);
        at(0x314f4d);
        if (!flags.sf) {
            gp[ecx] = read(0x314f4f, 0x48c938);
            gp[edx] = read(0x314f55, gp[ecx]);
            at(0x314f57); gp[eax] = flags.logic(gp[eax] & 0x7fffffffu, 4);
            push(0x314f5c, 0x12);
            at(0x314f5e); gp[eax] = flags.shift(gp[eax], 2, 4);
            push(0x314f61, gp[eax]);
            gp[eax] = read(0x314f62, gp[esp] + 16);
            push(0x314f66, gp[eax]);
            indirect(0x314f67, 0x314f6a, gp[edx] + 20, dispatch);
        }
        at(0x314f6a); gp[eax] = gp[esi];
        pop(0x314f6c, esi);
        at(0x314f6d); gp[esp] = flags.plus(gp[esp], 0x1a0, 4);
        finish(0x314f73, 12);
    }

    // 3139F0. Each owned array is released separately. The signed capacity
    // denotes borrowed storage, including inline temporary slots.
    template<class Dispatch> void release_storage(Dispatch dispatch) {
        push(0x3139f0, ~0u);
        push(0x3139f2, 0x37f1b9);
        gp[eax] = read(0x3139f7, s.fs_base);
        push(0x3139fd, gp[eax]);
        store(0x3139fe, s.fs_base, 4, gp[esp]);
        push(0x313a05, gp[ecx]);
        push(0x313a06, gp[esi]);
        at(0x313a07); gp[esi] = gp[ecx];
        push(0x313a09, gp[edi]);
        store(0x313a0a, gp[esp] + 8, 4, gp[esi]);
        gp[eax] = read(0x313a0e, gp[esi] + 0x2108);
        at(0x313a14); flags.logic(gp[eax], 4);
        store(0x313a16, gp[esp] + 20, 4, 1);
        at(0x313a1e);
        if (!flags.sf) {
            gp[edx] = read(0x313a20, gp[esi] + 0x2100);
            gp[ecx] = read(0x313a26, 0x48c938);
            gp[edi] = read(0x313a2c, gp[ecx]);
            at(0x313a2e); gp[eax] = flags.logic(gp[eax] & 0x7fffffffu, 4);
            push(0x313a33, 0x12);
            at(0x313a35); gp[eax] = flags.shift(gp[eax], 5, 4);
            push(0x313a38, gp[eax]);
            push(0x313a39, gp[edx]);
            indirect(0x313a3a, 0x313a3d, gp[edi] + 20, dispatch);
        }
        gp[eax] = read(0x313a3d, gp[esi] + 0x1b8);
        at(0x313a43); flags.logic(gp[eax], 4);
        store(0x313a45, gp[esp] + 20, 1, 0);
        at(0x313a4a);
        if (!flags.sf) {
            gp[edx] = read(0x313a4c, gp[esi] + 0x1b0);
            gp[ecx] = read(0x313a52, 0x48c938);
            gp[edi] = read(0x313a58, gp[ecx]);
            at(0x313a5a); gp[eax] = flags.logic(gp[eax] & 0x7fffffffu, 4);
            at(0x313a5f); gp[eax] *= 5;
            push(0x313a62, 0x12);
            at(0x313a64); gp[eax] = flags.shift(gp[eax], 4, 4);
            push(0x313a67, gp[eax]);
            push(0x313a68, gp[edx]);
            indirect(0x313a69, 0x313a6c, gp[edi] + 20, dispatch);
        }
        gp[eax] = read(0x313a6c, gp[esi] + 16);
        at(0x313a6f); flags.logic(gp[eax], 4);
        store(0x313a71, gp[esp] + 20, 4, ~0u);
        at(0x313a79);
        if (!flags.sf) {
            gp[ecx] = read(0x313a7b, 0x48c938);
            gp[edx] = read(0x313a81, gp[ecx]);
            at(0x313a83); gp[eax] = flags.logic(gp[eax] & 0x7fffffffu, 4);
            push(0x313a88, 0x12);
            at(0x313a8a); gp[eax] = flags.shift(gp[eax], 2, 4);
            push(0x313a8d, gp[eax]);
            gp[eax] = read(0x313a8e, gp[esi] + 8);
            push(0x313a91, gp[eax]);
            indirect(0x313a92, 0x313a95, gp[edx] + 20, dispatch);
        }
        gp[ecx] = read(0x313a95, gp[esp] + 12);
        pop(0x313a99, edi);
        pop(0x313a9a, esi);
        store(0x313a9b, s.fs_base, 4, gp[ecx]);
        at(0x313aa2); gp[esp] = flags.plus(gp[esp], 16, 4);
        finish(0x313aa5, 0);
    }

    // 314710 records a begin and end marker only while the provider has
    // space. The nested solve can move the recording cursor.
    void marker(Word base, Word name) {
        store(base, gp[ecx], 4, name);
        timestamp(base + 6);
        store(base + 8, gp[esp] + 12, 4, gp[eax]);
        gp[eax] = read(base + 12, gp[esp] + 12);
        store(base + 16, gp[ecx] + 4, 4, gp[eax]);
        at(base + 19); gp[ecx] = flags.plus(gp[ecx], 12, 4);
        store(base + 22, 0x48c974, 4, gp[ecx]);
    }
    template<class Solve> void solve(Solve run) {
        enter(0x314710, 0x6c);
        gp[ecx] = read(0x314719, 0x48c974);
        flags.minus(gp[ecx], read(0x31471f, 0x48c978), 4);
        push(0x314725, gp[esi]);
        at(0x314726);
        if (flags.cf) marker(0x314728, 0x41d784);
        gp[eax] = read(0x314744, gp[ebp] + 16);
        load_vector(0x314747, 0, gp[eax]);
        gp[ecx] = read(0x31474a, gp[ebp] + 8);
        gp[edx] = read(0x31474d, gp[ebp] + 12);
        put_vector(0x314750, gp[esp] + 16, 0);
        load_vector(0x314755, 0, gp[eax] + 16);
        put_vector(0x314759, gp[esp] + 32, 0);
        load_vector(0x31475e, 0, gp[eax] + 32);
        store(0x314762, gp[esp] + 0x50, 4, gp[ecx]);
        gp[ecx] = read(0x314766, gp[ebp] + 24);
        put_vector(0x314769, gp[esp] + 48, 0);
        load_vector(0x31476e, 0, gp[eax] + 48);
        gp[eax] = read(0x314772, gp[ebp] + 20);
        store(0x314775, gp[esp] + 0x54, 4, gp[edx]);
        gp[edx] = read(0x314779, gp[ebp] + 28);
        store(0x31477c, gp[esp] + 0x60, 4, gp[ecx]);
        push(0x314780, gp[edx]);
        at(0x314781); gp[ecx] = gp[esp] + 20;
        put_vector(0x314785, gp[esp] + 0x44, 0);
        store(0x31478a, gp[esp] + 0x5c, 4, gp[eax]);
        store(0x31478e, gp[esp] + 0x60, 4, 0);
        push(0x314796, 0x31479b); run(s);
        gp[ecx] = read(0x31479b, 0x48c974);
        at(0x3147a1); gp[esi] = gp[eax];
        flags.minus(gp[ecx], read(0x3147a3, 0x48c978), 4);
        at(0x3147a9);
        if (flags.cf) marker(0x3147ab, 0x41c394);
        at(0x3147c7); gp[eax] = gp[esi];
        pop(0x3147c9, esi);
        leave(0x3147ca, 0);
    }

    // 306ED0. The query supplies a local hit vector and a byte result.
    // Rotate all four lanes in the original product and summation order
    // before giving the retained receiver the temporary result.
    template<class Dispatch> void project_hit(Dispatch dispatch) {
        auto &x = s.xmm;
        enter(0x306ed0, 0x2c);
        gp[edx] = read(0x306ed9, gp[ecx]);
        push(0x306edb, gp[esi]);
        gp[esi] = read(0x306edc, gp[ebp] + 16);
        gp[eax] = read(0x306edf, gp[esi] + 4);
        store(0x306ee2, gp[esp] + 0x24, 4, gp[eax]);
        at(0x306ee6); gp[eax] = gp[esp] + 16;
        push(0x306eea, gp[eax]);
        gp[eax] = read(0x306eeb, gp[ebp] + 8);
        push(0x306eee, gp[eax]);
        at(0x306eef); gp[eax] = gp[esp] + 0x17;
        push(0x306ef3, gp[eax]);
        indirect(0x306ef4, 0x306ef7, gp[edx] + 32, dispatch);
        flags.minus(read(0x306ef7, gp[eax], 1), 0, 1);
        at(0x306efa);
        if (!flags.zf) {
            load_vector(0x306efc, 0, gp[esp] + 16);
            gp[ecx] = read(0x306f01, gp[ebp] + 12);
            gp[eax] = read(0x306f04, gp[ecx] + 8);
            load_vector(0x306f07, 2, gp[eax] + 64);
            load_vector(0x306f0b, 3, gp[eax] + 48);
            gp[edx] = read(0x306f0f, gp[esi]);
            at(0x306f11); gp[eax] = flags.plus(gp[eax], 32, 4);
            register_block(s, [&](auto step) {
                step(0x306f14); x[1] = x[0];
                step(0x306f17); x[1] = _mm_shuffle_ps(x[1], x[0], 0xaa);
                step(0x306f1b); x[2] = ordered_mul_ps(x[2], x[1]);
                step(0x306f1e); x[1] = x[0];
                step(0x306f21); x[1] = _mm_shuffle_ps(x[1], x[0], 0x55);
                step(0x306f25); x[3] = ordered_mul_ps(x[3], x[1]);
                step(0x306f28); x[1] = x[0];
                step(0x306f2b); x[1] = _mm_shuffle_ps(x[1], x[0], 0);
            });
            load_vector(0x306f2f, 0, gp[eax]);
            at(0x306f32); gp[eax] = gp[esp] + 16;
            at(0x306f36); x[0] = ordered_mul_ps(x[0], x[1]);
            push(0x306f39, gp[eax]);
            at(0x306f3a); x[0] = ordered_add_ps(x[0], x[3]);
            push(0x306f3d, gp[ecx]);
            at(0x306f3e); x[0] = ordered_add_ps(x[0], x[2]);
            at(0x306f41); gp[ecx] = gp[esi];
            put_vector(0x306f43, gp[esp] + 24, 0);
            indirect(0x306f48, 0x306f4a, gp[edx], dispatch);
        }
        pop(0x306f4a, esi);
        leave(0x306f4b, 12);
    }


    // 31FA20. Walk the array backwards and close each null slot. The
    // observers can modify the list during the shift, so reload both fields.
    void compact() {
        push(0x31fa20, gp[esi]);
        gp[esi] = read(0x31fa21, gp[eax] + 4);
        at(0x31fa24); gp[esi] = flags.increment(gp[esi], 4, true);
        at(0x31fa25);
        if (!flags.sf) {
            push(0x31fa27, gp[edi]);
            do {
                gp[ecx] = read(0x31fa28, gp[eax]);
                flags.minus(read(0x31fa2a, gp[ecx] + gp[esi] * 4), 0, 4);
                at(0x31fa2e);
                if (flags.zf) {
                    gp[ecx] = read(0x31fa30, gp[eax] + 4);
                    at(0x31fa33); gp[ecx] = flags.increment(gp[ecx], 4, true);
                    at(0x31fa34); gp[edx] = gp[ecx];
                    at(0x31fa36); flags.minus(gp[esi], gp[edx], 4);
                    store(0x31fa38, gp[eax] + 4, 4, gp[ecx]);
                    at(0x31fa3b); gp[ecx] = gp[esi];
                    at(0x31fa3d);
                    if (flags.sf != flags.of) {
                        at(0x31fa3f);
                        do {
                            gp[edx] = read(0x31fa40, gp[eax]);
                            gp[edi] = read(0x31fa42, gp[edx] + gp[ecx] * 4 + 4);
                            at(0x31fa46); gp[edx] += gp[ecx] * 4;
                            store(0x31fa49, gp[edx], 4, gp[edi]);
                            gp[edx] = read(0x31fa4b, gp[eax] + 4);
                            at(0x31fa4e); gp[ecx] = flags.increment(gp[ecx], 4, false);
                            at(0x31fa4f); flags.minus(gp[ecx], gp[edx], 4);
                            at(0x31fa51);
                        } while (flags.sf != flags.of);
                    }
                }
                at(0x31fa53); gp[esi] = flags.increment(gp[esi], 4, true);
                at(0x31fa54);
            } while (!flags.sf);
            pop(0x31fa56, edi);
        }
        pop(0x31fa57, esi);
        finish(0x31fa58, 0);
    }

    // 31FC02. Process both lists when either is nonempty. The two first
    // calls leave their arguments on the stack until the second one returns.
    template<class Compact, class Dispatch>
    void submit_pairs(Compact compact_list, Dispatch &dispatch) {
        push(0x31fc02, gp[eax]);
        gp[eax] = read(0x31fc03, gp[esp] + 0x20);
        push(0x31fc07, gp[eax]);
        this->call(0x31fc08, 0x31fc0d, 0x37cbf0, dispatch);
        gp[ecx] = read(0x31fc0d, gp[esp] + 0x14);
        gp[edx] = read(0x31fc11, gp[esp] + 0x10);
        push(0x31fc15, gp[ecx]);
        push(0x31fc16, gp[edx]);
        this->call(0x31fc17, 0x31fc1c, 0x37cbf0, dispatch);
        gp[eax] = read(0x31fc1c, gp[esi] + 8);
        gp[ecx] = read(0x31fc1f, gp[eax] + 0xd0);
        at(0x31fc25); gp[esp] = flags.plus(gp[esp], 16, 4);
        at(0x31fc28); flags.logic(gp[ecx], 4);
        at(0x31fc2a);
        if (flags.zf) {
            at(0x31fc31); gp[ecx] = flags.logic(0, 4);
        } else {
            at(0x31fc2c); gp[ecx] = flags.plus(gp[ecx], 8, 4);
            at(0x31fc2f);
        }
        gp[edx] = read(0x31fc33, gp[esp] + 8);
        gp[eax] = read(0x31fc37, gp[eax] + 0x138);
        push(0x31fc3d, gp[ecx]);
        gp[ecx] = read(0x31fc3e, gp[esp] + 16);
        push(0x31fc42, gp[ecx]);
        gp[ecx] = read(0x31fc43, gp[esp] + 0x28);
        push(0x31fc47, gp[edx]);
        gp[edx] = read(0x31fc48, gp[esp] + 0x28);
        push(0x31fc4c, gp[ecx]);
        push(0x31fc4d, gp[edx]);
        at(0x31fc4e); gp[ecx] = gp[eax];
        this->call(0x31fc50, 0x31fc55, 0x37c960, dispatch);
        at(0x31fc55); gp[eax] = gp[esi] + 0x3c;
        push(0x31fc58, 0x31fc5d);
        compact_list(s);
    }

    // 31FB60. Register the two temporary pair lists with the original
    // exception chain, invoke the callback and release in reverse order.
    template<class Compact, class Dispatch>
    void update_pairs(Compact compact_list, Dispatch dispatch) {
        gp[eax] = read(0x31fb60, s.fs_base);
        push(0x31fb66, ~0u);
        push(0x31fb68, 0x37fd30);
        push(0x31fb6d, gp[eax]);
        store(0x31fb6e, s.fs_base, 4, gp[esp]);
        at(0x31fb75); gp[esp] = flags.minus(gp[esp], 0x2c, 4);
        push(0x31fb78, gp[esi]);
        at(0x31fb79); gp[esi] = gp[ecx];
        gp[eax] = read(0x31fb7b, gp[esi] + 8);
        at(0x31fb7e); flags.logic(gp[eax], 4);
        at(0x31fb80);
        if (!flags.zf) {
            gp[eax] = read(0x31fb86, gp[eax] + 0x238);
            if (!native_frame_bound_sweep::reserve(s, 0x31fb91u)) {
                push(0x31fb8c, gp[eax]);
                at(0x31fb8d); gp[ecx] = gp[esp] + 0x20;
                this->call(0x31fb91, 0x31fb96, 0x3177e0, dispatch);
            }
            gp[ecx] = read(0x31fb96, gp[esi] + 8);
            gp[edx] = read(0x31fb99, gp[ecx] + 0x238);
            if (!native_frame_bound_sweep::reserve(s, 0x31fbacu)) {
                push(0x31fb9f, gp[edx]);
                at(0x31fba0); gp[ecx] = gp[esp] + 12;
                store(0x31fba4, gp[esp] + 0x3c, 4, 0);
                this->call(0x31fbac, 0x31fbb1, 0x3177e0, dispatch);
            }
            at(0x31fbb1); gp[eax] = gp[esi] + 12;
            at(0x31fbb4); flags.logic(gp[eax], 4);
            store(0x31fbb6, gp[esp] + 0x38, 1, 1);
            at(0x31fbbb);
            if (flags.zf) {
                store(0x31fbc6, gp[esp] + 4, 4, 0);
            } else {
                at(0x31fbbd); gp[ecx] = gp[esi] + 0x1c;
                store(0x31fbc0, gp[esp] + 4, 4, gp[ecx]);
                at(0x31fbc4);
            }
            gp[edx] = read(0x31fbce, gp[esi] + 8);
            gp[ecx] = read(0x31fbd1, gp[edx] + 0xc4);
            gp[eax] = read(0x31fbd7, gp[ecx]);
            if (!native_frame_bound_sweep::transfer(s)) {
                at(0x31fbd9); gp[edx] = gp[esp] + 8;
                push(0x31fbdd, gp[edx]);
                at(0x31fbde); gp[edx] = gp[esp] + 0x20;
                push(0x31fbe2, gp[edx]);
                gp[edx] = read(0x31fbe3, gp[esp] + 0x48);
                push(0x31fbe7, 1);
                push(0x31fbe9, gp[edx]);
                at(0x31fbea); gp[edx] = gp[esp] + 0x14;
                push(0x31fbee, gp[edx]);
                indirect(0x31fbef, 0x31fbf2, gp[eax] + 20, dispatch);
            }
            gp[eax] = read(0x31fbf2, gp[esp] + 0x20);
            at(0x31fbf6); flags.logic(gp[eax], 4);
            at(0x31fbf8);
            if (flags.zf) {
                gp[ecx] = read(0x31fbfa, gp[esp] + 12);
                at(0x31fbfe); flags.logic(gp[ecx], 4);
                at(0x31fc00);
            }
            if (!flags.zf) submit_pairs(compact_list, dispatch);
            at(0x31fc5d); gp[ecx] = gp[esp] + 8;
            store(0x31fc61, gp[esp] + 0x38, 1, 0);
            if (!native_frame_bound_sweep::release(s, 0x31fc66u))
                this->call(0x31fc66, 0x31fc6b, 0x317870, dispatch);
            at(0x31fc6b); gp[ecx] = gp[esp] + 0x1c;
            store(0x31fc6f, gp[esp] + 0x38, 4, ~0u);
            if (!native_frame_bound_sweep::release(s, 0x31fc77u))
                this->call(0x31fc77, 0x31fc7c, 0x317870, dispatch);
        }
        gp[ecx] = read(0x31fc7c, gp[esp] + 0x30);
        pop(0x31fc80, esi);
        store(0x31fc81, s.fs_base, 4, gp[ecx]);
        at(0x31fc88); gp[esp] = flags.plus(gp[esp], 0x38, 4);
        finish(0x31fc8b, 4);
    }

    // 31C7A0. Keep load/store order for overlapping transforms. The
    // callback fills the temporary bounds passed into pair collection.
    template<class Pairs, class Dispatch>
    void move(Pairs pairs, Dispatch dispatch) {
        enter(0x31c7a0, 0x28);
        gp[eax] = read(0x31c7a9, gp[ebp] + 8);
        load_vector(0x31c7ac, 0, gp[eax]);
        push(0x31c7af, gp[esi]);
        at(0x31c7b0); gp[esi] = gp[ecx];
        put_vector(0x31c7b2, gp[esi] + 0x80, 0);
        load_vector(0x31c7b9, 0, gp[eax] + 16);
        put_vector(0x31c7bd, gp[esi] + 0x90, 0);
        load_vector(0x31c7c4, 0, gp[eax] + 32);
        push(0x31c7c8, gp[edi]);
        put_vector(0x31c7c9, gp[esi] + 0xa0, 0);
        load_vector(0x31c7d0, 0, gp[eax] + 48);
        put_vector(0x31c7d4, gp[esi] + 0xb0, 0);
        gp[ecx] = read(0x31c7db, gp[esi] + 12);
        gp[edx] = read(0x31c7de, gp[ecx]);
        at(0x31c7e0); gp[edi] = gp[esp] + 16;
        push(0x31c7e4, gp[edi]);
        gp[edi] = read(0x31c7e5, gp[esi] + 8);
        gp[edi] = read(0x31c7e8, gp[edi] + 0xcc);
        gp[edi] = read(0x31c7ee, gp[edi] + 8);
        push(0x31c7f1, gp[edi]);
        push(0x31c7f2, gp[eax]);
        indirect(0x31c7f3, 0x31c7f6, gp[edx] + 24, dispatch);
        at(0x31c7f6); gp[eax] = gp[esp] + 16;
        push(0x31c7fa, gp[eax]);
        at(0x31c7fb); gp[ecx] = gp[esi];
        push(0x31c7fd, 0x31c802);
        pairs(s);
        pop(0x31c802, edi);
        pop(0x31c803, esi);
        leave(0x31c804, 4);
    }

    // 2E8B40. Transform both endpoints by the transpose of the three
    // basis vectors. The original rereads the basis for the second point
    // and writes the two query records around the transform composition.
    template<class Dispatch> void transform_query(Dispatch dispatch) {
        auto &x = s.xmm;
        enter(0x2e8b40, 0xa8);
        push(0x2e8b4c, gp[esi]);
        at(0x2e8b4d); gp[esi] = gp[ecx];
        gp[ecx] = read(0x2e8b4f, gp[ebp] + 8);
        gp[eax] = read(0x2e8b52, gp[ecx] + 32);
        load_vector(0x2e8b55, 3, gp[esi] + 48);
        load_vector(0x2e8b59, 1, gp[esi] + 64);
        load_vector(0x2e8b5d, 0, gp[ecx]);
        load_vector(0x2e8b60, 2, gp[esi] + 16);
        load_vector(0x2e8b64, 5, gp[esi] + 32);
        at(0x2e8b68); x[0] = _mm_sub_ps(x[0], x[1]);
        gp[edx] = read(0x2e8b6b, gp[ecx] + 36);
        store(0x2e8b6e, gp[esp] + 0x3c, 4, gp[eax]);
        at(0x2e8b72); gp[eax] = gp[esi] + 16;
        register_block(s, [&](auto step) {
            step(0x2e8b75); x[4] = x[3];
            step(0x2e8b78); x[4] = _mm_shuffle_ps(x[4], x[3], 0x44);
            step(0x2e8b7c); x[7] = x[3];
            step(0x2e8b7f); x[7] = _mm_shuffle_ps(x[7], x[3], 0xee);
            step(0x2e8b83); x[1] = x[2];
            step(0x2e8b86); x[1] = _mm_shuffle_ps(x[1], x[5], 0x44);
            step(0x2e8b8a); x[2] = _mm_shuffle_ps(x[2], x[5], 0xee);
            step(0x2e8b8e); x[5] = x[1];
            step(0x2e8b91); x[1] = _mm_shuffle_ps(x[1], x[4], 0x88);
            step(0x2e8b95); x[5] = _mm_shuffle_ps(x[5], x[4], 0xdd);
            step(0x2e8b99); x[3] = x[0];
            step(0x2e8b9c); x[3] = _mm_shuffle_ps(x[3], x[0], 0x55);
            step(0x2e8ba0); x[5] = ordered_mul_ps(x[5], x[3]);
            step(0x2e8ba3); x[2] = _mm_shuffle_ps(x[2], x[7], 0x88);
            step(0x2e8ba7); x[3] = x[0];
            step(0x2e8baa); x[3] = _mm_shuffle_ps(x[3], x[0], 0);
            step(0x2e8bae); x[1] = ordered_mul_ps(x[1], x[3]);
        });
        load_vector(0x2e8bb1, 3, gp[eax] + 32);
        at(0x2e8bb5); x[1] = ordered_add_ps(x[1], x[5]);
        load_vector(0x2e8bb8, 5, gp[eax] + 16);
        at(0x2e8bbc); x[6] = x[0];
        at(0x2e8bbf); x[6] = _mm_shuffle_ps(x[6], x[0], 0xaa);
        load_vector(0x2e8bc3, 0, gp[ecx] + 16);
        at(0x2e8bc7); x[2] = ordered_mul_ps(x[2], x[6]);
        at(0x2e8bca); x[1] = ordered_add_ps(x[1], x[2]);
        load_vector(0x2e8bcd, 2, gp[eax]);
        put_vector(0x2e8bd0, gp[esp] + 0x1c, 1);

        load_vector(0x2e8bd5, 1, gp[eax] + 48);
        register_block(s, [&](auto step) {
            step(0x2e8bd9); x[0] = _mm_sub_ps(x[0], x[1]);
            step(0x2e8bdc); x[4] = x[3];
            step(0x2e8bdf); x[4] = _mm_shuffle_ps(x[4], x[3], 0x44);
            step(0x2e8be3); x[7] = x[3];
            step(0x2e8be6); x[1] = x[2];
            step(0x2e8be9); x[1] = _mm_shuffle_ps(x[1], x[5], 0x44);
            step(0x2e8bed); x[7] = _mm_shuffle_ps(x[7], x[3], 0xee);
            step(0x2e8bf1); x[2] = _mm_shuffle_ps(x[2], x[5], 0xee);
            step(0x2e8bf5); x[5] = x[1];
            step(0x2e8bf8); x[3] = x[0];
            step(0x2e8bfb); x[3] = _mm_shuffle_ps(x[3], x[0], 0x55);
        });
        push(0x2e8bff, gp[edi]);
        gp[edi] = read(0x2e8c00, gp[ebp] + 12);
        gp[ecx] = read(0x2e8c03, gp[edi] + 8);
        register_block(s, [&](auto step) {
            step(0x2e8c06); x[5] = _mm_shuffle_ps(x[5], x[4], 0xdd);
            step(0x2e8c0a); x[5] = ordered_mul_ps(x[5], x[3]);
            step(0x2e8c0d); x[3] = x[0];
            step(0x2e8c10); x[6] = x[0];
            step(0x2e8c13); x[3] = _mm_shuffle_ps(x[3], x[0], 0);
            step(0x2e8c17); x[1] = _mm_shuffle_ps(x[1], x[4], 0x88);
            step(0x2e8c1b); x[6] = _mm_shuffle_ps(x[6], x[0], 0xaa);
            step(0x2e8c1f); x[1] = ordered_mul_ps(x[1], x[3]);
            step(0x2e8c22); x[2] = _mm_shuffle_ps(x[2], x[7], 0x88);
        });
        if (!native_frame_bound_sweep::compose(s)) {
            push(0x2e8c26, gp[eax]);
            at(0x2e8c27); x[2] = ordered_mul_ps(x[2], x[6]);
            at(0x2e8c2a); x[1] = ordered_add_ps(x[1], x[5]);
            store(0x2e8c2d, gp[esp] + 0x48, 4, gp[edx]);
            at(0x2e8c31); x[1] = ordered_add_ps(x[1], x[2]);
            put_vector(0x2e8c34, gp[esp] + 0x34, 1);
            load_vector(0x2e8c39, 0, gp[ecx]);
            at(0x2e8c3c); gp[eax] = gp[ecx];
            put_vector(0x2e8c3e, gp[esp] + 0x54, 0);
            load_vector(0x2e8c43, 0, gp[ecx] + 16);
            at(0x2e8c47); gp[eax] = flags.plus(gp[eax], 32, 4);
            push(0x2e8c4a, gp[eax]);
            at(0x2e8c4b); gp[ecx] = gp[esp] + 0x78;
            put_vector(0x2e8c4f, gp[esp] + 0x68, 0);
            this->call(0x2e8c54, 0x2e8c59, 0x2e44d0, dispatch);
        }
        store(0x2e8c59, gp[esp] + 0x1c, 4, gp[edi]);
        at(0x2e8c5d); gp[ecx] = gp[esp] + 0x50;
        gp[eax] = read(0x2e8c61, gp[esi] + 12);
        store(0x2e8c64, gp[esp] + 0x18, 4, gp[ecx]);
        gp[edx] = read(0x2e8c68, gp[edi] + 4);
        store(0x2e8c6b, gp[esp] + 16, 4, gp[eax]);
        at(0x2e8c6f); gp[ecx] = gp[eax];
        gp[eax] = read(0x2e8c71, gp[ebp] + 16);
        push(0x2e8c74, gp[eax]);
        at(0x2e8c75); gp[eax] = gp[esp] + 20;
        push(0x2e8c79, gp[eax]);
        at(0x2e8c7a); gp[eax] = gp[esp] + 40;
        store(0x2e8c7e, gp[esp] + 28, 4, gp[edx]);
        gp[edx] = read(0x2e8c82, gp[ecx]);
        push(0x2e8c84, gp[eax]);
        indirect(0x2e8c85, 0x2e8c88, gp[edx] + 36, dispatch);
        pop(0x2e8c88, edi);
        pop(0x2e8c89, esi);
        leave(0x2e8c8a, 12);
    }

    // 3122F0. Shared solver with the original live stack, including the
    // determinant and output aliases and the six original return sites.
    void project_weights() { native_solver_hull_barycentric_detail::project_live(s); }

    static __m128 lane_y(__m128 v) { return _mm_shuffle_ps(v, v, 0x55); }
    static __m128 lane_z(__m128 v) { return _mm_shuffle_ps(v, v, 0xaa); }
    static __m128 broadcast(__m128 v) { return _mm_shuffle_ps(v, v, 0); }
    static Word low(__m128 v) { return u(_mm_cvtss_f32(v)); }
    long double scalar(Word pc, Word address) { return ext(f(read(pc, address))); }
    void publish(Word pc, Word address, bool pop_value = true) {
        at(pc);
        w(s.memory, s.observe, pc, address, 4, u(spill(s.fp.st(0))));
        if (pop_value) s.fp.pop();
    }
    void status(Word pc) {
        at(pc);
        gp[eax] = (gp[eax] & 0xffff0000u) | s.fp.word();
    }

    // Each full dot uses (Y + X) + Z in this operand order. XMM4/5 also
    // retain their upper lanes at the boundary with the following store.
    template<class Visit> void dot(Word pc, unsigned left, unsigned right, Visit visit) {
        auto &x = s.xmm;
        visit(pc);      x[0] = x[left];
        visit(pc + 3);  x[0] = ordered_mul_ps(x[0], x[right]);
        visit(pc + 6);  x[4] = x[0];
        visit(pc + 9);  x[4] = lane_y(x[0]);
        visit(pc + 13); x[4] = ordered_add_ss(x[4], x[0]);
        visit(pc + 17); x[5] = x[0];
        visit(pc + 20); x[5] = lane_z(x[0]);
        visit(pc + 24); x[5] = ordered_add_ss(x[5], x[4]);
    }

    // 2E7FF0. Project onto the closed segment. Retain x87 comparisons
    // against zero and the squared length, including unordered behavior.
    void point_to_segment() {
        auto &x = s.xmm;
        auto &fp = s.fp;
        enter(0x2e7ff0, 16);
        gp[eax] = read(0x2e7ff9, gp[ebp] + 12);
        load_vector(0x2e7ffc, 2, gp[eax]);
        gp[ecx] = read(0x2e7fff, gp[ebp] + 16);
        load_vector(0x2e8002, 3, gp[ecx]);
        gp[edx] = read(0x2e8005, gp[ebp] + 8);
        load_vector(0x2e8008, 0, gp[edx]);
        register_block(s, [&](auto visit) {
            visit(0x2e800b); x[1] = x[3];
            visit(0x2e800e); x[1] = _mm_sub_ps(x[1], x[2]);
            visit(0x2e8011); x[4] = x[2];
            visit(0x2e8014); x[4] = _mm_sub_ps(x[4], x[0]);
            dot(0x2e8017, 1, 4, visit);
            visit(0x2e8033); gp[eax] = gp[esp] + 8;
        });
        store(0x2e8037, gp[eax], 4, low(x[5]));
        fp.push(scalar(0x2e803b, gp[esp] + 8));
        at(0x2e803f); fp.st(0) = -fp.st(0);
        at(0x2e8041); x[0] = x[1];
        publish(0x2e8044, gp[esp] + 8, false);
        at(0x2e8048); x[0] = ordered_mul_ps(x[0], x[1]);
        fp.comparison(scalar(0x2e804b, 0x46a0e8), 1);
        at(0x2e8051); x[4] = x[0];
        at(0x2e8054); x[4] = lane_y(x[0]);
        at(0x2e8058); x[5] = x[0];
        at(0x2e805b); x[4] = ordered_add_ss(x[4], x[0]);
        status(0x2e805f);
        at(0x2e8061); x[5] = lane_z(x[0]);
        at(0x2e8065); gp[ecx] = gp[esp] + 12;
        at(0x2e8069); flags.logic((gp[eax] >> 8) & 0x41u, 1);
        at(0x2e806c); x[5] = ordered_add_ss(x[5], x[4]);
        store(0x2e8070, gp[ecx], 4, low(x[5]));
        at(0x2e8074);
        if (!flags.pf) {
            gp[edx] = read(0x2e8076, gp[ebp] + 20);
            put_vector(0x2e8079, gp[edx], 2);
            return leave(0x2e807c, 16);
        }
        fp.push(scalar(0x2e8082, gp[esp] + 8));
        fp.comparison(scalar(0x2e8086, gp[esp] + 12), 1);
        status(0x2e808a);
        at(0x2e808c); flags.logic((gp[eax] >> 8) & 1, 1);
        at(0x2e808f);
        if (flags.zf) {
            gp[eax] = read(0x2e8091, gp[ebp] + 20);
            put_vector(0x2e8094, gp[eax], 3);
            return leave(0x2e8097, 16);
        }
        fp.push(scalar(0x2e809d, gp[esp] + 8));
        gp[ecx] = read(0x2e80a1, gp[ebp] + 20);
        const auto length = scalar(0x2e80a4, gp[esp] + 12);
        fp.st(0) = divide(fp.st(0), length);
        publish(0x2e80a8, gp[esp] + 12);
        x[0] = _mm_set_ss(f(read(0x2e80ac, gp[esp] + 12)));
        at(0x2e80b2); x[3] = x[0];
        at(0x2e80b5); x[3] = broadcast(x[0]);
        at(0x2e80b9); x[3] = ordered_mul_ps(x[3], x[1]);
        at(0x2e80bc); x[2] = ordered_add_ps(x[2], x[3]);
        put_vector(0x2e80bf, gp[ecx], 2);
        leave(0x2e80c2, 16);
    }

    // 2E7E20. The five dot products share registers. Each low-lane
    // spill is rounded before the determinant and ratio computations.
    void line_terms() {
        auto &x = s.xmm;
        register_block(s, [&](auto visit) {
            dot(0x2e7e47, 3, 2, visit);
            visit(0x2e7e63); x[0] = x[3];
            visit(0x2e7e66); x[0] = ordered_mul_ps(x[0], x[1]);
            visit(0x2e7e69); x[4] = x[0];
            visit(0x2e7e6c); x[4] = lane_y(x[0]);
            visit(0x2e7e70); x[4] = ordered_add_ss(x[4], x[0]);
            visit(0x2e7e74); gp[eax] = gp[esp] + 24;
        });
        store(0x2e7e78, gp[eax], 4, low(x[5]));
        register_block(s, [&](auto visit) {
            visit(0x2e7e7c); x[5] = x[0];
            visit(0x2e7e7f); x[5] = lane_z(x[0]);
            visit(0x2e7e83); x[0] = x[2];
            visit(0x2e7e86); x[0] = ordered_mul_ps(x[0], x[1]);
            visit(0x2e7e89); x[1] = x[0];
            visit(0x2e7e8c); x[1] = lane_y(x[0]);
            visit(0x2e7e90); x[1] = ordered_add_ss(x[1], x[0]);
            visit(0x2e7e94); x[5] = ordered_add_ss(x[5], x[4]);
            visit(0x2e7e98); x[4] = x[0];
            visit(0x2e7e9b); x[4] = lane_z(x[0]);
            visit(0x2e7e9f); x[4] = ordered_add_ss(x[4], x[1]);
            visit(0x2e7ea3); x[0] = x[3];
            visit(0x2e7ea6); x[0] = ordered_mul_ps(x[0], x[3]);
            visit(0x2e7ea9); gp[eax] = gp[esp] + 44;
        });
        store(0x2e7ead, gp[eax], 4, low(x[5]));
        register_block(s, [&](auto visit) {
            visit(0x2e7eb1); x[1] = x[0];
            visit(0x2e7eb4); x[1] = lane_y(x[0]);
            visit(0x2e7eb8); x[1] = ordered_add_ss(x[1], x[0]);
            visit(0x2e7ebc); x[3] = x[0];
            visit(0x2e7ebf); gp[eax] = gp[esp] + 40;
            visit(0x2e7ec3); x[3] = lane_z(x[0]);
            visit(0x2e7ec7); x[0] = x[2];
            visit(0x2e7eca); x[0] = ordered_mul_ps(x[0], x[2]);
            visit(0x2e7ecd); x[3] = ordered_add_ss(x[3], x[1]);
        });
        store(0x2e7ed1, gp[eax], 4, low(x[4]));
        at(0x2e7ed5); gp[eax] = gp[esp] + 36;
        store(0x2e7ed9, gp[eax], 4, low(x[3]));
        register_block(s, [&](auto visit) {
            visit(0x2e7edd); x[1] = x[0];
            visit(0x2e7ee0); x[1] = lane_y(x[0]);
            visit(0x2e7ee4); x[2] = x[0];
            visit(0x2e7ee7); x[1] = ordered_add_ss(x[1], x[0]);
            visit(0x2e7eeb); x[2] = lane_z(x[0]);
            visit(0x2e7eef); gp[eax] = gp[esp] + 28;
            visit(0x2e7ef3); x[2] = ordered_add_ss(x[2], x[1]);
        });
        store(0x2e7ef7, gp[eax], 4, low(x[2]));
    }

    void line_parameters() {
        auto &fp = s.fp;
        auto multiply = [&](Word pc, Word offset) {
            const auto operand = scalar(pc, gp[esp] + offset);
            fp.st(0) = mul(fp.st(0), operand);
        };
        fp.push(scalar(0x2e7efb, gp[esp] + 28));
        multiply(0x2e7eff, 36);
        fp.push(scalar(0x2e7f03, gp[esp] + 24));
        multiply(0x2e7f07, 24);
        publish(0x2e7f0b, gp[esp] + 32, false);
        at(0x2e7f0f); fp.st(0) = sub(fp.st(1), fp.st(0));
        publish(0x2e7f11, gp[esp] + 36, false);
        at(0x2e7f15); fp.st(0) = std::fabs(fp.st(0));
        at(0x2e7f17); std::swap(fp.st(0), fp.st(1));
        at(0x2e7f19); fp.st(0) = std::fabs(fp.st(0));
        at(0x2e7f1b); std::swap(fp.st(0), fp.st(1));
        at(0x2e7f1d); std::swap(fp.st(0), fp.st(1));
        const auto square = scalar(0x2e7f1f, gp[esp] + 32);
        fp.st(0) = add(fp.st(0), square);
        const auto tolerance = scalar(0x2e7f23, 0x46a25c);
        fp.st(0) = mul(fp.st(0), tolerance);
        at(0x2e7f29); fp.comparison(fp.st(1), 2);
        status(0x2e7f2b);
        at(0x2e7f2d); flags.logic((gp[eax] >> 8) & 5, 1);
        gp[eax] = read(0x2e7f30, gp[ebp] + 28);
        at(0x2e7f33);
        if (flags.pf) {
            store(0x2e7f4f, gp[eax], 4, 0);
        } else {
            fp.push(scalar(0x2e7f35, gp[esp] + 28));
            multiply(0x2e7f39, 44);
            fp.push(scalar(0x2e7f3d, gp[esp] + 40));
            multiply(0x2e7f41, 24);
            at(0x2e7f45); fp.st(1) = sub(fp.st(1), fp.st(0)); fp.pop();
            const auto determinant = scalar(0x2e7f47, gp[esp] + 36);
            fp.st(0) = divide(fp.st(0), determinant);
            publish(0x2e7f4b, gp[eax]);
            at(0x2e7f4d);
        }
        // The rounded first parameter is reloaded from the caller's
        // address. A second output may alias it before the final reload.
        fp.push(scalar(0x2e7f55, gp[esp] + 24));
        gp[ebx] = read(0x2e7f59, gp[ebp] + 32);
        const auto first = scalar(0x2e7f5c, gp[eax]);
        fp.st(0) = mul(fp.st(0), first);
        const auto offset = scalar(0x2e7f5e, gp[esp] + 40);
        fp.st(0) = sub(fp.st(0), offset);
        const auto length = scalar(0x2e7f62, gp[esp] + 28);
        fp.st(0) = divide(fp.st(0), length);
        at(0x2e7f66); fp.push(fp.st(0));
        publish(0x2e7f68, gp[ebx]);
    }

    // 2E7E20. Publish both parameters, points and squared separation.
    void closest_lines() {
        auto &x = s.xmm;
        enter(0x2e7e20, 36);
        gp[ecx] = read(0x2e7e29, gp[ebp] + 8);
        gp[edx] = read(0x2e7e2c, gp[ebp] + 16);
        load_vector(0x2e7e2f, 0, gp[ecx]);
        load_vector(0x2e7e32, 1, gp[edx]);
        at(0x2e7e35); x[1] = _mm_sub_ps(x[1], x[0]);
        push(0x2e7e38, gp[ebx]);
        push(0x2e7e39, gp[esi]);
        gp[esi] = read(0x2e7e3a, gp[ebp] + 20);
        load_vector(0x2e7e3d, 2, gp[esi]);
        push(0x2e7e40, gp[edi]);
        gp[edi] = read(0x2e7e41, gp[ebp] + 12);
        load_vector(0x2e7e44, 3, gp[edi]);
        line_terms();
        line_parameters();

        gp[eax] = read(0x2e7f6a, gp[eax]);
        load_vector(0x2e7f6c, 1, gp[edi]);
        store(0x2e7f6f, gp[esp] + 44, 4, gp[eax]);
        x[0] = _mm_set_ss(f(read(0x2e7f73, gp[esp] + 44)));
        publish(0x2e7f79, gp[esp] + 44);
        at(0x2e7f7d); x[2] = x[0];
        at(0x2e7f80); x[2] = broadcast(x[0]);
        x[0] = _mm_set_ss(f(read(0x2e7f84, gp[esp] + 44)));
        at(0x2e7f8a); x[2] = ordered_mul_ps(x[2], x[1]);
        load_vector(0x2e7f8d, 1, gp[ecx]);
        gp[ecx] = read(0x2e7f90, gp[ebp] + 36);
        at(0x2e7f93); x[1] = ordered_add_ps(x[1], x[2]);
        load_vector(0x2e7f96, 2, gp[esi]);
        at(0x2e7f99); x[3] = x[0];
        at(0x2e7f9c); x[3] = broadcast(x[0]);
        at(0x2e7fa0); x[3] = ordered_mul_ps(x[3], x[2]);
        load_vector(0x2e7fa3, 2, gp[edx]);
        gp[edx] = read(0x2e7fa6, gp[ebp] + 40);
        at(0x2e7fa9); x[2] = ordered_add_ps(x[2], x[3]);
        at(0x2e7fac); x[0] = x[1];
        put_vector(0x2e7faf, gp[ecx], 1);
        gp[ecx] = read(0x2e7fb2, gp[ebp] + 24);
        at(0x2e7fb5); x[0] = _mm_sub_ps(x[0], x[2]);
        at(0x2e7fb8); x[0] = ordered_mul_ps(x[0], x[0]);
        put_vector(0x2e7fbb, gp[edx], 2);
        register_block(s, [&](auto visit) {
            visit(0x2e7fbe); x[1] = x[0];
            visit(0x2e7fc1); x[1] = lane_y(x[0]);
            visit(0x2e7fc5); x[2] = x[0];
            visit(0x2e7fc8); x[1] = ordered_add_ss(x[1], x[0]);
            visit(0x2e7fcc); x[2] = lane_z(x[0]);
            visit(0x2e7fd0); gp[eax] = gp[esp] + 44;
        });
        pop(0x2e7fd4, edi);
        at(0x2e7fd5); x[2] = ordered_add_ss(x[2], x[1]);
        store(0x2e7fd9, gp[eax], 4, low(x[2]));
        s.fp.push(scalar(0x2e7fdd, gp[esp] + 40));
        pop(0x2e7fe1, esi);
        publish(0x2e7fe2, gp[ecx]);
        pop(0x2e7fe4, ebx);
        leave(0x2e7fe5, 36);
    }
};
} // namespace halo2::native_live_hull
