#pragma once

#include "halo2/detail/native_bsp_contact_ring.hpp"
#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_bsp_contact_visit_detail {

using namespace native_bsp_contact_ring_detail;

inline constexpr auto tu15 = SourcePhysicsContactImage::TitleUpdate15;
inline constexpr auto map_pack = SourcePhysicsContactImage::MapPack11;

template<SourcePhysicsContactImage Image> struct ImageLayout;
template<> struct ImageLayout<tu15> {
    static constexpr std::uint32_t entry = 0x1e6570u;
    static constexpr std::uint32_t projection_axes = 0x44ac8cu;
    static constexpr std::uint32_t intersects = 0x120fa0u;
};
template<> struct ImageLayout<map_pack> {
    static constexpr std::uint32_t entry = 0x1e1cb0u;
    static constexpr std::uint32_t projection_axes = 0x4471e4u;
    static constexpr std::uint32_t intersects = 0x11fd00u;
};

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace sse = native_bsp_surface_2d_detail;
inline __m128 subtract_components(__m128 a, __m128 b) {
    asm volatile("subps %1,%0" : "+x"(a) : "x"(b));
    return a;
}
inline __m128 square_components(__m128 a) {
    asm volatile("mulps %0,%0" : "+x"(a));
    return a;
}

// This frame adapts the mapped BSP records and observed callback ABI to the
// same edge-ring walk as object placement. Word rereads retain their original
// order so an observing store may change what a following access sees.
template<bool Literal, SourcePhysicsContactImage Image, class State, class Child>
class ContactFrame {
    using Layout = ImageLayout<Image>;
    using Port = native_object_tick_detail::boundary::Port<State, true, Literal>;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;
    static constexpr std::uint32_t walk_bsp = 0, walk_breakable_limit = 4, walk_breakable_bits = 8,
        walk_center = 12, walk_radius = 16, walk_output = 20, walk_axis = 0x21cu,
        walk_winding = 0x21eu, walk_projected_x = 0x220u, walk_projected_y = 0x224u;
    static constexpr std::uint32_t bsp_surfaces = 0x2cu, bsp_edges = 0x34u, bsp_vertices = 0x3cu;
    static constexpr std::uint32_t vertex_list = 0x808u, edge_list = 0x404u, surface_list = 0;
    static constexpr std::uint32_t list_capacity = 256;
    static constexpr unsigned record_start_edge = 2, edge_first_next = 4, edge_back_surface = 10;
    static constexpr std::uint32_t saved_surface = 0x3cu, saved_side = 0x28u, touched = 0x13u;

    State &state;
    Port port;
    Child &child;
    decltype(state.gp) &gp = state.gp;
    decltype(state.flags) &flags = state.flags;
    decltype(state.xmm) &xmm = state.xmm;

    static constexpr std::uint32_t pc(std::uint32_t site) { return Layout::entry + site; }
    void at(std::uint32_t site) { port.at(pc(site)); }
    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned size = 4) {
        return port.read(pc(site), address, size);
    }
    std::uint32_t low_byte(unsigned reg) const { return gp[reg] & 255u; }
    static std::uint32_t sign_half(std::uint32_t value) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
    }
    void stack_store(std::uint32_t site, std::uint32_t offset, std::uint32_t value, unsigned width = 4) {
        port.store(pc(site), gp[esp] + offset, width, value);
    }
    void push(std::uint32_t site, unsigned reg) { port.push(pc(site), gp[reg]); }
    void clear(std::uint32_t site, unsigned reg) {
        at(site);
        gp[reg] = flags.logic(0, 4);
    }
    std::uint32_t scalar_bits(unsigned lane) const {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(xmm[lane]));
    }
    __m128 scalar(std::uint32_t site, std::uint32_t address) { return sse::scalar(read(site, address)); }
    // Counts and cursors are live at both the entry write and the increment.
    // Keep the read/modify/write on the count's original instruction.
    void increment_count(std::uint32_t site, std::uint32_t address) {
        const auto current = read(site, address);
        const auto updated = flags.increment(current, 4, false);
        physics_step_detail::w(state.memory, state.observe, pc(site), address, 4, updated);
    }

    bool admit_surface() {
        at(0x000); gp[esp] = flags.minus(gp[esp], 0x28u, 4);
        gp[edx] = read(0x003, gp[esp] + 0x2cu);
        push(0x007, ebp);
        push(0x008, esi);
        at(0x009); gp[esi] = gp[eax];
        gp[eax] = read(0x00b, gp[esi] + walk_bsp);
        gp[ecx] = read(0x00d, gp[eax] + bsp_surfaces);
        state.set(eax, read(0x010, gp[ecx] + gp[edx] * 8u + 4u, 1), 1);
        at(0x014); flags.logic(low_byte(eax) & 8u, 1);
        at(0x016); gp[ebp] = gp[ecx] + gp[edx] * 8u;
        push(0x019, edi);
        stack_store(0x01a, 0x14u, gp[ebp]);
        at(0x01e);
        if (flags.zf) return true;

        gp[eax] = read(0x020, gp[ebp] + 5u, 1);
        flags.minus(gp[eax] & 0xffffu, read(0x024, gp[esi] + walk_breakable_limit, 2), 2);
        at(0x028);
        if (flags.sf == flags.of) return true;

        gp[ecx] = read(0x02a, gp[ebp] + 5u, 1);
        gp[eax] = read(0x02e, gp[esi] + walk_breakable_bits);
        at(0x031); gp[edx] = gp[ecx];
        at(0x033); gp[ecx] = flags.logic(gp[ecx] & 31u, 4);
        at(0x036); gp[edi] = 1;
        at(0x03b); gp[edi] = flags.shift(gp[edi], low_byte(ecx), 4);
        at(0x03d); gp[edx] = flags.right(gp[edx], 5, 4, false);
        flags.logic(read(0x040, gp[eax] + gp[edx] * 4u) & gp[edi], 4);
        at(0x043);
        return !flags.zf;
    }

    // Vertices and edges use the same list protocol with different register and PC slots.
    void add_vertex() {
        gp[eax] = read(0x0d9, gp[esi] + walk_output);
        gp[ebp] = read(0x0dc, gp[eax] + vertex_list);
        clear(0x0e2, ebx);
        at(0x0e4); flags.logic(gp[ebp], 4);
        at(0x0e6);
        bool duplicate = false;
        if (!flags.zf && flags.sf == flags.of) {
            clear(0x0e8, ecx);
            at(0x0ea);
            do {
                flags.minus(read(0x0f0, gp[eax] + vertex_list + 4u + gp[ecx] * 4u), gp[edx], 4);
                at(0x0f7);
                if (flags.zf) {
                    duplicate = true;
                    break;
                }
                at(0x0f9); gp[ebx] = flags.increment(gp[ebx], 4, false);
                at(0x0fa); gp[ecx] = sign_half(gp[ebx]);
                flags.minus(gp[ecx], read(0x0fd, gp[eax] + vertex_list), 4);
                at(0x103);
            } while (flags.sf != flags.of);
        }
        if (!duplicate) {
            at(0x105); flags.minus(gp[ebp], list_capacity, 4);
            at(0x10b);
            if (flags.sf != flags.of) {
                port.store(pc(0x10d), gp[eax] + vertex_list + 4u + gp[ebp] * 4u, 4, gp[edx]);
                increment_count(0x114, gp[eax] + vertex_list);
            }
        }
        gp[ebx] = read(0x11a, gp[esp] + saved_side);
        gp[ebp] = read(0x11e, gp[esp] + 0x18u);
        stack_store(0x122, touched, 1, 1);
    }

    RingStep visit_vertex(std::uint32_t edge) {
        gp[ecx] = read(0x064, gp[esi] + walk_bsp);
        at(0x066); gp[edx] = edge * 3u;
        gp[eax] = read(0x069, gp[ecx] + bsp_edges);
        at(0x06c); gp[edi] = gp[eax] + gp[edx] * 4u;
        gp[edx] = sign_half(read(0x06f, gp[edi] + edge_back_surface, 2));
        flags.minus(gp[edx], read(0x073, gp[esp] + saved_surface), 4);
        at(0x077); state.set(eax, flags.zf, 1);
        at(0x07a); gp[ebx] = low_byte(eax);
        gp[edx] = read(0x07d, gp[edi] + gp[ebx] * 2u, 2);
        at(0x081); gp[eax] = gp[edx];
        at(0x083); gp[eax] = flags.shift(gp[eax], 4, 4);
        gp[eax] = flags.plus(gp[eax], read(0x086, gp[ecx] + bsp_vertices), 4);
        gp[ecx] = read(0x089, gp[esi] + walk_center);
        stack_store(0x08c, saved_side, gp[ebx]);
        stack_store(0x090, 0x20u, gp[eax]);
        stack_store(0x094, 0x1cu, gp[ecx]);
        gp[eax] = read(0x098, gp[esp] + 0x24u);
        gp[ecx] = read(0x09c, gp[esp] + 0x20u);
        xmm[0] = scalar(0x0a0, gp[ecx]);
        xmm[0] = port.read_half(pc(0x0a4), gp[ecx] + 4u, xmm[0], 8);
        gp[ecx] = read(0x0a8, gp[esp] + 0x1cu);
        xmm[1] = scalar(0x0ac, gp[ecx]);
        xmm[1] = port.read_half(pc(0x0b0), gp[ecx] + 4u, xmm[1], 8);
        at(0x0b4); xmm[0] = subtract_components(xmm[0], xmm[1]);
        at(0x0b7); xmm[0] = square_components(xmm[0]);
        at(0x0ba); xmm[2] = _mm_move_ss(xmm[2], xmm[0]);
        at(0x0be); xmm[0] = _mm_shuffle_ps(xmm[0], xmm[0], 14);
        at(0x0c2); xmm[2] = sse::add(xmm[2], xmm[0]);
        at(0x0c6); xmm[0] = _mm_shuffle_ps(xmm[0], xmm[0], 57);
        at(0x0ca); xmm[2] = sse::add(xmm[2], xmm[0]);
        port.store(pc(0x0ce), gp[eax], 4, scalar_bits(2));
        flags.scalar_compare(xmm[3], scalar(0x0d2, gp[esp] + 0x14u), false);
        at(0x0d7);
        if (!flags.cf) add_vertex();

        gp[eax] = read(0x127, gp[edi] + edge_first_next + gp[ebx] * 2u, 2);
        gp[edx] = read(0x12c, gp[ebp] + record_start_edge, 2);
        at(0x130); flags.minus(gp[eax], gp[edx], 4);
        at(0x132);
        return follow_edge(gp[eax], gp[edx]);
    }

    void add_edge() {
        gp[eax] = read(0x1bc, gp[esi] + walk_output);
        gp[ebp] = read(0x1bf, gp[eax] + edge_list);
        clear(0x1c5, edx);
        at(0x1c7); flags.logic(gp[ebp], 4);
        at(0x1c9);
        bool duplicate = false;
        if (!flags.zf && flags.sf == flags.of) {
            clear(0x1cb, ecx);
            at(0x1cd);
            do {
                flags.minus(read(0x1d0, gp[eax] + edge_list + 4u + gp[ecx] * 4u), gp[ebx], 4);
                at(0x1d7);
                if (flags.zf) {
                    duplicate = true;
                    break;
                }
                at(0x1d9); gp[edx] = flags.increment(gp[edx], 4, false);
                at(0x1da); gp[ecx] = sign_half(gp[edx]);
                flags.minus(gp[ecx], read(0x1dd, gp[eax] + edge_list), 4);
                at(0x1e3);
            } while (flags.sf != flags.of);
        }
        if (!duplicate) {
            at(0x1e5); flags.minus(gp[ebp], list_capacity, 4);
            at(0x1eb);
            if (flags.sf != flags.of) {
                port.store(pc(0x1ed), gp[eax] + edge_list + 4u + gp[ebp] * 4u, 4, gp[ebx]);
                increment_count(0x1f4, gp[eax] + edge_list);
            }
        }
        stack_store(0x1fa, touched, 1, 1);
    }

    RingStep visit_edge(std::uint32_t edge) {
        gp[eax] = read(0x140, gp[esi] + walk_bsp);
        gp[edx] = read(0x142, gp[eax] + bsp_edges);
        gp[ebp] = read(0x145, gp[eax] + bsp_vertices);
        at(0x148); gp[ecx] = edge * 3u;
        at(0x14b); gp[edi] = gp[edx] + gp[ecx] * 4u;
        gp[ecx] = sign_half(read(0x14e, gp[edi] + edge_back_surface, 2));
        flags.minus(gp[ecx], read(0x152, gp[esp] + saved_surface), 4);
        at(0x156); state.set(edx, flags.zf, 1);
        at(0x159); gp[ecx] = low_byte(edx);
        stack_store(0x15c, saved_side, gp[ecx]);
        gp[ecx] = read(0x160, gp[edi] + gp[ecx] * 2u, 2);
        clear(0x164, eax);
        at(0x166); gp[ecx] = flags.shift(gp[ecx], 4, 4);
        at(0x169); gp[ecx] = flags.plus(gp[ecx], gp[ebp], 4);
        at(0x16b); flags.logic(low_byte(edx), 1);
        gp[edx] = read(0x16d, gp[esi] + walk_radius);
        at(0x170); state.set(eax, flags.zf, 1);
        push(0x173, edx);
        at(0x174); gp[edx] = gp[esp] + 0x30u;
        gp[eax] = read(0x178, gp[edi] + gp[eax] * 2u, 2);
        at(0x17c); gp[eax] = flags.shift(gp[eax], 4, 4);
        xmm[0] = scalar(0x17f, gp[eax] + gp[ebp]);
        xmm[0] = sse::subtract(xmm[0], scalar(0x184, gp[ecx]));
        at(0x188); gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        stack_store(0x18a, 0x30u, scalar_bits(0));
        xmm[0] = scalar(0x190, gp[eax] + 4u);
        xmm[0] = sse::subtract(xmm[0], scalar(0x195, gp[ecx] + 4u));
        stack_store(0x19a, 0x34u, scalar_bits(0));
        xmm[0] = scalar(0x1a0, gp[eax] + 8u);
        xmm[0] = sse::subtract(xmm[0], scalar(0x1a5, gp[ecx] + 8u));
        gp[eax] = read(0x1aa, gp[esi] + walk_center);
        stack_store(0x1ad, 0x38u, scalar_bits(0));
        port.push(pc(0x1b3), pc(0x1b8));
        child(state, Layout::intersects, pc(0x1b3));
        at(0x1b8); flags.logic(low_byte(eax), 1);
        at(0x1ba);
        if (!flags.zf) add_edge();

        gp[eax] = read(0x1ff, gp[esp] + saved_side);
        gp[ecx] = read(0x203, gp[esp] + 0x18u);
        gp[ebx] = read(0x207, gp[edi] + edge_first_next + gp[eax] * 2u, 2);
        gp[edx] = read(0x20c, gp[ecx] + record_start_edge, 2);
        at(0x210); flags.minus(gp[ebx], gp[edx], 4);
        at(0x212);
        return follow_edge(gp[ebx], gp[edx]);
    }

    bool projected_inside() {
        at(0x224); xmm[4] = _mm_setzero_ps();
        at(0x227); gp[eax] = gp[ecx];
        gp[ecx] = read(0x229, gp[esi] + walk_bsp);
        gp[edx] = read(0x22b, gp[ecx] + bsp_edges);
        gp[ebp] = read(0x22e, gp[ecx] + bsp_vertices);
        state.set(ecx, read(0x231, gp[esi] + walk_winding, 1), 1);
        gp[eax] = read(0x237, gp[eax] + record_start_edge, 2);
        at(0x23b); gp[ecx] = low_byte(ecx);
        stack_store(0x23e, saved_side, gp[edx]);
        gp[edx] = sign_half(read(0x242, gp[esi] + walk_axis, 2));
        at(0x249); gp[ecx] += gp[edx] * 2u;
        at(0x24c); gp[ecx] *= 3u;
        at(0x24f); gp[ecx] = flags.shift(gp[ecx], 1, 4);
        gp[edx] = sign_half(read(0x251, Layout::projection_axes + gp[ecx], 2));
        gp[ecx] = sign_half(read(0x258, Layout::projection_axes + gp[ecx] + 2u, 2));
        at(0x25f); gp[edx] = flags.shift(gp[edx], 2, 4);
        at(0x262); gp[ecx] = flags.shift(gp[ecx], 2, 4);
        stack_store(0x265, 0x18u, gp[eax]);
        stack_store(0x269, 0x24u, gp[edx]);
        stack_store(0x26d, 0x20u, gp[ecx]);
        return walk_ring(gp[eax], [&](std::uint32_t edge) { return test_projected_edge(edge); });
    }

    RingStep test_projected_edge(std::uint32_t edge) {
        at(0x271); gp[edx] = edge * 3u;
        gp[eax] = read(0x274, gp[esp] + saved_side);
        gp[ecx] = sign_half(read(0x278, gp[eax] + gp[edx] * 4u + edge_back_surface, 2));
        at(0x27d); gp[edi] = gp[eax] + gp[edx] * 4u;
        flags.minus(gp[ecx], read(0x280, gp[esp] + saved_surface), 4);
        at(0x284); state.set(ecx, flags.zf, 1);
        gp[ebx] = read(0x287, gp[esi] + walk_winding, 1);
        at(0x28e); gp[eax] = low_byte(ecx);
        stack_store(0x291, 0x1cu, gp[eax]);
        gp[eax] = read(0x295, gp[edi] + gp[eax] * 2u, 2);
        clear(0x299, edx);
        at(0x29b); gp[eax] = flags.shift(gp[eax], 4, 4);
        at(0x29e); gp[eax] = flags.plus(gp[eax], gp[ebp], 4);
        at(0x2a0); flags.logic(low_byte(ecx), 1);
        at(0x2a2); state.set(edx, flags.zf, 1);
        gp[ecx] = read(0x2a5, gp[edi] + gp[edx] * 2u, 2);
        gp[edx] = sign_half(read(0x2a9, gp[esi] + walk_axis, 2));
        at(0x2b0); gp[edx] = gp[ebx] + gp[edx] * 2u;
        at(0x2b3); gp[edx] *= 3u;
        at(0x2b6); gp[edx] = flags.shift(gp[edx], 1, 4);
        gp[ebx] = sign_half(read(0x2b8, Layout::projection_axes + gp[edx], 2));
        gp[edx] = sign_half(read(0x2bf, Layout::projection_axes + gp[edx] + 2u, 2));
        xmm[2] = scalar(0x2c6, gp[eax] + gp[edx] * 4u);
        xmm[1] = scalar(0x2cb, gp[eax] + gp[ebx] * 4u);
        gp[eax] = read(0x2d0, gp[esp] + 0x24u);
        gp[edx] = read(0x2d4, gp[esp] + 0x20u);
        xmm[1] = sse::subtract(xmm[1], scalar(0x2d8, gp[esi] + walk_projected_x));
        xmm[2] = sse::subtract(xmm[2], scalar(0x2e0, gp[esi] + walk_projected_y));
        at(0x2e8); gp[ecx] = flags.shift(gp[ecx], 4, 4);
        at(0x2eb); gp[ecx] = flags.plus(gp[ecx], gp[ebp], 4);
        xmm[3] = scalar(0x2ed, gp[eax] + gp[ecx]);
        xmm[0] = scalar(0x2f2, gp[edx] + gp[ecx]);
        xmm[0] = sse::subtract(xmm[0], scalar(0x2f7, gp[esi] + walk_projected_y));
        xmm[3] = sse::subtract(xmm[3], scalar(0x2ff, gp[esi] + walk_projected_x));
        at(0x307); xmm[0] = sse::multiply(xmm[0], xmm[1]);
        at(0x30b); xmm[2] = sse::multiply(xmm[2], xmm[3]);
        at(0x30f); xmm[0] = sse::subtract(xmm[0], xmm[2]);
        at(0x313); flags.scalar_compare(xmm[4], xmm[0], false);
        at(0x316);
        if (!flags.cf && !flags.zf) return {edge, RingProgress::outside};

        gp[eax] = read(0x318, gp[esp] + 0x1cu);
        gp[eax] = read(0x31c, gp[edi] + edge_first_next + gp[eax] * 2u, 2);
        const auto first = read(0x321, gp[esp] + 0x18u);
        flags.minus(gp[eax], first, 4);
        at(0x325);
        return follow_edge(gp[eax], first);
    }

    void add_surface() {
        gp[esi] = read(0x32b, gp[esi] + walk_output);
        gp[edx] = read(0x32e, gp[esi] + surface_list);
        clear(0x330, ecx);
        at(0x332); flags.logic(gp[edx], 4);
        at(0x334);
        if (!flags.zf && flags.sf == flags.of) {
            clear(0x336, eax);
            at(0x338);
            do {
                gp[eax] = read(0x340, gp[esi] + surface_list + 4u + gp[eax] * 4u);
                flags.minus(gp[eax], read(0x344, gp[esp] + saved_surface), 4);
                at(0x348);
                if (flags.zf) return;
                gp[edi] = read(0x34a, gp[esi] + surface_list);
                at(0x34c); gp[ecx] = flags.increment(gp[ecx], 4, false);
                at(0x34d); gp[eax] = sign_half(gp[ecx]);
                at(0x350); flags.minus(gp[eax], gp[edi], 4);
                at(0x352);
            } while (flags.sf != flags.of);
        }
        at(0x354); flags.minus(gp[edx], list_capacity, 4);
        at(0x35a);
        if (flags.sf == flags.of) return;
        gp[ecx] = read(0x35c, gp[esp] + saved_surface);
        port.store(pc(0x360), gp[esi] + surface_list + 4u + gp[edx] * 4u, 4, gp[ecx]);
        increment_count(0x364, gp[esi] + surface_list);
    }

    void finish() {
        gp[edi] = port.pop(pc(0x367));
        gp[esi] = port.pop(pc(0x368));
        gp[ebp] = port.pop(pc(0x369));
        at(0x36a); gp[esp] = flags.plus(gp[esp], 0x28u, 4);
        port.ret(pc(0x36d), 4);
    }

public:
    ContactFrame(State &active, Child &invoke) : state(active), port(active, nullptr, nullptr, {}), child(invoke) {}

    void visit() {
        if (!admit_surface()) {
            finish();
            return;
        }
        xmm[3] = scalar(0x049, gp[esi] + walk_radius);
        gp[eax] = read(0x04e, gp[ebp] + record_start_edge, 2);
        at(0x052); gp[ecx] = gp[esp] + 0x10u;
        stack_store(0x056, 0x0fu, 0, 1);
        at(0x05b); xmm[3] = sse::multiply(xmm[3], xmm[3]);
        stack_store(0x05f, 0x20u, gp[ecx]);
        push(0x063, ebx);
        walk_ring(gp[eax], [&](std::uint32_t edge) { return visit_vertex(edge); });
        gp[ebx] = read(0x138, gp[ebp] + record_start_edge, 2);
        at(0x13c);
        walk_ring(gp[ebx], [&](std::uint32_t edge) { return visit_edge(edge); });
        state.set(eax, read(0x218, gp[esp] + touched, 1), 1);
        at(0x21c); flags.logic(low_byte(eax), 1);
        at(0x21e);
        if (!flags.zf || projected_inside()) add_surface();
        gp[ebx] = port.pop(pc(0x366));
        finish();
    }
};

template<bool Literal, SourcePhysicsContactImage Image, class State, class Child>
void visit(State &state, Child child) {
    ContactFrame<Literal, Image, State, Child> frame(state, child);
    frame.visit();
}
#endif

} // namespace halo2::native_bsp_contact_visit_detail
