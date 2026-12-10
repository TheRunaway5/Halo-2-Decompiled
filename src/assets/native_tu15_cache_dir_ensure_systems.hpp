#pragma once
// Native TU1.5 cache directory ensure-exists helper (21CE50).
// Builds a 0x110-byte stack file-reference ('filo' header + path via 0x139E00),
// checks existence via 0x1393D0, and if missing calls run_1392b0 to create it.
#include <cstdint>

namespace halo2::native_cache_dir_ensure {

inline constexpr std::uint32_t init_path_target = 0x139e00u;
inline constexpr std::uint32_t file_exists_target = 0x1393d0u;
inline constexpr std::uint32_t file_create_target = 0x1392b0u;
inline constexpr std::uint32_t stack_frame_bytes = 0x114u;
inline constexpr std::uint32_t clear_dwords = 0x44u;
inline constexpr std::uint32_t filo_magic = 0x66696c6fu;
inline constexpr std::uint32_t invalid_word = 0xffffu;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct cache_dir_ensure {
    enum class Access : unsigned {
        ref_zero_dword,
        path_arg_read,
        local_ok_write,
        filo_magic_write,
        filo_flag_write,
        local_ok_read,
    };

    enum class Outcome : unsigned {
        already_exists_forward,
        already_exists_backward,
        created_ok,
        create_failed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.enter_frame();
        const bool backward = frame.direction_backward();
        std::uint32_t dst = frame.begin_ref_zero();
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = clear_dwords; left > 0u; --left) {
            memory.store32(ref_zero_dword, dst, 0u);
            dst += step;
            frame.step_stosd(dst, left - 1u);
        }

        (void)memory.load32(path_arg_read, frame.path_arg_addr());
        frame.setup_filo_regs();
        memory.store8(local_ok_write, frame.local_ok_addr(), 1u);
        memory.store32(filo_magic_write, frame.filo_base_addr(), filo_magic);
        memory.store16(filo_flag_write, frame.filo_base_addr() + 6u, invalid_word);

        frame.call_init_path();
        const std::uint32_t exists = frame.call_file_exists();
        if (frame.test_al_nonzero(exists)) {
            frame.finish_exists();
            return backward ? Outcome::already_exists_backward : Outcome::already_exists_forward;
        }

        const std::uint32_t created = frame.call_file_create();
        if (frame.test_al_nonzero(created)) {
            (void)memory.load8(local_ok_read, frame.local_ok_addr());
            frame.finish_created();
            return Outcome::created_ok;
        }

        frame.finish_failed();
        return Outcome::create_failed;
    }
};

} // namespace halo2::native_cache_dir_ensure
