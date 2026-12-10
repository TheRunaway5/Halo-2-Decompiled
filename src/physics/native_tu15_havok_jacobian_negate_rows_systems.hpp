#pragma once
// Native TU1.5 Havok constraint Jacobian row negator (2FC7F0).
// Records the Jacobian list's initial entry count ([(*out)->count]), invokes
// run_2fbba0 to append newly built Jacobian rows (stride 0x30 bytes each),
// and XORs every newly appended row's second 16-byte vector (+0x10) with the
// 128-bit sign-flip mask at 0x461960.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_jacobian_negate_rows {

inline constexpr std::uint32_t sign_mask_vec_global = 0x461960u;
inline constexpr std::uint32_t build_jacobians_target = 0x2fbba0u;

inline constexpr std::uint32_t jacobian_row_stride = 0x30u;
inline constexpr std::uint32_t jacobian_vec_offset = 0x10u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct JacobianArrayLayout {
    std::uint32_t data_ptr; // +0x00
    std::int32_t count;     // +0x04
};
static_assert(offsetof(JacobianArrayLayout, data_ptr) == 0x00u);
static_assert(offsetof(JacobianArrayLayout, count) == 0x04u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct havok_jacobian_negate_rows {
    enum class Access : unsigned {
        arg3_read,
        arg4_out_read,
        init_arr_ptr_read,
        init_count_read,
        arg1_read,
        arg2_read,
        post_arr_ptr_read,
        post_count_read,
        loop_data_ptr_read,
        row_vec_read,
        sign_mask_read,
        row_vec_write,
        next_arr_ptr_read,
        next_count_read,
    };

    enum class Outcome : unsigned {
        no_new_rows,
        negated_rows,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prologue_align_stack();
        const std::uint32_t arg3 = memory.load32(arg3_read, frame.ebp_off(0x10u));
        frame.push_esi_edi();
        const std::uint32_t out_ptr = memory.load32(arg4_out_read, frame.ebp_off(0x14u));
        const std::uint32_t arr_before = memory.load32(init_arr_ptr_read, out_ptr);
        const std::uint32_t start_count = memory.load32(
            init_count_read, at(arr_before, offsetof(JacobianArrayLayout, count)));
        const std::uint32_t arg1 = memory.load32(arg1_read, frame.ebp_off(0x08u));
        frame.push_out_and_arg3(out_ptr, arg3);
        const std::uint32_t arg2 = memory.load32(arg2_read, frame.ebp_off(0x0cu));
        frame.push_arg1_arg2_and_call(arg1, arg2);

        std::uint32_t arr = memory.load32(post_arr_ptr_read, out_ptr);
        const std::uint32_t end_count = memory.load32(
            post_count_read, at(arr, offsetof(JacobianArrayLayout, count)));
        if (!frame.has_more_rows(start_count, end_count)) {
            frame.finish(stack_cleanup_bytes);
            return Outcome::no_new_rows;
        }

        std::uint32_t byte_off = frame.compute_initial_row_offset(start_count);
        for (;;) {
            const std::uint32_t data = memory.load32(
                loop_data_ptr_read, at(arr, offsetof(JacobianArrayLayout, data_ptr)));
            const std::uint32_t vec_addr = data + byte_off + jacobian_vec_offset;
            const auto row_vec = memory.load128(row_vec_read, vec_addr);
            const auto mask_vec = memory.load128(sign_mask_read, sign_mask_vec_global);
            const auto flipped = frame.xor_row_vec(vec_addr, row_vec, mask_vec);
            memory.store128(row_vec_write, vec_addr, flipped);

            arr = memory.load32(next_arr_ptr_read, out_ptr);
            const std::uint32_t cur_end = memory.load32(
                next_count_read, at(arr, offsetof(JacobianArrayLayout, count)));
            if (!frame.advance_and_check(byte_off, jacobian_row_stride, cur_end)) {
                break;
            }
        }

        frame.finish(stack_cleanup_bytes);
        return Outcome::negated_rows;
    }
};

} // namespace halo2::native_havok_jacobian_negate_rows
