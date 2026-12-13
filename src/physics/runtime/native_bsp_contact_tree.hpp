#pragma once

#include "halo2/detail/native_bsp_sphere_walk_layout.hpp"
#include "physics/runtime/native_bsp_contact_branch.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"

#include <cmath>

namespace halo2::native_bsp_contact_visit_detail {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
using namespace native_bsp_sphere_walk_detail;

// The 3D walk uses its caller's plane stack, including the overlapping
// projection/stop slots. Recursion preserves the original depth, argument
// words and leaf-result order through the observed 2D child.
template<bool Literal, SourcePhysicsContactImage Image, class State, class ProjectedTree>
class SphereTreeFrame {
    using Port = native_object_tick_detail::boundary::Port<State,true,Literal>;
    static constexpr std::uint32_t entry = Image == tu15 ? 0x1e6150u : 0x1e1890u;
    static constexpr std::uint32_t projected_tree = Image == tu15 ? 0x1e64d0u : 0x1e1c10u;
    static constexpr std::uint32_t projection_axes = ImageLayout<Image>::projection_axes;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;

    State &state;
    Port port;
    ProjectedTree &child;
    decltype(state.gp) &gp = state.gp;
    decltype(state.flags) &flags = state.flags;
    decltype(state.xmm) &xmm = state.xmm;

    static constexpr std::uint32_t pc(unsigned offset) { return entry + offset; }
    void at(unsigned offset) { port.at(pc(offset)); }
    std::uint32_t read(unsigned offset, std::uint32_t address, unsigned width = 4) {
        return port.read(pc(offset),address,width);
    }
    void store(unsigned offset, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        port.store(pc(offset),address,width,value);
    }
    __m128 scalar(unsigned offset, std::uint32_t address) { return sse::scalar(read(offset,address)); }
    std::uint32_t scalar_bits(unsigned lane) const {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[lane]));
    }
    static std::uint32_t widen(std::uint32_t word) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(word))));
    }
    std::uint32_t low(unsigned reg) const { return gp[reg] & 0xffu; }
    void push(unsigned offset, std::uint32_t value) {
        at(offset);
        native_crt_stack::push(state,pc(offset),value);
    }
    void pop(unsigned offset, unsigned reg) { gp[reg]=port.pop(pc(offset)); }
    void return_from_walk(unsigned frame_release, unsigned ret) {
        at(frame_release); gp[esp]=flags.plus(gp[esp],0x14u,4);
        port.ret(pc(ret),8u);
    }
    void increment_word(unsigned offset, std::uint32_t address) {
        const auto previous = read(offset,address);
        auto next = flags;
        const auto value = next.increment(previous,4,false);
        if (state.observe) {
            const SourcePhysicsContactRecordObserver commit = [&](const auto &record) {
                flags = next;
                state.observe(record);
            };
            physics_step_detail::w(state.memory,commit,pc(offset),address,4,value);
        } else {
            physics_step_detail::w(state.memory,state.observe,pc(offset),address,4,value);
            flags = next;
        }
    }

    void load_x87(unsigned offset, std::uint32_t address) {
        const auto value = read(offset,address);
        long double extended;
        asm volatile("flds %1\n\tfstpt %0" : "=m"(extended) : "m"(value) : "st");
        state.fp.push(extended);
    }
    void absolute_x87(unsigned offset) {
        at(offset);
        state.fp.st(0) = std::fabs(state.fp.st(0));
        state.fp.status &= ~0x200u;
    }
    void spill_x87(unsigned offset, std::uint32_t address) {
        at(offset);
        const auto input = state.fp.st(0);
        const auto previous = physics_contact_runtime_detail::source_x87_exception_flags();
        std::uint32_t value;
        std::uint16_t status;
        asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(value), "=m"(status) : "m"(input) : "st");
        bool retired = false;
        const auto commit = [&] {
            retired = true;
            state.fp.status = (state.fp.status & ~0x200u) | (status & 0x200u);
            state.fp.pop();
        };
        try {
            if (state.observe) {
                const SourcePhysicsContactRecordObserver publish = [&](const auto &store) {
                    commit();
                    state.observe(store);
                };
                physics_step_detail::w(state.memory,publish,pc(offset),address,4,value);
            } else {
                physics_step_detail::w(state.memory,state.observe,pc(offset),address,4,value);
                commit();
            }
        } catch (...) {
            if (!retired) physics_contact_runtime_detail::source_load_x87_exception_flags(previous);
            throw;
        }
    }
    void compare_x87(unsigned offset) {
        at(offset);
        const auto right = state.fp.st(1), left = state.fp.st(0);
        unsigned char carry, zero, parity;
        asm volatile("fldt %4\n\tfldt %3\n\tfcomip %%st(1),%%st\n\tsetb %0\n\tsete %1\n\tsetp %2\n\tfstp %%st(0)"
            : "=qm"(carry), "=qm"(zero), "=qm"(parity) : "m"(left), "m"(right) : "st", "cc");
        flags.cf=carry; flags.zf=zero; flags.pf=parity; flags.af=flags.sf=flags.of=false;
        state.fp.status &= ~0x200u;
        state.fp.pop();
    }

    // Both child encodings are read before classification. Cache hints own
    // callback sites but issue no data-bank loads in the source contract.
    void read_children() {
        gp[ebp]=read(0x01c,gp[edx]+BspLayout::nodes);
        gp[ecx]=read(0x01f,gp[ebp]+gp[eax]*BspLayout::node_stride+1u);
        gp[edi]=read(0x023,gp[ebp]+gp[eax]*BspLayout::node_stride+4u);
        at(0x027); gp[ebx]=gp[ebp]+gp[eax]*BspLayout::node_stride;
        at(0x02b); gp[ecx]=flags.right(gp[ecx],8,4,true);
        at(0x02e); gp[edi]=flags.right(gp[edi],8,4,true);
        at(0x031); flags.logic(gp[ecx]&leaf_bit,4);
        at(0x037);
        if (flags.zf) {
            at(0x039);
            at(0x03e); gp[ebp]+=gp[ecx]*BspLayout::node_stride;
            at(0x042);
        } else {
            at(0x044); flags.minus(gp[ecx],no_child,4);
            at(0x047);
            if (!flags.zf) {
                gp[ebp]=read(0x049,gp[edx]+BspLayout::leaves);
                at(0x04c); gp[eax]=gp[ecx];
                at(0x04e); gp[eax]=flags.logic(gp[eax]&leaf_index_mask,4);
                at(0x053);
                at(0x058); gp[eax]=gp[ebp]+gp[eax]*BspLayout::leaf_stride;
            }
        }
        at(0x05c); flags.logic(gp[edi]&leaf_bit,4);
        at(0x062);
        if (flags.zf) {
            gp[eax]=read(0x064,gp[edx]+BspLayout::nodes);
            at(0x067); gp[eax]+=gp[edi]*BspLayout::node_stride;
            at(0x06a);
        } else {
            at(0x06c); flags.minus(gp[edi],no_child,4);
            at(0x06f);
            if (flags.zf) return;
            gp[ebp]=read(0x071,gp[edx]+BspLayout::leaves);
            at(0x074); gp[eax]=gp[edi];
            at(0x076); gp[eax]=flags.logic(gp[eax]&leaf_index_mask,4);
            at(0x07b); gp[eax]=gp[ebp]+gp[eax]*BspLayout::leaf_stride;
        }
        at(0x07f);
    }

    bool straddles() {
        gp[ebp]=widen(read(0x082,gp[ebx],2));
        at(0x085); gp[eax]=gp[ebp];
        at(0x087); gp[eax]=flags.shift(gp[eax],4,4);
        gp[eax]=flags.plus(gp[eax],read(0x08a,gp[edx]+BspLayout::planes),4);
        gp[edx]=read(0x08d,gp[esi]+WalkLayout::center);
        xmm[0]=scalar(0x090,gp[edx]+8u);
        xmm[0]=sse::multiply(xmm[0],scalar(0x095,gp[eax]+8u));
        xmm[1]=scalar(0x09a,gp[edx]+4u);
        xmm[1]=sse::multiply(xmm[1],scalar(0x09f,gp[eax]+4u));
        at(0x0a4); xmm[0]=sse::add(xmm[0],xmm[1]);
        xmm[1]=scalar(0x0a8,gp[eax]);
        xmm[1]=sse::multiply(xmm[1],scalar(0x0ac,gp[edx]));
        at(0x0b0); xmm[0]=sse::add(xmm[0],xmm[1]);
        xmm[0]=sse::subtract(xmm[0],scalar(0x0b4,gp[eax]+12u));
        xmm[1]=scalar(0x0b9,gp[esi]+WalkLayout::radius);
        at(0x0be); flags.scalar_compare(xmm[1],xmm[0],false);
        at(0x0c1);
        if (flags.cf || flags.zf) {
            at(0x0c7); state.set(edx,flags.logic(0,1),1);
        } else {
            at(0x0c3); state.set(edx,1,1);
            at(0x0c5);
        }
        at(0x0c9); xmm[1]=sse::scalar(0);
        xmm[1]=sse::subtract(xmm[1],scalar(0x0cc,gp[esi]+WalkLayout::radius));
        at(0x0d1); flags.scalar_compare(xmm[0],xmm[1],false);
        at(0x0d4);
        if (flags.cf || flags.zf) {
            at(0x166); state.set(eax,flags.logic(0,1),1);
            return false;
        }
        at(0x0da); flags.logic(low(edx),1);
        at(0x0dc); state.set(eax,1,1);
        at(0x0de);
        return !flags.zf;
    }

    void visit_one_child() {
        at(0x168); gp[eax]=low(eax);
        at(0x16b); gp[ecx]=gp[ebx]+gp[eax]*2u;
        gp[edx]=read(0x16e,gp[eax]+gp[ecx]+1u);
        at(0x172); gp[edx]=flags.right(gp[edx],8,4,true);
        push(0x175,gp[edx]);
        push(0x176,gp[esi]);
        push(0x177,pc(0x17c)); walk();
        pop(0x17c,edi); pop(0x17d,esi); pop(0x17e,ebp); pop(0x17f,ebx);
        return_from_walk(0x180,0x183);
    }

    bool visit_both_children() {
        gp[edx]=read(0x0e4,gp[esi]+WalkLayout::depth);
        at(0x0e7); gp[ebp]=flags.logic(gp[ebp]|first_side_plane_mask,4);
        store(0x0ed,gp[esi]+WalkLayout::plane_stack+gp[edx]*4u,gp[ebp]);
        gp[ebp]=read(0x0f1,gp[esi]+WalkLayout::depth);
        push(0x0f4,gp[ecx]);
        at(0x0f5); gp[ebp]=flags.increment(gp[ebp],4,false);
        push(0x0f6,gp[esi]);
        store(0x0f7,gp[esi]+WalkLayout::depth,gp[ebp]);
        push(0x0fa,pc(0x0ff)); walk();
        state.set(eax,read(0x0ff,gp[esi]+WalkLayout::stop,1),1);
        at(0x105); flags.logic(low(eax),1);
        at(0x107);
        if (!flags.zf) {
            gp[eax]=read(0x109,gp[esi]+WalkLayout::output);
            gp[ecx]=read(0x10c,gp[eax]+ResultLayout::leaf_count);
            at(0x112); flags.logic(gp[ecx],4);
            at(0x114);
            if (!flags.zf && flags.sf==flags.of) return false;
        }

        gp[eax]=read(0x11a,gp[esi]+WalkLayout::depth);
        at(0x11d); gp[eax]=flags.increment(gp[eax],4,true);
        store(0x11e,gp[esi]+WalkLayout::depth,gp[eax]);
        at(0x121); gp[ecx]=flags.logic(0,4);
        state.set(ecx,read(0x123,gp[ebx],2),2);
        push(0x126,gp[edi]);
        push(0x127,gp[esi]);
        at(0x128); gp[ecx]=flags.logic(gp[ecx]&plane_index_mask,4);
        store(0x12e,gp[esi]+WalkLayout::plane_stack+gp[eax]*4u,gp[ecx]);
        increment_word(0x132,gp[esi]+WalkLayout::depth);
        push(0x135,pc(0x13a)); walk();
        state.set(eax,read(0x13a,gp[esi]+WalkLayout::stop,1),1);
        at(0x140); flags.logic(low(eax),1);
        at(0x142);
        if (!flags.zf) {
            gp[edx]=read(0x144,gp[esi]+WalkLayout::output);
            gp[eax]=read(0x147,gp[edx]+ResultLayout::leaf_count);
            at(0x14d); flags.logic(gp[eax],4);
            at(0x14f);
            if (!flags.zf && flags.sf==flags.of) return false;
        }

        gp[eax]=read(0x155,gp[esi]+WalkLayout::depth);
        pop(0x158,edi);
        at(0x159); gp[eax]=flags.increment(gp[eax],4,true);
        store(0x15a,gp[esi]+WalkLayout::depth,gp[eax]);
        pop(0x15d,esi); pop(0x15e,ebp); pop(0x15f,ebx);
        return_from_walk(0x160,0x163);
        return true;
    }

    bool matches_stacked_plane() {
        gp[edi]=read(0x1e0,gp[esi]+WalkLayout::bsp);
        gp[eax]=read(0x1e2,gp[edi]+BspLayout::references);
        at(0x1e5); gp[ebp]=gp[eax]+gp[ebx]*BspLayout::reference_stride;
        gp[eax]=read(0x1e8,gp[esi]+WalkLayout::depth);
        at(0x1eb); gp[edx]=flags.logic(0,4);
        at(0x1ed); flags.logic(gp[eax],4);
        at(0x1ef);
        if (flags.zf || flags.sf!=flags.of) return false;
        gp[eax]=widen(read(0x1f5,gp[ebp],2));
        at(0x1f9); gp[ecx]=flags.logic(0,4);
        at(0x1fb);
        do {
            flags.minus(read(0x200,gp[esi]+WalkLayout::plane_stack+gp[ecx]*4u),gp[eax],4);
            at(0x204);
            if (flags.zf) return true;
            at(0x206); gp[edx]=flags.increment(gp[edx],4,false);
            at(0x207); gp[ecx]=widen(gp[edx]);
            flags.minus(gp[ecx],read(0x20a,gp[esi]+WalkLayout::depth),4);
            at(0x20d);
        } while (flags.sf!=flags.of);
        at(0x20f);
        return false;
    }

    // First compute the three projected coordinates in source SSE operand
    // order. The original spills the absolute plane components through x87
    // while computing those coordinates, including over the dead arguments.
    void project_components() {
        gp[ecx]=read(0x214,gp[edi]+BspLayout::planes);
        at(0x217); xmm[1]=sse::scalar(0);
        at(0x21a); gp[eax]=flags.logic(gp[eax]&plane_index_mask,4);
        at(0x21f); gp[eax]=flags.shift(gp[eax],4,4);
        load_x87(0x222,gp[eax]+gp[ecx]);
        at(0x225); gp[eax]=flags.plus(gp[eax],gp[ecx],4);
        gp[ecx]=read(0x227,gp[esi]+WalkLayout::center);
        absolute_x87(0x22a);
        xmm[2]=scalar(0x22c,gp[ecx]+8u);
        xmm[2]=sse::multiply(xmm[2],scalar(0x231,gp[eax]+8u));
        xmm[0]=scalar(0x236,gp[ecx]+4u);
        xmm[0]=sse::multiply(xmm[0],scalar(0x23b,gp[eax]+4u));
        at(0x240); xmm[2]=sse::add(xmm[2],xmm[0]);
        xmm[0]=scalar(0x244,gp[ecx]);
        xmm[0]=sse::multiply(xmm[0],scalar(0x248,gp[eax]));
        at(0x24c); xmm[2]=sse::add(xmm[2],xmm[0]);
        xmm[2]=sse::subtract(xmm[2],scalar(0x250,gp[eax]+12u));
        spill_x87(0x255,gp[esp]+0x10u);
        load_x87(0x259,gp[eax]+4u);
        at(0x25c); xmm[0]=xmm[1];
        absolute_x87(0x25f);
        at(0x261); xmm[0]=sse::subtract(xmm[0],xmm[2]);
        spill_x87(0x265,gp[esp]+0x2cu);
        load_x87(0x269,gp[eax]+8u);
        at(0x26c); xmm[2]=xmm[0];
        xmm[2]=sse::multiply(xmm[2],scalar(0x26f,gp[eax]));
        absolute_x87(0x273);
        xmm[2]=sse::add(xmm[2],scalar(0x275,gp[ecx]));
        store(0x279,gp[esp]+0x18u,scalar_bits(2));
        at(0x27f); xmm[2]=xmm[0];
        xmm[2]=sse::multiply(xmm[2],scalar(0x282,gp[eax]+4u));
        xmm[2]=sse::add(xmm[2],scalar(0x287,gp[ecx]+4u));
        store(0x28c,gp[esp]+0x1cu,scalar_bits(2));
        xmm[2]=scalar(0x292,gp[eax]+8u);
        spill_x87(0x297,gp[esp]+0x28u);
        load_x87(0x29b,gp[esp]+0x2cu);
        at(0x29f); xmm[2]=sse::multiply(xmm[2],xmm[0]);
        load_x87(0x2a3,gp[esp]+0x28u);
        xmm[2]=sse::add(xmm[2],scalar(0x2a7,gp[ecx]+8u));
        xmm[0]=scalar(0x2ac,gp[esp]+0x10u);
        compare_x87(0x2b2);
        at(0x2b4); state.fp.status &= ~0x200u; state.fp.pop();
        store(0x2b6,gp[esp]+0x20u,scalar_bits(2));
    }

    void select_axis() {
        at(0x2bc);
        if (!flags.cf) {
            xmm[2]=scalar(0x2be,gp[esp]+0x28u);
            at(0x2c4); flags.scalar_compare(xmm[2],xmm[0],false);
            at(0x2c7);
            if (!flags.cf) {
                at(0x2c9); gp[ecx]=2;
                at(0x2ce);
                return;
            }
        }
        xmm[2]=scalar(0x2d0,gp[esp]+0x2cu);
        at(0x2d6); flags.scalar_compare(xmm[2],xmm[0],false);
        at(0x2d9);
        if (flags.cf) {
            at(0x2e2); gp[ecx]=flags.logic(0,4);
        } else {
            at(0x2db); gp[ecx]=1;
            at(0x2e0);
        }
    }

    void visit_projection() {
        project_components();
        select_axis();
        store(0x2e4,gp[esi]+WalkLayout::axis,gp[ecx],2);
        at(0x2eb); gp[ecx]=widen(gp[ecx]);
        xmm[0]=scalar(0x2ee,gp[eax]+gp[ecx]*4u);
        at(0x2f3); flags.scalar_compare(xmm[0],xmm[1],false);
        at(0x2f6);
        if (flags.cf || flags.zf) {
            at(0x2ff); gp[eax]=flags.logic(0,4);
        } else {
            at(0x2f8); gp[eax]=1;
            at(0x2fd);
        }
        at(0x301); gp[edx]=flags.logic(0,4);
        state.set(edx,read(0x303,gp[ebp],2),2);
        at(0x307); gp[edx]=flags.right(gp[edx],15,4,false);
        at(0x30a); gp[edx]=flags.logic(gp[edx]&1u,4);
        at(0x30d); flags.minus(low(eax),low(edx),1);
        at(0x30f); state.set(eax,!flags.zf,1);
        store(0x312,gp[esi]+WalkLayout::winding,low(eax),1);
        at(0x318); gp[eax]=low(eax);
        at(0x31b); gp[eax]+=gp[ecx]*2u;
        at(0x31e); gp[eax]*=3u;
        at(0x321); gp[eax]=flags.shift(gp[eax],1,4);
        gp[ecx]=widen(read(0x323,projection_axes+gp[eax]+2u,2));
        gp[edx]=widen(read(0x32a,projection_axes+gp[eax],2));
        xmm[0]=scalar(0x331,gp[esp]+gp[ecx]*4u+0x18u);
        gp[eax]=read(0x337,gp[esp]+gp[edx]*4u+0x18u);
        store(0x33b,gp[esi]+WalkLayout::projected_u,gp[eax]);
        store(0x341,gp[esi]+WalkLayout::projected_v,scalar_bits(0));
        gp[ecx]=widen(read(0x349,gp[ebp]+2u,2));
        push(0x34d,gp[ecx]);
        push(0x34e,gp[esi]);
        push(0x34f,pc(0x354)); port.enter(projected_tree,child);
    }

    void visit_leaf() {
        at(0x186); flags.minus(gp[eax],no_child,4);
        at(0x189);
        if (flags.zf) return;
        gp[ecx]=read(0x18f,gp[edx]+BspLayout::leaves);
        at(0x192); gp[eax]=flags.logic(gp[eax]&leaf_index_mask,4);
        at(0x197); gp[edi]=gp[ecx]+gp[eax]*BspLayout::leaf_stride;
        gp[ecx]=read(0x19a,gp[esi]+WalkLayout::output);
        gp[edx]=read(0x19d,gp[ecx]+ResultLayout::leaf_count);
        at(0x1a3); flags.minus(gp[edx],result_leaf_capacity,4);
        store(0x1a9,gp[esp]+0x14u,gp[edi]);
        at(0x1ad);
        if (flags.sf!=flags.of) {
            store(0x1af,gp[ecx]+gp[edx]*4u+ResultLayout::leaves,gp[eax]);
            gp[eax]=read(0x1b6,gp[esi]+WalkLayout::output);
            increment_word(0x1b9,gp[eax]+ResultLayout::leaf_count);
        }
        state.set(eax,read(0x1bf,gp[esi]+WalkLayout::stop,1),1);
        at(0x1c5); flags.logic(low(eax),1);
        at(0x1c7);
        if (!flags.zf) return;
        gp[ebx]=read(0x1cd,gp[edi]+2u,2);
        gp[edx]=read(0x1d1,gp[edi]+1u,1);
        at(0x1d5); gp[edx]=flags.plus(gp[edx],gp[ebx],4);
        at(0x1d7); flags.minus(gp[ebx],gp[edx],4);
        at(0x1d9);
        if (flags.sf==flags.of) return;
        at(0x1df);
        do {
            if (matches_stacked_plane()) visit_projection();
            gp[eax]=read(0x354,gp[esp]+0x14u);
            gp[edx]=read(0x358,gp[eax]+2u,2);
            gp[eax]=read(0x35c,gp[eax]+1u,1);
            at(0x360); gp[ebx]=flags.increment(gp[ebx],4,false);
            at(0x361); gp[edx]=flags.plus(gp[edx],gp[eax],4);
            at(0x363); flags.minus(gp[ebx],gp[edx],4);
            at(0x365);
        } while (flags.sf!=flags.of);
    }

public:
    SphereTreeFrame(State &value, ProjectedTree &next) : state(value),port(state,nullptr,nullptr,{}),child(next) {}

    void walk() {
        gp[eax]=read(0x000,gp[esp]+8u);
        at(0x004); gp[esp]=flags.minus(gp[esp],0x14u,4);
        at(0x007); flags.logic(gp[eax]&leaf_bit,4);
        push(0x00c,gp[ebx]); push(0x00d,gp[ebp]); push(0x00e,gp[esi]);
        gp[esi]=read(0x00f,gp[esp]+0x24u);
        gp[edx]=read(0x013,gp[esi]+WalkLayout::bsp);
        push(0x015,gp[edi]);
        at(0x016);
        if (!flags.zf) visit_leaf();
        else {
            read_children();
            if (!straddles()) { visit_one_child(); return; }
            if (visit_both_children()) return;
        }
        pop(0x36b,edi); pop(0x36c,esi); pop(0x36d,ebp); pop(0x36e,ebx);
        return_from_walk(0x36f,0x372);
    }
};

template<bool Literal, SourcePhysicsContactImage Image, class State, class ProjectedTree>
void visit_sphere_tree(State &state, ProjectedTree &&child) {
    SphereTreeFrame<Literal,Image,State,std::remove_reference_t<ProjectedTree>>{state,child}.walk();
}
#else
template<bool Literal, SourcePhysicsContactImage Image, class State, class ProjectedTree>
void visit_sphere_tree(State &, ProjectedTree &&) {
    throw std::runtime_error("Native BSP sphere traversal arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_bsp_contact_visit_detail
