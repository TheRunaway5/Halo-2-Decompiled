#pragma once
// Native TU1.5 level-handles co-op flag scanner (1A5960).
// Clears byte 0x55D688; when the active cache header's map type ([0x4ECC20]+0x10)
// equals 2, opens an iterator via 90F50, tests each entry with 1A5770 (setting
// 0x55D688 = 1 when 1A5770 returns 0), and advances via 90FD0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_level_handles_scan_coop_flags {

inline constexpr std::uint32_t kMapHeaderPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kCoopFlagAddr = 0x55d688u;
inline constexpr std::uint32_t kStackFrameSize = 0x208u;
inline constexpr std::uint16_t kCampaignMapType = 0x2u;

inline constexpr std::uint32_t kIterBeginTarget = 0x90f50u;
inline constexpr std::uint32_t kCheckEntryTarget = 0x1a5770u;
inline constexpr std::uint32_t kIterNextTarget = 0x90fd0u;

struct MapHeader {
    std::byte pad0[0x10];
    std::uint16_t map_type;
};
static_assert(offsetof(MapHeader, map_type) == 0x10u);

struct level_handles_scan_coop_flags {
    enum class Access : unsigned {
        map_header_ptr_read,
        coop_flag_clear_write,
        map_type_read,
        iter_init_byte_write,
        iter_init_word_write,
        iter_handle_read,
        coop_flag_set_write,
    };

    enum class Outcome : unsigned {
        not_campaign,
        iter_empty,
        scanned_none_flagged,
        scanned_flagged,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t hdr = memory.load32(Access::map_header_ptr_read, kMapHeaderPtrAddr);
        abi.zero_eax_and_sub_frame(kStackFrameSize);
        memory.store8(Access::coop_flag_clear_write, kCoopFlagAddr, 0u);
        const std::uint16_t mtype = memory.load16(Access::map_type_read, hdr + offsetof(MapHeader, map_type));
        if (!abi.is_map_type_campaign(mtype, kCampaignMapType)) {
            abi.finish_early(kStackFrameSize);
            return Outcome::not_campaign;
        }
        abi.prep_iter_begin();
        memory.store8(Access::iter_init_byte_write, abi.esp_val() + 0xcu, 0u);
        memory.store16(Access::iter_init_word_write, abi.esp_val() + 0x110u, 0u);
        if (!abi.call_iter_begin(kIterBeginTarget)) {
            abi.finish_after_ebx(kStackFrameSize);
            return Outcome::iter_empty;
        }
        abi.push_esi_edi();
        const std::uint32_t iter_h = memory.load32(Access::iter_handle_read, abi.esp_val() + 0xcu);
        abi.set_bl_one();
        bool flagged = false;
        for (;;) {
            if (!abi.call_check_entry(kCheckEntryTarget)) {
                memory.store8(Access::coop_flag_set_write, kCoopFlagAddr, 1u);
                flagged = true;
            }
            if (!abi.call_iter_next(iter_h, kIterNextTarget)) break;
        }
        abi.finish_full(kStackFrameSize);
        return flagged ? Outcome::scanned_flagged : Outcome::scanned_none_flagged;
    }
};

} // namespace halo2::native_level_handles_scan_coop_flags
