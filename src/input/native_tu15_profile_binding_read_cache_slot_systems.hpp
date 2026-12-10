#pragma once
// Native TU1.5 profile cache slot reader (65850).
// Indexes the 4-slot profile cache at 0x4DA128 (stride 0xD0): if active,
// optionally copies the header dword (+0x10) to ECX, the 0x24-dword payload
// (+0x14, direction-flag aware) to arg0, and the footer dword (+0xA4) to EBX,
// returning 1 in AL (or 0 if inactive).
#include <cstddef>
#include <cstdint>

namespace halo2::native_profile_binding_read_cache_slot {

struct ProfileCacheSlot {
    std::uint8_t active;
    std::byte key12[0xc];
    std::byte pad0[0x3];
    std::uint32_t header_word;
    std::uint32_t payload[0x24];
    std::uint32_t footer_word;
    std::byte pad1[0x28];
};
static_assert(offsetof(ProfileCacheSlot, active) == 0x0u);
static_assert(offsetof(ProfileCacheSlot, header_word) == 0x10u);
static_assert(offsetof(ProfileCacheSlot, payload) == 0x14u);
static_assert(offsetof(ProfileCacheSlot, footer_word) == 0xa4u);
static_assert(sizeof(ProfileCacheSlot) == 0xd0u);

struct profile_binding_read_cache_slot {
    static constexpr std::uint32_t cache_base = 0x4da128u;
    static constexpr std::uint32_t payload_dwords = 0x24u;
    static constexpr std::uint32_t pop_bytes = 4u;

    enum class Access : unsigned {
        slot_active_read,
        arg_payload_read,
        header_word_read,
        out_header_write,
        payload_dword_read,
        payload_dword_write,
        footer_word_read,
        out_footer_write,
    };

    enum class Outcome : unsigned {
        slot_inactive,
        active_no_outputs,
        active_payload_only,
        active_all_outputs,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t slot_off = port.mul_slot_stride(std::uint32_t(sizeof(ProfileCacheSlot)));
        const std::uint8_t active = memory.load8(
            slot_active_read, cache_base + slot_off + std::uint32_t(offsetof(ProfileCacheSlot, active)));
        const bool is_active = port.cmp_active_and_push_edi(active);
        const std::uint32_t out_payload = memory.load32(arg_payload_read, port.esp_val() + 8u);
        port.at(0x65863u);
        if (!is_active) {
            port.finish(pop_bytes);
            return Outcome::slot_inactive;
        }

        const std::uint32_t out_header = port.ecx_val();
        const bool wrote_header = port.is_nonzero32(out_header, 0x65865u);
        if (wrote_header) {
            const std::uint32_t hw = memory.load32(
                header_word_read, cache_base + slot_off + std::uint32_t(offsetof(ProfileCacheSlot, header_word)));
            memory.store32(out_header_write, out_header, hw);
        }

        const bool wrote_payload = port.is_nonzero32(out_payload, 0x65871u);
        if (wrote_payload) {
            std::uint32_t src = port.setup_movsd(
                cache_base + slot_off + std::uint32_t(offsetof(ProfileCacheSlot, payload)), payload_dwords);
            std::uint32_t dst = out_payload;
            const std::uint32_t step = port.df_set() ? 0xfffffffcu : 4u;
            for (std::uint32_t i = 0u; i < payload_dwords; ++i) {
                const std::uint32_t w = memory.load32(payload_dword_read, src);
                memory.store32(payload_dword_write, dst, w);
                port.step_movsd(src, dst, step);
            }
            port.pop_esi();
        }

        const std::uint32_t out_footer = port.ebx_val();
        const bool wrote_footer = port.is_nonzero32(out_footer, 0x65884u);
        if (wrote_footer) {
            const std::uint32_t fw = memory.load32(
                footer_word_read, cache_base + slot_off + std::uint32_t(offsetof(ProfileCacheSlot, footer_word)));
            memory.store32(out_footer_write, out_footer, fw);
        }

        port.set_al_one();
        port.finish(pop_bytes);
        if (wrote_header && wrote_payload && wrote_footer) return Outcome::active_all_outputs;
        if (wrote_payload) return Outcome::active_payload_only;
        return Outcome::active_no_outputs;
    }
};
} // namespace halo2::native_profile_binding_read_cache_slot
