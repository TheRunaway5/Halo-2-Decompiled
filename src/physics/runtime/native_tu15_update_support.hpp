#pragma once

// The damage runtime can report either set of source PCs. Vehicle math
// retains canonical store sites, but the Phantom composition remaps its
// instruction cursor to TU1.5 addresses.
#include "physics/runtime/native_tu15_move_queries.hpp"
#include "physics/runtime/physics_instruction_remap_tu15.hpp"
#include "gameplay/players/native_tu15_player_factor.hpp"

namespace halo2::native_update_support {
using Word = std::uint32_t;
using enum native_object_tick_detail::boundary::Register;
using native_move_queries::Fields;
namespace tick = native_object_tick_detail;
namespace fp = physics_step_detail;
constexpr Word none = 0xffffffff;

struct CursorSite {
    Word delta{};
    Word operator()(Word pc) const { return pc + delta; }
};

// Match every canonical instruction, including arithmetic and branches
// skipped by the native path. The surviving memory events alone cannot
// authenticate the source mapping for an entire invocation.
inline constexpr Word query_sites[]{
    0x183c50, 0x183c54, 0x183c5a, 0x183c5d, 0x183c62, 0x183c65, 0x183c68, 0x183c6c,
    0x183c6e, 0x183c71, 0x183c72, 0x183c76, 0x183c79, 0x183c7b, 0x183c7e, 0x183c7f,
    0x183c81, 0x183c87, 0x183c89, 0x183c8b, 0x183c8d, 0x183c95, 0x183c97, 0x183c9b,
    0x183c9e, 0x183ca0, 0x183ca1, 0x183ca4, 0x183ca9, 0x183caf, 0x183cb6, 0x183cbd,
    0x183cc1, 0x183cc4, 0x183cc7, 0x183cc8, 0x183cca, 0x183ccb, 0x183ccd, 0x183cd3,
    0x183cd7, 0x183cdb, 0x183ce1, 0x183ce7, 0x183cec, 0x183cf1, 0x183cf9, 0x183cfd,
    0x183d03, 0x183d07, 0x183d0b, 0x183d10, 0x183d12, 0x183d17, 0x183d1b, 0x183d21,
    0x183d24, 0x183d28, 0x183d2d, 0x183d31, 0x183d32, 0x183d34, 0x183d37, 0x183d3c,
    0x183d40, 0x183d43, 0x183d47, 0x183d4c, 0x183d51, 0x183d56, 0x183d5b, 0x183d60,
    0x183d63, 0x183d64, 0x183d65, 0x183d68
};
inline constexpr Word remainder_sites[]{0x32e3f8, 0x32e3fa, 0x32e3fc, 0x32e3fe};

template<std::size_t N>
bool mapped(const PhysicsInstructionRemapTu15 &remap, const Word (&sites)[N], Word delta) {
    const auto *first = remap.find(sites[0]);
    return first && remap.bindings.size() - std::size_t(first - remap.bindings.data()) >= N &&
        std::equal(std::begin(sites), std::end(sites), first,
            [delta](Word pc, const auto &row) { return row.key == pc && row.value == pc + delta; });
}

template<Word Entry, class State>
bool admitted(const State &s, Word *&cursor, CursorSite &map) {
    static_assert(Entry == 0xda150 || Entry == 0x159ef0 || Entry == 0x183c50 || Entry == 0x32e3f8);
    Word start = Entry, last = Entry == 0xda150 ? 0xda29e : Entry == 0x183c50 ? 0x183d68 : 0x32e3fe;
    if constexpr (Entry == 0xda150) {
        if (s.selected_observation_pcs) { start = 0xdb0a0; last = 0xdb1ee; }
    } else if constexpr (Entry == 0x159ef0) {
        last = 0x159fb8;
        if (s.selected_observation_pcs) { start = 0x15b2d0; last = 0x15b398; }
    }
    cursor = nullptr;
    map.delta = 0;
    if (s.active_mmx || s.image != SourcePhysicsContactImage::TitleUpdate15 ||
        std::endian::native != std::endian::little) return false;
    if (!s.services.instruction) return !s.observe;
    if constexpr (Entry == 0x183c50 || Entry == 0x32e3f8) {
        if (const auto *remap = s.services.instruction.template target<PhysicsInstructionRemapTu15>()) {
            // The display executor can bind the vehicle table over an
            // empty service. The remapper then makes no observations.
            // The zero case touches no memory until the final return read,
            // so a provider cannot install a callback between its x87 steps.
            if constexpr (Entry == 0x32e3f8) {
                if (remap->source && !remap->source->instruction && !s.observe)
                    return mapped(*remap, remainder_sites, 0x3b70);
            }
            const auto *live = remap->live_cursor();
            if (!live || (live->first_trace && *live->first_trace) || (live->second_trace && *live->second_trace) ||
                (s.observe && !live->observation_only_stores)) return false;
            constexpr Word offset = Entry == 0x183c50 ? 0x1420 : 0x3b70;
            if constexpr (Entry == 0x183c50) {
                if (!mapped(*remap, query_sites, offset)) return false;
            } else if (!mapped(*remap, remainder_sites, offset)) return false;
            cursor = live->position;
            map.delta = offset;
            return true;
        }
    }
    if (!s.instruction_cursor) return native_census_detail::uncursored(s, start, last);
    const auto *policy = s.live_instruction_cursor();
    return policy && State::has_literal_service_sites(*policy) && tick::admitted(s, start, last, cursor, false);
}

struct Decay {
    Word first_delay, first_duration, second_delay, second_duration;
};
struct Contact {
    std::uint8_t active;
    std::byte reserved[3];
    Word fraction;
    std::uint16_t material;
    std::byte shape[26];
    Word first, second;
    std::uint8_t valid;
    std::byte tail[15];
};
static_assert(sizeof(Decay) == 16 && sizeof(Contact) == 60 &&
              offsetof(Contact, first) == 0x24 && offsetof(Contact, valid) == 0x2c);
enum Outcome : unsigned {
    inactive, overridden, first_wait, first_step, first_reset, second_wait, second_step,
    second_reset, force, complete, fill, no_provider, provider, zero
};

template<class State>
struct Frame : native_move_queries::Frame<State, CursorSite> {
    using Base = native_move_queries::Frame<State, CursorSite>;
    using Base::Base;
    using Base::s;
    using Base::gp;
    using Base::flags;
    using Base::cursor;
    using Base::read;
    using Base::field;
    using Base::store;
    using Base::push;
    using Base::pop;
    using Base::scalar;
    using Base::write_scalar;
    using Base::reached;
    Word take(Word pc) {
        const auto result = read(pc, gp[esp]);
        gp[esp] += 4;
        return result;
    }
    void leave(Word pc, Word args) {
        take(pc);
        gp[esp] += args;
    }
    Word site(Word pc) const { return s.selected_observation_pcs ? pc : pc - 0xf50; }
    static Word signed_byte(Word n) { return Word(std::bit_cast<std::int8_t>(std::uint8_t(n))); }
    Word tick_rate(Word pc) { return native_object_update::widen16(read(site(pc), gp[eax] + 2, 2)); }
    bool positive(__m128 value, __m128 threshold) {
        flags.scalar_compare(value, threshold, false);
        return !flags.cf && !flags.zf;
    }

    // 159EF0 shares the player-factor rules with LiveSupport 15B2D0.
    // Damage has its own observation map, live fault ABI and class-table
    // branch resolver. Resolve through that unit even on a bad jump target.
    template<class Branch> struct Factor {
        Frame &frame;
        Branch branch;
        using Access = native_player_factor_detail::Access;
        Word site(Word pc) const { return frame.s.selected_observation_pcs ? pc : pc - 0x13e0; }
        Word argument() const { return frame.gp[esp] + 8; }
        Word instruction(Access access, Word) {
            if (access == Access::mask_address)
                frame.gp[esi] = frame.flags.shift(1, frame.gp[ecx] & 0xff, 4);
            return site(native_player_factor_detail::sites[unsigned(access)]);
        }
        Word read(Word pc, Word address, Word width) { return frame.read(pc, address, width); }
        void loaded(Access access, Word, Word value) {
            using enum Access;
            auto &g = frame.gp;
            auto &fl = frame.flags;
            auto &s = frame.s;
            switch (access) {
            case players: case game: g[edx] = value; break;
            case one:
                s.xmm[0] = native_player_factor_detail::lane0_only(value);
                g[ecx] = fl.logic(g[ecx] & 0xffff, 4);
                g[eax] = fl.product(g[ecx], native_player_factor::player_size);
                frame.push(site(0x15b2ec), g[esi]);
                break;
            case player_data: g[esi] = value; break;
            case kind:
                g[eax] = fl.plus(g[eax], g[esi], 4);
                g[edx] = fl.minus(value, native_player_factor::applying_kind, 4);
                break;
            case mode: fl.minus(value, native_player_factor::masked_mode, 4); break;
            case mask_address: g[ecx] = value; break;
            case mask: g[ecx] = value; fl.logic(value & g[esi], 4); break;
            case game_flags: fl.logic(value & native_player_factor::special_flag, 1); break;
            case special: case special_masked: s.xmm[0] = native_player_factor_detail::lane0_only(value); break;
            case setting: case masked_setting:
                g[ecx] = fl.minus(value, 0, 4);
                if (!fl.zf) g[ecx] = fl.increment(g[ecx], 4, true);
                if (!fl.zf) g[ecx] = fl.increment(g[ecx], 4, true);
                break;
            case player_class: g[eax] = signed_byte(value); fl.minus(g[eax], native_player_factor::classes, 4); break;
            case class_case: (void)branch(value, s.image); break;
            default: break;
            }
        }
        void zeroed() { frame.s.xmm[0] = _mm_setzero_ps(); }
        void scaled(Word value) { frame.s.xmm[0] = native_player_factor_detail::lane0_only(value); }
        [[noreturn]] void unknown_case() {
            throw std::runtime_error("Required original solver dispatch target unavailable");
        }
        void run() {
            using Outcome = native_player_factor::player_factor::Outcome;
            tick::boundary::Memory<Factor> memory{*this};
            const auto result = native_player_factor::player_factor::of(memory, *this, frame.gp[ecx]);
            frame.reached(unsigned(result.outcome));
            const auto end = site(result.outcome == Outcome::first ? 0x15b37f :
                                  result.outcome == Outcome::second ? 0x15b38b : 0x15b397);
            const Fields saved(frame.s.memory, frame.gp[esp], 8);
            frame.gp[esi] = frame.pop(end, saved);
            frame.pop(end + 1, saved);
            frame.gp[esp] += 4;
        }
    };
    template<class Branch> void factor(Branch branch) { Factor<Branch>{*this, branch}.run(); }

    // DB0A0. The timer saturates at 127 and uses a signed byte. Two
    // independent delayed decays share the timer. Both writes of a
    // clamped result are observable, even if they store the same bits.
    void parameters() {
        auto &x = s.xmm;
        flags.logic(gp[edx], 4);
        x[0] = scalar(site(0xdb0b2), 0x46a11c);
        x[3] = x[1] = _mm_setzero_ps();
        x[4] = x[5] = x[0];
        if (!flags.zf) {
            reached(overridden);
            const Fields row(s.memory, gp[edx] + 0x30, sizeof(Decay));
            const auto value = [&](Word pc, Word offset) { return _mm_set_ss(fp::f(field(site(pc), row, offset))); };
            x[3] = value(0xdb0c8, offsetof(Decay, first_delay));
            x[0] = value(0xdb0cd, offsetof(Decay, first_duration));
            x[5] = value(0xdb0d2, offsetof(Decay, second_delay));
            x[4] = value(0xdb0d7, offsetof(Decay, second_duration));
        }
        gp[eax] = flags.increment(signed_byte(gp[ecx]), 4, false);
        flags.minus(gp[eax], 127, 4);
        if (!flags.zf && flags.sf == flags.of) gp[eax] = 127;
        x[6] = scalar(site(0xdb0ea), 0x46a0ec);
        store(site(0xdb0f2), gp[esi], gp[eax], 1);
        x[2] = scalar(site(0xdb0f4), gp[edi]);
        gp[eax] = read(site(0xdb0f8), 0x51df54);
        flags.scalar_compare(x[2], x[1], false);
        x[2] = scalar(site(0xdb100), 0x46a0d0);
    }
    template<bool First, class Mul> bool delay(Mul mul) {
        constexpr auto rate = First ? ecx : edx, elapsed = First ? edx : ecx;
        const Word scaled = gp[esp] + (First ? 0 : 4), ticks = gp[esp] + (First ? 4 : 0);
        auto &x = s.xmm;
        auto &value = x[First ? 7 : 0];
        gp[rate] = tick_rate(First ? 0xdb10a : 0xdb16a);
        value = _mm_cvtsi32_ss(value, fp::si(gp[rate]));
        value = mul(value, x[First ? 3 : 5]);
        write_scalar(site(First ? 0xdb116 : 0xdb176), scaled, value);
        s.require_x87();
        s.fp.push(fp::ext(fp::f(read(site(First ? 0xdb11b : 0xdb17c), scaled))));
        s.require_x87();
        // This owner uses the one-argument FISTP helper, retaining C1.
        store(site(First ? 0xdb11e : 0xdb180), ticks,
              physics_contact_runtime_detail::integer_spill(s.fp.st(0)));
        s.fp.pop();
        gp[elapsed] = signed_byte(read(site(First ? 0xdb122 : 0xdb183), gp[esi], 1));
        flags.minus(gp[elapsed], read(site(First ? 0xdb125 : 0xdb186), ticks), 4);
        return flags.sf != flags.of;
    }
    template<bool First, class Mul> void decay(Mul mul) {
        auto &x = s.xmm;
        const Word address = gp[First ? edi : ebx];
        if (delay<First>(mul)) { reached(First ? first_wait : second_wait); return; }
        if (!positive(x[First ? 0 : 4], x[6])) {
            reached(First ? first_reset : second_reset);
            write_scalar(site(First ? 0xdb15d : 0xdb1ba), address, x[1]);
            return;
        }
        reached(First ? first_step : second_step);
        constexpr auto rate = First ? ecx : edx;
        gp[rate] = tick_rate(First ? 0xdb130 : 0xdb190);
        auto &duration = x[First ? 3 : 0];
        duration = _mm_cvtsi32_ss(duration, fp::si(gp[rate]));
        duration = mul(duration, x[First ? 0 : 4]);
        if constexpr (First) {
            x[0] = scalar(site(0xdb13c), address);
            x[7] = _mm_div_ss(x[2], x[3]);
        } else {
            x[2] = _mm_div_ss(x[2], x[0]);
            x[0] = scalar(site(0xdb1a0), address);
        }
        x[0] = _mm_sub_ss(x[0], x[First ? 7 : 2]);
        const bool below = positive(x[1], x[0]);
        write_scalar(site(First ? 0xdb14e : 0xdb1ab), address, x[0]);
        if (below) x[0] = x[1];
        write_scalar(site(First ? 0xdb157 : 0xdb1b4), address, x[0]);
    }
    bool finished(Word pc, Word address) {
        s.xmm[0] = scalar(site(pc), address);
        flags.scalar_compare(s.xmm[0], s.xmm[1], true);
        s.set(eax, flags.bits() | 2u, 1, 8);
        flags.logic((gp[eax] >> 8) & 0x44, 1);
        return !flags.pf;
    }
    template<class Mul> void timer(Mul mul) {
        s.set(ecx, read(site(0xdb0a0), gp[esi], 1), 1);
        gp[esp] = flags.minus(gp[esp], 8, 4);
        s.set(eax, flags.logic(0, 1), 1);
        flags.minus(gp[ecx], 0xff, 1);
        if (flags.zf) reached(inactive);
        else {
            parameters();
            if (!flags.cf && !flags.zf) decay<true>(mul);
            s.xmm[0] = scalar(site(0xdb161), gp[ebx]);
            if (positive(s.xmm[0], s.xmm[1])) decay<false>(mul);
            s.set(eax, read(site(0xdb1be), gp[esp] + 12, 1), 1);
            this->test8(gp[eax]);
            bool first_zero = !flags.zf;
            if (first_zero) {
                reached(force);
                write_scalar(site(0xdb1c6), gp[edi], s.xmm[1]);
            } else first_zero = finished(0xdb1cc, gp[edi]);
            if (first_zero && finished(0xdb1d9, gp[ebx])) {
                reached(complete);
                store(site(0xdb1e6), gp[esi], 0xff, 1);
            }
            s.set(eax, 1, 1);
        }
        gp[esp] = flags.plus(gp[esp], 8, 4);
        leave(site(0xdb1ee), 4);
    }

    // 185070 (canonical 183C50). Material is a live halfword sampled
    // between stores on each iteration. Tail and shape bytes stay untouched.
    void initialize() {
        reached(fill);
        gp[eax] = read(0x183c97, gp[esp] + 0x2c);
        gp[eax] = flags.plus(gp[eax], offsetof(Contact, first), 4);
        gp[ecx] = gp[ebp];
        push(0x183ca0, gp[ebx]);
        do {
            const Word row = gp[eax] - Word(offsetof(Contact, first));
            store(0x183ca1, row + offsetof(Contact, active), gp[edx], 1);
            write_scalar(0x183ca4, row + offsetof(Contact, fraction), s.xmm[0]);
            store(0x183ca9, row + offsetof(Contact, first), none);
            store(0x183caf, row + offsetof(Contact, second), none);
            s.set(ebx, read(0x183cb6, 0x55d728, 2), 2);
            store(0x183cbd, row + offsetof(Contact, material), gp[ebx], 2);
            store(0x183cc1, row + offsetof(Contact, valid), gp[edx], 1);
            gp[eax] = flags.plus(gp[eax], sizeof(Contact), 4);
            gp[ecx] = flags.increment(gp[ecx], 4, true);
        } while (!flags.zf);
        gp[ebx] = take(0x183cca);
    }
    void contacts() {
        gp[eax] = read(0x183c50, gp[esp] + 4);
        gp[ecx] = read(0x183c54, 0x52be5c);
        gp[edx] = read(0x183c5a, gp[ecx] + 0x44);
        gp[eax] = flags.logic(gp[eax] & 0xffff, 4);
        gp[eax] = flags.shift(gp[eax] * 5, 5, 4);
        gp[ecx] = read(0x183c68, gp[eax] + gp[edx] + 4);
        gp[eax] = flags.plus(gp[eax], gp[edx], 4);
        gp[esp] = flags.minus(gp[esp], 24, 4);
        push(0x183c71, gp[ebp]);
        gp[ebp] = read(0x183c72, gp[esp] + 0x2c);
        gp[ecx] = flags.right(gp[ecx], 5, 4, false);
        gp[edx] = flags.logic(0, 4);
        flags.logic(gp[ecx] & 1, 1);
        push(0x183c7e, gp[esi]);
        gp[esi] = flags.zf ? flags.logic(0, 4) : read(0x183c81, gp[eax] + 0x98);
        flags.minus(gp[ebp], gp[edx], 4);
        s.xmm[0] = scalar(0x183c8d, 0x45695c);
        if (!flags.zf && flags.sf == flags.of) initialize();
        flags.minus(gp[esi], gp[edx], 4);
    }
    template<class Child>
    void callback(Word pc, Word next, Word target, Child child) {
        push(pc, next + 0x1420);
        this->enter(target, child);
        if (!admitted<0x183c50>(s, cursor, this->cursor_site)) throw native_move_queries::Resume{next};
    }
    void prepare_query() {
        {
            const Fields args(s.memory, gp[esp] + 0x24, 12);
            gp[edx] = field(0x183cd3, args, 8);
            gp[eax] = field(0x183cd7, args, 0);
        }
        write_scalar(0x183cdb, gp[esp] + 12, s.xmm[0]);
        s.xmm[0] = scalar(0x183ce1, gp[esp] + 40);
        push(0x183ce7, 0x8001f);
        push(0x183cec, 0x9001f);
        store(0x183cf1, gp[esp] + 16, 0x45f8c0);
        store(0x183cf9, gp[esp] + 24, gp[edx]);
        write_scalar(0x183cfd, gp[esp] + 28, s.xmm[0]);
        store(0x183d03, gp[esp] + 32, gp[ebp]);
        store(0x183d07, gp[esp] + 36, gp[eax]);
    }
    void begin_masked() {
        gp[edx] = read(0x183d10, gp[esi]);
        store(0x183d12, gp[esp] + 0x34, _mm_getcsr());
        gp[ecx] = read(0x183d17, gp[esp] + 0x34);
        gp[ecx] = flags.logic(gp[ecx] | 0x1f80, 4);
        gp[esp] = flags.plus(gp[esp], 8, 4);
        store(0x183d24, gp[esp] + 0x2c, gp[ecx]);
        _mm_setcsr(read(0x183d28, gp[esp] + 0x2c));
    }
    void clear_status() {
        store(0x183d37, gp[esp] + 0x2c, _mm_getcsr());
        gp[ecx] = read(0x183d3c, gp[esp] + 0x2c);
        gp[ecx] = flags.logic(gp[ecx] & 0xffffffc0, 4);
        store(0x183d43, gp[esp] + 0x2c, gp[ecx]);
        _mm_setcsr(read(0x183d47, gp[esp] + 0x2c));
    }
    template<class Control, class Clear, class Dispatch>
    void query(Control control, Clear clear, Dispatch dispatch) {
        contacts();
        if (!flags.zf) {
            reached(provider);
            prepare_query();
            callback(0x183d0b, 0x183d10, 0x32b3d6, control);
            begin_masked();
            gp[eax] = gp[esp] + 8;
            push(0x183d31, gp[eax]);
            gp[ecx] = gp[esi];
            const Word target = read(0x183d34, gp[edx] + 0x2c);
            callback(0x183d34, 0x183d37, target, [&](State &v) { dispatch(v, target, 0x183d34, false); });
            clear_status();
            callback(0x183d4c, 0x183d51, 0x32b3c5, clear);
            push(0x183d51, 0xfffff);
            push(0x183d56, 0x9001f);
            callback(0x183d5b, 0x183d60, 0x32b3d6, control);
            gp[esp] = flags.plus(gp[esp], 8, 4);
        } else reached(no_provider);
        {
            const Fields saved(s.memory, gp[esp], 8);
            gp[esi] = pop(0x183d63, saved);
            gp[ebp] = pop(0x183d64, saved);
        }
        gp[esp] = flags.plus(gp[esp], 24, 4);
        leave(0x183d68, 16);
    }
    void zero_remainder() {
        reached(zero);
        this->position(0x32e3f8);
        s.fp.pop();
        this->position(0x32e3fa);
        s.fp.pop();
        this->position(0x32e3fc);
        s.fp.push(0.L);
        leave(0x32e3fe, 0);
    }
};

template<class State, class Operation>
struct Recording : Frame<State> {
    Operation execute;
    void run() { execute(*this); }
};

template<Word Entry, class State, class Reference, class... Children>
Word bridge(State &s, Reference reference, Children... children) {
    static const bool disabled = native_small_queries_detail::flag("HALO2_REFERENCE_UPDATE_SUPPORT");
    static const bool verify = native_small_queries_detail::flag("HALO2_VERIFY_UPDATE_SUPPORT");
    Word *cursor;
    CursorSite map;
    if (disabled || !admitted<Entry>(s, cursor, map)) return none;
    const auto operation = [&](Frame<State> &frame) {
        frame.cursor_site = map;
        if constexpr (Entry == 0xda150) frame.timer(children...);
        if constexpr (Entry == 0x159ef0) frame.factor(children...);
        if constexpr (Entry == 0x183c50) frame.query(children...);
        if constexpr (Entry == 0x32e3f8) frame.zero_remainder();
    };
    try {
        if (!verify) {
            Frame<State> frame(s, cursor, nullptr);
            operation(frame);
            return 0;
        }
        static native_small_queries_detail::VerifySummary total(
            Entry == 0xda150 ? "Damage timer" : Entry == 0x159ef0 ? "Damage factor" :
            Entry == 0x183c50 ? "Vehicle contact query" : "Zero remainder");
        const auto replay = [&](State &state) {
            if constexpr (Entry == 0xda150 || Entry == 0x159ef0)
                state.selected_observation_pcs = s.selected_observation_pcs;
            reference(state);
        };
        tick::execute(s, cursor, true, total.hit, total.calls, total, replay,
            [&](State &state, Word *pc, tick::Trace<State> *record) {
                return Recording<State, decltype(operation)>{{state, pc, record}, operation};
            });
    } catch (native_move_queries::Resume continuation) {
        return continuation.pc;
    }
    return 0;
}
} // namespace halo2::native_update_support
