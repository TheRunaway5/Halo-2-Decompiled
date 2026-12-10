#pragma once
// Native TU1.5 receiver transparent render request enqueue (47860).
// Allocates a transparent render queue node via 0x1E2B0 when callback EDI is
// non-null, computes negated camera-forward depth against camera origin/forward
// at 0x491E38..0x491E4C, populates node type 3, trampoline 0x48E30, position
// copy (+0x64), and payload (arg0, arg1, callback). Sets overflow flag 0x56E198
// if allocation returns null.
#include <cstddef>
#include <cstdint>

namespace halo2::native_receiver_request_enqueue {

inline constexpr std::uint32_t queue_alloc_target = 0x1e2b0u;
inline constexpr std::uint32_t dispatch_trampoline_pc = 0x48e30u;
inline constexpr std::uint32_t request_node_kind = 3u;
inline constexpr std::uint32_t camera_frame_global = 0x491e38u;
inline constexpr std::uint32_t queue_overflow_flag_global = 0x56e198u;

struct CameraFrameLayout {
    float origin_x;  // +0x00 (0x491e38)
    float origin_y;  // +0x04 (0x491e3c)
    float origin_z;  // +0x08 (0x491e40)
    float forward_x; // +0x0c (0x491e44)
    float forward_y; // +0x10 (0x491e48)
    float forward_z; // +0x14 (0x491e4c)
};
static_assert(offsetof(CameraFrameLayout, origin_x) == 0x0u);
static_assert(offsetof(CameraFrameLayout, origin_y) == 0x4u);
static_assert(offsetof(CameraFrameLayout, origin_z) == 0x8u);
static_assert(offsetof(CameraFrameLayout, forward_x) == 0xcu);
static_assert(offsetof(CameraFrameLayout, forward_y) == 0x10u);
static_assert(offsetof(CameraFrameLayout, forward_z) == 0x14u);

struct RenderRequestNodeLayout {
    std::uint32_t kind;          // +0x00
    float sort_depth;            // +0x04
    std::byte pad_08[0x18];
    std::uint32_t trampoline_pc; // +0x20
    std::uint32_t arg0;          // +0x24
    std::uint32_t arg1;          // +0x28
    std::uint32_t callback_pc;   // +0x2c
    std::byte pad_30[0x34];
    float position[3];           // +0x64..+0x6f
};
static_assert(offsetof(RenderRequestNodeLayout, kind) == 0x0u);
static_assert(offsetof(RenderRequestNodeLayout, sort_depth) == 0x4u);
static_assert(offsetof(RenderRequestNodeLayout, trampoline_pc) == 0x20u);
static_assert(offsetof(RenderRequestNodeLayout, arg0) == 0x24u);
static_assert(offsetof(RenderRequestNodeLayout, arg1) == 0x28u);
static_assert(offsetof(RenderRequestNodeLayout, callback_pc) == 0x2cu);
static_assert(offsetof(RenderRequestNodeLayout, position) == 0x64u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct receiver_request_enqueue {
    enum class Access : unsigned {
        pos_x_load,
        cam_origin_x_load,
        pos_y_load,
        cam_origin_y_load,
        pos_z_load,
        cam_origin_z_load,
        node_kind_write,
        cam_forward_z_load,
        cam_forward_y_load,
        cam_forward_x_load,
        node_trampoline_write,
        node_depth_write,
        copy_pos_x_read,
        copy_pos_x_write,
        copy_pos_y_read,
        copy_pos_y_write,
        copy_pos_z_read,
        copy_pos_z_write,
        arg0_read,
        arg1_read,
        node_arg0_write,
        node_arg1_write,
        node_callback_write,
        overflow_flag_read,
        overflow_flag_write,
    };

    enum class Outcome : unsigned {
        null_callback,
        alloc_failed_already_flagged,
        alloc_failed_set_flag,
        enqueued,
    };

    struct Kept {
        std::uint32_t pos_ptr;
        std::uint32_t callback_pc;
    };

    template<class Memory, class Frame>
    static Outcome enqueue(Memory &memory, Frame &frame, std::uint32_t pos_ptr, std::uint32_t callback_pc) {
        using enum Access;

        if (!frame.test_non_null(callback_pc)) {
            frame.return_early();
            return Outcome::null_callback;
        }

        Kept kept{pos_ptr, callback_pc};
        const std::uint32_t node = frame.call_queue_alloc(kept);
        if (!frame.test_non_null(node)) {
            const std::uint32_t flagged = memory.load8(overflow_flag_read, queue_overflow_flag_global);
            if (frame.test_byte_nonzero(flagged)) {
                frame.return_early();
                return Outcome::alloc_failed_already_flagged;
            }
            memory.store8(overflow_flag_write, queue_overflow_flag_global, 1u);
            frame.return_early();
            return Outcome::alloc_failed_set_flag;
        }

        const std::uint32_t px = memory.load32(pos_x_load, kept.pos_ptr);
        const std::uint32_t cx = memory.load32(cam_origin_x_load, at(camera_frame_global, offsetof(CameraFrameLayout, origin_x)));
        frame.sub_delta_x(px, cx);

        const std::uint32_t py = memory.load32(pos_y_load, at(kept.pos_ptr, 4u));
        const std::uint32_t cy = memory.load32(cam_origin_y_load, at(camera_frame_global, offsetof(CameraFrameLayout, origin_y)));
        frame.sub_delta_y(py, cy);

        const std::uint32_t pz = memory.load32(pos_z_load, at(kept.pos_ptr, 8u));
        const std::uint32_t cz = memory.load32(cam_origin_z_load, at(camera_frame_global, offsetof(CameraFrameLayout, origin_z)));
        frame.sub_delta_z(pz, cz);

        memory.store32(node_kind_write, at(node, offsetof(RenderRequestNodeLayout, kind)), request_node_kind);

        const std::uint32_t fz = memory.load32(cam_forward_z_load, at(camera_frame_global, offsetof(CameraFrameLayout, forward_z)));
        frame.mul_z_term(fz);
        const std::uint32_t fy = memory.load32(cam_forward_y_load, at(camera_frame_global, offsetof(CameraFrameLayout, forward_y)));
        frame.mul_y_term(fy);
        const std::uint32_t fx = memory.load32(cam_forward_x_load, at(camera_frame_global, offsetof(CameraFrameLayout, forward_x)));
        frame.mul_x_term_and_zero_xmm0(fx);

        memory.store32(node_trampoline_write, at(node, offsetof(RenderRequestNodeLayout, trampoline_pc)), dispatch_trampoline_pc);
        const std::uint32_t depth_bits = frame.finish_negated_depth();
        memory.store32(node_depth_write, at(node, offsetof(RenderRequestNodeLayout, sort_depth)), depth_bits);

        const std::uint32_t cpx = memory.load32(copy_pos_x_read, kept.pos_ptr);
        const std::uint32_t dst_pos = frame.set_ecx_node_pos(at(node, offsetof(RenderRequestNodeLayout, position)));
        memory.store32(copy_pos_x_write, dst_pos, cpx);
        const std::uint32_t cpy = memory.load32(copy_pos_y_read, at(kept.pos_ptr, 4u));
        memory.store32(copy_pos_y_write, at(dst_pos, 4u), cpy);
        const std::uint32_t cpz = memory.load32(copy_pos_z_read, at(kept.pos_ptr, 8u));
        memory.store32(copy_pos_z_write, at(dst_pos, 8u), cpz);

        const std::uint32_t arg0 = memory.load32(arg0_read, frame.arg0_addr());
        const std::uint32_t arg1 = memory.load32(arg1_read, frame.arg1_addr());
        memory.store32(node_arg0_write, at(node, offsetof(RenderRequestNodeLayout, arg0)), arg0);
        memory.store32(node_arg1_write, at(node, offsetof(RenderRequestNodeLayout, arg1)), arg1);
        memory.store32(node_callback_write, at(node, offsetof(RenderRequestNodeLayout, callback_pc)), kept.callback_pc);

        frame.return_enqueued();
        return Outcome::enqueued;
    }
};

} // namespace halo2::native_receiver_request_enqueue
