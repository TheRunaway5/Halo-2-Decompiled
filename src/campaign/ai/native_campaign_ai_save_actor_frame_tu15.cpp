#include "halo2/native_campaign_ai_save_actor_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_raw_x87_scope.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
namespace x87 = native_raw_x87_detail;

enum Register : unsigned { eax, ecx, edx, ebx, esp, ebp, esi, edi };
constexpr Word none = 0xffffffffu;
constexpr Word actor_pool = 0x5020c8u;
constexpr Word object_pool = 0x4ecbd0u;
constexpr Word tag_rows = 0x4f0414u;
constexpr Word queries = 0x50eeecu;
constexpr Word properties = 0x50eef0u;
constexpr Word groups = 0x50eef4u;
constexpr Word clock_binding = 0x51df54u;
constexpr Word near_radius = 0x46a120u;
constexpr Word actor_return = 0x22cbb1u;

std::int32_t signed_word(Word value) {
    return std::bit_cast<std::int32_t>(value);
}

Word signed_half(Word value) {
    return Word(std::bit_cast<std::int16_t>(std::uint16_t(value)));
}

Word signed_byte(Word value) {
    return Word(std::bit_cast<std::int8_t>(std::uint8_t(value)));
}

Word scalar_bits(__m128 value) {
    return Word(_mm_cvtsi128_si32(_mm_castps_si128(value)));
}

bool above(Frame &frame, __m128 first, __m128 second) {
    frame.flags.scalar_compare(first, second, false);
    return !frame.flags.cf && !frame.flags.zf;
}

bool next_property(Frame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.flags.increment(frame.read(0x1d25b3u, g[esp] + 0x44u), 4u, false);
    if (signed_word(g[eax]) < 0)
        return false;
    g[ecx] = frame.read(0x1d25bau, properties);
    g[esi] = frame.read(0x1d25c0u, g[ecx] + 0x38u);
    frame.flags.minus(g[eax], g[esi], 4u);
    if (signed_word(g[eax]) >= signed_word(g[esi]))
        return false;
    g[edx] = frame.read(0x1d25c7u, g[ecx] + 0x48u);
    do {
        g[ecx] = frame.flags.logic(g[eax] & 31u, 4u);
        g[edi] = frame.flags.shift(1u, g[ecx], 4u);
        g[ecx] = frame.flags.right(g[eax], 5u, 4u, true);
        if (frame.flags.logic(frame.read(0x1d25e1u, g[edx] + g[ecx] * 4u) & g[edi], 4u)) {
            frame.flags.minus(g[eax], none, 4u);
            return g[eax] != none;
        }
        g[eax] = frame.flags.increment(g[eax], 4u, false);
        frame.flags.minus(g[eax], g[esi], 4u);
    } while (signed_word(g[eax]) < signed_word(g[esi]));
    return false;
}

bool read_player_group(Frame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0x1d25fdu, properties);
    g[edi] = frame.read(0x1d2603u, g[ecx] + 0x24u);
    g[edx] = frame.read(0x1d2606u, g[ecx] + 0x44u);
    g[edi] = frame.flags.product(g[edi], g[eax]);
    g[ecx] = frame.read(0x1d260cu, groups);
    g[esi] = frame.read(0x1d2612u, g[ecx] + 0x44u);
    g[edi] = frame.flags.plus(g[edi], g[edx], 4u);
    g[edx] = signed_half(frame.read(0x1d2617u, g[edi], 2u));
    frame.store(0x1d261au, g[esp] + 0x44u, g[eax]);
    g[edx] = frame.flags.logic(frame.flags.shift(g[edx], 16u, 4u) | g[eax], 4u);
    g[eax] = frame.flags.logic(frame.read(0x1d2623u, g[edi] + 8u) & 0xffffu, 4u);
    g[eax] = frame.flags.product(g[eax], 0xc4u);
    frame.set(ecx, frame.read(0x1d2631u, g[eax] + g[esi] + 0x25u, 1u), 1u);
    g[eax] = frame.flags.plus(g[eax], g[esi], 4u);
    const auto enabled = frame.flags.logic(frame.reg(ecx, 1u), 1u);
    frame.store(0x1d2639u, g[esp] + 0x40u, g[edx]);
    if (!enabled)
        return false;
    frame.set(ecx, frame.read(0x1d2643u, g[eax] + 0x23u, 1u), 1u);
    if (!frame.flags.logic(frame.reg(ecx, 1u), 1u))
        return false;
    g[eax] = frame.read(0x1d264eu, g[eax] + 8u);
    g[ecx] = frame.read(0x1d2651u, object_pool);
    g[ecx] = frame.read(0x1d2657u, g[ecx] + 0x44u);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u) * 3u;
    g[eax] = frame.read(0x1d2662u, g[ecx] + g[eax] * 4u + 8u);
    return frame.flags.minus(frame.read(0x1d2666u, g[eax] + 0x13cu), none, 4u) != 0;
}

bool read_active_actor(Frame &frame) {
    auto &g = frame.gp;
    g[ebp] = frame.read(0x1d2673u, g[edi] + 4u);
    g[eax] = frame.read(0x1d2676u, actor_pool);
    g[esi] = frame.read(0x1d267bu, g[eax] + 0x44u);
    frame.store(0x1d267eu, g[esp] + 0x10u, g[ebp]);
    g[ebp] = frame.flags.product(frame.flags.logic(g[ebp] & 0xffffu, 4u), 0x888u);
    frame.set(eax, frame.read(0x1d268eu, g[ebp] + g[esi] + 9u, 1u), 1u);
    g[ebp] = frame.flags.plus(g[ebp], g[esi], 4u);
    frame.set(ebx, frame.flags.logic(0, 1u), 1u);
    if (!frame.flags.logic(frame.reg(eax, 1u), 1u))
        frame.set(ebx, 1, 1u);
    frame.set(eax, frame.read(0x1d269cu, g[ebp] + 7u, 1u), 1u);
    if (!frame.flags.logic(frame.reg(eax, 1u), 1u)) {
        g[eax] = frame.flags.logic(frame.read(0x1d26a3u, g[ebp] + 0x18u) & 0xffffu, 4u) * 3u;
        g[ecx] = frame.read(0x1d26aeu, g[ecx] + g[eax] * 4u + 8u);
        g[eax] = frame.read(0x1d26b2u, g[ecx]);
        g[ecx] = frame.read(0x1d26b4u, tag_rows);
        g[eax] = frame.flags.shift(frame.flags.logic(g[eax] & 0xffffu, 4u), 4u, 4u);
        g[eax] = frame.read(0x1d26c2u, g[eax] + g[ecx] + 8u);
        g[ecx] = frame.flags.right(frame.read(0x1d26c6u, g[eax] + 0xbcu), 19u, 4u, false);
        if (frame.flags.logic(frame.reg(ecx, 1u) & 1u, 1u)) {
            frame.xmm[0] = frame.scalar(0x1d26d4u, g[edi] + 0x28u);
            if (above(frame, frame.xmm[0], frame.scalar(0x1d26d9u, near_radius)))
                frame.set(ebx, 1, 1u);
        }
    }
    frame.set(eax, frame.read(0x1d26e4u, g[esp] + 0x4cu, 1u), 1u);
    if (frame.flags.logic(frame.reg(eax, 1u), 1u))
        throw std::runtime_error("Native save actor requires the argument-zero selector");
    return frame.flags.logic(frame.reg(ebx, 1u), 1u) == 0;
}

void select_tracking(Frame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(0x1d2718u, g[edi] + 0x14u);
    g[ebx] = frame.flags.logic(0, 4u);
    if (frame.flags.minus(g[eax], none, 4u) != 0) {
        g[edx] = frame.read(0x1d2722u, queries);
        g[ecx] = frame.read(0x1d2728u, g[edx] + 0x44u);
        g[eax] = frame.flags.product(frame.flags.logic(g[eax] & 0xffffu, 4u), 0x124u);
        g[eax] = frame.flags.plus(g[eax], g[ecx], 4u);
        if (g[eax])
            g[ebx] = g[eax] + 0x70u;
    }
}

void spill_actor_distance(Frame &frame) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    auto &g = frame.gp;
    x87::Scope scope(frame);
    scope.require_capacity(5);
    const auto read = [&](Word site, Word address) {
        Word result{};
        scope.io([&] { result = frame.read(site, address); });
        return result;
    };
    const auto x = read(0x1d2749u, g[esp] + 0x2cu);
    asm volatile("flds %0" :: "m"(x) : "memory", "st");
    frame.flags.logic(g[ebx], 4u);
    const auto actor_x = read(0x1d274fu, g[ebp] + 0x238u);
    asm volatile("fsubs %0" :: "m"(actor_x) : "memory", "st");
    const auto y = read(0x1d2755u, g[esp] + 0x30u);
    asm volatile("flds %0" :: "m"(y) : "memory", "st");
    const auto actor_y = read(0x1d2759u, g[ebp] + 0x23cu);
    asm volatile("fsubs %0" :: "m"(actor_y) : "memory", "st");
    const auto z = read(0x1d275fu, g[esp] + 0x34u);
    asm volatile("flds %0" :: "m"(z) : "memory", "st");
    const auto actor_z = read(0x1d2763u, g[ebp] + 0x240u);
    asm volatile("fsubs %0; fld %%st(0); fmul %%st(1),%%st; fld %%st(2); fmul %%st(3),%%st; faddp; "
        "fld %%st(3); fmul %%st(4),%%st; faddp; fsqrt; fstp %%st(3); fstp %%st(0); fstp %%st(0)"
        :: "m"(actor_z) : "memory", "st", "st(1)", "st(2)", "st(3)", "st(4)");

    constexpr Word site = 0x1d2781u;
    const auto address = g[esp] + 0x18u;
    scope.io([&] { frame.at(site); });
    const auto spill = scope.stage_single(true);
    SourcePhysicsContactRecordStore event{site, address, {}, std::vector<std::byte>(4)};
    for (unsigned n = 0; n < 4u; ++n)
        event.written[n] = std::byte(spill.bits >> (n * 8u));
    scope.io([&] {
        if (frame.observe) {
            event.before.resize(4);
            frame.memory.read(address, event.before);
        }
        frame.memory.write(address, event.written);
    });
    scope.commit(spill);
    if (frame.observe)
        scope.io([&] { frame.observe(event); });
#else
    throw std::runtime_error("Native save actor distance requires x87");
#endif
}

void spill_tick_window(Frame &frame, Word site, Word destination, Word single) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    x87::Scope scope(frame);
    scope.require_capacity(1);
    asm volatile("flds %0" :: "m"(single) : "memory", "st");
    scope.io([&] { frame.at(site); });
    const auto before = x87::capture();
    Word rounded{};
    asm volatile("fistpl %0" : "=m"(rounded) :: "memory", "st");
    const auto after = x87::capture();
    x87::restore(before);
    bool written = false;
    try {
        scope.io([&] {
            const SourcePhysicsContactRecordObserver committed = frame.observe
                ? SourcePhysicsContactRecordObserver([&](const auto &event) {
                      written = true;
                      frame.observe(event);
                  })
                : SourcePhysicsContactRecordObserver{};
            w(frame.memory, committed, site, destination, 4u, rounded);
        });
    } catch (...) {
        if (written)
            x87::restore(after);
        throw;
    }
    x87::restore(after);
#else
    throw std::runtime_error("Native save actor tick window requires x87");
#endif
}

bool recent_tracking(Frame &frame) {
    auto &g = frame.gp;
    if (!g[ebx])
        return false;
    frame.set(eax, frame.read(0x1d278du, g[edi] + 0x24u, 2u), 2u);
    const auto kind = signed_word(signed_half(g[eax]));
    frame.flags.minus(frame.reg(eax, 2u), 1u, 2u);
    if (kind >= 1) {
        frame.flags.minus(frame.reg(eax, 2u), 2u, 2u);
        if (kind == 1 || kind == 2)
            return false;
    }
    if (!frame.flags.minus(frame.read(0x1d279du, g[ebx] + 0x10u), none, 4u))
        return false;
    g[eax] = frame.read(0x1d27a3u, clock_binding);
    g[ecx] = signed_half(frame.read(0x1d27a8u, g[eax] + 2u, 2u));
    frame.xmm[0] = _mm_cvtsi32_ss(frame.xmm[0], signed_word(g[ecx]));
    frame.xmm[0] = _mm_mul_ss(frame.xmm[0], frame.scalar(0x1d27b0u, 0x46a0e4u));
    frame.store(0x1d27b8u, g[esp] + 0x1cu, scalar_bits(frame.xmm[0]));
    const auto single = frame.read(0x1d27beu, g[esp] + 0x1cu);
    spill_tick_window(frame, 0x1d27c2u, g[esp] + 0x20u, single);
    g[edx] = frame.read(0x1d27c6u, g[esp] + 0x14u);
    g[ecx] = frame.read(0x1d27cau, g[ebx] + 0x10u);
    g[eax] = frame.read(0x1d27cdu, g[esp] + 0x20u);
    g[edx] = frame.flags.minus(g[edx], g[ecx], 4u);
    frame.flags.minus(g[edx], g[eax], 4u);
    return signed_word(g[edx]) < signed_word(g[eax]) && above(frame, frame.xmm[6], frame.xmm[2]);
}

// 1EA1D0 searches the secondary unit before the actor's primary unit. Retain
// both sets of partial register updates and the secondary path's saved ESI.
void actor_weapon(Frame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0x1ea1d0u, actor_pool);
    g[edx] = frame.read(0x1ea1d6u, g[ecx] + 0x44u);
    g[eax] = frame.flags.product(frame.flags.logic(g[eax] & 0xffffu, 4u), 0x888u);
    g[eax] = frame.flags.plus(g[eax], g[edx], 4u);
    g[edx] = g[eax];
    frame.set(ecx, frame.read(0x1ea1e8u, g[edx] + 0x268u, 1u), 1u);
    g[eax] = frame.flags.logic(none, 4u);
    const auto secondary = frame.flags.logic(frame.reg(ecx, 1u), 1u);
    frame.push_word(0x1ea1f3u, g[edi]);
    g[edi] = frame.read(0x1ea1f4u, object_pool);
    if (secondary) {
        g[ecx] = frame.read(0x1ea1fcu, g[edx] + 0x274u);
        if (frame.flags.minus(g[ecx], none, 4u)) {
            g[ecx] = frame.flags.logic(g[ecx] & 0xffffu, 4u);
            g[eax] = g[ecx] * 3u;
            g[ecx] = frame.read(0x1ea210u, g[edi] + 0x44u);
            g[eax] = frame.read(0x1ea213u, g[ecx] + g[eax] * 4u + 8u);
            frame.set(ecx, signed_byte(frame.read(0x1ea217u, g[eax] + 0x212u, 1u)), 2u);
            frame.push_word(0x1ea21fu, g[esi]);
            g[esi] = frame.flags.logic(none, 4u);
            if (frame.flags.minus(frame.reg(ecx, 2u), 0xffffu, 2u)) {
                g[ecx] = signed_half(g[ecx]);
                g[esi] = frame.read(0x1ea22cu, g[eax] + g[ecx] * 4u + 0x218u);
            }
            g[eax] = g[esi];
            frame.flags.minus(g[esi], none, 4u);
            g[esi] = frame.pop_word(0x1ea238u);
        }
    }
    if (g[eax] == none) {
        g[ecx] = frame.read(0x1ea23bu, g[edx] + 0x18u);
        if (frame.flags.minus(g[ecx], none, 4u)) {
            g[eax] = frame.flags.logic(g[ecx] & 0xffffu, 4u);
            g[edx] = g[eax] * 3u;
            g[eax] = frame.read(0x1ea24du, g[edi] + 0x44u);
            g[ecx] = frame.read(0x1ea250u, g[eax] + g[edx] * 4u + 8u);
            frame.set(edx, signed_byte(frame.read(0x1ea254u, g[ecx] + 0x212u, 1u)), 2u);
            g[eax] = frame.flags.logic(none, 4u);
            if (frame.flags.minus(frame.reg(edx, 2u), 0xffffu, 2u)) {
                g[edx] = signed_half(g[edx]);
                g[eax] = frame.read(0x1ea268u, g[ecx] + g[edx] * 4u + 0x218u);
            }
        }
    }
    g[edi] = frame.pop_word(0x1ea26fu);
    frame.finish(0x1ea270u, 0x1d280fu);
}

void character_weapon_block(Frame &frame) {
    auto &g = frame.gp;
    g[edx] = frame.read(0x1ed530u, actor_pool);
    g[edx] = frame.read(0x1ed536u, g[edx] + 0x44u);
    g[ecx] = frame.flags.product(frame.flags.logic(g[ecx] & 0xffffu, 4u), 0x888u);
    g[ecx] = frame.read(0x1ed545u, g[ecx] + g[edx] + 0x54u);
    g[eax] = frame.flags.logic(0, 4u);
    const auto has_character = frame.flags.minus(g[ecx], none, 4u) != 0;
    frame.push_word(0x1ed54eu, g[ebp]);
    g[ebp] = frame.read(0x1ed54fu, g[esp] + 8u);
    bool matched{};
    if (has_character) {
        g[eax] = frame.read(0x1ed555u, tag_rows);
        frame.push_word(0x1ed55au, g[ebx]);
        frame.push_word(0x1ed55bu, g[esi]);
        frame.push_word(0x1ed55cu, g[edi]);
        do {
            g[ecx] = frame.flags.shift(frame.flags.logic(g[ecx] & 0xffffu, 4u), 4u, 4u);
            g[edx] = frame.read(0x1ed569u, g[ecx] + g[eax] + 8u);
            g[esi] = frame.read(0x1ed56du, g[edx] + 0xccu);
            g[edi] = frame.flags.logic(0, 4u);
            frame.flags.logic(g[esi], 4u);
            if (signed_word(g[esi]) > 0) {
                g[ebx] = frame.read(0x1ed579u, g[edx] + 0xd0u);
                g[ecx] = frame.flags.logic(0, 4u);
                do {
                    g[ecx] = frame.flags.plus(frame.flags.product(g[ecx], 0xccu), g[ebx], 4u);
                    matched = !frame.flags.minus(frame.read(0x1ed589u, g[ecx] + 8u), g[ebp], 4u);
                    if (matched)
                        break;
                    g[edi] = frame.flags.increment(g[edi], 4u, false);
                    g[ecx] = signed_half(g[edi]);
                    frame.flags.minus(g[ecx], g[esi], 4u);
                } while (signed_word(g[ecx]) < signed_word(g[esi]));
            }
            if (matched)
                break;
            g[ecx] = frame.read(0x1ed596u, g[edx] + 8u);
        } while (frame.flags.minus(g[ecx], none, 4u));
        g[edi] = frame.pop_word(matched ? 0x1ed5a7u : 0x1ed59eu);
        g[esi] = frame.pop_word(matched ? 0x1ed5a8u : 0x1ed59fu);
        if (matched)
            g[eax] = g[ecx];
        g[ebx] = frame.pop_word(matched ? 0x1ed5abu : 0x1ed5a0u);
        if (!matched)
            g[eax] = frame.flags.logic(0, 4u);
    }
    g[ebp] = frame.pop_word(has_character && !matched ? 0x1ed5a3u : 0x1ed5acu);
    frame.finish(has_character && !matched ? 0x1ed5a4u : 0x1ed5adu, 0x1d2833u, 4u);
}

void focused_weapon_range(Frame &frame) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    g[esi] = frame.read(0x1d2801u, g[esp] + 0x10u);
    g[eax] = g[esi];
    x[1] = x[5];
    frame.push_word(0x1d280au, 0x1d280fu);
    actor_weapon(frame);
    if (!frame.flags.minus(g[eax], none, 4u))
        return;
    g[edx] = frame.read(0x1d2814u, object_pool);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4u);
    g[ecx] = g[eax] * 3u;
    g[eax] = frame.read(0x1d2822u, g[edx] + 0x44u);
    g[ecx] = frame.read(0x1d2825u, g[eax] + g[ecx] * 4u + 8u);
    g[edx] = frame.read(0x1d2829u, g[ecx]);
    frame.push_word(0x1d282bu, g[edx]);
    g[ecx] = g[esi];
    frame.push_word(0x1d282eu, 0x1d2833u);
    character_weapon_block(frame);
    if (!frame.flags.logic(g[eax], 4u) ||
        !frame.flags.logic(frame.read(0x1d2837u, g[eax], 1u) & 4u, 1u))
        return;
    x[0] = frame.scalar(0x1d283cu, g[eax] + 0xcu);
    x[0] = _mm_add_ss(x[0], x[7]);
    if (!above(frame, x[5], x[0]))
        x[1] = x[0];
}

void tracked_extension(Frame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0x267450u, g[ecx] + 0x14u);
    g[eax] = frame.flags.logic(0, 4u);
    if (frame.flags.minus(g[ecx], none, 4u)) {
        g[edx] = frame.read(0x26745au, queries);
        g[ecx] = frame.flags.product(frame.flags.logic(g[ecx] & 0xffffu, 4u), 0x124u);
        const auto rows = frame.read(0x26746cu, g[edx] + 0x44u);
        g[ecx] = frame.flags.plus(g[ecx], rows, 4u);
        if (g[ecx])
            g[eax] = g[ecx] + 0x70u;
    }
    frame.finish(0x267474u, 0x1d2873u);
}

bool focused_threat(Frame &frame) {
    auto &g = frame.gp;
    auto &x = frame.xmm;
    g[eax] = frame.read(0x1d27f1u, g[esp] + 0x40u);
    if (frame.flags.minus(frame.read(0x1d27f5u, g[ebp] + 0x338u), g[eax], 4u))
        return false;
    focused_weapon_range(frame);
    frame.set(eax, frame.read(0x1d284du, g[edi] + 0x24u, 2u), 2u);
    const auto kind = signed_word(signed_half(g[eax]));
    frame.flags.minus(frame.reg(eax, 2u), 1u, 2u);
    if (kind >= 1) {
        frame.flags.minus(frame.reg(eax, 2u), 2u, 2u);
        if (kind <= 2 && above(frame, x[1], x[2]))
            return true;
    }
    frame.flags.minus(frame.reg(eax, 2u), 3u, 2u);
    if (kind < 3)
        return false;
    g[ecx] = g[edi];
    frame.push_word(0x1d286eu, 0x1d2873u);
    tracked_extension(frame);
    if (!frame.flags.logic(g[eax], 4u) || !above(frame, x[6], x[2]))
        return false;

    g[ecx] = frame.read(0x1d2884u, clock_binding);
    g[edx] = signed_half(frame.read(0x1d288au, g[ecx] + 2u, 2u));
    x[0] = _mm_mul_ss(_mm_cvtsi32_ss(x[0], signed_word(g[edx])), x[7]);
    frame.store(0x1d2896u, g[esp] + 0x24u, scalar_bits(x[0]));
    const auto single = frame.read(0x1d289cu, g[esp] + 0x24u);
    spill_tick_window(frame, 0x1d28a0u, g[esp] + 0x28u, single);
    g[edx] = frame.read(0x1d28a4u, g[eax] + 0x10u);
    g[ecx] = frame.read(0x1d28a7u, g[esp] + 0x14u);
    g[eax] = frame.read(0x1d28abu, g[esp] + 0x28u);
    g[ecx] = frame.flags.minus(g[ecx], g[edx], 4u);
    frame.flags.minus(g[ecx], g[eax], 4u);
    return signed_word(g[ecx]) < signed_word(g[eax]);
}

void restore_actor_frame(Frame &frame, Word first_pop, Word result) {
    auto &g = frame.gp;
    g[edi] = frame.pop_word(first_pop);
    g[eax] = result;
    const auto pop_esi = first_pop + (first_pop == 0x1d28b9u ? 3u : 1u);
    g[esi] = frame.pop_word(pop_esi);
    g[ebp] = frame.pop_word(pop_esi + 1u);
    g[ebx] = frame.pop_word(pop_esi + (first_pop == 0x1d25ebu ? 5u : 2u));
    const auto stack_add = pop_esi + (first_pop == 0x1d25ebu ? 6u : 3u);
    frame.at(stack_add);
    g[esp] = frame.flags.plus(g[esp], 0x38u, 4u);
    frame.finish(stack_add + 3u, actor_return, 4u);
}

void actor_selector(Frame &frame) {
    auto &g = frame.gp;
    frame.at(0x1d2580u);
    g[esp] = frame.flags.minus(g[esp], 0x38u, 4u);
    g[eax] = frame.read(0x1d2583u, clock_binding);
    g[ecx] = frame.read(0x1d2588u, g[eax] + 8u);
    frame.xmm[5] = frame.scalar(0x1d258bu, 0x46a108u);
    frame.xmm[6] = frame.scalar(0x1d2593u, 0x46a124u);
    frame.xmm[7] = frame.scalar(0x1d259bu, 0x46a100u);
    frame.push_word(0x1d25a3u, g[ebx]);
    frame.push_word(0x1d25a4u, g[ebp]);
    frame.push_word(0x1d25a5u, g[esi]);
    frame.store(0x1d25a6u, g[esp] + 0x10u, g[ecx]);
    frame.store(0x1d25aau, g[esp] + 0x40u, none);
    frame.push_word(0x1d25b2u, g[edi]);

    while (next_property(frame)) {
        if (!read_player_group(frame) || !read_active_actor(frame))
            continue;
        select_tracking(frame);
        g[eax] = frame.read(0x1d273du, g[edi] + 0x20u);
        g[esi] = g[esp] + 0x2cu;
        frame.call(0x1d2744u, 0xbbe00u, 0x1d2749u);
        spill_actor_distance(frame);
        frame.xmm[2] = frame.scalar(0x1d2785u, g[esp] + 0x18u);
        if (recent_tracking(frame) ||
            above(frame, frame.xmm[0] = frame.scalar(0x1d27e0u, near_radius), frame.xmm[2])) {
            const auto result = frame.read(0x1d28c5u, g[esp] + 0x10u);
            restore_actor_frame(frame, 0x1d28c9u, result);
            return;
        }
        if (focused_threat(frame)) {
            restore_actor_frame(frame, 0x1d28b9u, g[esi]);
            return;
        }
    }
    restore_actor_frame(frame, 0x1d25ebu, none);
}

void capture_actor(Frame &frame, SourcePhysicsWorldRuntimeAbi &abi, bool parent, bool &veto) {
    auto &g = frame.gp;
    frame.load(abi);
    try {
        if (parent) {
            frame.push_word(0x22cbaau, 0u);
            frame.push_word(0x22cbacu, actor_return);
        } else if (r(frame.memory, g[esp] + 4u, 1u)) {
            throw std::runtime_error("Native save actor requires the argument-zero selector");
        }
        actor_selector(frame);
        if (parent && frame.flags.minus(g[eax], none, 4u)) {
            veto = true;
            g[ecx] = frame.read(0x22cbb6u, actor_pool);
            g[edx] = frame.read(0x22cbbcu, g[ecx] + 0x44u);
            g[eax] = frame.flags.product(frame.flags.logic(g[eax] & 0xffffu, 4u), 0x888u);
            g[eax] = frame.read(0x22cbcau, g[eax] + g[edx] + 0x18u);
            frame.set(ebx, frame.flags.logic(0u, 1u), 1u);
            frame.store(0x22cbd0u, 0x47c914u, g[eax]);
            frame.set(eax, frame.reg(ebx, 1u), 1u);
            g[ebx] = frame.pop_word(0x22cbd7u);
            static_cast<void>(frame.pop_word(0x22cbd8u));
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}
} // namespace

void native_campaign_ai_save_actor_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    bool veto{};
    capture_actor(frame, abi, false, veto);
}

NativeCampaignAiSaveActorStageTu15 native_campaign_ai_save_safety_actor_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    bool veto{};
    capture_actor(frame, abi, true, veto);
    return veto ? NativeCampaignAiSaveActorStageTu15::actor_veto
                : NativeCampaignAiSaveActorStageTu15::next_safety_pending;
}
} // namespace halo2
