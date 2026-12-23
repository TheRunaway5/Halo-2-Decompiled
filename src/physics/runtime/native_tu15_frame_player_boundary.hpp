#pragma once

#include "physics/runtime/native_tu15_frame_animation_boundary.hpp"
#include "physics/runtime/native_tu15_player_action_systems.hpp"

namespace halo2::native_frame_player {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_object_update::none;
using native_object_update::widen16;
using native_object_update::widen8;
using native_object_update::DataArray;
using native_object_update::ObjectHeader;
using native_object_update::handle_index;
using native_player_action::ObjectBounds;
using native_frame_animation::Resume;
using native_frame_animation::admissible;
namespace tick = native_object_tick_detail;
namespace sse = native_aim_clusters::sse;
namespace fp = physics_step_detail;
namespace x87 = physics_contact_runtime_detail;
using sse::bits;
using sse::scalar;

inline constexpr Word players = native_player_action::globals::players;
inline constexpr Word objects = native_object_update::globals::object_headers;
inline constexpr Word game = native_object_update::globals::game_globals;
inline constexpr Word clock_data = 0x51df54, globals = 0x4ecc1c;

// The live phase and the command builder share the same player datum.
// The two byte countdowns are signed. The inactivity counter is unsigned.
struct Player {
    std::uint16_t identifier;
    std::uint8_t flags, options;
    std::byte unused04[0x24];
    std::int16_t local;
    std::uint16_t reserved;
    Word unit;
    std::byte unused30[0xe];
    std::uint8_t counter;
    std::int8_t timer_a, timer_b;
    std::byte unused41[0x12b];
    Word timeout;
    std::byte unused170[12];
    std::int16_t active_frames, inactive_frames, grace;
    std::uint16_t reserved182;
    Word target;
    std::int16_t target_index, reserved18a;
    Word target_age;
    std::byte unused190[0x8c];
};
static_assert(sizeof(Player) == native_player_action::player_size && offsetof(Player, local) == 0x28 &&
              offsetof(Player, unit) == offsetof(native_player_action::Player, unit) &&
              offsetof(Player, counter) == 0x3e && offsetof(Player, timeout) == 0x16c &&
              offsetof(Player, active_frames) == 0x17c && offsetof(Player, grace) == 0x180 &&
              offsetof(Player, target) == 0x184 && offsetof(Player, target_age) == 0x18c);

inline __m128 add_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::add(bits(a), bits(b))));
}
inline __m128 sub_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::subtract(bits(a), bits(b))));
}
inline __m128 mul_ss(__m128 a, __m128 b) {
    return _mm_move_ss(a, scalar(sse::multiply(bits(a), bits(b))));
}
inline bool reference() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_REFERENCE_FRAME_PLAYER_COMMANDS");
        return p && *p;
    }();
    return enabled;
}
inline bool verifying() {
    static const bool enabled = [] {
        const auto *p = std::getenv("HALO2_VERIFY_FRAME_PLAYER_COMMANDS");
        return p && *p;
    }();
    return enabled;
}

// Use the same child and observation contract as the live animation frame.
// A checked typed read copies one ordinary record, never holding the pointer
// over a callback, memory adapter or store. Replay logs every scalar instead.
template<class State, class Services, Word first, Word last>
struct Frame : native_frame_animation::Boundary<State, Services, first, last> {
    using Base = native_frame_animation::Boundary<State, Services, first, last>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::read;
    using Base::write;
    using Base::pop;
    using Base::slot;

    static constexpr Word begin_pc = first, end_pc = last;
    void word(unsigned reg, Word value) { s.set(reg, value, 2, 0); }
    bool equal(Word left, Word right, unsigned width = 4) {
        flags.minus(left, right, width);
        return flags.zf;
    }
    bool greater() const { return !flags.zf && flags.sf == flags.of; }
    bool positive(Word value, unsigned width = 4) {
        flags.logic(value, width);
        return greater();
    }
    template<class T> std::optional<T> ordinary(Word address) const {
        static_assert(std::is_trivially_copyable_v<T>);
        if constexpr (std::endian::native != std::endian::little) return {};
        if (this->trace || std::uint64_t(address) + sizeof(T) > (std::uint64_t{1} << 32)) return {};
        T value;
        if (const auto *page = s.memory.direct_page(address, sizeof(T))) {
            std::memcpy(&value, page->bytes + (address & 4095), sizeof(T));
        } else {
            const auto bytes = s.memory.try_read_view(address, sizeof(T));
            if (!bytes || bytes->size() != sizeof(T)) return {};
            std::memcpy(&value, bytes->data(), sizeof(T));
        }
        return value;
    }
    void return_to(Word pc, Word locals, Word args) {
        if (locals) gp[esp] = flags.plus(gp[esp], locals, 4);
        pop(pc);
        gp[esp] += args;
    }
    void integer(Word pc, Word offset) {
        if (this->cursor) *this->cursor = pc;
        write(pc, slot(offset), x87::integer_spill(s.fp.st(0), s.fp.status));
        s.fp.pop();
    }
};

struct Summary : tick::Tally {
    std::atomic<std::uint64_t> hits{}, calls{}, resumed{};
    ~Summary() {
        std::fprintf(stderr, "TU1.5 player commands verified %llu calls, %llu accesses, %llu stores, "
            "%llu children, %llu retained continuations\n", (unsigned long long)calls.load(),
            (unsigned long long)accesses.load(), (unsigned long long)stores.load(),
            (unsigned long long)children.load(), (unsigned long long)resumed.load());
    }
};
inline Summary &summary() { static Summary value; return value; }

template<class Owner, class State, class Replay, class... Args>
Word run(State &s, Replay replay, Args... args) {
    Word *cursor;
    if (reference() || !admissible(s, cursor, Owner::begin_pc, Owner::end_pc)) return none;
    try {
        if (!verifying()) Owner{s, cursor, nullptr, args...}.run();
        else {
            auto &stats = summary();
            tick::execute(s, cursor, true, stats.hits, stats.calls, stats, replay,
                [&](State &v, Word *pc, tick::Trace<State> *trace) {
                    return Owner{v, pc, trace, args...};
                });
        }
        return 0;
    } catch (Resume resume) {
        if (verifying()) ++summary().resumed;
        return resume.pc;
    }
}
} // namespace halo2::native_frame_player
