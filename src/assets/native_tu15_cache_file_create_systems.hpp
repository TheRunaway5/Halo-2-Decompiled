#pragma once
// Native TU1.5 cache file or directory creator (1392B0).
// Aligns an 0x100-byte stack path buffer, zeroes it via byte + 0x3F REP STOSD
// + STOSW + STOSB, builds the path from EBX+8 via 0x139FA0, and depending on
// file_ref->flags (+0x04) bit 0 either creates+closes a file (0x2DC640/0x2DBE2A)
// or creates a directory (0x33BB15). On failure calls 0x2DBC2E and 0x2DBC56(0)
// and returns AL=0; on success returns AL=1.
#include <cstddef>
#include <cstdint>

namespace halo2::native_cache_file_create {

inline constexpr std::uint32_t build_path_target = 0x139fa0u;
inline constexpr std::uint32_t create_file_target = 0x2dc640u;
inline constexpr std::uint32_t close_handle_target = 0x2dbe2au;
inline constexpr std::uint32_t create_dir_target = 0x33bb15u;
inline constexpr std::uint32_t get_last_error_target = 0x2dbc2eu;
inline constexpr std::uint32_t report_error_target = 0x2dbc56u;

inline constexpr std::uint32_t stack_frame_bytes = 0x100u;
inline constexpr std::uint32_t clear_dwords = 0x3fu;
inline constexpr std::uint32_t flag_create_file_bit = 0x01u;
inline constexpr std::uint32_t generic_write_access = 0x40000000u;
inline constexpr std::uint32_t create_always_disposition = 2u;
inline constexpr std::uint32_t file_attribute_normal = 0x80u;
inline constexpr std::uint32_t invalid_handle_value = 0xffffffffu;

struct FileReferenceLayout {
    std::byte pad_00[0x04u];
    std::uint8_t flags;   // +0x04
    std::byte pad_05[0x03u];
    std::uint8_t path[1]; // +0x08
};
static_assert(offsetof(FileReferenceLayout, flags) == 0x04u);
static_assert(offsetof(FileReferenceLayout, path) == 0x08u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct cache_file_create {
    enum class Access : unsigned {
        path_lead_zero_write,
        path_zero_dword,
        path_zero_word,
        path_zero_byte,
        ref_flags_read,
    };

    enum class Outcome : unsigned {
        file_created_forward,
        file_created_backward,
        file_failed,
        dir_created,
        dir_failed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t file_ref) {
        using enum Access;

        frame.enter_frame();
        memory.store8(path_lead_zero_write, frame.path_buf_addr(), 0u);

        const bool backward = frame.direction_backward();
        std::uint32_t dst = frame.begin_path_zero();
        const std::uint32_t step4 = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = clear_dwords; left > 0u; --left) {
            memory.store32(path_zero_dword, dst, 0u);
            dst += step4;
            frame.step_stosd(dst, left - 1u);
        }
        memory.store16(path_zero_word, dst, 0u);
        dst += backward ? 0xfffffffeu : 2u;
        frame.step_edi(dst);
        memory.store8(path_zero_byte, dst, 0u);
        dst += backward ? 0xffffffffu : 1u;
        frame.step_edi(dst);

        frame.call_build_path(at(file_ref, offsetof(FileReferenceLayout, path)));

        const std::uint32_t fl = memory.load8(
            ref_flags_read, at(file_ref, offsetof(FileReferenceLayout, flags)));
        const bool is_file = frame.test_create_file_and_push_null(fl);

        if (is_file) {
            const std::uint32_t handle = frame.call_create_file();
            if (!frame.is_invalid_handle(handle)) {
                frame.call_close_handle(handle);
                frame.finish_success();
                return backward ? Outcome::file_created_backward : Outcome::file_created_forward;
            }
            frame.call_error_handlers();
            frame.finish_failure();
            return Outcome::file_failed;
        }

        const std::uint32_t ok = frame.call_create_dir();
        if (frame.test_nonzero(ok)) {
            frame.finish_success();
            return Outcome::dir_created;
        }

        frame.call_error_handlers();
        frame.finish_failure();
        return Outcome::dir_failed;
    }
};

} // namespace halo2::native_cache_file_create
