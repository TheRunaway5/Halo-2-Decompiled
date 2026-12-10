#pragma once

#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"

namespace halo2::native_portal_selection_seed {

enum class Next { translated, walk_portals, prepare_output };
enum class WalkNext { translated, evaluate_link, prepare_output };

namespace layout {
inline constexpr std::uint32_t frame_bytes = 0x428;
inline constexpr std::uint32_t structure_portals = 0xa0;
inline constexpr std::uint32_t structure_partitions = 0x14c;
inline constexpr std::uint32_t structure_connections = 0x60;
inline constexpr std::uint32_t portal_bytes = 0xb0;
inline constexpr std::uint32_t portal_selection = 0x72;
inline constexpr std::uint32_t portal_partition = 0x78;
inline constexpr std::uint32_t partition_bytes = 0x14;
inline constexpr std::uint32_t partition_link_count = 4;
inline constexpr std::uint32_t partition_links = 8;
inline constexpr std::uint32_t connection_bytes = 36;
inline constexpr std::uint32_t connection_flags = 0x18;
inline constexpr std::uint32_t disabled_connection_flags = 0x28;
inline constexpr std::uint32_t peer_portal = 0x20;
inline constexpr std::uint32_t next_link = 0x14;
inline constexpr std::uint32_t partition = 0x18;
inline constexpr std::uint32_t initial_gain = 0x1c;
inline constexpr std::uint32_t output_count = 0x20;
inline constexpr std::uint32_t visited = 0x24;
inline constexpr std::uint32_t gain = 0x38;
inline constexpr std::uint32_t previous_portal = 0x138;
inline constexpr std::uint32_t source_portal = 0x338;
inline constexpr std::uint32_t structure_argument = 0x43c;
inline constexpr std::uint32_t fallback_link_gain = 0x448;
inline constexpr std::uint32_t structure_portal_parameters = 0xd8;
inline constexpr std::uint32_t parameter_bytes = 0x64;
inline constexpr std::uint32_t parameter_gain = 0x44;
inline constexpr std::uint32_t default_gain = 0x45695c;
}

namespace detail {
using namespace native_object_tick_detail::boundary;
using physics_step_detail::r;
using physics_step_detail::w;

inline std::uint32_t signed_index(std::uint32_t word) {
    return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(word))));
}

// Publish the original memory-access site before touching the bank. The caller
// still owns a translated continuation, so the adapter keeps the ABI at each
// observable access instead of committing the register packet after the phase.
template<class State> struct Frame {
    State &state;
    std::uint32_t *cursor;

    void position(std::uint32_t site) const {
        if (cursor) *cursor = site;
    }
    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned bytes = 4) const {
        position(site);
        return r(state.memory, address, bytes);
    }
    void write(std::uint32_t site, std::uint32_t address, std::uint32_t bits) const {
        position(site);
        w(state.memory, state.observe, site, address, 4, bits);
    }
    void push_saved(std::uint32_t site, unsigned reg) const {
        position(site);
        state.push(site, state.gp[reg]);
    }

    // An existing selection seeds the two portal-index tables and marks its
    // visited bit. The second portal-id load owns its own original alias point.
    void seed_active_portal() const {
        using namespace layout;
        auto &g = state.gp;
        auto &flags = state.flags;
        g[eax] = signed_index(read(0x190569, g[ebp] + portal_selection, 2));
        state.xmm[1] = _mm_setzero_ps();
        const auto slot_offset = flags.shift(g[eax], 2, 4);
        g[eax] = slot_offset;
        write(0x190573, g[esp] + source_portal + slot_offset, g[ecx]);
        write(0x19057a, g[esp] + gain + slot_offset, 0);
        const auto bit_index = signed_index(read(0x190580, g[ebp] + portal_selection, 2));
        g[ecx] = bit_index;
        write(0x190584, g[esp] + previous_portal + slot_offset, g[edx]);
        g[edx] = flags.right(bit_index, 5, 4, true);
        const auto bit_word = g[esp] + visited + 4 * g[edx];
        g[eax] = bit_word;
        g[ecx] = flags.logic(bit_index & 31u, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        const auto previous_bits = read(0x19059e, bit_word);
        write(0x19059e, bit_word, flags.logic(previous_bits | g[edx], 4));
    }

    Next initialize() const {
        using namespace layout;
        auto &g = state.gp;
        auto &flags = state.flags;
        g[esp] = flags.minus(g[esp], frame_bytes, 4);
        const auto portal_index = read(0x190526, g[esp] + frame_bytes + 8);
        g[ecx] = portal_index;
        const auto gain_bits = read(0x19052d, default_gain);
        state.xmm[0] = _mm_set_ss(std::bit_cast<float>(gain_bits));
        push_saved(0x190535, ebx);
        push_saved(0x190536, ebp);
        g[ebp] = flags.product(portal_index, portal_bytes);
        push_saved(0x19053f, esi);
        g[esi] = read(0x190540, g[esp] + frame_bytes + 16);
        const auto portal_list = read(0x190547, g[esi] + structure_portals);
        g[edx] = portal_list;
        g[eax] = flags.logic(0, 4);
        const auto portal_address = flags.plus(g[ebp], portal_list, 4);
        g[ebp] = portal_address;
        g[edx] = flags.logic(UINT32_MAX, 4);
        flags.minus(read(0x190554, portal_address + portal_selection, 2), 0xffffu, 2);
        write(0x190558, g[esp] + output_count, 0);
        push_saved(0x19055c, edi);
        write(0x19055d, g[esp] + visited + 4, 0);
        write(0x190561, g[esp] + initial_gain, gain_bits);
        if (!flags.zf) seed_active_portal();

        const auto partition_index = signed_index(read(0x1905a0, g[ebp] + portal_partition, 2));
        g[eax] = partition_index;
        const auto partition_list = read(0x1905a4, g[esi] + structure_partitions);
        g[ecx] = partition_list;
        g[eax] = 5 * partition_index;
        const auto partition_address = partition_list + partition_bytes * partition_index;
        g[edx] = partition_address;
        const auto links = read(0x1905b0, partition_address + partition_link_count);
        g[eax] = links;
        flags.logic(links, 4);
        write(0x1905b5, g[esp] + partition, partition_address);
        write(0x1905b9, g[esp] + next_link, 0);
        if (flags.zf || flags.sf != flags.of) {
            position(0x1905c1);
            return Next::prepare_output;
        }
        position(0x1905c7);
        return Next::walk_portals;
    }
};

// The two child calls stay in the Scene unit. The walk joins at their first
// argument load and resumes after both returns with the original scratch ABI.
template<class State> struct Walk : Frame<State> {
    using Frame<State>::state;
    using Frame<State>::position;
    using Frame<State>::read;
    using Frame<State>::write;

    __m128 scalar(std::uint32_t site, std::uint32_t address) const {
        return _mm_set_ss(std::bit_cast<float>(read(site, address)));
    }
    static std::uint32_t scalar_bits(__m128 value) {
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(value));
    }
    void load_selection_word(std::uint32_t site, unsigned portal_reg) const {
        auto &g = state.gp;
        const auto selection = read(site, g[portal_reg] + layout::portal_selection, 2);
        g[eax] = (g[eax] & 0xffff0000u) | selection;
    }

    bool select_link() const {
        using namespace layout;
        auto &g = state.gp;
        auto &flags = state.flags;
        g[ecx] = read(0x1905d0, g[esp] + next_link);
        g[eax] = read(0x1905d4, g[edx] + partition_links);
        const auto link = signed_index(read(0x1905d7, g[eax] + 2 * g[ecx], 2));
        g[eax] = link;
        g[esi] = read(0x1905db, g[esi] + structure_connections);
        g[ecx] = flags.logic(link & 0x7fffu, 4);
        g[ebx] = g[ecx];
        g[eax] = flags.right(link, 15, 4, false);
        g[ecx] = 9 * g[ebx];
        g[edi] = g[esi] + connection_bytes * g[ebx];
        g[eax] = flags.logic(g[eax] & 1u, 4);
        g[ecx] = signed_index(read(0x1905f5, g[edi] + 2 * g[eax], 2));
        g[eax] = read(0x1905f9, g[esp] + structure_argument);
        g[esi] = flags.product(g[ecx], portal_bytes);
        const auto portals = read(0x190608, g[eax] + structure_portals);
        g[esi] = flags.plus(g[esi], portals, 4);
        const auto control = read(0x19060e, g[edi] + connection_flags, 1);
        flags.logic(control & disabled_connection_flags, 1);
        write(0x190612, g[esp] + peer_portal, g[ecx]);
        if (!flags.zf) return false;
        load_selection_word(0x19061c, esi);
        const auto original = read(0x190620, g[ebp] + portal_selection, 2);
        flags.minus(g[eax] & 0xffffu, original, 2);
        return !flags.zf;
    }

    void update_initial_gain() const {
        using namespace layout;
        auto &g = state.gp;
        auto &flags = state.flags;
        auto &x = state.xmm;
        x[1] = scalar(0x190657, g[esp] + initial_gain);
        x[0] = native_world_leaves_detail::ordered_add_ss(x[0], x[7]);
        flags.scalar_compare(x[1], x[0], false);
        if (flags.cf) return;
        load_selection_word(0x190666, ebp);
        flags.minus(g[eax] & 0xffffu, 0xffffu, 2);
        if (flags.zf) return;
        g[ecx] = signed_index(g[eax]);
        write(0x190673, g[esp] + previous_portal + 4 * g[ecx], g[ebx]);
        write(0x19067a, g[esp] + initial_gain, scalar_bits(x[0]));
    }

    void publish_peer_gain() const {
        using namespace layout;
        auto &g = state.gp;
        auto &flags = state.flags;
        auto &x = state.xmm;
        load_selection_word(0x190680, esi);
        flags.minus(g[eax] & 0xffffu, 0xffffu, 2);
        if (flags.zf) return;

        g[ecx] = read(0x19068a, g[edi] + structure_portal_parameters);
        g[edx] = signed_index(g[eax]);
        g[eax] = flags.product(g[edx], parameter_bytes);
        g[eax] = flags.plus(g[eax], g[ecx], 4);
        // A null parameter row reads the explicit caller-supplied gain.
        x[1] = flags.zf ? scalar(0x1906a3, g[esp] + fallback_link_gain)
                        : scalar(0x19069c, g[eax] + parameter_gain);
        flags.scalar_compare(x[1], x[7], false);
        if (flags.cf) return;

        g[ecx] = flags.logic(g[edx] & 31u, 4);
        g[eax] = flags.shift(1, g[ecx], 4);
        g[ecx] = flags.right(g[edx], 5, 4, true);
        const auto seen = read(0x1906c2, g[esp] + visited + 4 * g[ecx]);
        flags.logic(seen & g[eax], 4);
        if (!flags.zf) x[1] = scalar(0x1906c8, g[esp] + gain + 4 * g[edx]);
        flags.scalar_compare(x[1], x[0], false);
        if (flags.cf) return;

        g[edx] = signed_index(read(0x1906d3, g[esi] + portal_selection, 2));
        g[eax] = read(0x1906d7, g[esp] + peer_portal);
        write(0x1906db, g[esp] + gain + 4 * g[edx], scalar_bits(x[0]));
        // This load can observe an alias of the just-published gain.
        g[ecx] = signed_index(read(0x1906e1, g[esi] + portal_selection, 2));
        g[edx] = flags.right(g[ecx], 5, 4, true);
        write(0x1906ea, g[esp] + source_portal + 4 * g[ecx], g[eax]);
        g[eax] = g[esp] + visited + 4 * g[edx];
        write(0x1906f5, g[esp] + previous_portal + 4 * g[ecx], g[ebx]);
        g[ecx] = flags.logic(g[ecx] & 31u, 4);
        g[edx] = flags.shift(1, g[ecx], 4);
        const auto previous_bits = read(0x190706, g[eax]);
        write(0x190706, g[eax], flags.logic(previous_bits | g[edx], 4));
    }

    bool advance_link() const {
        using namespace layout;
        auto &g = state.gp;
        auto &flags = state.flags;
        g[eax] = read(0x19070c, g[esp] + next_link);
        g[ecx] = read(0x190710, g[edx] + partition_link_count);
        g[esi] = read(0x190713, g[esp] + structure_argument);
        g[eax] = flags.increment(g[eax], 4, false);
        flags.minus(g[eax], g[ecx], 4);
        write(0x19071d, g[esp] + next_link, g[eax]);
        return flags.sf != flags.of;
    }

    WalkNext prepare_output() const {
        state.xmm[0] = scalar(0x190727, layout::default_gain);
        position(0x19072f);
        return WalkNext::prepare_output;
    }

    WalkNext before_children() const {
        do {
            if (select_link()) {
                position(0x19062a);
                return WalkNext::evaluate_link;
            }
        } while (advance_link());
        return prepare_output();
    }

    WalkNext after_children() const {
        update_initial_gain();
        publish_peer_gain();
        state.gp[edx] = read(0x190708, state.gp[esp] + layout::partition);
        return advance_link() ? before_children() : prepare_output();
    }
};

inline bool seed_reference_enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_AUDIO_PORTAL_SEED");
        return value && *value;
    }();
    return reference;
}

inline bool walk_reference_enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_AUDIO_PORTAL_WALK");
        return value && *value;
    }();
    return seed_reference_enabled() || reference;
}

template<class State> bool admitted(const State &state, std::uint32_t first, std::uint32_t last,
                                    std::uint32_t *&cursor, bool reference) {
    if (!native_object_tick_detail::admitted(state, first, last, cursor, reference))
        return false;
    // Mutable service providers retain the original per-instruction delivery.
    return !cursor || state.immutable_cursor.cursor;
}
} // namespace detail

template<class State> Next enter(State &state) {
    std::uint32_t *cursor;
    if (!detail::admitted(state, 0x190520, 0x1905c7, cursor, detail::seed_reference_enabled()))
        return Next::translated;
    return detail::Frame<State>{state, cursor}.initialize();
}

template<class State> WalkNext walk_before_children(State &state) {
    std::uint32_t *cursor;
    if (!detail::admitted(state, 0x1905d0, 0x190727, cursor, detail::walk_reference_enabled()))
        return WalkNext::translated;
    return detail::Walk<State>{{state, cursor}}.before_children();
}

template<class State> WalkNext walk_after_children(State &state) {
    std::uint32_t *cursor;
    if (!detail::admitted(state, 0x1905d0, 0x190727, cursor, detail::walk_reference_enabled()))
        return WalkNext::translated;
    return detail::Walk<State>{{state, cursor}}.after_children();
}
} // namespace halo2::native_portal_selection_seed
