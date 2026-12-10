#pragma once
// Native TU1.5 AC97 channel PRD packet enqueuer (38EF59).
// Under lock (383D70/383D92), clears pending-underrun flag bit 1 and decrements
// packet_count if set, fills the next 8-byte PRD descriptor at ((civ+count)&31)
// with physical address, 16-bit sample length (bytes>>1), and IOC/BUP control
// bits (0xC000 mask, |0x40, |0x80), then calls 38EDF4 to update LVI.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_queue_buffer_packet {

struct Ac97PrdDescriptor {
    std::uint32_t phys_address;
    std::uint16_t sample_length;
    std::uint16_t control_flags;
};
static_assert(offsetof(Ac97PrdDescriptor, phys_address) == 0u);
static_assert(offsetof(Ac97PrdDescriptor, sample_length) == 4u);
static_assert(offsetof(Ac97PrdDescriptor, control_flags) == 6u);
static_assert(sizeof(Ac97PrdDescriptor) == 8u);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kSetIndicesTarget = 0x38edf4u;

struct sound_ac97_queue_buffer_packet {
    enum class Access : unsigned {
        lock_clr_r, lock_clr_w,
        flags_r, count_dec_r, count_dec_w, flags_w,
        civ_r, count_r, prd1_r, phys_arg_r, prd_addr_w,
        prd2_r, len_arg_r, prd_len_w,
        prd3_r, prd_ctrl_and_r, prd_ctrl_and_w,
        prd4_r, prd_ctrl_or40_r, prd_ctrl_or40_w,
        prd5_r, prd_ctrl_or80_r, prd_ctrl_or80_w,
        count_for_call_r, civ_for_call_r,
    };
    enum class Outcome : unsigned { queued_direct, queued_after_clearing_pending_flag };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t prev = memory.load32(lock_clr_r, bp - 4u);
        memory.store32(lock_clr_w, bp - 4u, port.zero_with_and(prev));
        const std::uint32_t ch = port.prolog_lock();

        const std::uint32_t fl = memory.load32(flags_r, ch + 0xcu);
        const bool had_pending = port.test_pending_flag(fl);
        if (had_pending) {
            const std::uint32_t cleared = port.clear_pending_bit(fl);
            const std::uint8_t old_cnt = std::uint8_t(memory.load8(count_dec_r, ch + 0x24u));
            memory.store8(count_dec_w, ch + 0x24u, port.dec8(old_cnt));
            memory.store32(flags_w, ch + 0xcu, cleared);
        }

        const std::uint8_t civ = std::uint8_t(memory.load8(civ_r, ch + 0x25u));
        const std::uint8_t cnt = std::uint8_t(memory.load8(count_r, ch + 0x24u));
        const std::uint8_t sum = port.add8_al(civ, cnt);
        const std::uint32_t prd1 = memory.load32(prd1_r, ch + 0x18u);
        const std::uint32_t phys = memory.load32(phys_arg_r, bp + 8u);
        const std::uint32_t slot_off = port.compute_slot_off(sum);
        memory.store32(prd_addr_w, prd1 + slot_off, phys);

        const std::uint32_t prd2 = memory.load32(prd2_r, ch + 0x18u);
        const std::uint32_t byte_len = memory.load32(len_arg_r, bp + 0xcu);
        const std::uint16_t sample_len = port.shr1_ecx(byte_len);
        memory.store16(prd_len_w, prd2 + slot_off + 4u, sample_len);

        const std::uint32_t prd3 = memory.load32(prd3_r, ch + 0x18u);
        const std::uint32_t entry3 = port.lea_ecx(prd3 + slot_off + 4u);
        const std::uint16_t ctrl0 = std::uint16_t(memory.load16(prd_ctrl_and_r, entry3 + 2u));
        memory.store16(prd_ctrl_and_w, entry3 + 2u, port.and16_c000(ctrl0));

        const std::uint32_t prd4 = memory.load32(prd4_r, ch + 0x18u);
        const std::uint32_t entry4 = port.lea_ecx(prd4 + slot_off + 4u);
        const std::uint8_t hi0 = std::uint8_t(memory.load8(prd_ctrl_or40_r, entry4 + 3u));
        memory.store8(prd_ctrl_or40_w, entry4 + 3u, port.or8(hi0, 0x40u));

        const std::uint32_t prd5 = memory.load32(prd5_r, ch + 0x18u);
        const std::uint32_t entry5 = port.lea_eax(prd5 + slot_off + 4u);
        const std::uint8_t hi1 = std::uint8_t(memory.load8(prd_ctrl_or80_r, entry5 + 3u));
        memory.store8(prd_ctrl_or80_w, entry5 + 3u, port.or8(hi1, 0x80u));

        port.zero_eax();
        const std::uint8_t cnt2 = std::uint8_t(memory.load8(count_for_call_r, ch + 0x24u));
        port.push_set_indices_args1(ch, cnt2);
        const std::uint8_t civ2 = std::uint8_t(memory.load8(civ_for_call_r, ch + 0x25u));
        port.call_set_indices(civ2);
        port.unlock_and_return();
        return had_pending ? Outcome::queued_after_clearing_pending_flag : Outcome::queued_direct;
    }
};

} // namespace halo2::native_sound_ac97_queue_buffer_packet
