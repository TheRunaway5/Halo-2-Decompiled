#pragma once
#include "physics/runtime/native_tu15_motion_call.hpp"
#include "physics/runtime/native_tu15_frame_body_matrix.hpp"
#include "physics/runtime/native_tu15_frame_inverse.hpp"
#include "physics/runtime/native_tu15_frame_object_updates.hpp"
#include "physics/runtime/native_tu15_frame_rotation_quaternion.hpp"
#include "physics/runtime/native_tu15_frame_transform_product.hpp"
#include "physics/runtime/native_tu15_body_island_transfer.hpp"
#include "physics/runtime/native_tu15_motion_position.hpp"
#include "physics/runtime/native_tu15_presented_transform.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include "physics/runtime/native_tu15_rotated_vector.hpp"
#include "physics/runtime/native_tu15_scalar_sse.hpp"

// TU1.5 component relocation. 1DC270 receives the component in EAX and
// a cluster on the stack. 1D8ED0 builds the Havok transform from the WORLD
// transform in EAX, and 1D8FA0 sends it to the indexed body. 323B20 is
// the motion's +4C virtual on the ordinary Zanzibar placement path.
namespace halo2::native_object_motion_tail::transform {
using native_scalar_sse::mul_scalar;
using native_scalar_sse::add_scalar;
enum Path : unsigned {
    packed, motion_copy, offset, direct, remove_reinsert, query_body, activate, inactive,
    set_motion, retained, rebuild, remove, reinsert, single, subtract_offset, multiple,
    no_rows, row, next, orthogonalize, first_long, first_short, up_long, up_short,
    projected_long, projected_short, cross_long, cross_short, parented, skip_alignment,
    special_state, replace_up, preserve_up, replace_forward, preserve_forward, flatten, rotated, path_count
};
static_assert(path_count <= 64);
inline std::atomic<std::uint64_t> coverage{};

constexpr Word last_pc(Word entry) {
    switch (entry) {
    case 0xe24f0: return 0xe25b5;
    case 0x1d8ed0: return 0x1d8f93;
    case 0x1d8fa0: return 0x1d907b;
    case 0x1dc270: return 0x1dc607;
    case 0x2e5810: return 0x2e58e2;
    case 0x323b20: return 0x323b77;
    default: return 0;
    }
}

template<Word Entry, class State, class Route> struct Component : MotionCall<State, Route> {
    using Base = MotionCall<State, Route>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::child;
    using Base::load;
    using Base::read;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::slot;
    using Base::scalar;
    using Base::spill;
    using Base::write_scalar;
    using Base::extend;
    using Base::reached;
    using Base::finish;

    static void low(Word &reg, Word value) { reg = (reg & ~255u) | (value & 255u); }
    void copy_row(Word from_pc, Word to_pc, Word from, Word to) {
        s.xmm[0] = this->read_vector(from_pc, from);
        this->store_vector(to_pc, to, s.xmm[0]);
    }

    // E24F0 uses UCOMISS, LAHF and TEST AH,44h. Unordered takes the
    // same edge as unequal. Both AH and the final TEST flags are live.
    bool different(__m128 lhs, __m128 rhs) {
        flags.scalar_compare(lhs, rhs, true);
        const auto ah = (flags.bits() | 2u) & 255u;
        gp[eax] = (gp[eax] & ~0xff00u) | (ah << 8);
        flags.logic(ah & 0x44u, 1);
        return flags.pf;
    }

    void project_forward() {
        s.xmm[1] = scalar(0xe2575, gp[esi] + 8);
        s.xmm[0] = _mm_setzero_ps();
        if (!different(s.xmm[1], s.xmm[0])) return;
        reached(flatten);
        gp[eax] = gp[esi];
        write_scalar(0xe2588, gp[esi] + 8, s.xmm[0]);
        child(0xe258d, 0xe2592, 0x30bd0);
        if (different(s.xmm[0], scalar(0xe2592, 0x46a0e8))) {
            reached(preserve_forward);
            return;
        }
        reached(replace_forward);
        gp[eax] = load(0xe259f, 0x474d08);
        gp[ecx] = load(0xe25a4, gp[eax]);
        store(0xe25a6, gp[esi], 4, gp[ecx]);
        gp[edx] = load(0xe25a8, gp[eax] + 4);
        store(0xe25ab, gp[esi] + 4, 4, gp[edx]);
        gp[eax] = load(0xe25ae, gp[eax] + 8);
        store(0xe25b1, gp[esi] + 8, 4, gp[eax]);
    }

    // Biped relocation callback, reached from B95D0. Keep the optional
    // vector reads and stores in source order even if they overlap.
    void biped_placement() {
        gp[eax] = slot(0xe24f0, 4);
        gp[ecx] = load(0xe24f4, 0x4ecbd0);
        gp[edx] = load(0xe24fa, gp[ecx] + 0x44);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4) * 3u;
        gp[eax] = load(0xe2505, gp[edx] + gp[eax] * 4 + 8);
        flags.minus(load(0xe2509, gp[eax] + 0x14), ~0u, 4);
        if (!flags.zf) {
            reached(parented);
            return finish(0xe25b5, 16);
        }
        gp[ecx] = load(0xe2513, gp[eax]);
        gp[edx] = load(0xe2515, 0x4f0414);
        gp[ecx] = flags.logic(gp[ecx] & 0xffffu, 4);
        gp[ecx] = flags.shift(gp[ecx], 4, 4);
        gp[ecx] = load(0xe2524, gp[ecx] + gp[edx] + 8);
        gp[edx] = load(0xe2528, gp[ecx] + 0x264);
        gp[edx] = flags.right(gp[edx], 3, 4, false);
        flags.logic(gp[edx] & 1u, 1);
        if (!flags.zf) {
            reached(skip_alignment);
            return finish(0xe25b5, 16);
        }
        flags.minus(read(0xe2536, gp[eax] + 0x3dc, 1), 3, 1);
        if (flags.zf) {
            reached(special_state);
            return finish(0xe25b5, 16);
        }
        gp[ecx] = slot(0xe253f, 16);
        flags.logic(gp[ecx], 4);
        if (!flags.zf) {
            gp[edx] = load(0xe2547, 0x474d10);
            s.xmm[0] = scalar(0xe254d, gp[ecx] + 8);
            if (different(s.xmm[0], scalar(0xe2552, gp[edx] + 8))) {
                reached(replace_up);
                gp[eax] = load(0xe255c, gp[edx]);
                store(0xe255e, gp[ecx], 4, gp[eax]);
                gp[eax] = load(0xe2560, gp[edx] + 4);
                store(0xe2563, gp[ecx] + 4, 4, gp[eax]);
                gp[edx] = load(0xe2566, gp[edx] + 8);
                store(0xe2569, gp[ecx] + 8, 4, gp[edx]);
            } else reached(preserve_up);
        }
        push(0xe256c, gp[esi]);
        gp[esi] = slot(0xe256d, 16);
        flags.logic(gp[esi], 4);
        if (!flags.zf) project_forward();
        gp[esi] = pop(0xe25b4);
        finish(0xe25b5, 16);
    }

    void pack_transform() {
        reached(packed);
        push(0x1d8ed0, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.minus(flags.logic(gp[esp] & ~15u, 4), 0x5c, 4);
        push(0x1d8ed9, gp[ebx]);
        native_presented_transform::Rows rows;
        if(!this->trace && !s.observe &&
           native_presented_transform::prepare(s.memory,this->cursor,gp[esp],gp[ebp],gp[eax],rows)) {
            gp[ebx]=rows.component;
            gp[eax]=gp[esp]+0x20u;
            s.xmm[0]=std::bit_cast<__m128>(rows.translation);
            s.xmm[1]=std::bit_cast<__m128>(std::array<Word,4>{rows.translation[2],0,0,0});
            this->at(0x1d8f85);
        } else pack_ordered_rows();
        child(0x1d8f8a, 0x1d8f8f, 0x1d8fa0);
        gp[ebx] = pop(0x1d8f8f);
        gp[esp] = gp[ebp];
        gp[ebp] = pop(0x1d8f92);
        finish(0x1d8f93, 4);
    }

    void pack_ordered_rows() {
        // The translation is staged below the basis, then moved as a row.
        // Reads and spills interleave: keep them ordered even for aliases.
        const auto matrix = gp[eax];
        auto &x = s.xmm;
        x[1] = scalar(0x1d8eda, matrix + 0x10);
        x[0] = scalar(0x1d8edf, matrix + 4);
        spill(0x1d8ee4, 0x30, x[1]);
        x[1] = scalar(0x1d8eea, matrix + 0x14);
        spill(0x1d8eef, 0x34, x[1]);
        x[1] = scalar(0x1d8ef5, matrix + 0x18);
        spill(0x1d8efa, 0x38, x[1]);
        x[1] = scalar(0x1d8f00, matrix + 0x1c);
        spill(0x1d8f05, 0x40, x[1]);
        x[1] = scalar(0x1d8f0b, matrix + 0x20);
        spill(0x1d8f10, 0x44, x[1]);
        x[1] = scalar(0x1d8f16, matrix + 0x24);
        spill(0x1d8f1b, 0x20, x[0]);
        x[0] = scalar(0x1d8f21, matrix + 8);
        spill(0x1d8f26, 0x48, x[1]);
        x[1] = scalar(0x1d8f2c, matrix + 0x28);
        spill(0x1d8f31, 0x24, x[0]);
        x[0] = scalar(0x1d8f37, matrix + 0xc);
        spill(0x1d8f3c, 0x10, x[1]);
        x[1] = scalar(0x1d8f42, matrix + 0x2c);
        spill(0x1d8f47, 0x28, x[0]);
        x[0] = _mm_setzero_ps();
        spill(0x1d8f50, 0x14, x[1]);
        x[1] = scalar(0x1d8f56, matrix + 0x30);
        gp[ebx] = load(0x1d8f5b, gp[ebp] + 8);
        spill(0x1d8f5e, 0x2c, x[0]);
        spill(0x1d8f64, 0x3c, x[0]);
        spill(0x1d8f6a, 0x4c, x[0]);
        spill(0x1d8f70, 0x18, x[1]);
        spill(0x1d8f76, 0x1c, x[0]);
        x[0] = this->read_vector(0x1d8f7c, gp[esp] + 0x10);
        gp[eax] = gp[esp] + 0x20;
        this->store_vector(0x1d8f85, gp[esp] + 0x50, x[0]);
    }

    void set_body() {
        push(0x1d8fa0, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.minus(flags.logic(gp[esp] & ~15u, 4), 0x88, 4);
        copy_row(0x1d8fac, 0x1d8faf, gp[eax], gp[esp] + 8);
        copy_row(0x1d8fb4, 0x1d8fb8, gp[eax] + 0x10, gp[esp] + 0x18);
        copy_row(0x1d8fbd, 0x1d8fc1, gp[eax] + 0x20, gp[esp] + 0x28);
        s.xmm[0] = this->read_vector(0x1d8fc6, gp[eax] + 0x30);
        gp[eax] = load(0x1d8fca, gp[ebx] + 4);
        push(0x1d8fcd, gp[esi]);
        gp[eax] = flags.right(gp[eax], 6, 4, false);
        flags.logic(gp[eax] & 1, 1);
        push(0x1d8fd3, gp[edi]);
        gp[esi] = gp[ecx];
        this->store_vector(0x1d8fd6, gp[esp] + 0x40, s.xmm[0]);
        if (!flags.zf) {
            reached(offset);
            gp[ecx] = gp[ebx] + 0x30;
            push(0x1d8fe0, gp[ecx]);
            gp[ecx] = gp[esp] + 0x54;
            child(0x1d8fe5, 0x1d8fea, 0x2e4470);
            gp[edx] = gp[esp] + 0x50;
            push(0x1d8fee, gp[edx]);
            gp[ecx] = gp[esp] + 0x14;
            child(0x1d8ff3, 0x1d8ff8, 0x2e4650);
        } else reached(direct);

        gp[eax] = load(0x1d8ff8, gp[ebx] + 0x70);
        gp[esi] = flags.shift(gp[esi] * 3, 5, 4);
        gp[edi] = load(0x1d9001, gp[eax] + gp[esi] + 0x40);
        low(gp[eax], read(0x1d9005, gp[edi] + 0x40, 1));
        flags.logic(gp[eax] & 255u, 1);
        if (!flags.zf) {
            gp[ecx] = flags.right(load(0x1d900c, gp[ebx] + 4), 5, 4, false);
            flags.logic(gp[ecx] & 1, 1);
            if (!flags.zf) {
                reached(remove_reinsert);
                gp[ecx] = gp[ebx];
                child(0x1d9019, 0x1d901e, 0x1d9510);
                gp[eax] = load(0x1d901e, gp[ebx] + 0x70);
                gp[esi] = load(0x1d9021, gp[eax] + gp[esi] + 0x40);
                gp[edx] = gp[esp] + 0x10;
                push(0x1d9029, gp[edx]);
                child(0x1d902a, 0x1d902f, 0x1e1130);
                gp[ecx] = gp[ebx];
                child(0x1d9031, 0x1d9036, 0x1d97f0);
                gp[edi] = pop(0x1d9036);
                gp[esi] = pop(0x1d9037);
                gp[esp] = gp[ebp];
                gp[ebp] = pop(0x1d903a);
                return finish(0x1d903b);
            }
        }
        reached(query_body);
        Word active;
        if (this->trace || !native_body_island_transfer::query(s, this->cursor, gp, flags,
                {0x1d9043u, gp[edi], gp[esp] + 15u}, active,
                [&] { this->route(s, 0x315c90u, 0x1d9043u); })) {
            gp[ecx] = gp[esp] + 15;
            push(0x1d9040, gp[ecx]);
            gp[ecx] = gp[edi];
            child(0x1d9043, 0x1d9048, 0x315c90);
            active = read(0x1d9048, gp[eax], 1);
        }
        flags.minus(active, 0, 1);
        if (flags.zf) {
            gp[eax] = load(0x1d904d, gp[edi] + 0x44);
            flags.logic(gp[eax], 4);
            if (!flags.zf) {
                reached(activate);
                gp[ecx] = gp[edi];
                child(0x1d9056, 0x1d905b, 0x315cb0);
            }
        } else reached(inactive);
        low(gp[eax], read(0x1d905b, gp[edi] + 0x40, 1));
        flags.logic(gp[eax] & 255u, 1);
        if (!flags.zf) {
            gp[eax] = load(0x1d9062, gp[edi] + 8);
            flags.logic(gp[eax], 4);
        }
        if (flags.zf) {
            reached(set_motion);
            gp[ecx] = load(0x1d9069, gp[edi] + 0x3c);
            gp[edx] = load(0x1d906c, gp[ecx]);
            gp[eax] = gp[esp] + 0x10;
            push(0x1d9072, gp[eax]);
            const auto target = load(0x1d9073, gp[edx] + 0x4c);
            child(0x1d9073, 0x1d9076, target);
        } else reached(retained);
        gp[edi] = pop(0x1d9076);
        gp[esi] = pop(0x1d9077);
        gp[esp] = gp[ebp];
        gp[ebp] = pop(0x1d907a);
        finish(0x1d907b);
    }

    void assign_motion() {
        reached(motion_copy);
        gp[eax] = slot(0x323b20, 4);
        push(0x323b24, gp[esi]);
        gp[esi] = gp[ecx];
        extend(0x323b27, gp[esi] + 0x6c);
        push(0x323b2a, gp[edi]);
        s.fp.st(0) = physics_step_detail::add(s.fp.st(0),
            physics_step_detail::ext(std::bit_cast<float>(load(0x323b2b, 0x41bf00))));
        gp[edi] = gp[esi] + 0x80;
        push(0x323b37, gp[eax]);
        gp[ecx] = gp[esi] + 0x30;
        store(0x323b3b, gp[esi] + 0x6c, 4, std::bit_cast<Word>(physics_step_detail::spill(s.fp.st(0))));
        s.fp.pop();
        copy_row(0x323b3e, 0x323b41, gp[eax], gp[edi]);
        copy_row(0x323b44, 0x323b48, gp[eax] + 0x10, gp[edi] + 0x10);
        copy_row(0x323b4c, 0x323b50, gp[eax] + 0x20, gp[edi] + 0x20);
        copy_row(0x323b54, 0x323b58, gp[eax] + 0x30, gp[edi] + 0x30);
        if (!native_frame_rotation_quaternion::transfer_port(*this, 0x323b5cu, 0x323b61u))
            child(0x323b5c, 0x323b61, 0x2e4350);
        if (!native_motion_position::transform(*this, {gp[esi] + 0x20u, gp[edi], gp[esi] + 0x70u})) {
            gp[eax] = gp[esi] + 0x20;
            push(0x323b64, gp[eax]);
            push(0x323b65, gp[edi]);
            gp[ecx] = gp[esi] + 0x70;
            child(0x323b69, 0x323b6e, 0x2e4690);
        }
        gp[edi] = pop(0x323b6e);
        store(0x323b6f, gp[esi] + 0x7c, 4, 0);
        gp[esi] = pop(0x323b76);
        finish(0x323b77, 4);
    }

    // 1DC3C0..1DC5DF. The length threshold compares the extended result,
    // but the reciprocal uses the rounded stack slot. Cross Z remains live
    // on the x87 stack for the first multiply of the last length.
    void factor(Word pc, Word at) {
        const auto v = physics_step_detail::ext(std::bit_cast<float>(slot(pc, at)));
        s.fp.st(0) = physics_step_detail::mul(s.fp.st(0), v);
    }
    void product(Word pc, Word a, Word b) {
        extend(pc, gp[esp] + a);
        factor(pc + 4, b);
    }
    void sum() {
        s.fp.st(1) = physics_step_detail::add(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
    }
    void save_fp(Word pc, Word at) {
        this->save(pc, at, std::bit_cast<Word>(physics_step_detail::spill(s.fp.st(0))));
    }
    void difference(Word pc, Word at) {
        s.fp.st(1) = physics_step_detail::sub(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        save_fp(pc, at);
    }
    bool normalize(Word save_pc, Word epsilon_pc, Word compare_pc, Path yes, Path no) {
        auto &fp = s.fp;
        this->at(save_pc - 2);
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        save_fp(save_pc, 12);
        fp.st(0) = std::fabs(fp.st(0));
        extend(epsilon_pc, 0x46a0ec);
        this->at(compare_pc);
        s.flags = flags;
        s.compare_and_pop(fp.st(1));
        flags = s.flags;
        fp.pop();
        const bool scale = flags.cf || flags.zf;
        reached(scale ? yes : no);
        return scale;
    }
    __m128 inverse_length(Word pc) {
        const auto one = scalar(pc, 0x46a0d0);
        return _mm_div_ss(one, scalar(pc + 8, gp[esp] + 12));
    }
    void orthogonalize_basis() {
        reached(orthogonalize);
        auto &x = s.xmm;
        const auto base = gp[esp];
        extend(0x1dc3c0, base + 0x18);
        x[4] = scalar(0x1dc3c4, base + 0x18);
        factor(0x1dc3ca, 0x18);
        x[5] = scalar(0x1dc3ce, base + 0x14);
        product(0x1dc3d4, 0x14, 0x14);
        sum();
        product(0x1dc3de, 0x1c, 0x1c);
        sum();
        if (normalize(0x1dc3ea, 0x1dc3f0, 0x1dc3f6, first_long, first_short)) {
            x[6] = inverse_length(0x1dc3fc);
            x[5] = mul_scalar(x[5], x[6]);
            x[4] = mul_scalar(x[4], x[6]);
            x[6] = mul_scalar(x[6], scalar(0x1dc412, base + 0x1c));
            spill(0x1dc418, 0x14, x[5]);
            spill(0x1dc41e, 0x18, x[4]);
            spill(0x1dc424, 0x1c, x[6]);
        } else x[6] = scalar(0x1dc42c, base + 0x1c);

        extend(0x1dc432, base + 0x34);
        x[1] = scalar(0x1dc436, base + 0x34);
        factor(0x1dc43c, 0x34);
        x[2] = scalar(0x1dc440, base + 0x30);
        extend(0x1dc446, base + 0x30);
        x[3] = scalar(0x1dc44a, base + 0x2c);
        factor(0x1dc450, 0x30);
        sum();
        product(0x1dc456, 0x2c, 0x2c);
        sum();
        if (normalize(0x1dc462, 0x1dc468, 0x1dc46e, up_long, up_short)) {
            x[0] = inverse_length(0x1dc474);
            x[3] = mul_scalar(x[3], x[0]);
            x[2] = mul_scalar(x[2], x[0]);
            x[1] = mul_scalar(x[1], x[0]);
        }

        // Remove the component along forward, then normalize the new up.
        x[0] = mul_scalar(x[2], x[4]);
        x[7] = mul_scalar(x[1], x[6]);
        x[0] = add_scalar(x[0], x[7]);
        x[7] = mul_scalar(x[5], x[3]);
        x[0] = add_scalar(x[0], x[7]);
        x[6] = mul_scalar(x[6], x[0]);
        x[1] = _mm_sub_ss(x[1], x[6]);
        spill(0x1dc4b3, 0x34, x[1]);
        product(0x1dc4b9, 0x34, 0x34);
        x[4] = mul_scalar(x[4], x[0]);
        x[2] = _mm_sub_ss(x[2], x[4]);
        spill(0x1dc4c9, 0x30, x[2]);
        product(0x1dc4cf, 0x30, 0x30);
        x[5] = mul_scalar(x[5], x[0]);
        x[3] = _mm_sub_ss(x[3], x[5]);
        spill(0x1dc4df, 0x2c, x[3]);
        sum();
        product(0x1dc4e7, 0x2c, 0x2c);
        sum();
        if (normalize(0x1dc4f3, 0x1dc4f9, 0x1dc4ff, projected_long, projected_short)) {
            x[0] = inverse_length(0x1dc505);
            x[4] = mul_scalar(x[0], x[3]);
            x[2] = mul_scalar(x[2], x[0]);
            x[1] = mul_scalar(x[1], x[0]);
            spill(0x1dc522, 0x2c, x[4]);
            spill(0x1dc528, 0x30, x[2]);
            spill(0x1dc52e, 0x34, x[1]);
        }

        // Rebuild left = up x forward. The final multiply reloads the
        // rounded Z from memory while retaining the extended Z in ST0.
        product(0x1dc534, 0x30, 0x1c);
        product(0x1dc53c, 0x34, 0x18);
        difference(0x1dc546, 0x20);
        s.fp.pop();
        product(0x1dc54a, 0x34, 0x14);
        product(0x1dc552, 0x2c, 0x1c);
        difference(0x1dc55c, 0x24);
        s.fp.pop();
        product(0x1dc560, 0x18, 0x2c);
        product(0x1dc568, 0x30, 0x14);
        difference(0x1dc572, 0x28);
        factor(0x1dc576, 0x28);
        product(0x1dc57a, 0x24, 0x24);
        sum();
        product(0x1dc584, 0x20, 0x20);
        sum();
        if (normalize(0x1dc590, 0x1dc596, 0x1dc59c, cross_long, cross_short)) {
            x[0] = inverse_length(0x1dc5a2);
            x[1] = mul_scalar(x[0], scalar(0x1dc5b3, base + 0x20));
            spill(0x1dc5b9, 0x20, x[1]);
            x[1] = scalar(0x1dc5bf, base + 0x24);
            x[1] = mul_scalar(x[1], x[0]);
            spill(0x1dc5c9, 0x24, x[1]);
            x[1] = scalar(0x1dc5cf, base + 0x28);
            x[1] = mul_scalar(x[1], x[0]);
            spill(0x1dc5d9, 0x28, x[1]);
        }
    }

    void finish_component(Word pc) {
        gp[edi] = pop(pc);
        gp[ebx] = pop(pc + 1);
        gp[esp] = flags.plus(gp[esp], 0x13c, 4);
        finish(pc + 8, 4);
    }
    void reset_component() {
        reached(rebuild);
        gp[ebx] = flags.right(gp[ebx], 5, 4, false);
        low(gp[ebx], flags.logic(gp[ebx] & 1, 1));
        if (!flags.zf) {
            reached(remove);
            gp[ecx] = gp[edi];
            child(0x1dc290, 0x1dc295, 0x1d9510);
        }
        push(0x1dc295, gp[edi]);
        child(0x1dc296, 0x1dc29b, 0x1d8470);
        gp[ecx] = load(0x1dc29b, gp[edi] + 8);
        push(0x1dc29e, gp[ecx]);
        child(0x1dc29f, 0x1dc2a4, 0xbf050);
        gp[eax] = slot(0x1dc2a4, 0x148);
        child(0x1dc2ab, 0x1dc2b0, 0x1d73d0);
        flags.logic(gp[ebx] & 255u, 1);
        if (flags.zf) return finish_component(0x1dc5ff);
        reached(reinsert);
        gp[ecx] = gp[edi];
        child(0x1dc2ba, 0x1dc2bf, 0x1d97f0);
        finish_component(0x1dc2bf);
    }
    void single_body_frame() {
        gp[eax] = load(0x1dc2d2, gp[edi] + 8);
        gp[edx] = gp[esp] + 12;
        if (!native_frame_object_updates::transfer(*this,
                native_frame_object_updates::Frame{native_frame_object_updates::single_site,gp[eax],gp[edx]})) {
            native_frame_object_updates::checked(*this,this->route,0x1dc2d9,gp[edx],0x1dc2da,0x1dc2df,0xbc190);
        }
    }
    void single_body() {
        reached(single);
        single_body_frame();
        gp[eax] = load(0x1dc2df, gp[edi] + 8);
        gp[edx] = load(0x1dc2e2, 0x4ecbd0);
        gp[edx] = load(0x1dc2e8, gp[edx] + 0x44);
        gp[ecx] = flags.logic(gp[eax] & 65535u, 4) * 3;
        low(gp[ecx], read(0x1dc2f6, gp[edx] + gp[ecx] * 4 + 3, 1));
        gp[ebx] = flags.shift(1, gp[ecx] & 255u, 4);
        flags.logic(gp[ebx] & 1, 1);
        if (!flags.zf) {
            gp[ecx] = gp[esp] + 8;
            push(0x1dc30a, gp[ecx]);
            child(0x1dc30b, 0x1dc310, 0xe32c0);
            flags.logic(gp[eax] & 255u, 1);
            if (!flags.zf) {
                reached(subtract_offset);
                s.xmm[0] = scalar(0x1dc314, gp[esp] + 0x3c);
                s.xmm[0] = _mm_sub_ss(s.xmm[0], scalar(0x1dc31a, gp[esp] + 8));
                spill(0x1dc320, 0x3c, s.xmm[0]);
            }
        }
        push(0x1dc326, gp[edi]);
        gp[eax] = gp[esp] + 0x10;
        gp[ecx] = flags.logic(0, 4);
        child(0x1dc32d, 0x1dc332, 0x1d8ed0);
        finish_component(0x1dc332);
    }

    void multiple_body_frame() {
        namespace updates = native_frame_object_updates;
        // The original PUSH precedes the component read. In particular
        // [EDI+8] can name the just-written argument, or fault after it.
        gp[eax] = gp[esp] + 0x74;
        const auto output = gp[eax];
        updates::saved(*this,0x1dc34e,output);
        gp[eax] = load(0x1dc34f, gp[edi] + 8);
        if (!updates::transfer(*this,updates::Frame{updates::multiple_site,gp[eax],output})) {
            updates::saved(*this,0x1dc352,0x1dc357);
            this->enter(0xbc190u,[&](auto &state){ this->route(state,0xbc190u,0x1dc352u); });
        }
    }
    void row_matrix() {
        gp[esi] = gp[esp] + 0xac;
        gp[eax] = gp[ebx];
        gp[ecx] = gp[edi];
        native_frame_body_matrix::call<native_frame_body_matrix::row>(*this,this->route);
    }
    void inverse_body_frame() {
        native_frame_inverse::call<native_frame_inverse::component>(*this, this->route, gp[esp] + 0xdc, gp[esp] + 0x40);
    }
    void multiple_bodies() {
        reached(multiple);
        gp[edx] = gp[esp] + 0xdc;
        push(0x1dc344, gp[edx]);
        child(0x1dc345, 0x1dc34a, 0x1dc610);
        multiple_body_frame();
        inverse_body_frame();
        gp[ecx] = gp[esp] + 0x110;
        push(0x1dc36e, gp[ecx]);
        gp[edx] = gp[esp] + 0x44;
        gp[ecx] = gp[esp] + 0x78;
        if (!native_frame_transform_product::transfer_port(*this, 0x1dc377u, 0x1dc37cu))
            child(0x1dc377, 0x1dc37c, 0x145560);
        gp[eax] = load(0x1dc37c, gp[edi] + 0x74);
        gp[ebx] = flags.logic(0, 4);
        flags.logic(gp[eax], 4);
        if (!flags.zf && !this->less()) {
            push(0x1dc389, gp[esi]);
            do {
                reached(row);
                row_matrix();
                gp[edx] = gp[esp] + 0x10;
                push(0x1dc3a4, gp[edx]);
                gp[edx] = gp[esi];
                gp[ecx] = gp[esp] + 0x118;
                if (!native_frame_transform_product::transfer_port(*this, 0x1dc3aeu, 0x1dc3b3u))
                    child(0x1dc3ae, 0x1dc3b3, 0x145560);
                flags.logic(load(0x1dc3b3, gp[edi] + 4) & 0x10000, 4);
                if (!flags.zf) orthogonalize_basis();
                push(0x1dc5df, gp[edi]);
                gp[eax] = gp[esp] + 0x14;
                gp[ecx] = gp[ebx];
                child(0x1dc5e6, 0x1dc5eb, 0x1d8ed0);
                gp[eax] = load(0x1dc5eb, gp[edi] + 0x74);
                gp[ebx] = flags.increment(gp[ebx], 4, false);
                flags.minus(gp[ebx], gp[eax], 4);
                if (this->less()) reached(next);
            } while (this->less());
            gp[esi] = pop(0x1dc5f7);
        } else reached(no_rows);
        const auto at = gp[edi] + 4;
        store(0x1dc5f8, at, 4, flags.logic(load(0x1dc5f8, at) | 0x10000, 4));
        finish_component(0x1dc5ff);
    }

    void relocate() {
        gp[esp] = flags.minus(gp[esp], 0x13c, 4);
        push(0x1dc276, gp[ebx]);
        push(0x1dc277, gp[edi]);
        gp[edi] = gp[eax];
        gp[ebx] = load(0x1dc27a, gp[edi] + 4);
        gp[eax] = flags.right(gp[ebx], 10, 4, false);
        flags.logic(gp[eax] & 1, 1);
        if (!flags.zf) return reset_component();
        gp[ebx] = flags.right(gp[ebx], 9, 4, false);
        flags.logic(gp[ebx] & 1, 1);
        if (!flags.zf) return single_body();
        multiple_bodies();
    }

    void rotate_vector() {
        reached(rotated);
        push(0x2e5810, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.minus(flags.logic(gp[esp] & ~15u, 4), 0x20, 4);
        gp[eax] = load(0x2e5819, gp[ebp] + 12);
        s.xmm[1] = this->read_vector(0x2e581c, gp[eax]);
        gp[eax] = load(0x2e581f, gp[ebp] + 8);
        rotate_components(*this);
        gp[esp] = gp[ebp];
        gp[ebp] = pop(0x2e58e1);
        finish(0x2e58e2, 8);
    }

    void run() {
        if constexpr (Entry == 0x2e5810) rotate_vector();
        else if constexpr (Entry == 0x1dc270) relocate();
        else if constexpr (Entry == 0xe24f0) biped_placement();
        else if constexpr (Entry == 0x1d8ed0) pack_transform();
        else if constexpr (Entry == 0x1d8fa0) set_body();
        else if constexpr (Entry == 0x323b20) assign_motion();
        else static_assert(Entry == 0, "Unknown component transform owner");
    }
};
} // namespace halo2::native_object_motion_tail::transform
