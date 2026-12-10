#pragma once
// Native TU1.5 sound chunk ensure-ready helper (21F260).
// Ensures a sound gestalt chunk's cache entry is loaded/touched/waited/pinned
// according to request_flags (bit 0 = wait, bit 1 = load if missing, bit 2 = pin),
// returning a status bitmask (bit 0 = pending, bit 1 = ready, bit 2 = pinned).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_chunk_ensure_ready {

inline constexpr std::uint32_t sound_cache_entries_global = 0x50ebdcu;
inline constexpr std::uint32_t sound_cache_manager_global = 0x50ebe4u;
inline constexpr std::uint32_t load_chunk_target = 0x21f420u;
inline constexpr std::uint32_t spin_yield_target = 0x2dbf74u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t status_pending_bit = 0x1u;
inline constexpr std::uint32_t status_ready_bit = 0x2u;
inline constexpr std::uint32_t status_pinned_bit = 0x4u;
inline constexpr std::uint32_t status_clear_pending_mask = 0xfffffffeu;

struct SoundChunkLayout {
    std::byte pad_00[0x08u];
    std::uint32_t cache_datum; // +0x08
};
static_assert(offsetof(SoundChunkLayout, cache_datum) == 0x08u);

struct SoundCacheManagerLayout {
    std::byte pad_00[0x38u];
    std::uint32_t current_stamp; // +0x38
    std::byte pad_3c[0x28u];
    std::uint32_t lru_array;     // +0x64
};
static_assert(offsetof(SoundCacheManagerLayout, current_stamp) == 0x38u);
static_assert(offsetof(SoundCacheManagerLayout, lru_array) == 0x64u);

struct DatumArrayLayout {
    std::byte pad_00[0x44u];
    std::uint32_t data; // +0x44
};
static_assert(offsetof(DatumArrayLayout, data) == 0x44u);

struct SoundCacheLruEntryLayout {
    std::byte pad_00[0x14u];
    std::uint32_t last_used_stamp; // +0x14
};
static_assert(offsetof(SoundCacheLruEntryLayout, last_used_stamp) == 0x14u);
static_assert(sizeof(SoundCacheLruEntryLayout) == 0x18u);

struct SoundCacheEntryLayout {
    std::byte pad_00[0x02u];
    std::uint8_t ready;     // +0x02
    std::uint8_t was_used;  // +0x03
    std::uint8_t pin_count; // +0x04
    std::byte pad_05[0x0bu];
};
static_assert(offsetof(SoundCacheEntryLayout, ready) == 0x02u);
static_assert(offsetof(SoundCacheEntryLayout, was_used) == 0x03u);
static_assert(offsetof(SoundCacheEntryLayout, pin_count) == 0x04u);
static_assert(sizeof(SoundCacheEntryLayout) == 0x10u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_chunk_ensure_ready {
    enum class Access : unsigned {
        request_flags_arg,
        chunk_ptr_arg,
        initial_cache_datum,
        local_result_init,
        local_wait_write,
        local_pin_write,
        tag_datum_arg,
        local_wait_reload,
        local_pin_reload,
        local_result_reload_after_load,
        cache_datum_check,
        cache_manager_ptr,
        lru_array_ptr,
        lru_data_ptr,
        current_stamp_read,
        lru_stamp_write,
        cache_datum_for_entry,
        cache_entries_ptr,
        cache_entries_data_ptr,
        wait_ready_first,
        wait_ready_recheck,
        wait_ready_after_spin,
        local_result_reload_after_spin,
        ready_check,
        was_used_read,
        was_used_write,
        local_result_ready_write,
        local_result_ready_reload,
        pin_count_read,
        pin_count_write,
        final_cache_datum_check,
    };

    enum class Outcome : unsigned {
        missing_no_load,
        missing_after_load,
        pending_unpinned,
        pending_pinned,
        ready_already_used,
        ready_marked_used,
        loaded_then_ready,
        wait_already_ready,
        wait_ready_on_recheck,
        wait_spun_ready,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.enter_frame();
        const std::uint32_t req_flags = memory.load32(request_flags_arg, frame.req_flags_addr_pre_push());
        frame.push_callee_saved();

        const std::uint32_t chunk = memory.load32(chunk_ptr_arg, frame.chunk_arg_addr());
        const std::uint32_t init_datum = memory.load32(
            initial_cache_datum, at(chunk, offsetof(SoundChunkLayout, cache_datum)));

        std::uint8_t wait_req = 0u;
        std::uint8_t pin_req = 0u;
        const bool initially_missing = frame.decode_flags_and_cmp(req_flags, init_datum, wait_req, pin_req);

        memory.store32(local_result_init, frame.local_result_addr(), 0u);
        memory.store8(local_wait_write, frame.local_wait_addr(), wait_req);
        memory.store8(local_pin_write, frame.local_pin_addr(), pin_req);

        std::uint32_t result = 0u;
        bool called_load = false;
        if (initially_missing) {
            const std::uint32_t tag_datum = memory.load32(tag_datum_arg, frame.tag_datum_arg_addr());
            if (!frame.cmp_invalid_datum(tag_datum) && frame.test_load_flag(req_flags)) {
                called_load = true;
                frame.call_load_chunk(tag_datum, chunk);
                wait_req = static_cast<std::uint8_t>(memory.load8(local_wait_reload, frame.local_wait_addr()));
                pin_req = static_cast<std::uint8_t>(memory.load8(local_pin_reload, frame.local_pin_addr()));
                result = memory.load32(local_result_reload_after_load, frame.local_result_addr());
            }
        }

        const std::uint32_t datum = memory.load32(
            cache_datum_check, at(chunk, offsetof(SoundChunkLayout, cache_datum)));
        if (frame.cmp_invalid_datum(datum)) {
            frame.finish_after_body(memory, chunk, result);
            return called_load ? Outcome::missing_after_load : Outcome::missing_no_load;
        }

        const std::uint32_t lru_idx3 = frame.compute_lru_triple(datum);
        const std::uint32_t mgr = memory.load32(cache_manager_ptr, sound_cache_manager_global);
        frame.push_ebp();
        const std::uint32_t lru_arr = memory.load32(
            lru_array_ptr, at(mgr, offsetof(SoundCacheManagerLayout, lru_array)));
        const std::uint32_t lru_data = memory.load32(
            lru_data_ptr, at(lru_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t stamp = memory.load32(
            current_stamp_read, at(mgr, offsetof(SoundCacheManagerLayout, current_stamp)));
        memory.store32(lru_stamp_write,
                       lru_data + lru_idx3 * 8u + offsetof(SoundCacheLruEntryLayout, last_used_stamp),
                       stamp);

        const std::uint32_t datum2 = memory.load32(
            cache_datum_for_entry, at(chunk, offsetof(SoundChunkLayout, cache_datum)));
        const std::uint32_t entries_arr = memory.load32(cache_entries_ptr, sound_cache_entries_global);
        const std::uint32_t entries_data = memory.load32(
            cache_entries_data_ptr, at(entries_arr, offsetof(DatumArrayLayout, data)));
        const std::uint32_t entry = frame.compute_entry_ptr(datum2, entries_data);

        const bool do_wait = frame.test_wait_and_pop_ebp(wait_req);
        bool skip_ready_retest = false;
        bool wait_first_hit = false;
        bool wait_recheck_hit = false;
        bool wait_spun = false;

        if (do_wait) {
            const std::uint8_t r1 = static_cast<std::uint8_t>(
                memory.load8(wait_ready_first, at(entry, offsetof(SoundCacheEntryLayout, ready))));
            if (frame.test_byte_nonzero(r1)) {
                skip_ready_retest = true;
                wait_first_hit = true;
            } else {
                const std::uint8_t r2 = static_cast<std::uint8_t>(
                    memory.load8(wait_ready_recheck, at(entry, offsetof(SoundCacheEntryLayout, ready))));
                if (frame.test_byte_nonzero(r2)) {
                    skip_ready_retest = true;
                    wait_recheck_hit = true;
                } else {
                    wait_spun = true;
                    for (;;) {
                        frame.call_spin_yield();
                        const std::uint8_t rs = static_cast<std::uint8_t>(
                            memory.load8(wait_ready_after_spin, at(entry, offsetof(SoundCacheEntryLayout, ready))));
                        if (frame.test_byte_nonzero(rs)) {
                            break;
                        }
                    }
                    result = memory.load32(local_result_reload_after_spin, frame.local_result_addr());
                }
            }
        }

        bool is_ready = skip_ready_retest;
        if (!skip_ready_retest) {
            const std::uint8_t r3 = static_cast<std::uint8_t>(
                memory.load8(ready_check, at(entry, offsetof(SoundCacheEntryLayout, ready))));
            is_ready = frame.test_byte_nonzero(r3);
        }

        bool marked_used = false;
        if (is_ready) {
            const std::uint8_t used = static_cast<std::uint8_t>(
                memory.load8(was_used_read, at(entry, offsetof(SoundCacheEntryLayout, was_used))));
            if (!frame.test_byte_nonzero(used)) {
                memory.store8(was_used_write, at(entry, offsetof(SoundCacheEntryLayout, was_used)), 1u);
                marked_used = true;
            }
            memory.store32(local_result_ready_write, frame.local_result_addr(), status_ready_bit);
            result = memory.load32(local_result_ready_reload, frame.local_result_addr());
        }

        bool did_pin = false;
        if (frame.test_byte_nonzero(pin_req)) {
            did_pin = true;
            const std::uint32_t cur_pin = memory.load8(
                pin_count_read, at(entry, offsetof(SoundCacheEntryLayout, pin_count)));
            memory.store8(pin_count_write, at(entry, offsetof(SoundCacheEntryLayout, pin_count)),
                          frame.inc_byte(cur_pin));
            result = frame.or_pinned(result);
        }

        frame.finish_after_body(memory, chunk, result);

        if (do_wait) {
            if (wait_first_hit) return Outcome::wait_already_ready;
            if (wait_recheck_hit) return Outcome::wait_ready_on_recheck;
            return Outcome::wait_spun_ready;
        }
        if (!is_ready) {
            return did_pin ? Outcome::pending_pinned : Outcome::pending_unpinned;
        }
        if (called_load) return Outcome::loaded_then_ready;
        return marked_used ? Outcome::ready_marked_used : Outcome::ready_already_used;
    }
};

} // namespace halo2::native_sound_chunk_ensure_ready
