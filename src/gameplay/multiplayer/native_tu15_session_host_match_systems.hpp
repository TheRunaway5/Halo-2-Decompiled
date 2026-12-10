#pragma once
// Native TU1.5 session host peer identity matcher (878C0).
// Checks whether the 6-byte peer identifier at EAX matches the current host
// peer of session [ECX+0x0C] (validating membership via 0x877C0, session state
// in (2, 8], and comparing 3 words via REPE CMPSW); returns AL = 1 if matched,
// 0 otherwise (RET 0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_session_host_match {

inline constexpr std::uint32_t stack_frame_bytes = 0x8u;
inline constexpr std::uint32_t invalid_peer_index = 0xffffffffu;
inline constexpr std::uint32_t min_active_state_exclusive = 2u;
inline constexpr std::uint32_t max_active_state_inclusive = 8u;
inline constexpr std::uint32_t peer_entry_stride = 0x10cu;
inline constexpr std::uint32_t peer_id_words = 3u;
inline constexpr std::uint32_t peer_lookup_target = 0x877c0u;

struct SessionContextLayout {
    std::byte pad_00[0xc];
    std::uint32_t session_ptr; // +0x0c
};
static_assert(offsetof(SessionContextLayout, session_ptr) == 0xcu);

struct SessionLayout {
    std::byte pad_00[0x40];
    std::uint32_t host_peer_index; // +0x40
    std::byte pad_44[0x14];
    std::byte peers_table[0x10c];  // +0x58 (peer id begins at +0x0a within entry)
    std::byte pad_164[0x72b8];
    std::uint32_t session_state;   // +0x741c
};
static_assert(offsetof(SessionLayout, host_peer_index) == 0x40u);
static_assert(offsetof(SessionLayout, peers_table) == 0x58u);
static_assert(offsetof(SessionLayout, session_state) == 0x741cu);

inline constexpr std::uint32_t peer_entry_id_offset = 0xau;

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct session_host_match {
    enum class Access : unsigned {
        session_ptr_read,
        session_state_read,
        host_peer_index_read,
        host_id_lo_read,
        host_id_hi_read,
        local_id_lo_write,
        local_id_hi_write,
        cmps_peer_word,
        cmps_host_word,
    };

    enum class Outcome : unsigned {
        null_session,
        peer_not_found,
        state_too_low,
        state_too_high,
        host_mismatch,
        host_matched,
    };

    struct Kept {
        std::uint32_t peer_id_ptr;
        std::uint32_t session_ptr;
    };

    template<class Memory, class Frame>
    static Outcome check(Memory &memory, Frame &frame, std::uint32_t peer_id_ptr, std::uint32_t ctx_ptr) {
        using enum Access;

        frame.open_frame();
        const std::uint32_t session =
            memory.load32(session_ptr_read, at(ctx_ptr, offsetof(SessionContextLayout, session_ptr)));
        if (!frame.init_bl_and_test_session(session, peer_id_ptr)) {
            frame.return_false();
            return Outcome::null_session;
        }

        Kept kept{peer_id_ptr, session};
        const std::uint32_t peer_idx = frame.call_peer_lookup(kept);
        if (frame.is_invalid_peer(peer_idx)) {
            frame.return_false();
            return Outcome::peer_not_found;
        }

        const std::uint32_t state =
            memory.load32(session_state_read, at(kept.session_ptr, offsetof(SessionLayout, session_state)));
        if (frame.is_state_le_min(state)) {
            frame.return_false();
            return Outcome::state_too_low;
        }
        if (frame.is_state_gt_max(state)) {
            frame.return_false();
            return Outcome::state_too_high;
        }

        const std::uint32_t host_idx =
            memory.load32(host_peer_index_read, at(kept.session_ptr, offsetof(SessionLayout, host_peer_index)));
        const std::uint32_t host_id_ptr = frame.compute_host_id_ptr(kept.session_ptr, host_idx);
        const std::uint32_t id_lo = memory.load32(host_id_lo_read, host_id_ptr);
        const std::uint32_t id_hi = memory.load16(host_id_hi_read, at(host_id_ptr, 4u));

        const std::uint32_t local_buf = frame.local_id_addr();
        memory.store32(local_id_lo_write, local_buf, id_lo);
        frame.prepare_cmpsw(local_buf);
        memory.store16(local_id_hi_write, at(local_buf, 4u), id_hi);

        std::uint32_t p_cur = kept.peer_id_ptr;
        std::uint32_t h_cur = local_buf;
        const std::uint32_t step = frame.cmps_step();
        bool matched = true;
        for (std::uint32_t i = 0u; i < peer_id_words; ++i) {
            const std::uint32_t pw = memory.load16(cmps_peer_word, p_cur);
            const std::uint32_t hw = memory.load16(cmps_host_word, h_cur);
            p_cur += step;
            h_cur += step;
            if (!frame.step_cmpsw(pw, hw)) {
                matched = false;
                break;
            }
        }

        if (frame.set_al_one_and_matched()) {
            frame.return_true();
            return Outcome::host_matched;
        }
        (void)matched;
        frame.return_false();
        return Outcome::host_mismatch;
    }
};

} // namespace halo2::native_session_host_match
