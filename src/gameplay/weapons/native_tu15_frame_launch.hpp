#pragma once
#include "gameplay/weapons/native_tu15_frame_aim.hpp"
#include "gameplay/weapons/native_tu15_instant_projectile_launch.hpp"
#include "gameplay/weapons/native_tu15_projectile_spread_angle.hpp"
#include <optional>

namespace halo2::native_frame_firing {
namespace motion = native_instant_projectile_launch_tu15;

// Publish a real argument pair only when the factory or activation child
// is selected. Its ordinary service ABI, return, and side effects stay
// with that owner. A refused publication re-enters before the byte read.
template<bool Factory, class Live, class Child>
std::optional<bool> requested(Live &s, Child &child) {
    constexpr Word first = Factory ? 0x10a2b0 : 0x10a379;
    constexpr Word call = Factory ? 0x10a2c4 : 0x10a382;
    constexpr Word offset = Factory ? 0x25 : 0x13;
    auto &g = s.gp;
    Word *cursor;
    if (allowed(s, first, call, cursor) && g[esp] <= 0xffffffffu - 0x104) {
        const auto request = [&]() -> std::optional<Word> {
            const auto bytes = s.memory.try_read_view(g[esp] + offset, 1);
            if (bytes && bytes->size() == 1) return std::to_integer<unsigned>(bytes->front());
            return {};
        }();
        if (request) {
            const Word enabled = *request;
            const Word argument = Factory ? g[esp] + 0x104 : g[edi];
            const std::array fields{Field{call - 1, 4, 4, argument}, Field{call, 0, 4, call + 5}};
            if (!enabled || Arguments(s, 8).publish(fields)) {
                s.set(eax, enabled, 1);
                s.flags.logic(enabled, 1);
                reached(cursor, enabled ? call : first + 6);
                if (enabled) {
                    if constexpr (Factory) g[ecx] = argument;
                    g[esp] -= 8;
                    child(s);
                }
                return enabled != 0;
            }
        }
    }
    return std::nullopt;
}

// 10A395 -> FF100. A non-instantaneous projectile has no immediate
// movement callback or launch velocity scratch. Preserve both residual
// writes and the final ADD ESP flags. FDEB0 always uses the full owner.
inline bool deferred_motion(State &s) {
    Word *cursor;
    if (!allowed(s, 0x10a395, 0x10a395, cursor) || !allowed(s, 0xff100, 0xff164, cursor)) return false;
    auto &g = s.gp;
    Arguments args(s, 20);
    Word objects, rows, body, tag, tags, data, flags;
    if (!args.load(motion::object_pool_address, objects) || !args.load(objects + 0x44, rows) ||
        !args.load(rows + (g[ecx] & 0xffff) * 12 + 8, body) || !args.load(body, tag) ||
        !args.load(motion::tag_table_address, tags) || !args.load(tags + (tag & 0xffff) * 16 + 8, data) ||
        !args.load(data + motion::projectile_flags_offset, flags)) return false;
    const Word shifted = flags >> motion::instantaneous_motion_bit;
    if (shifted & 1) return false;
    const std::array fields{Field{0x10a395, 16, 4, 0x10a39a}, Field{0xff125, 0, 4, g[esi]}};
    if (!args.publish(fields)) return false;
    g[eax] = body;
    g[edx] = shifted;
    s.flags.plus(g[esp] - 16, 12, 4);
    reached(cursor, 0xff164);
    return true;
}

inline Word signed_short(Word value) {
    return Word(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
}

struct Rotation {
    // Direction, axis, sine and cosine. The shared arithmetic uses byte
    // offsets into these private words and the authenticated unit scalar.
    Word words[8], one;
    bool load(const Arguments &args, Word top) {
        if (!args.includes_stack(0x144) || !args.load(0x46a0d0, one)) return false;
        for (unsigned i = 0; i < 6; ++i)
            if (!args.load(top + 0x12c + 4 * i, words[i])) return false;
        return true;
    }
    Word slot(Word offset) const { return 16 + offset; }
    void at(Word) const {}
    __m128 read_lane(Word, Word offset) const {
        return _mm_set_ss(fp::f(offset == 0x46a0d0 ? one : words[offset / 4]));
    }
    void write_lane(Word, Word offset, __m128 value) {
        words[offset / 4] = fp::u(_mm_cvtss_f32(value));
    }
};

// 10A114 -> 10A680. Keep the authored mode, interval, count and shot
// index in native values throughout the angle calculation. The direct
// rotation requires ordinary contiguous storage for both vectors.
inline bool spread(State &s) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    namespace raw = native_raw_x87_detail;
    Word *cursor;
    if (!allowed(s, 0x10a114, 0x10a136, cursor) || !allowed(s, 0x10a680, 0x10a80c, cursor) ||
        s.fp.count || s.fp.top || !raw::supported(s)) return false;
    Arguments args(s, 20);
    auto &g = s.gp;
    const Word top = g[esp];
    Word mode, interval, count, index, half;
    if (top > 0xffffffffu - 0x143 || !args.load(top + 0x20, mode) ||
        !args.load(g[ebp] + 0x6c, interval) || !args.load(g[ebp] + 0x68, count, 2) ||
        !args.load(top + 0x14, index) || (!(mode & 1) && !args.load(0x46a0cc, half))) return false;
    Rotation rotation{};
    if (count == 1 && !rotation.load(args, top)) return false;
    std::array<Field, 12> writes{};
    unsigned used = 0;
    auto write = [&](Word pc, std::uint16_t offset, Word value, std::uint16_t width = 4) {
        writes[used++] = Field{pc, offset, width, value};
    };
    write(0x10a121, 16, mode);
    write(0x10a126, 12, interval);
    write(0x10a12e, 8, count);
    write(0x10a136, 4, 0x10a13b);
    const auto previous = raw::capture();
    const auto status = s.fp.status;
    auto flags = s.flags;
    __m128 lanes[8];
    std::memcpy(lanes, s.xmm, sizeof lanes);
    auto &x0 = lanes[0], &x1 = lanes[1];
    auto bits = [](__m128 v) { return fp::u(_mm_cvtss_f32(v)); };
    Word angle;
    if (mode & 1) {
        flags.logic(index, 2);
        if (flags.zf) {
            x0 = _mm_setzero_ps();
            write(0x10a68f, 16, 0);
        } else {
            const Word ordinal = index - 1;
            write(0x10a69b, 16, ordinal);
            if (ordinal & 1) {
                const Word magnitude = flags.right(ordinal & 0xffff, 1, 2, true);
                write(0x10a6a1, 16, magnitude, 2);
                x0 = _mm_cvtsi32_ss(x0, fp::si(signed_short(magnitude)));
                write(0x10a6af, 16, bits(x0));
            } else {
                const Word opposite = flags.minus(0, flags.right(ordinal & 0xffff, 1, 2, true), 4);
                write(0x10a6c3, 16, opposite);
                x0 = _mm_cvtsi32_ss(x0, fp::si(signed_short(opposite)));
                write(0x10a6ce, 16, bits(x0));
            }
        }
        angle = bits(x0);
    } else {
        write(0x10a6d6, 0, g[esi]);
        const Word ordinal = flags.right(index & 0xffff, 1, 2, true);
        flags.logic(index & 1, 1);
        x0 = _mm_cvtsi32_ss(x0, fp::si(signed_short(ordinal)));
        x0 = native_tu15_leaves::ordered_difference_ss(x0, _mm_set_ss(fp::f(half)));
        angle = bits(x0);
        write(0x10a6ef, 16, angle);
        if (!flags.zf) {
            x1 = native_tu15_leaves::ordered_difference_ss(_mm_setzero_ps(), x0);
            angle = bits(x1);
            write(0x10a6ff, 16, angle);
        }
    }
    const Word last = flags.increment(signed_short(count), 4, true);
    Word cosine, sine;
    {
        raw::Scope<State> scope(s);
        asm volatile("flds %2\n\tfmuls %3\n\tfld %%st(0)\n\tfcos\n\tfstps %0\n\tfsin\n\tfstps %1"
            : "=m"(cosine), "=m"(sine) : "m"(angle), "m"(interval) : "memory", "st", "st(1)");
    }
    write(0x10a717, 16, cosine);
    write(0x10a71d, 12, sine);
    if (flags.zf) {
        rotation.words[6] = sine;
        rotation.words[7] = cosine;
        native_projectile_spread_angle::detail::Frame::rotate(rotation, lanes, 0, 12);
        write(0x10a7c7, 0x140, rotation.words[0]);
        write(0x10a7ed, 0x144, rotation.words[1]);
        write(0x10a807, 0x148, rotation.words[2]);
    }
    if (!args.publish(std::span(writes).first(used))) {
        // The provider declined before any write. Roll back speculative
        // x87/SSE status before entering the observed or faulting owner.
        s.fp.status = status;
        raw::restore(previous);
        return false;
    }
    std::memcpy(s.xmm, lanes, sizeof lanes);
    s.flags = flags;
    g[eax] = top + 0x12c;
    g[ecx] = top + 0x138;
    g[edx] = last;
    reached(cursor, 0x10a80c);
    return true;
#else
    return false;
#endif
}
// The specializer opts in only the authenticated Sandbox LiveState and
// its exact prepared callers. Other users of the shared weapon helpers
// keep their own call and observation policies.
struct Launch {
    static constexpr auto no_candidate = native_frame_firing::no_candidate;
    static constexpr auto deferred_motion = native_frame_firing::deferred_motion;
    static constexpr auto spread = native_frame_firing::spread;
    template<bool Factory, class Live, class Child>
    static std::optional<bool> requested(Live &s, Child &child) {
        return native_frame_firing::requested<Factory>(s, child);
    }
};
} // namespace halo2::native_frame_firing
