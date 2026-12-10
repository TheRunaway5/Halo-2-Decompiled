#pragma once
// Native TU1.5 Havok high-frequency rigid-body deactivator (31E690).
// Compares squared linear displacement |saved_pos(+0x30) - motion->pos(+0xB0)|^2
// against deactivator->pos_threshold(+0x58)^2 and squared orientation delta
// |saved_rot(+0x40) - motion->rot(+0x30)|^2 * radius_sq(+0x08) against
// deactivator->rot_threshold(+0x5C)^2. Writes *out_bool = 1 when both are within
// threshold; otherwise refreshes saved_rot/saved_pos and writes *out_bool = 0.
#include <cstddef>
#include <cstdint>
#include <xmmintrin.h>

namespace halo2::native_havok_high_freq_deactivate {

inline constexpr std::uint32_t stack_align_mask = 0xfffffff0u;
inline constexpr std::uint32_t stack_frame_bytes = 0xcu;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;
inline constexpr std::uint8_t pos_fail_mask = 0x05u;
inline constexpr std::uint8_t rot_fail_mask = 0x41u;

struct HavokDeactivatorLayout {
    std::byte pad_00[0x08u];
    float rot_scale_sq;   // +0x08
    std::byte pad_0c[0x24u];
    float saved_pos[4];   // +0x30
    float saved_rot[4];   // +0x40
    std::byte pad_50[0x08u];
    float pos_threshold;  // +0x58
    float rot_threshold;  // +0x5C
};
static_assert(offsetof(HavokDeactivatorLayout, rot_scale_sq) == 0x08u);
static_assert(offsetof(HavokDeactivatorLayout, saved_pos) == 0x30u);
static_assert(offsetof(HavokDeactivatorLayout, saved_rot) == 0x40u);
static_assert(offsetof(HavokDeactivatorLayout, pos_threshold) == 0x58u);
static_assert(offsetof(HavokDeactivatorLayout, rot_threshold) == 0x5cu);

struct HavokRigidBodyLayout {
    std::byte pad_00[0x3cu];
    std::uint32_t motion_ptr; // +0x3C
};
static_assert(offsetof(HavokRigidBodyLayout, motion_ptr) == 0x3cu);

struct HavokMotionStateLayout {
    std::byte pad_00[0x30u];
    float cur_rot[4]; // +0x30
    std::byte pad_40[0x70u];
    float cur_pos[4]; // +0xB0
};
static_assert(offsetof(HavokMotionStateLayout, cur_rot) == 0x30u);
static_assert(offsetof(HavokMotionStateLayout, cur_pos) == 0xb0u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct havok_high_freq_deactivate {
    enum class Access : unsigned {
        body_arg_read,
        pos_threshold_read,
        motion_ptr_read,
        cur_pos_read,
        saved_pos_read,
        saved_rot_read,
        pos_dist_spill_write,
        pos_dist_spill_read,
        cur_rot_read,
        rot_dist_spill_write,
        rot_threshold_read,
        rot_dist_spill_read,
        rot_scale_read,
        out_ptr_deactivate_read,
        out_byte_deactivate_write,
        out_ptr_active_read,
        saved_rot_write,
        motion_ptr_reload,
        cur_pos_reload,
        saved_pos_write,
        out_byte_active_write,
    };

    enum class Outcome : unsigned {
        should_deactivate,
        kept_active_pos_exceeded,
        kept_active_rot_exceeded,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t deactivator) {
        using enum Access;

        frame.enter_frame();
        const std::uint32_t body = memory.load32(body_arg_read, frame.body_arg_addr());
        const std::uint32_t pos_thresh_bits = memory.load32(
            pos_threshold_read, at(deactivator, offsetof(HavokDeactivatorLayout, pos_threshold)));
        frame.x87_push_pos_threshold(pos_thresh_bits);

        const std::uint32_t motion = memory.load32(
            motion_ptr_read, at(body, offsetof(HavokRigidBodyLayout, motion_ptr)));
        frame.x87_dup_pos_threshold();

        const __m128 cur_pos = memory.load128(
            cur_pos_read, at(motion, offsetof(HavokMotionStateLayout, cur_pos)));
        frame.x87_square_pos_threshold();

        const __m128 saved_pos = memory.load128(
            saved_pos_read, at(deactivator, offsetof(HavokDeactivatorLayout, saved_pos)));
        const std::uint32_t pos_dist_bits = frame.compute_pos_dist_sq(saved_pos, cur_pos);

        const __m128 saved_rot = memory.load128(
            saved_rot_read, at(deactivator, offsetof(HavokDeactivatorLayout, saved_rot)));
        const std::uint32_t pos_spill_addr = frame.push_esi_pos_spill();
        memory.store32(pos_dist_spill_write, pos_spill_addr, pos_dist_bits);

        const std::uint32_t reloaded_pos_dist = memory.load32(pos_dist_spill_read, pos_spill_addr);
        frame.x87_push_pos_dist(reloaded_pos_dist);

        const __m128 cur_rot = memory.load128(
            cur_rot_read, at(motion, offsetof(HavokMotionStateLayout, cur_rot)));
        frame.x87_compare_pos();

        const std::uint32_t rot_dist_bits = frame.compute_rot_dist_sq_and_pop_x87(saved_rot, cur_rot);
        memory.store32(rot_dist_spill_write, frame.rot_spill_addr(), rot_dist_bits);

        bool kept_by_pos = frame.check_pos_exceeded();
        if (!kept_by_pos) {
            const std::uint32_t rot_thresh_bits = memory.load32(
                rot_threshold_read, at(deactivator, offsetof(HavokDeactivatorLayout, rot_threshold)));
            frame.x87_push_rot_threshold(rot_thresh_bits);

            const std::uint32_t reloaded_rot_dist = memory.load32(rot_dist_spill_read, frame.rot_spill_addr());
            frame.x87_push_rot_dist(reloaded_rot_dist);

            const std::uint32_t rot_scale_bits = memory.load32(
                rot_scale_read, at(deactivator, offsetof(HavokDeactivatorLayout, rot_scale_sq)));
            if (!frame.x87_scale_and_check_rot_exceeded(rot_scale_bits)) {
                const std::uint32_t out_ptr = memory.load32(out_ptr_deactivate_read, frame.out_ptr_arg_addr());
                memory.store8(out_byte_deactivate_write, out_ptr, 1u);
                frame.finish_deactivate();
                return Outcome::should_deactivate;
            }
        }

        const std::uint32_t out_ptr = memory.load32(out_ptr_active_read, frame.out_ptr_arg_addr());
        memory.store128(saved_rot_write, at(deactivator, offsetof(HavokDeactivatorLayout, saved_rot)), cur_rot);
        const std::uint32_t motion2 = memory.load32(
            motion_ptr_reload, at(body, offsetof(HavokRigidBodyLayout, motion_ptr)));
        const __m128 cur_pos2 = memory.load128(
            cur_pos_reload, at(motion2, offsetof(HavokMotionStateLayout, cur_pos)));
        memory.store128(saved_pos_write, at(deactivator, offsetof(HavokDeactivatorLayout, saved_pos)), cur_pos2);
        memory.store8(out_byte_active_write, out_ptr, 0u);
        frame.finish_active();
        return kept_by_pos ? Outcome::kept_active_pos_exceeded : Outcome::kept_active_rot_exceeded;
    }
};

} // namespace halo2::native_havok_high_freq_deactivate
