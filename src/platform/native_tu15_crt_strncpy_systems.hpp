#pragma once
// Native TU1.5 CRT strncpy implementation (32A4E0).
// Copies up to count ([ESP+12]) bytes from src ([ESP+8]) to dst ([ESP+4]),
// aligning src for dword-at-a-time NUL scanning (0x7EFEFEFF / 0x81010100),
// zero-padding dst to count bytes if a NUL terminator is encountered early,
// and returning dst in EAX (cdecl RET 0).
#include <cstdint>

namespace halo2::native_crt_strncpy {

inline constexpr std::uint32_t dst_arg_offset_initial = 0x04u;
inline constexpr std::uint32_t count_arg_offset_initial = 0x0cu;
inline constexpr std::uint32_t dst_arg_offset_one_push = 0x08u;
inline constexpr std::uint32_t dst_arg_offset_three_push = 0x10u;
inline constexpr std::uint32_t src_arg_offset_three_push = 0x14u;
inline constexpr std::uint32_t align_mask = 3u;
inline constexpr std::uint32_t nul_magic_add = 0x7efefeffu;
inline constexpr std::uint32_t nul_magic_mask = 0x81010100u;

struct crt_strncpy {
    enum class Access : unsigned {
        count_arg_read,
        src_arg_read,
        dst_arg_read,
        head_byte_read,
        head_byte_write,
        tail_byte_read,
        tail_byte_write,
        ret_dst_nonnull_read,
        pad_align_byte_write,
        pad_tail_byte_write,
        ret_dst_zero_or_tailpad_read,
        dword_full_write,
        dword_scan_read,
        dword_reload_read,
        dword_nul3_write,
        dword_nul2_write,
        dword_nul1_write,
        dword_nul0_write,
        pad_dword_write,
        ret_dst_pad_done_read,
    };

    enum class Outcome : unsigned {
        zero_count,
        unaligned_exhausted,
        unaligned_nul_padded,
        dword_nul_byte0,
        dword_nul_byte1,
        dword_nul_byte2,
        dword_nul_byte3,
        dword_false_positive_done,
        tail_nul_padded,
        full_nonnull_copy,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        std::uint32_t ecx_val = memory.load32(count_arg_read, frame.esp_off(count_arg_offset_initial));
        frame.push_edi();
        if (frame.test_zero32(ecx_val)) {
            (void)memory.load32(ret_dst_zero_or_tailpad_read, frame.esp_off(dst_arg_offset_one_push));
            frame.finish_584();
            return Outcome::zero_count;
        }

        frame.push_esi_ebx_copy_count(ecx_val);
        std::uint32_t ebx_val = ecx_val;
        std::uint32_t esi_val = memory.load32(src_arg_read, frame.esp_off(src_arg_offset_three_push));
        const bool src_aligned = frame.test_aligned(esi_val);
        std::uint32_t edi_val = memory.load32(dst_arg_read, frame.esp_off(dst_arg_offset_three_push));

        enum class Phase { head, dword_scan, tail_check, tail_copy, pad_from_head, pad_dwords, pad_tail_check, pad_tail_write, pad_tail_dec, done_546, done_5fc };
        Phase phase = Phase::head;
        bool saw_false_positive = false;
        int nul_lane = -1;
        bool nul_in_head = false;
        bool nul_in_tail = false;
        bool exhausted_in_head = false;

        if (src_aligned) {
            ecx_val = frame.shr2(ecx_val);
            phase = (ecx_val != 0u) ? Phase::dword_scan : Phase::tail_copy;
        }

        for (;;) {
            if (phase == Phase::head) {
                const std::uint32_t ch = memory.load8(head_byte_read, esi_val);
                esi_val = frame.inc_esi(esi_val);
                memory.store8(head_byte_write, edi_val, ch & 0xffu);
                edi_val = frame.inc_edi(edi_val);
                ecx_val = frame.dec_ecx(ecx_val);
                if (ecx_val == 0u) {
                    exhausted_in_head = true;
                    phase = Phase::done_546;
                    continue;
                }
                if (frame.test_zero8(ch)) {
                    nul_in_head = true;
                    phase = Phase::pad_from_head;
                    continue;
                }
                if (!frame.test_aligned(esi_val)) {
                    continue;
                }
                ebx_val = frame.copy_ebx_from_ecx(ecx_val);
                ecx_val = frame.shr2(ecx_val);
                phase = (ecx_val != 0u) ? Phase::dword_scan : Phase::tail_check;
                continue;
            }

            if (phase == Phase::dword_scan) {
                for (;;) {
                    frame.set_edx_magic();
                    const std::uint32_t w_scan = memory.load32(dword_scan_read, esi_val);
                    const std::uint32_t mask_test = frame.eval_nul_magic(w_scan);
                    const std::uint32_t w_val = memory.load32(dword_reload_read, esi_val);
                    esi_val = frame.add_esi4(esi_val);
                    bool write_full = false;
                    if (frame.test_nul_magic_clear(mask_test)) {
                        write_full = true;
                    } else if (frame.test_byte0_zero(w_val)) {
                        const std::uint32_t z = frame.zero_edx();
                        memory.store32(dword_nul0_write, edi_val, z);
                        nul_lane = 0;
                    } else if (frame.test_byte1_zero(w_val)) {
                        const std::uint32_t m = frame.mask_edx(w_val, 0xffu);
                        memory.store32(dword_nul1_write, edi_val, m);
                        nul_lane = 1;
                    } else if (frame.test_byte2_zero(w_val)) {
                        const std::uint32_t m = frame.mask_edx(w_val, 0xffffu);
                        memory.store32(dword_nul2_write, edi_val, m);
                        nul_lane = 2;
                    } else if (!frame.test_byte3_zero(w_val)) {
                        saw_false_positive = true;
                        write_full = true;
                    } else {
                        memory.store32(dword_nul3_write, edi_val, w_val);
                        nul_lane = 3;
                    }

                    if (write_full) {
                        memory.store32(dword_full_write, edi_val, w_val);
                        edi_val = frame.add_edi4(edi_val);
                        ecx_val = frame.dec_ecx(ecx_val);
                        if (ecx_val == 0u) {
                            phase = Phase::tail_check;
                            break;
                        }
                        continue;
                    }

                    // L32a5dd: NUL found in dword
                    edi_val = frame.add_edi4(edi_val);
                    frame.zero_eax();
                    ecx_val = frame.dec_ecx(ecx_val);
                    phase = (ecx_val == 0u) ? Phase::pad_tail_check : Phase::pad_dwords;
                    break;
                }
                continue;
            }

            if (phase == Phase::tail_check) {
                ebx_val = frame.mask_ebx3(ebx_val);
                phase = (ebx_val == 0u) ? Phase::done_546 : Phase::tail_copy;
                continue;
            }

            if (phase == Phase::tail_copy) {
                const std::uint32_t ch = memory.load8(tail_byte_read, esi_val);
                esi_val = frame.inc_esi(esi_val);
                memory.store8(tail_byte_write, edi_val, ch & 0xffu);
                edi_val = frame.inc_edi(edi_val);
                if (frame.test_zero8(ch)) {
                    nul_in_tail = true;
                    phase = Phase::pad_tail_dec;
                    continue;
                }
                ebx_val = frame.dec_ebx(ebx_val);
                if (ebx_val != 0u) {
                    continue;
                }
                phase = Phase::done_546;
                continue;
            }

            if (phase == Phase::pad_from_head) {
                if (!frame.test_aligned(edi_val)) {
                    for (;;) {
                        memory.store8(pad_align_byte_write, edi_val, 0u);
                        edi_val = frame.inc_edi(edi_val);
                        ecx_val = frame.dec_ecx(ecx_val);
                        if (ecx_val == 0u) {
                            phase = Phase::done_5fc;
                            break;
                        }
                        if (frame.test_aligned(edi_val)) {
                            break;
                        }
                    }
                    if (phase == Phase::done_5fc) continue;
                }
                ebx_val = frame.copy_ebx_from_ecx(ecx_val);
                ecx_val = frame.shr2(ecx_val);
                phase = (ecx_val != 0u) ? Phase::pad_dwords : Phase::pad_tail_write;
                continue;
            }

            if (phase == Phase::pad_dwords) {
                frame.zero_eax();
                for (;;) {
                    memory.store32(pad_dword_write, edi_val, 0u);
                    edi_val = frame.add_edi4(edi_val);
                    ecx_val = frame.dec_ecx(ecx_val);
                    if (ecx_val == 0u) break;
                }
                phase = Phase::pad_tail_check;
                continue;
            }

            if (phase == Phase::pad_tail_check) {
                ebx_val = frame.mask_ebx3(ebx_val);
                phase = (ebx_val != 0u) ? Phase::pad_tail_write : Phase::done_5fc;
                continue;
            }

            if (phase == Phase::pad_tail_write) {
                memory.store8(pad_tail_byte_write, edi_val, 0u);
                edi_val = frame.inc_edi(edi_val);
                phase = Phase::pad_tail_dec;
                continue;
            }

            if (phase == Phase::pad_tail_dec) {
                ebx_val = frame.dec_ebx(ebx_val);
                if (ebx_val != 0u) {
                    phase = Phase::pad_tail_write;
                    continue;
                }
                frame.pop_ebx_esi_for_57f();
                (void)memory.load32(ret_dst_zero_or_tailpad_read, frame.esp_off(dst_arg_offset_one_push));
                frame.finish_584();
                break;
            }

            if (phase == Phase::done_546) {
                (void)memory.load32(ret_dst_nonnull_read, frame.esp_off(dst_arg_offset_three_push));
                frame.finish_54d();
                break;
            }

            // Phase::done_5fc
            (void)memory.load32(ret_dst_pad_done_read, frame.esp_off(dst_arg_offset_three_push));
            frame.finish_603();
            break;
        }

        if (exhausted_in_head) return Outcome::unaligned_exhausted;
        if (nul_in_head) return Outcome::unaligned_nul_padded;
        if (nul_lane == 0) return Outcome::dword_nul_byte0;
        if (nul_lane == 1) return Outcome::dword_nul_byte1;
        if (nul_lane == 2) return Outcome::dword_nul_byte2;
        if (nul_lane == 3) return Outcome::dword_nul_byte3;
        if (nul_in_tail) return Outcome::tail_nul_padded;
        if (saw_false_positive) return Outcome::dword_false_positive_done;
        return Outcome::full_nonnull_copy;
    }
};

} // namespace halo2::native_crt_strncpy
