#pragma once
// Native TU1.5 sound class ducking/envelope gain evaluator (129B20).
// Looks up class entry CX*16 in [0x50EBF0]; if ducking-immune (bit 0 of +0x0C
// set), returns base gain (+0x04) immediately. Otherwise resolves ducking table
// via run_228220 and evaluates active/previous ducking slots ([0x4F2C50]+0x1F8..
// +0x207) against fade-in/hold/fade-out envelopes, returning summed float gain
// in EAX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_class_ducking_gain {

inline constexpr std::uint32_t sound_class_state_global = 0x50ebf0u;
inline constexpr std::uint32_t sound_listeners_global = 0x4f2c50u;
inline constexpr std::uint32_t unit_one_global = 0x46a0d0u;
inline constexpr std::uint32_t min_duration_eps_global = 0x46a180u;
inline constexpr std::uint32_t ducking_table_query_target = 0x228220u;

inline constexpr std::uint32_t stack_frame_bytes = 0x0cu;
inline constexpr std::uint32_t invalid_slot_index = 0xffffffffu;
inline constexpr std::uint32_t ducking_table_base_offset = 0x28u;
inline constexpr std::uint8_t immune_flag_bit = 0x01u;

struct SoundClassStateEntryLayout {
    std::uint32_t pad_00;
    float base_gain;        // +0x04
    std::uint32_t pad_08;
    std::uint8_t flags_0c;  // +0x0C
    std::byte pad_0d[3];
};
static_assert(offsetof(SoundClassStateEntryLayout, base_gain) == 0x04u);
static_assert(offsetof(SoundClassStateEntryLayout, flags_0c) == 0x0cu);
static_assert(sizeof(SoundClassStateEntryLayout) == 0x10u);

struct SoundDuckingGlobalsLayout {
    std::byte pad_00[0x1f8u];
    std::uint32_t current_slot;   // +0x1F8
    float current_elapsed;        // +0x1FC
    std::uint32_t previous_slot;  // +0x200
    float previous_elapsed;       // +0x204
};
static_assert(offsetof(SoundDuckingGlobalsLayout, current_slot) == 0x1f8u);
static_assert(offsetof(SoundDuckingGlobalsLayout, current_elapsed) == 0x1fcu);
static_assert(offsetof(SoundDuckingGlobalsLayout, previous_slot) == 0x200u);
static_assert(offsetof(SoundDuckingGlobalsLayout, previous_elapsed) == 0x204u);

struct DuckingSlotEnvelopeLayout {
    float target_gain;       // +0x00 (table + 0x28)
    float fade_in_duration;  // +0x04 (table + 0x2C)
    float hold_duration;     // +0x08 (table + 0x30)
    float fade_out_duration; // +0x0C (table + 0x34)
};
static_assert(sizeof(DuckingSlotEnvelopeLayout) == 0x10u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_class_ducking_gain {
    enum class Access : unsigned {
        class_state_base_read,
        base_gain_read,
        class_flags_read,
        local_gain_init_write,
        listeners_base_read,
        prev_slot_read,
        cur_slot_same_read,
        cur_elapsed_same_read,
        prev_elapsed_same_read,
        same_hold_cmp_read,
        same_fade_in_read,
        same_eps_read,
        same_fade_out_read,
        same_hold_add_read,
        same_one_read,
        same_fade_in_div1_read,
        same_hold_sub_read,
        cur_elapsed_overlap_read,
        same_fade_in_div2_read,
        overlap_target_read,
        overlap_local_target_write,
        overlap_local_target_sse_read,
        overlap_local_zero_write,
        overlap_local_zero_sse_read,
        overlap_local_base_read,
        overlap_local_out_write,
        overlap_local_out_read,
        fadein_cur_elapsed_read,
        fadein_one_read,
        fadein_dur_div_read,
        fadein_target_read,
        fadein_local_target_write,
        fadein_local_target_sse_read,
        fadein_local_zero_write,
        fadein_local_zero_sse_read,
        fadein_local_base_read,
        fadein_local_out_write,
        fadein_local_out_read,
        hold_target_read,
        hold_local_target_write,
        hold_local_target_sse_read,
        hold_local_base_read,
        hold_local_out_write,
        hold_local_out_read,
        dist_one_read,
        dist_eps_read,
        prev_fade_out_read,
        prev_hold_read,
        prev_elapsed_dist_read,
        prev_target_read,
        prev_local_zero_write,
        prev_local_zero_sse_read,
        prev_local_target_write,
        prev_local_target_sse_read,
        prev_local_base_read,
        prev_local_base_write,
        prev_local_base_reload,
        cur_slot_dist_read,
        cur_fade_in_read,
        cur_elapsed_dist_read,
        cur_fade_in_div_read,
        cur_target_read,
        cur_local_zero_write,
        cur_local_zero_sse_read,
        cur_local_target_write,
        cur_local_target_sse_read,
        cur_local_base_read,
        cur_local_out_write,
        cur_local_out_read,
    };

    enum class Outcome : unsigned {
        immune_fast_return,
        same_slot_hold_full,
        same_slot_overlap_fade,
        same_slot_fade_in_only,
        same_slot_zero_fade_in_skip,
        distinct_both_fading,
        distinct_fade_out_only,
        distinct_fade_in_only,
        distinct_neither_active,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t class_idx_word) {
        using enum Access;

        frame.sub_stack();
        const std::uint32_t state_base = memory.load32(class_state_base_read, sound_class_state_global);
        const std::uint32_t class_entry = frame.compute_class_entry_push_edi(class_idx_word, state_base);
        const std::uint32_t base_gain = memory.load32(
            base_gain_read, at(class_entry, offsetof(SoundClassStateEntryLayout, base_gain)));
        const std::uint32_t flags_byte = memory.load8(
            class_flags_read, at(class_entry, offsetof(SoundClassStateEntryLayout, flags_0c)));
        const bool active = frame.test_ducking_enabled(flags_byte);
        memory.store32(local_gain_init_write, frame.esp_off(4u), base_gain);

        if (!active) {
            frame.finish_fast();
            return Outcome::immune_fast_return;
        }

        const std::uint32_t duck_tbl = frame.push_esi_and_call_table_query(class_idx_word);
        const std::uint32_t globals = memory.load32(listeners_base_read, sound_listeners_global);
        const std::uint32_t prev_slot = memory.load32(
            prev_slot_read, at(globals, offsetof(SoundDuckingGlobalsLayout, previous_slot)));

        bool enter_same = false;
        std::uint32_t cur_slot_same = 0u;
        if (!frame.eq32(prev_slot, invalid_slot_index)) {
            cur_slot_same = memory.load32(
                cur_slot_same_read, at(globals, offsetof(SoundDuckingGlobalsLayout, current_slot)));
            enter_same = frame.eq32(cur_slot_same, prev_slot);
        }

        if (enter_same) {
            const std::uint32_t cur_el = memory.load32(
                cur_elapsed_same_read, at(globals, offsetof(SoundDuckingGlobalsLayout, current_elapsed)));
            const std::uint32_t prev_el = memory.load32(
                prev_elapsed_same_read, at(globals, offsetof(SoundDuckingGlobalsLayout, previous_elapsed)));
            const std::uint32_t slot_off = frame.compute_same_delta_and_slot_off(cur_el, prev_el, cur_slot_same);
            const std::uint32_t hold_dur = memory.load32(same_hold_cmp_read, duck_tbl + slot_off + 0x30u);
            const std::uint32_t env_ptr = frame.set_eax_env_and_cmp_hold(duck_tbl, slot_off, hold_dur);

            if (frame.same_in_hold()) {
                const std::uint32_t tgt = memory.load32(hold_target_read, env_ptr);
                memory.store32(hold_local_target_write, frame.esp_off(0x10u), tgt);
                const std::uint32_t t_sse = memory.load32(hold_local_target_sse_read, frame.esp_off(0x10u));
                const std::uint32_t b_sse = memory.load32(hold_local_base_read, frame.esp_off(0x08u));
                const std::uint32_t out_v = frame.add_hold_pop_esi(t_sse, b_sse);
                memory.store32(hold_local_out_write, frame.esp_off(0x04u), out_v);
                (void)memory.load32(hold_local_out_read, frame.esp_off(0x04u));
                frame.finish_after_pop_esi(0x129cc5u, 0x129cc6u, 0x129cc9u);
                return Outcome::same_slot_hold_full;
            }

            const std::uint32_t fade_in = memory.load32(
                same_fade_in_read, at(env_ptr, offsetof(DuckingSlotEnvelopeLayout, fade_in_duration)));
            const std::uint32_t eps = memory.load32(same_eps_read, min_duration_eps_global);
            if (frame.scalar_lt_xmm1_xmm0(fade_in, eps)) {
                frame.finish_129dbe();
                return Outcome::same_slot_zero_fade_in_skip;
            }

            const std::uint32_t fade_out = memory.load32(
                same_fade_out_read, at(env_ptr, offsetof(DuckingSlotEnvelopeLayout, fade_out_duration)));
            bool use_overlap = false;
            if (!frame.scalar_lt_xmm1_xmm0_keep_eps(fade_out)) {
                const std::uint32_t hold_add = memory.load32(
                    same_hold_add_read, at(env_ptr, offsetof(DuckingSlotEnvelopeLayout, hold_duration)));
                use_overlap = frame.overlap_duration_exceeds_delta(hold_add);
            }

            if (use_overlap) {
                (void)memory.load32(same_one_read, unit_one_global);
                const std::uint32_t fi_div1 = memory.load32(
                    same_fade_in_div1_read, at(env_ptr, offsetof(DuckingSlotEnvelopeLayout, fade_in_duration)));
                frame.overlap_prep_inv_fi(fi_div1);
                const std::uint32_t hold_sub = memory.load32(
                    same_hold_sub_read, at(env_ptr, offsetof(DuckingSlotEnvelopeLayout, hold_duration)));
                frame.overlap_step_mul(hold_sub);
                const std::uint32_t cur_el2 = memory.load32(
                    cur_elapsed_overlap_read, at(globals, offsetof(SoundDuckingGlobalsLayout, current_elapsed)));
                frame.overlap_step_accum(cur_el2);
                const std::uint32_t fi_div2 = memory.load32(
                    same_fade_in_div2_read, at(env_ptr, offsetof(DuckingSlotEnvelopeLayout, fade_in_duration)));
                frame.overlap_clamp_factor(fi_div2);

                const std::uint32_t tgt = memory.load32(overlap_target_read, env_ptr);
                memory.store32(overlap_local_target_write, frame.esp_off(0x0cu), tgt);
                const std::uint32_t t_sse = memory.load32(overlap_local_target_sse_read, frame.esp_off(0x0cu));
                memory.store32(overlap_local_zero_write, frame.esp_off(0x10u), 0u);
                const std::uint32_t z_sse = memory.load32(overlap_local_zero_sse_read, frame.esp_off(0x10u));
                frame.overlap_lerp_mul(t_sse, z_sse);
                const std::uint32_t b_sse = memory.load32(overlap_local_base_read, frame.esp_off(0x08u));
                const std::uint32_t out_v = frame.overlap_lerp_add_pop_esi(b_sse);
                memory.store32(overlap_local_out_write, frame.esp_off(0x04u), out_v);
                (void)memory.load32(overlap_local_out_read, frame.esp_off(0x04u));
                frame.finish_after_pop_esi(0x129c46u, 0x129c47u, 0x129c4au);
                return Outcome::same_slot_overlap_fade;
            }

            // L129c4b: same_slot_fade_in_only
            const std::uint32_t cur_el_fi = memory.load32(
                fadein_cur_elapsed_read, at(globals, offsetof(SoundDuckingGlobalsLayout, current_elapsed)));
            (void)memory.load32(fadein_one_read, unit_one_global);
            const std::uint32_t fi_dur = memory.load32(
                fadein_dur_div_read, at(env_ptr, offsetof(DuckingSlotEnvelopeLayout, fade_in_duration)));
            frame.fadein_compute_clamp(cur_el_fi, fi_dur);

            const std::uint32_t tgt = memory.load32(fadein_target_read, env_ptr);
            memory.store32(fadein_local_target_write, frame.esp_off(0x10u), tgt);
            const std::uint32_t t_sse = memory.load32(fadein_local_target_sse_read, frame.esp_off(0x10u));
            memory.store32(fadein_local_zero_write, frame.esp_off(0x0cu), 0u);
            const std::uint32_t z_sse = memory.load32(fadein_local_zero_sse_read, frame.esp_off(0x0cu));
            const std::uint32_t b_sse = memory.load32(fadein_local_base_read, frame.esp_off(0x08u));
            const std::uint32_t out_v = frame.fadein_lerp_pop_esi(t_sse, z_sse, b_sse);
            memory.store32(fadein_local_out_write, frame.esp_off(0x04u), out_v);
            (void)memory.load32(fadein_local_out_read, frame.esp_off(0x04u));
            frame.finish_after_pop_esi(0x129ca3u, 0x129ca4u, 0x129ca7u);
            return Outcome::same_slot_fade_in_only;
        }

        // L129cca: distinct slots (or prev == -1)
        (void)memory.load32(dist_one_read, unit_one_global);
        (void)memory.load32(dist_eps_read, min_duration_eps_global);
        frame.zero_esi();

        bool did_fade_out = false;
        if (!frame.eq32(prev_slot, invalid_slot_index)) {
            const std::uint32_t p_off = frame.shl4_ecx(prev_slot);
            const std::uint32_t p_fout = memory.load32(prev_fade_out_read, duck_tbl + p_off + 0x34u);
            const std::uint32_t p_env = frame.set_ecx_env_and_cmp_eps(duck_tbl, p_off, p_fout);
            if (!frame.last_cf()) {
                const std::uint32_t p_hold = memory.load32(
                    prev_hold_read, at(p_env, offsetof(DuckingSlotEnvelopeLayout, hold_duration)));
                frame.prev_div_hold_by_fout(p_hold);
                const std::uint32_t p_el = memory.load32(
                    prev_elapsed_dist_read, at(globals, offsetof(SoundDuckingGlobalsLayout, previous_elapsed)));
                frame.prev_clamp_factor(p_el);
                const std::uint32_t p_tgt = memory.load32(prev_target_read, p_env);
                memory.store32(prev_local_zero_write, frame.esp_off(0x10u), 0u);
                const std::uint32_t z_sse = memory.load32(prev_local_zero_sse_read, frame.esp_off(0x10u));
                memory.store32(prev_local_target_write, frame.esp_off(0x0cu), p_tgt);
                const std::uint32_t t_sse = memory.load32(prev_local_target_sse_read, frame.esp_off(0x0cu));
                const std::uint32_t b_sse = memory.load32(prev_local_base_read, frame.esp_off(0x08u));
                const std::uint32_t updated = frame.prev_lerp_add(z_sse, t_sse, b_sse);
                memory.store32(prev_local_base_write, frame.esp_off(0x08u), updated);
                (void)memory.load32(prev_local_base_reload, frame.esp_off(0x08u));
                did_fade_out = true;
            }
        }

        const std::uint32_t cur_slot = memory.load32(
            cur_slot_dist_read, at(globals, offsetof(SoundDuckingGlobalsLayout, current_slot)));
        if (!frame.eq32(cur_slot, invalid_slot_index)) {
            const std::uint32_t c_off = frame.shl4_ecx(cur_slot);
            const std::uint32_t c_fin = memory.load32(cur_fade_in_read, duck_tbl + c_off + 0x2cu);
            const std::uint32_t c_env = frame.set_eax_env_and_cmp_eps(duck_tbl, c_off, c_fin);
            if (!frame.last_cf()) {
                const std::uint32_t c_el = memory.load32(
                    cur_elapsed_dist_read, at(globals, offsetof(SoundDuckingGlobalsLayout, current_elapsed)));
                const std::uint32_t c_fin2 = memory.load32(
                    cur_fade_in_div_read, at(c_env, offsetof(DuckingSlotEnvelopeLayout, fade_in_duration)));
                frame.cur_div_clamp(c_el, c_fin2);
                const std::uint32_t c_tgt = memory.load32(cur_target_read, c_env);
                memory.store32(cur_local_zero_write, frame.esp_off(0x0cu), 0u);
                const std::uint32_t z_sse = memory.load32(cur_local_zero_sse_read, frame.esp_off(0x0cu));
                memory.store32(cur_local_target_write, frame.esp_off(0x10u), c_tgt);
                const std::uint32_t t_sse = memory.load32(cur_local_target_sse_read, frame.esp_off(0x10u));
                const std::uint32_t b_sse = memory.load32(cur_local_base_read, frame.esp_off(0x08u));
                const std::uint32_t out_v = frame.cur_lerp_pop_esi(z_sse, t_sse, b_sse);
                memory.store32(cur_local_out_write, frame.esp_off(0x04u), out_v);
                (void)memory.load32(cur_local_out_read, frame.esp_off(0x04u));
                frame.finish_after_pop_esi(0x129db2u, 0x129db3u, 0x129db6u);
                return did_fade_out ? Outcome::distinct_both_fading : Outcome::distinct_fade_in_only;
            }
        }

        frame.finish_129dbe();
        return did_fade_out ? Outcome::distinct_fade_out_only : Outcome::distinct_neither_active;
    }
};

} // namespace halo2::native_sound_class_ducking_gain
