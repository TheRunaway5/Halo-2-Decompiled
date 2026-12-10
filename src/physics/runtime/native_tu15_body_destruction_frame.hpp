#pragma once

#include "physics/runtime/native_tu15_base_lock_frame.hpp"
#include "physics/runtime/native_tu15_body_deletion_listener_frame.hpp"

#include <algorithm>

namespace halo2::native_tu15_body_destruction_frame {
using namespace native_tu15_wake_world_frame;

inline constexpr std::uint32_t body_destructor = 0x31b4b0u;
inline constexpr std::uint32_t entity_destructor = 0x315fa0u;
inline constexpr std::uint32_t world_object_destructor = 0x315400u;
inline constexpr std::uint32_t reference_destructor = 0xb4150u;
inline constexpr std::uint32_t gameplay_policy_destructor = 0x1d9c80u;
inline constexpr std::uint32_t body_policy_destructor = 0x31e7f0u;
inline constexpr std::uint32_t transform_shape_destructor = 0x2e5cb0u;
inline constexpr std::uint32_t deleting_transform_shape = 0x2e6000u;
inline constexpr std::uint32_t controller_shape_destructor = 0x2e87d0u;
inline constexpr std::uint32_t deleting_controller_shape = 0x1cb060u;
inline constexpr std::uint32_t list_shape_destructor = 0x306470u;
inline constexpr std::uint32_t deleting_list_shape = 0x1f3690u;
inline constexpr std::uint32_t compound_shape_destructor = 0x1f37a0u;
inline constexpr std::uint32_t deleting_compound_shape = 0x1f3770u;
inline constexpr std::uint32_t entity_deletion_listeners = 0x31fd50u;
inline constexpr std::uint32_t motion_destructor = 0x2f7a10u;
inline constexpr std::uint32_t extended_motion_destructor = 0x3248a0u;
struct DeletingDestructor {
    std::uint32_t entry;
    std::uint32_t destructor;
    std::uint32_t allocation_class;
};
inline constexpr std::array deleting_destructors{
    DeletingDestructor{0x31b610u, body_destructor, 0x28u},
    DeletingDestructor{0x3235c0u, motion_destructor, 0x29u},
    DeletingDestructor{0x324870u, extended_motion_destructor, 0x29u},
    DeletingDestructor{body_policy_destructor, reference_destructor, 0x26u},
    DeletingDestructor{deleting_transform_shape, transform_shape_destructor, 0x22u},
    DeletingDestructor{deleting_list_shape, list_shape_destructor, 0x22u},
    DeletingDestructor{deleting_compound_shape, compound_shape_destructor, 0x22u},
};
inline constexpr std::array<std::uint32_t, 6> motion_kind_entries{
    0x31d520u, 0x31e2f0u, 0x2e8cf0u, 0x31dd70u, 0x31edf0u, 0x31ede0u};

inline bool owns(std::uint32_t entry) {
    return entry == body_destructor || entry == entity_destructor || entry == world_object_destructor ||
        entry == reference_destructor || entry == gameplay_policy_destructor || entry == entity_deletion_listeners ||
        entry == transform_shape_destructor || entry == controller_shape_destructor ||
        entry == deleting_controller_shape || entry == list_shape_destructor || entry == compound_shape_destructor ||
        entry == native_tu15_body_deletion_listener_frame::entry ||
        entry == native_tu15_base_lock_frame::set_object_lock || entry == native_tu15_base_lock_frame::set_registry_name ||
        std::ranges::find(deleting_destructors, entry, &DeletingDestructor::entry) != deleting_destructors.end();
}

// The three class destructors share the exception-chain registration and
// epilogue. Their local saves and unwind states differ in the body.
template<class BodyFrame>
void begin_exception_frame(BodyFrame &frame, std::uint32_t pc, std::uint32_t handler) {
    frame.push(pc, 0xffffffffu);
    frame.push(pc + 2u, handler);
    frame.gp[eax] = frame.read(pc + 7u, frame.state.fs_base);
    frame.push(pc + 0xdu, frame.gp[eax]);
    frame.write(pc + 0xeu, frame.state.fs_base, frame.sp);
}

template<class BodyFrame>
void end_exception_frame(BodyFrame &frame, std::uint32_t pc) {
    auto &g = frame.gp;
    g[ecx] = frame.read(pc, frame.sp + 0xcu);
    frame.pop(pc + 4u, edi);
    frame.pop(pc + 5u, esi);
    frame.write(pc + 6u, frame.state.fs_base, g[ecx]);
    frame.at(pc + 0xdu);
    g[esp] = frame.flags.plus(frame.sp, 0x10u, 4);
    frame.ret(pc + 0x10u);
}

template<class BodyFrame>
void destroy_and_release(BodyFrame &frame, const DeletingDestructor &owner) {
    auto &g = frame.gp;
    const auto pc = owner.entry;
    frame.push(pc, g[esi]);
    frame.copy(pc + 1u, esi, g[ecx]);
    frame.call(pc + 3u, owner.destructor, pc + 8u);
    frame.flags.logic(frame.read(pc + 8u, frame.sp + 8u, 1) & 1u, 1);
    frame.at(pc + 0xdu);
    if (!frame.flags.zf) {
        g[edx] = frame.read(pc + 0xfu, g[esi] + 4u, 2);
        g[ecx] = frame.read(pc + 0x13u, 0x48c938u);
        g[eax] = frame.read(pc + 0x19u, g[ecx]);
        frame.push(pc + 0x1bu, owner.allocation_class);
        frame.push(pc + 0x1du, g[edx]);
        frame.push(pc + 0x1eu, g[esi]);
        frame.virtual_call(pc + 0x1fu, g[eax] + 0x14u, pc + 0x22u);
    }
    frame.copy(pc + 0x22u, eax, g[esi]);
    frame.pop(pc + 0x24u, esi);
    frame.ret(pc + 0x25u, 1);
}

template<class BodyFrame>
void destroy_nested_motion(BodyFrame &frame, std::uint32_t site, std::uint32_t kind) {
    auto &g = frame.gp;
    frame.cmp(site, g[eax], kind);
    frame.at(site + 3u);
    if (!frame.flags.zf) return;
    frame.copy(site + 5u, ecx, g[esi]);
    frame.call(site + 7u, 0x3161f0u, site + 12u);
    frame.test(site + 12u, g[eax]);
    frame.at(site + 14u);
    if (frame.flags.zf) return;
    g[edx] = frame.read(site + 16u, g[eax]);
    frame.push(site + 18u, 1u);
    frame.copy(site + 20u, ecx, g[eax]);
    frame.virtual_call(site + 22u, g[edx], site + 24u);
}

template<class BodyFrame>
void destroy_body(BodyFrame &frame) {
    auto &g = frame.gp;
    begin_exception_frame(frame, body_destructor, 0x37f8c8u);
    frame.push(0x31b4c5u, g[ecx]);
    frame.push(0x31b4c6u, g[esi]);
    frame.push(0x31b4c7u, g[edi]);
    frame.copy(0x31b4c8u, edi, g[ecx]);
    frame.write(0x31b4cau, frame.sp + 8u, g[edi]);
    frame.write(0x31b4ceu, g[edi], 0x41e3c0u);

    g[ecx] = frame.read(0x31b4d4u, g[edi] + 0x3cu);
    g[eax] = frame.read(0x31b4d7u, g[ecx]);
    frame.write(0x31b4d9u, frame.sp + 0x14u, 0);
    frame.copy(0x31b4e1u, esi, g[ecx]);
    frame.virtual_call(0x31b4e3u, g[eax] + 0x18u, 0x31b4e6u);
    destroy_nested_motion(frame, 0x31b4e6u, 6);

    g[ecx] = frame.read(0x31b4feu, g[edi] + 0x3cu);
    g[eax] = frame.read(0x31b501u, g[ecx]);
    frame.virtual_call(0x31b503u, g[eax] + 0x18u, 0x31b506u);
    destroy_nested_motion(frame, 0x31b506u, 7);

    frame.test(0x31b51eu, g[esi]);
    frame.at(0x31b520u);
    if (!frame.flags.zf) {
        g[eax] = frame.read(0x31b522u, g[esi]);
        frame.push(0x31b524u, 1u);
        frame.copy(0x31b526u, ecx, g[esi]);
        frame.virtual_call(0x31b528u, g[eax], 0x31b52au);
    }
    frame.copy(0x31b52au, ecx, g[edi]);
    frame.write(0x31b52cu, frame.sp + 0x14u, 0xffffffffu);
    frame.call(0x31b534u, entity_destructor, 0x31b539u);
    end_exception_frame(frame, 0x31b539u);
}

template<class BodyFrame>
void notify_secondary_listeners(BodyFrame &frame, std::uint32_t pc, unsigned data_offset, unsigned padding) {
    auto &g = frame.gp;
    g[eax] = frame.read(pc, g[esi] + data_offset + 4u);
    frame.at(pc + 6u);
    g[edi] = frame.flags.logic(0, 4);
    frame.test(pc + 8u, g[eax]);
    frame.at(pc + 10u);
    if (frame.le()) return;
    frame.at(pc + 12u);
    const auto loop = pc + 12u + padding;
    do {
        g[eax] = frame.read(loop, g[esi] + data_offset);
        g[eax] = frame.read(loop + 6u, g[eax] + g[edi] * 4u);
        frame.test(loop + 9u, g[eax]);
        frame.at(loop + 11u);
        if (!frame.flags.zf) {
            g[edx] = frame.read(loop + 13u, g[eax] + 8u);
            frame.copy(loop + 16u, ecx, g[eax] + 8u);
            frame.push(loop + 19u, g[esi]);
            frame.virtual_call(loop + 20u, g[edx] + 4u, loop + 23u);
        }
        g[eax] = frame.read(loop + 23u, g[esi] + data_offset + 4u);
        frame.adjust_register(loop + 29u, edi, false);
        frame.cmp(loop + 30u, g[edi], g[eax]);
        frame.at(loop + 32u);
    } while (frame.lt());
}

template<class BodyFrame>
void notify_entity_deletion(BodyFrame &frame) {
    auto &g = frame.gp;
    frame.push(0x31fd50u, g[esi]);
    g[esi] = frame.read(0x31fd51u, frame.sp + 8u);
    frame.push(0x31fd55u, g[edi]);
    g[edi] = frame.read(0x31fd56u, g[esi] + 0x80u);
    frame.adjust_register(0x31fd5cu, edi);
    frame.at(0x31fd5du);
    if (!frame.flags.sf) {
        frame.at(0x31fd5fu);
        do {
            g[eax] = frame.read(0x31fd60u, g[esi] + 0x7cu);
            g[ecx] = frame.read(0x31fd63u, g[eax] + g[edi] * 4u);
            frame.test(0x31fd66u, g[ecx]);
            frame.at(0x31fd68u);
            if (!frame.flags.zf) {
                g[edx] = frame.read(0x31fd6au, g[ecx]);
                frame.push(0x31fd6cu, g[esi]);
                frame.virtual_call(0x31fd6du, g[edx] + 4u, 0x31fd70u);
            }
            frame.adjust_register(0x31fd70u, edi);
            frame.at(0x31fd71u);
        } while (!frame.flags.sf);
    }
    notify_secondary_listeners(frame, 0x31fd73u, 0x88u, 1u);
    notify_secondary_listeners(frame, 0x31fda2u, 0x94u, 2u);
    frame.pop(0x31fdd2u, edi);
    frame.pop(0x31fdd3u, esi);
    frame.ret(0x31fdd4u);
}

template<class BodyFrame>
void release_last_reference(BodyFrame &frame, std::uint32_t pc, Register reference, Register table = eax) {
    auto &g = frame.gp;
    frame.push(pc, g[reference]);
    frame.call(pc + 1u, 0x283450u, pc + 6u);
    frame.at(pc + 6u);
    g[esp] = frame.flags.plus(frame.sp, 4u, 4);
    frame.test(pc + 9u, frame.state.reg(eax, 1), 1);
    frame.at(pc + 11u);
    if (!frame.flags.zf) {
        frame.write(pc + 13u, g[reference] + 6u, 1u, 2);
        frame.at(pc + 19u);
    } else {
        g[table] = frame.read(pc + 21u, g[reference]);
        frame.push(pc + 23u, 1u);
        frame.copy(pc + 25u, ecx, g[reference]);
        frame.virtual_call(pc + 27u, g[table], pc + 29u);
    }
}

template<class BodyFrame>
void release_reference(BodyFrame &frame, std::uint32_t pc, Register reference) {
    auto &g = frame.gp;
    frame.adjust(pc, g[reference] + 6u, true, 2);
    frame.flags.minus(frame.read(pc + 4u, g[reference] + 6u, 2), 0, 2);
    frame.at(pc + 9u);
    if (frame.flags.zf) release_last_reference(frame, pc + 11u, reference);
}

template<class BodyFrame>
void destroy_transform_shape(BodyFrame &frame) {
    auto &g = frame.gp;
    begin_exception_frame(frame, transform_shape_destructor, 0x37df08u);
    frame.push(0x2e5cc5u, g[ecx]);
    frame.push(0x2e5cc6u, g[esi]);
    frame.push(0x2e5cc7u, g[edi]);
    frame.copy(0x2e5cc8u, edi, g[ecx]);
    frame.write(0x2e5ccau, frame.sp + 8u, g[edi]);
    frame.write(0x2e5cceu, g[edi], 0x41c3d0u);
    g[esi] = frame.read(0x2e5cd4u, g[edi] + 0x30u);
    frame.adjust(0x2e5cd7u, g[esi] + 6u, true, 2);
    frame.flags.minus(frame.read(0x2e5cdbu, g[esi] + 6u, 2), 0, 2);
    frame.write(0x2e5ce0u, frame.sp + 0x14u, 0u);
    frame.at(0x2e5ce8u);
    if (frame.flags.zf) release_last_reference(frame, 0x2e5ceau, esi);
    frame.copy(0x2e5d07u, ecx, g[edi]);
    frame.write(0x2e5d09u, frame.sp + 0x14u, 0xffffffffu);
    frame.call(0x2e5d11u, reference_destructor, 0x2e5d16u);
    end_exception_frame(frame, 0x2e5d16u);
}

template<class BodyFrame>
void release_owned_array(BodyFrame &frame, std::uint32_t pc, Register object, Register table,
                         unsigned data_offset, unsigned stride_shift, unsigned unwind_state) {
    auto &g = frame.gp;
    const auto capacity_offset = data_offset + 8u;
    g[eax] = frame.read(pc, g[object] + capacity_offset);
    pc += capacity_offset >= 0x80u ? 6u : 3u;
    frame.test(pc, g[eax]);
    frame.write(pc + 2u, frame.sp + 0x14u, unwind_state, 1);
    frame.at(pc + 7u);
    if (frame.flags.sf) return;

    pc += 9u;
    g[edx] = frame.read(pc, g[object] + data_offset);
    pc += data_offset >= 0x80u ? 6u : 3u;
    g[ecx] = frame.read(pc, 0x48c938u);
    g[table] = frame.read(pc + 6u, g[ecx]);
    frame.at(pc + 8u);
    g[eax] = frame.flags.logic(g[eax] & 0x7fffffffu, 4);
    frame.push(pc + 13u, 0x12u);
    frame.at(pc + 15u);
    g[eax] = frame.flags.shift(g[eax], stride_shift, 4);
    frame.push(pc + 18u, g[eax]);
    frame.push(pc + 19u, g[edx]);
    frame.virtual_call(pc + 20u, g[table] + 0x14u, pc + 23u);
}

template<class BodyFrame>
void destroy_controller_shape(BodyFrame &frame) {
    auto &g = frame.gp;
    begin_exception_frame(frame, controller_shape_destructor, 0x37dfa8u);
    frame.push(0x2e87e5u, g[ecx]);
    frame.push(0x2e87e6u, g[esi]);
    frame.copy(0x2e87e7u, esi, g[ecx]);
    frame.write(0x2e87e9u, frame.sp + 4u, g[esi]);
    frame.write(0x2e87edu, g[esi], 0x461488u);
    g[ecx] = frame.read(0x2e87f3u, g[esi] + 0xcu);
    frame.adjust(0x2e87f6u, g[ecx] + 6u, true, 2);
    frame.flags.minus(frame.read(0x2e87fau, g[ecx] + 6u, 2), 0, 2);
    frame.write(0x2e87ffu, frame.sp + 0x10u, 0u);
    frame.at(0x2e8807u);
    if (frame.flags.zf) {
        g[eax] = frame.read(0x2e8809u, g[ecx]);
        frame.push(0x2e880bu, 1u);
        frame.virtual_call(0x2e880du, g[eax], 0x2e880fu);
    }
    frame.copy(0x2e880fu, ecx, g[esi]);
    frame.write(0x2e8811u, frame.sp + 0x10u, 0xffffffffu);
    frame.call(0x2e8819u, reference_destructor, 0x2e881eu);
    g[ecx] = frame.read(0x2e881eu, frame.sp + 8u);
    frame.pop(0x2e8822u, esi);
    frame.write(0x2e8823u, frame.state.fs_base, g[ecx]);
    frame.at(0x2e882au);
    g[esp] = frame.flags.plus(frame.sp, 0x10u, 4);
    frame.ret(0x2e882du);
}

template<class BodyFrame>
void destroy_compound_shape(BodyFrame &frame) {
    auto &g = frame.gp;
    frame.push(compound_shape_destructor, g[esi]);
    frame.copy(0x1f37a1u, esi, g[ecx]);
    frame.push(0x1f37a3u, g[edi]);
    g[edi] = frame.read(0x1f37a4u, g[esi] + 0x10u);
    frame.write(0x1f37a7u, g[esi], 0x461e98u);
    frame.adjust(0x1f37adu, g[edi] + 6u, true, 2);
    frame.state.set(eax, frame.read(0x1f37b1u, g[edi] + 6u, 2), 2);
    frame.at(0x1f37b5u);
    if (frame.flags.zf) release_last_reference(frame, 0x1f37b7u, edi);
    g[edi] = frame.read(0x1f37d4u, g[esi] + 0xcu);
    frame.adjust(0x1f37d7u, g[edi] + 6u, true, 2);
    frame.flags.minus(frame.read(0x1f37dbu, g[edi] + 6u, 2), 0, 2);
    frame.at(0x1f37e0u);
    if (frame.flags.zf) release_last_reference(frame, 0x1f37e2u, edi, edx);

    frame.at(0x1f37ffu);
    g[eax] = frame.flags.logic(0, 4);
    g[eax] = frame.read(0x1f3801u, g[esi] + 4u, 2);
    frame.test(0x1f3805u, frame.state.reg(eax, 1, 8), 1);
    frame.write(0x1f3807u, g[esi], 0x45eddcu);
    frame.at(0x1f380du);
    if (frame.flags.sf) {
        frame.at(0x1f380fu);
        g[eax] = frame.flags.logic(g[eax] & 0x7fffu, 4);
        frame.push(0x1f3814u, 0u);
        frame.copy(0x1f3816u, ecx, g[esi]);
        frame.write(0x1f3818u, g[esi] + 4u, g[eax], 2);
        frame.call(0x1f381cu, native_tu15_base_lock_frame::set_object_lock, 0x1f3821u);
    }
    frame.pop(0x1f3821u, edi);
    frame.write(0x1f3822u, g[esi], 0x45edf0u);
    frame.pop(0x1f3828u, esi);
    frame.ret(0x1f3829u);
}

template<class BodyFrame>
void delete_controller_shape(BodyFrame &frame) {
    auto &g = frame.gp;
    frame.push(deleting_controller_shape, g[esi]);
    frame.copy(0x1cb061u, esi, g[ecx]);
    frame.call(0x1cb063u, controller_shape_destructor, 0x1cb068u);
    frame.flags.logic(frame.read(0x1cb068u, frame.sp + 8u, 1) & 1u, 1);
    frame.at(0x1cb06du);
    if (!frame.flags.zf) {
        g[ecx] = frame.read(0x1cb06fu, 0x48c938u);
        g[eax] = frame.read(0x1cb075u, g[ecx]);
        frame.push(0x1cb077u, 0x22u);
        frame.push(0x1cb079u, 0x50u);
        frame.push(0x1cb07bu, g[esi]);
        frame.virtual_call(0x1cb07cu, g[eax] + 0x14u, 0x1cb07fu);
    }
    frame.copy(0x1cb07fu, eax, g[esi]);
    frame.pop(0x1cb081u, esi);
    frame.ret(0x1cb082u, 1);
}

template<class BodyFrame>
void destroy_list_shape(BodyFrame &frame) {
    auto &g = frame.gp;
    begin_exception_frame(frame, list_shape_destructor, 0x37ef5bu);
    frame.push(0x306485u, g[ecx]);
    frame.push(0x306486u, g[esi]);
    frame.copy(0x306487u, esi, g[ecx]);
    frame.push(0x306489u, g[edi]);
    frame.write(0x30648au, frame.sp + 8u, g[esi]);
    frame.write(0x30648eu, g[esi], 0x461de0u);
    g[eax] = frame.read(0x306494u, g[esi] + 0x10u);
    frame.at(0x306497u);
    g[edi] = frame.flags.logic(0, 4);
    frame.test(0x306499u, g[eax]);
    frame.write(0x30649bu, frame.sp + 0x14u, 1u);
    frame.at(0x3064a3u);
    if (!frame.le()) {
        do {
            g[eax] = frame.read(0x3064a5u, g[esi] + 0xcu);
            g[ecx] = frame.read(0x3064a8u, g[eax] + g[edi] * 8u);
            frame.adjust(0x3064abu, g[ecx] + 6u, true, 2);
            frame.flags.minus(frame.read(0x3064afu, g[ecx] + 6u, 2), 0, 2);
            frame.at(0x3064b4u);
            if (frame.flags.zf) {
                g[edx] = frame.read(0x3064b6u, g[ecx]);
                frame.push(0x3064b8u, 1u);
                frame.virtual_call(0x3064bau, g[edx], 0x3064bcu);
            }
            g[eax] = frame.read(0x3064bcu, g[esi] + 0x10u);
            frame.adjust_register(0x3064bfu, edi, false);
            frame.cmp(0x3064c0u, g[edi], g[eax]);
            frame.at(0x3064c2u);
        } while (frame.lt());
    }
    release_owned_array(frame, 0x3064c4u, esi, edi, 0xcu, 3u, 0u);
    frame.write(0x3064eau, g[esi], 0x45eddcu);
    frame.at(0x3064f0u);
    g[eax] = frame.flags.logic(0, 4);
    g[eax] = frame.read(0x3064f2u, g[esi] + 4u, 2);
    frame.test(0x3064f6u, frame.state.reg(eax, 1, 8), 1);
    frame.write(0x3064f8u, frame.sp + 0x14u, 2u);
    frame.at(0x306500u);
    if (frame.flags.sf) {
        frame.at(0x306502u);
        g[eax] = frame.flags.logic(g[eax] & 0x7fffu, 4);
        frame.push(0x306507u, 0u);
        frame.copy(0x306509u, ecx, g[esi]);
        frame.write(0x30650bu, g[esi] + 4u, g[eax], 2);
        frame.call(0x30650fu, native_tu15_base_lock_frame::set_object_lock, 0x306514u);
    }
    g[ecx] = frame.read(0x306514u, frame.sp + 0xcu);
    frame.write(0x306518u, g[esi], 0x45edf0u);
    frame.pop(0x30651eu, edi);
    frame.pop(0x30651fu, esi);
    frame.write(0x306520u, frame.state.fs_base, g[ecx]);
    frame.at(0x306527u);
    g[esp] = frame.flags.plus(frame.sp, 0x10u, 4);
    frame.ret(0x30652au);
}

template<class BodyFrame>
void destroy_entity(BodyFrame &frame) {
    auto &g = frame.gp;
    begin_exception_frame(frame, entity_destructor, 0x37f325u);
    frame.push(0x315fb5u, g[ecx]);
    frame.push(0x315fb6u, g[esi]);
    frame.copy(0x315fb7u, esi, g[ecx]);
    frame.push(0x315fb9u, g[edi]);
    frame.write(0x315fbau, frame.sp + 8u, g[esi]);
    frame.write(0x315fbeu, g[esi], 0x41d914u);
    frame.push(0x315fc4u, g[esi]);
    frame.write(0x315fc5u, frame.sp + 0x18u, 5u);
    frame.call(0x315fcdu, entity_deletion_listeners, 0x315fd2u);
    g[edi] = frame.read(0x315fd2u, g[esi] + 0x54u);
    frame.at(0x315fd5u);
    g[esp] = frame.flags.plus(frame.sp, 4u, 4);
    frame.test(0x315fd8u, g[edi]);
    frame.at(0x315fdau);
    if (!frame.flags.zf) release_reference(frame, 0x315fdcu, edi);

    release_owned_array(frame, 0x316004u, esi, edi, 0x94u, 2u, 4u);
    release_owned_array(frame, 0x316030u, esi, edi, 0x88u, 2u, 3u);
    release_owned_array(frame, 0x31605cu, esi, edi, 0x7cu, 2u, 2u);
    release_owned_array(frame, 0x316085u, esi, edi, 0x70u, 2u, 1u);
    release_owned_array(frame, 0x3160abu, esi, edi, 0x60u, 2u, 0u);
    frame.copy(0x3160d1u, ecx, g[esi]);
    frame.write(0x3160d3u, frame.sp + 0x14u, 0xffffffffu);
    frame.call(0x3160dbu, world_object_destructor, 0x3160e0u);
    end_exception_frame(frame, 0x3160e0u);
}

template<class BodyFrame>
void destroy_world_object(BodyFrame &frame) {
    auto &g = frame.gp;
    begin_exception_frame(frame, world_object_destructor, 0x37f253u);
    frame.push(0x315415u, g[ecx]);
    frame.push(0x315416u, g[esi]);
    frame.push(0x315417u, g[edi]);
    frame.copy(0x315418u, edi, g[ecx]);
    frame.write(0x31541au, frame.sp + 8u, g[edi]);
    frame.write(0x31541eu, g[edi], 0x41d840u);
    g[esi] = frame.read(0x315424u, g[edi] + 0xcu);
    frame.test(0x315427u, g[esi]);
    frame.write(0x315429u, frame.sp + 0x14u, 1u);
    frame.at(0x315431u);
    if (!frame.flags.zf) release_reference(frame, 0x315433u, esi);

    release_owned_array(frame, 0x31545bu, edi, esi, 0x30u, 3u, 0u);
    frame.copy(0x315481u, ecx, g[edi]);
    frame.write(0x315483u, frame.sp + 0x14u, 0xffffffffu);
    frame.call(0x31548bu, reference_destructor, 0x315490u);
    end_exception_frame(frame, 0x315490u);
}

template<class BodyFrame>
void begin_reference_destruction(BodyFrame &frame, std::uint32_t pc) {
    auto &g = frame.gp;
    frame.push(pc, g[esi]);
    frame.copy(pc + 1u, esi, g[ecx]);
    frame.at(pc + 3u);
    g[eax] = frame.flags.logic(0, 4);
    g[eax] = frame.read(pc + 5u, g[esi] + 4u, 2);
    frame.test(pc + 9u, frame.state.reg(eax, 1, 8), 1);
    frame.write(pc + 0xbu, g[esi], 0x45eddcu);
    frame.at(pc + 0x11u);
    if (frame.flags.sf) {
        frame.at(pc + 0x13u);
        g[eax] = frame.flags.logic(g[eax] & 0x7fffu, 4);
        frame.push(pc + 0x18u, 0);
        frame.write(pc + 0x1au, g[esi] + 4u, g[eax], 2);
        frame.call(pc + 0x1eu, native_tu15_base_lock_frame::set_object_lock, pc + 0x23u);
    }
}

template<class BodyFrame>
void destroy_reference_header(BodyFrame &frame) {
    begin_reference_destruction(frame, reference_destructor);
    auto &g = frame.gp;
    frame.write(0xb4173u, g[esi], 0x45edf0u);
    frame.pop(0xb4179u, esi);
    frame.ret(0xb417au);
}

template<class BodyFrame>
void destroy_gameplay_policy(BodyFrame &frame) {
    begin_reference_destruction(frame, gameplay_policy_destructor);
    auto &g = frame.gp;
    frame.flags.logic(frame.read(0x1d9ca3u, frame.sp + 8u, 1) & 1u, 1);
    frame.write(0x1d9ca8u, g[esi], 0x45edf0u);
    frame.at(0x1d9caeu);
    if (!frame.flags.zf) {
        g[edx] = frame.read(0x1d9cb0u, g[esi] + 4u, 2);
        g[ecx] = frame.read(0x1d9cb4u, 0x48c938u);
        g[eax] = frame.read(0x1d9cbau, g[ecx]);
        frame.push(0x1d9cbcu, 0x26u);
        frame.push(0x1d9cbeu, g[edx]);
        frame.push(0x1d9cbfu, g[esi]);
        frame.virtual_call(0x1d9cc0u, g[eax] + 0x14u, 0x1d9cc3u);
    }
    frame.copy(0x1d9cc3u, eax, g[esi]);
    frame.pop(0x1d9cc5u, esi);
    frame.ret(0x1d9cc6u, 1);
}

template<class State>
bool query_motion(State &state, std::uint32_t entry) {
    Frame frame{state, nullptr, 0u};
    if (entry == 0x3161f0u) {
        frame.gp[eax] = frame.read(entry, frame.gp[ecx] + 0xc0u);
        frame.ret(0x3161f6u);
        return true;
    }
    const auto kind = std::ranges::find(motion_kind_entries, entry);
    if (kind == motion_kind_entries.end()) return false;
    frame.copy(entry, eax, 2u + std::uint32_t(kind - motion_kind_entries.begin()));
    frame.ret(entry + 5u);
    return true;
}

template<class State, class Dispatch>
void run(State &state, std::uint32_t entry, const Dispatch &dispatch) {
    if (native_tu15_base_lock_frame::owns(entry)) {
        native_tu15_base_lock_frame::run(state, entry, dispatch);
        return;
    }
    const auto route = [&](auto &live, auto target, auto site, bool tail) {
        if (owns(target) || target == motion_destructor || target == extended_motion_destructor ||
            target == 0x283450u || target == 0x2e4d60u || target == native_tu15_sized_release_frame::router ||
            target == native_tu15_sized_release_frame::primary_pool) native_tu15_body_destruction_frame::run(live, target, dispatch);
        else if (!query_motion(live, target)) dispatch(live, target, site, tail);
    };
    Frame frame{state, route, 0u};
    switch (entry) {
    case body_destructor: destroy_body(frame); return;
    case entity_destructor: destroy_entity(frame); return;
    case world_object_destructor: destroy_world_object(frame); return;
    case reference_destructor: destroy_reference_header(frame); return;
    case gameplay_policy_destructor: destroy_gameplay_policy(frame); return;
    case transform_shape_destructor: destroy_transform_shape(frame); return;
    case controller_shape_destructor: destroy_controller_shape(frame); return;
    case deleting_controller_shape: delete_controller_shape(frame); return;
    case list_shape_destructor: destroy_list_shape(frame); return;
    case compound_shape_destructor: destroy_compound_shape(frame); return;
    case entity_deletion_listeners: notify_entity_deletion(frame); return;
    case native_tu15_body_deletion_listener_frame::entry: native_tu15_body_deletion_listener_frame::remove(frame); return;
    case native_tu15_sized_release_frame::router: native_tu15_sized_release_frame::release(frame); return;
    case 0x283450u: frame.reserved_body_reference(); return;
    case 0x2e4d60u: frame.ret(entry, 1); return;
    case motion_destructor:
    case extended_motion_destructor:
        if (entry == extended_motion_destructor) frame.at(entry);
        frame.write(motion_destructor, frame.gp[ecx], 0x45edf0u);
        frame.ret(0x2f7a16u);
        return;
    default:
        const auto owner = std::ranges::find(deleting_destructors, entry, &DeletingDestructor::entry);
        if (owner == deleting_destructors.end()) throw std::logic_error("Unknown native TU1.5 body destruction owner");
        destroy_and_release(frame, *owner);
    }
}

template<class State>
void run(State &state, std::uint32_t entry) {
    run(state, entry, [](auto &live, auto target, auto site, bool tail) { live.required(site, target, tail); });
}
} // namespace halo2::native_tu15_body_destruction_frame
