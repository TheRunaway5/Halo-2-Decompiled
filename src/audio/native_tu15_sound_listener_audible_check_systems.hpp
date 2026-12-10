#pragma once
// Native TU1.5 sound listener cluster audibility / occlusion rejection (2287B0).
// Returns AL=1 if the sound source (EDX) should be rejected for listener index
// ECX at distance multiplier [ESP+4] (invalid listener -1, invalid source/listener
// cluster -1, or acoustic distance * scale >= [0x46A26C]); returns AL=0 if
// source is immune (flags bit 0 set, class nibble != 1, same BSP id, or same
// cluster, or acoustic distance * scale < [0x46A26C]). Returns RET 4.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_listener_audible_check {

inline constexpr std::uint32_t sound_listeners_global = 0x4f2c50u;
inline constexpr std::uint32_t structure_bsp_global = 0x4ecc18u;
inline constexpr std::uint32_t max_acoustic_dist_global = 0x46a26cu;
inline constexpr std::uint32_t acoustic_distance_target = 0x253070u;

inline constexpr std::uint32_t listener_array_offset = 0x88u;
inline constexpr std::uint32_t listener_stride = 0x48u; // 9 * 8 bytes
inline constexpr std::uint32_t invalid_listener_index = 0xffffffffu;
inline constexpr std::uint16_t invalid_cluster_index = 0xffffu;
inline constexpr std::uint8_t source_exempt_flag_bit = 0x01u;
inline constexpr std::uint8_t source_class_nibble_mask = 0x0fu;
inline constexpr std::uint8_t source_class_spatial = 0x01u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct SoundSourceClusterLayout {
    std::uint8_t flags_00;        // +0x00
    std::byte pad_01[2];
    std::uint8_t class_nibble_03; // +0x03
    std::byte pad_04[0x24u];
    std::uint32_t bsp_id;         // +0x28
    std::uint16_t cluster_index;  // +0x2C
};
static_assert(offsetof(SoundSourceClusterLayout, flags_00) == 0x00u);
static_assert(offsetof(SoundSourceClusterLayout, class_nibble_03) == 0x03u);
static_assert(offsetof(SoundSourceClusterLayout, bsp_id) == 0x28u);
static_assert(offsetof(SoundSourceClusterLayout, cluster_index) == 0x2cu);

struct SoundListenerEntryLayout {
    std::uint32_t bsp_id;        // +0x00
    std::uint16_t cluster_index; // +0x04
};
static_assert(offsetof(SoundListenerEntryLayout, bsp_id) == 0x00u);
static_assert(offsetof(SoundListenerEntryLayout, cluster_index) == 0x04u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_listener_audible_check {
    enum class Access : unsigned {
        source_flags_read,
        source_class_read,
        listeners_base_read,
        source_cluster_read,
        listener_cluster_read,
        listener_bsp_read,
        source_bsp_read,
        structure_bsp_read,
        scale_arg_read,
        max_dist_read,
    };

    enum class Outcome : unsigned {
        invalid_listener_rejected,
        source_flag_exempt,
        source_class_exempt,
        source_cluster_invalid_rejected,
        listener_cluster_invalid_rejected,
        same_bsp_or_cluster_audible,
        acoustic_within_threshold_audible,
        acoustic_exceeded_rejected,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t listener_idx, std::uint32_t source_ptr) {
        using enum Access;

        if (frame.is_invalid_listener(listener_idx)) {
            frame.finish_ret_only();
            return Outcome::invalid_listener_rejected;
        }

        frame.push_ebx();
        const std::uint32_t flags0 = memory.load8(
            source_flags_read, at(source_ptr, offsetof(SoundSourceClusterLayout, flags_00)));
        if (!frame.flag0_clear(flags0)) {
            frame.finish_pop_ebx();
            return Outcome::source_flag_exempt;
        }

        const std::uint32_t cls = memory.load8(
            source_class_read, at(source_ptr, offsetof(SoundSourceClusterLayout, class_nibble_03)));
        if (!frame.is_spatial_class(cls)) {
            frame.finish_pop_ebx();
            return Outcome::source_class_exempt;
        }

        const std::uint32_t idx9 = frame.compute_listener_idx9(listener_idx);
        const std::uint32_t listeners_base = memory.load32(listeners_base_read, sound_listeners_global);
        const std::uint32_t listener_ptr = frame.compute_listener_ptr(listeners_base, idx9);

        const std::uint32_t src_cluster = memory.load16(
            source_cluster_read, at(source_ptr, offsetof(SoundSourceClusterLayout, cluster_index)));
        if (frame.is_invalid_cluster(src_cluster)) {
            frame.finish_true_no_esi();
            return Outcome::source_cluster_invalid_rejected;
        }

        frame.push_esi();
        const std::uint32_t lst_cluster = memory.load16(
            listener_cluster_read, at(listener_ptr, offsetof(SoundListenerEntryLayout, cluster_index)));
        if (frame.is_invalid_cluster(lst_cluster)) {
            frame.finish_true_pop_esi();
            return Outcome::listener_cluster_invalid_rejected;
        }

        const std::uint32_t lst_bsp = memory.load32(
            listener_bsp_read, at(listener_ptr, offsetof(SoundListenerEntryLayout, bsp_id)));
        const std::uint32_t src_bsp = memory.load32(
            source_bsp_read, at(source_ptr, offsetof(SoundSourceClusterLayout, bsp_id)));
        if (frame.eq32(lst_bsp, src_bsp)) {
            frame.finish_false_pop_esi();
            return Outcome::same_bsp_or_cluster_audible;
        }

        if (frame.eq16(lst_cluster, src_cluster)) {
            frame.finish_false_pop_esi();
            return Outcome::same_bsp_or_cluster_audible;
        }

        const std::uint32_t bsp_ptr = memory.load32(structure_bsp_read, structure_bsp_global);
        frame.call_acoustic_distance(lst_cluster, src_cluster, bsp_ptr);
        const std::uint32_t scale_bits = memory.load32(scale_arg_read, frame.scale_arg_addr());
        frame.scale_distance(scale_bits);
        const std::uint32_t max_bits = memory.load32(max_dist_read, max_acoustic_dist_global);
        if (frame.exceeds_or_unordered(max_bits)) {
            frame.finish_true_pop_esi();
            return Outcome::acoustic_exceeded_rejected;
        }

        frame.finish_false_pop_esi();
        return Outcome::acoustic_within_threshold_audible;
    }
};

} // namespace halo2::native_sound_listener_audible_check
