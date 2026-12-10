#pragma once
// Native TU1.5 unit emotion target/blend setter (1110D0).
// Looks up a unit's cinematic block via objects_datum_array[unit_datum & 0xffff]
// + object->cinematic_offset (+0x33E), checks whether the emotion channel is
// active (high word of +0x5C != 0xFFFF), sets target emotion (+0x6C) and weight
// (+0x68), and either configures a timed blend rate (+0x60/+0x64) using game
// tick rate (0x51DF54->+0x02) or immediately zeroes all 13 emotion byte slots
// (+0x6E..+0x7A) and writes the clamped byte weight for the target emotion.
#include <cstddef>
#include <cstdint>

namespace halo2::native_unit_emotion_set {

inline constexpr std::uint32_t objects_datum_array_global = 0x4ecbd0u;
inline constexpr std::uint32_t game_time_globals_global = 0x51df54u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t scale_255_global = 0x46a270u;
inline constexpr std::uint32_t invalid_handle_word = 0xffffu;
inline constexpr std::uint32_t invalid_handle_dword = 0xffffffffu;
inline constexpr std::uint32_t emotion_count = 0xdu;
inline constexpr std::uint32_t byte_clamp_max = 0xffu;

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct ObjectHeaderEntryLayout {
    std::byte pad_00[0x08u];
    std::uint32_t object_ptr; // +0x08
};
static_assert(offsetof(ObjectHeaderEntryLayout, object_ptr) == 0x08u);
static_assert(sizeof(ObjectHeaderEntryLayout) == 0x0cu);

struct ObjectUnitLayout {
    std::byte pad_00[0x33eu];
    std::int16_t cinematic_offset; // +0x33E
};
static_assert(offsetof(ObjectUnitLayout, cinematic_offset) == 0x33eu);

struct GameTimeGlobalsLayout {
    std::byte pad_00[0x02u];
    std::int16_t ticks_per_second; // +0x02
};
static_assert(offsetof(GameTimeGlobalsLayout, ticks_per_second) == 0x02u);

struct UnitEmotionStateLayout {
    std::byte pad_00[0x5cu];
    std::uint32_t channel_handle;              // +0x5C
    float blend_rate;                          // +0x60
    float blend_progress;                      // +0x64
    float target_weight;                       // +0x68
    std::int16_t target_emotion;               // +0x6C
    std::uint8_t emotion_weights[emotion_count]; // +0x6E..+0x7A
};
static_assert(offsetof(UnitEmotionStateLayout, channel_handle) == 0x5cu);
static_assert(offsetof(UnitEmotionStateLayout, blend_rate) == 0x60u);
static_assert(offsetof(UnitEmotionStateLayout, blend_progress) == 0x64u);
static_assert(offsetof(UnitEmotionStateLayout, target_weight) == 0x68u);
static_assert(offsetof(UnitEmotionStateLayout, target_emotion) == 0x6cu);
static_assert(offsetof(UnitEmotionStateLayout, emotion_weights) == 0x6eu);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct unit_emotion_set {
    enum class Access : unsigned {
        objects_array_ptr,
        objects_data_ptr,
        object_record_ptr,
        cinematic_offset_read,
        channel_handle_read,
        local_handle_write,
        local_handle_read,
        target_emotion_valid_write,
        target_weight_valid_write,
        target_emotion_clear_write,
        target_weight_clear_write,
        transition_seconds_read,
        game_time_globals_ptr,
        ticks_per_second_read,
        unit_one_read,
        timed_blend_rate_write,
        timed_blend_progress_write,
        zero_scratch_write,
        loop_scratch_read,
        loop_emotion_byte_write,
        immediate_weight_read,
        scale_255_read,
        scaled_scratch_write,
        scaled_scratch_read,
        target_emotion_byte_write,
        immediate_blend_rate_write,
        immediate_blend_progress_write,
    };

    enum class Outcome : unsigned {
        inactive_channel,
        valid_timed,
        clear_timed,
        valid_immediate_unclamped,
        valid_immediate_clamped,
        clear_immediate,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_local_slot();
        const std::uint32_t objects_arr = memory.load32(objects_array_ptr, objects_datum_array_global);
        const std::uint32_t objects_data = memory.load32(
            objects_data_ptr, at(objects_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t triple = frame.object_index_triple();
        const std::uint32_t obj = memory.load32(
            object_record_ptr, objects_data + triple * 4u + offsetof(ObjectHeaderEntryLayout, object_ptr));
        const std::uint32_t cin_off = widen16(
            memory.load16(cinematic_offset_read, at(obj, offsetof(ObjectUnitLayout, cinematic_offset))));
        const std::uint32_t state = frame.add_cinematic_base(cin_off, obj);
        const std::uint32_t handle = memory.load32(
            channel_handle_read, at(state, offsetof(UnitEmotionStateLayout, channel_handle)));

        memory.store32(local_handle_write, frame.local_handle_addr(), handle);
        const std::uint32_t reloaded = memory.load32(local_handle_read, frame.local_handle_addr());
        if (frame.is_inactive_handle(reloaded)) {
            frame.finish_common();
            return Outcome::inactive_channel;
        }

        const bool valid_emotion = frame.check_emotion_valid();
        if (valid_emotion) {
            memory.store16(target_emotion_valid_write,
                           at(state, offsetof(UnitEmotionStateLayout, target_emotion)),
                           frame.emotion_word());
            memory.store32(target_weight_valid_write,
                           at(state, offsetof(UnitEmotionStateLayout, target_weight)),
                           frame.target_weight_bits());
        } else {
            memory.store16(target_emotion_clear_write,
                           at(state, offsetof(UnitEmotionStateLayout, target_emotion)),
                           invalid_handle_word);
            memory.store32(target_weight_clear_write,
                           at(state, offsetof(UnitEmotionStateLayout, target_weight)),
                           frame.zero_float_bits());
        }

        const std::uint32_t trans_bits = memory.load32(transition_seconds_read, frame.transition_arg_addr());
        if (frame.is_positive_transition(trans_bits)) {
            const std::uint32_t gt = memory.load32(game_time_globals_ptr, game_time_globals_global);
            const std::uint32_t tps = widen16(
                memory.load16(ticks_per_second_read, at(gt, offsetof(GameTimeGlobalsLayout, ticks_per_second))));
            frame.compute_transition_ticks(tps);
            const std::uint32_t one_bits = memory.load32(unit_one_read, unit_one_global);
            const std::uint32_t rate_bits = frame.compute_blend_rate(one_bits);
            memory.store32(timed_blend_rate_write,
                           at(state, offsetof(UnitEmotionStateLayout, blend_rate)),
                           rate_bits);
            memory.store32(timed_blend_progress_write,
                           at(state, offsetof(UnitEmotionStateLayout, blend_progress)),
                           frame.zero_float_bits());
            frame.finish_timed();
            return valid_emotion ? Outcome::valid_timed : Outcome::clear_timed;
        }

        frame.begin_immediate_clear();
        memory.store32(zero_scratch_write, frame.transition_arg_addr(), frame.zero_float_bits());

        std::uint32_t idx = 0u;
        for (;;) {
            const std::uint32_t scratch_bits = memory.load32(loop_scratch_read, frame.transition_arg_addr());
            const std::uint32_t clamped = frame.trunc_and_clamp_byte(scratch_bits).first;
            memory.store8(loop_emotion_byte_write,
                          state + idx + offsetof(UnitEmotionStateLayout, emotion_weights),
                          clamped);
            idx = frame.advance_emotion_index(idx);
            if (!frame.more_emotions(idx)) {
                break;
            }
        }

        const std::uint32_t weight_bits = memory.load32(
            immediate_weight_read, at(state, offsetof(UnitEmotionStateLayout, target_weight)));
        const std::uint32_t scale_bits = memory.load32(scale_255_read, scale_255_global);
        const std::uint32_t scaled_bits = frame.scale_target_weight(weight_bits, scale_bits);
        memory.store32(scaled_scratch_write, frame.transition_arg_addr(), scaled_bits);
        const std::uint32_t reloaded_scaled = memory.load32(scaled_scratch_read, frame.transition_arg_addr());
        const auto [final_byte, clamped_high] = frame.trunc_and_clamp_byte(reloaded_scaled);
        const std::uint32_t signed_emotion = frame.sign_extend_emotion();
        memory.store8(target_emotion_byte_write,
                      state + signed_emotion + offsetof(UnitEmotionStateLayout, emotion_weights),
                      final_byte);
        memory.store32(immediate_blend_rate_write,
                       at(state, offsetof(UnitEmotionStateLayout, blend_rate)),
                       frame.zero_float_bits());
        memory.store32(immediate_blend_progress_write,
                       at(state, offsetof(UnitEmotionStateLayout, blend_progress)),
                       frame.zero_float_bits());
        frame.finish_common();
        if (!valid_emotion) return Outcome::clear_immediate;
        return clamped_high ? Outcome::valid_immediate_clamped : Outcome::valid_immediate_unclamped;
    }
};

} // namespace halo2::native_unit_emotion_set
