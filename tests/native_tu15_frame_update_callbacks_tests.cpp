#include "native_tu15_movement_differential.hpp"
#include "gameplay/multiplayer/native_tu15_frame_update_spawn.hpp"
#include "gameplay/multiplayer/native_tu15_frame_update_offer.hpp"
#include "physics/runtime/native_tu15_frame_update_children.hpp"
#include "gameplay/objects/native_tu15_frame_sandbox_callbacks.hpp"
#include "physics/runtime/native_tu15_frame_update_components.hpp"
#include "physics/runtime/native_tu15_frame_update_contact.hpp"
#include "physics/runtime/native_tu15_frame_update_geometry.hpp"
#include "physics/runtime/native_tu15_frame_update_sphere.hpp"
#include "physics/runtime/native_tu15_frame_update_transform.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x20100c00, out = 0x10200030, source = out + 0x100, side = out + 0x240;
constexpr Word objects = 0x10000000, rows = objects + 0x300, body = objects + 0x500;
constexpr Word tags = 0x10001000, definition = tags + 0x100, model = tags + 0x300;
constexpr Word lists = tags + 0x500, choices = tags + 0x700;
constexpr Word scenario = 0x10002000, blocks = scenario + 0x300, slots = scenario + 0x700;
constexpr Word components = 0x10003000, component_rows = components + 0x400;
constexpr Word component = component_rows + 0xa0;
constexpr Word options = 0x10004000, random_word = options + 0x600;
constexpr Word cluster_rows = 0x10006000;
constexpr Word none = 0xffffffff, handle = 0xa0800001;
constexpr Word one = 0x3f800000, half = 0x3f000000;

// The probe's new stack, gathered plane records and clip results all
// reside in the original caller's frame. Vary the service return values
// independently of the initial radius and mutate the actual result slots.
constexpr Word probe_stack = stack - 0xb964;
constexpr Word sphere_frame = probe_stack - 16;
constexpr Word sphere_planes = sphere_frame + 0x4d88;
void sphere_case(Case& c, unsigned n) {
    auto& m = c.memory;
    const Word k = n % 24;
    std::mt19937_64 rng(n + 0x16d740);
    constexpr Word radii[]{0, 0xbf800000, 0x7f800001, 0x80000000, one, 0x7fc003a4};
    const Word radius = k < std::size(radii) ? radii[k] : k == 12 ? 1 : one;
    m.put(stack + 4, 0x589485);
    m.put(stack + 8, source);
    m.put(stack + 12, radius);
    m.put(stack + 16, 0x3285);
    m.put(stack + 20, 0x1234);
    m.put(stack + 24, k == 3 || k == 20 ? source + 4 : out);
    m.put(stack + 28, side);
    m.put(probe_stack - 60, 0);
    m.put(source, k == 15 ? 0x40000000 : k == 19 ? one : 0);
    m.put(source + 4, k == 18 ? 0xbf000000 : 0);
    m.put(source + 8, k == 7 || k == 9 || k == 16 ? 0 : k == 21 ? 0x39000000 : half);
    m.put(0x46a0e8, 0);
    m.put(0x46a0d0, one);
    m.put(0x46a0cc, half);
    m.put(0x46a0ec, 0x35800000);
    m.put(0x46a18c, 0x3a800000);
    m.put(0x45695c, 0x7f7fffff);
    m.put(0x474ce8, lists);
    for (Word i = 0; i < 3; ++i) m.put(lists + i * 4, 0);
    const Word count = k == 4 ? 0 : k == 22 ? 0xffff : k == 10 || k == 19 ? 2 : 1;
    m.put(sphere_frame + 0x170, count, 2);
    for (Word i = 0; i < 2; ++i) {
        const Word plane = sphere_planes + i * 0x6c;
        const Word axis = k == 17 ? 0 : k == 18 ? 1 : 2;
        const Word reverse = k == 15 ? 1 : 0;
        const Word lookup = 0x44ac8c + 6 * (axis * 2 + reverse);
        m.put(lookup, (axis + 1) % 3, 2);
        m.put(lookup + 2, (axis + 2) % 3, 2);
        for (Word j = 0; j < 3; ++j) {
            Word normal = axis == j ? one : 0;
            if (k == 16) normal = 0;
            if (n >= 24 && rng() % 7 == 0) normal = Word(rng() & 0x7f7fffffu);
            m.put(plane - 4 + j * 4, normal);
        }
        m.put(plane + 8, i == 1 ? 0x3e800000 : 0);
        m.put(plane + 16, axis, 2);
        m.put(plane + 18, reverse, 1);
        m.put(plane + 20, k == 6 || k == 7 ? 0 : k == 13 ? 9 : k == 23 ? 1 : 4);
        for (Word j = 0; j != 9; ++j) {
            const Word vertex = reverse ? (4 - j) % 4 : j % 4;
            const Word x = vertex == 0 || vertex == 3 ? 0xbf800000 : one;
            const Word y = vertex < 2 ? 0xbf800000 : one;
            m.put(plane + 24 + j * 8, x);
            m.put(plane + 28 + j * 8, y);
        }
    }
}

void child(WorldState& state, Word target, Word site = 0) {
    auto& g = state.gp;
    const auto address = r(state.memory, g[4], 4);
    const auto after = target == 0x243dc0 ? target : address;
    returns.insert(after);
    log_call(mix(mix(entry_hash(state, target), after), site));
    if (after == reject_child) {
        state.flags.minus(1, 2, 4);
        g[2] = 0x987654;
        throw std::runtime_error("Update callback interrupted");
    }
    const auto put = [&](Word ptr, Word value) { w(state.memory, state.observe, target, ptr, 4, value); };
    const auto load = [&](Word ptr) { return Word(r(state.memory, ptr, 4)); };
    const Word k = policy % 24;
    if (target == 0x243dc0) {
        if (address != 0xca18de00 || g[4] != stack) throw std::logic_error("Unexpected cluster tail");
        if (after == trace_after && activate_trace) activate_trace();
        state.instruction_literal(target);
        g[0] = load(g[4] + 4);
        g[4] += 16;
        return;
    }
    Word cleanup{}, value{}, amount{one};
    switch (after) {
    case 0xb8e8f:
        if (target != 0xb8d90 || load(g[4] + 4) != side)
            throw std::logic_error("Unexpected cluster membership service");
        cleanup = 4;
        value = 0x12345600 | (((g[0] & 0xffff) >= 5) != (k == 6));
        if (k == 8) put(objects + 0x38, 4);
        if (k == 9) put(source, 2);
        if (k == 10) put(rows + 12 + 8, cluster_rows + 3 * 0x100);
        break;
    case 0xb8ee0:
        if (target != 0xba570 || load(g[4] + 4) != g[7])
            throw std::logic_error("Unexpected cluster release");
        cleanup = 4;
        break;
    case 0xb8ef6: case 0xb8f29:
        put(g[6] + 0xb4, k + target);
        break;
    case 0xb8f01: case 0xb8f34:
        put(out, g[0]);
        break;
    case 0x180667:
        if (target != 0x140310 || g[7] != choices)
            throw std::logic_error("Unexpected placement deallocation");
        put(out, g[3]);
        if (k == 7) g[5] = none;
        if (k == 8) put(cluster_rows + 4 + 0x800 * 5, none);
        if (k == 9) put(g[4] + 20, 6);
        break;
    case 0x243e48:
        cleanup = 4;
        put(side + 32, load(g[4] + 4));
        if (k == 6) put(side, 0xb);
        break;
    case 0x243ef1:
        if (target != 0x181500 || load(g[4] + 8) != g[4] + 52)
            throw std::logic_error("Unexpected placement create service");
        cleanup = 24;
        for (Word i = 4; i <= cleanup; i += 4) log_call(load(g[4] + i));
        for (Word i = 0; i < 12; i += 4) put(side + 48 + i, load(g[4] + 52 + i));
        if (k == 7) put(g[7] + 0x7c, 1u << 16);
        if (k == 8) put(choices + 28, 0x807f0001);
        if (k == 9) put(stack + 12, 1);
        break;
    case 0x2f7a9d:
        if (site != 0x2f7a9a || target != load(load(g[1]) + 16))
            throw std::logic_error("Unexpected child agent method");
        for (Word i = 4; i <= 16; i += 4) log_call(load(g[4] + i));
        put(out + 8, load(load(g[4] + 4)));
        if (!g[6] && k == 3) put(source + 12, side);
        if (!g[6] && k == 7) put(slots + 4, model + 16);
        cleanup = 16;
        break;
    case 0x1f67b3:
        if (target != 0x1f5fe0 || site != 0x1f67ae || g[7])
            throw std::logic_error("Unexpected collision surface callback");
        cleanup = 20;
        for (Word i = 4; i <= cleanup; i += 4) log_call(load(g[4] + i));
        put(g[1], load(g[4] + 16));
        value = k % 5 ? g[1] : 0;
        break;
    case 0x230f06:
        if (target != 0xbbe00) throw std::logic_error("Unexpected contact position callback");
        for (Word i = 0; i < 12; i += 4) put(g[6] + i, g[0] + i);
        if (k == 11) g[3] = body + 4;
        if (k == 12) g[7] = out + 4;
        if (k == 13) put(body + 0x90, 0xa3541003);
        break;
    case 0x230f35: {
        if (target != 0x30bd0 || g[0] != g[6])
            throw std::logic_error("Unexpected contact normalization");
        constexpr Word sizes[]{0, 0x80000000, one, 0xbf800000, 0x7fc00104, 0x7f800032, 1, 0x7f800000};
        amount = sizes[k % std::size(sizes)];
        value = 0x11003ef4;
        put(g[0], 0x89123adc);
        if (k == 8) g[6] = out + 12;
        if (k == 9) g[3] = body + 8;
        if (k == 10) put(0x46a0e8, one);
        break;
    }
    case 0x16d74a:
        if (g[0] != 0xb964 || target != 0x32a660)
            throw std::runtime_error("Unexpected sphere stack service");
        cleanup = 0u - g[0];
        value = probe_stack;
        if (k == 23) put(stack + 12, half);
        break;
    case 0x16d7f4:
        if (load(g[4] + 32) != sphere_frame + 0x16c || target != 0x16d2a0)
            throw std::runtime_error("Unexpected sphere gather service");
        cleanup = 32;
        if (k == 8) put(sphere_planes + 8, one);
        break;
    case 0x16de17: case 0x16de98: case 0x16dfaf: {
        if (target != 0x24fcc0 || load(g[4] + 8) != source)
            throw std::runtime_error("Unexpected sphere clip service");
        cleanup = 16;
        const Word result = load(g[4] + 16);
        put(result + 20, one);
        put(result + 24, 0x3f200000);
        put(result + 28, half);
        value = after == 0x16dfaf ? (k >> 1) & 1 : k & 1;
        if (k == 11 && after == 0x16de17) put(sphere_frame + 0x18, 0x3f400000);
        break;
    }
    case 0x1cc35f: case 0x1cc382: put(out, g[1]); break;
    case 0x1cc365: cleanup = 4; put(body + 0xb4, 0x42320002); break;
    case 0x1cc377: put(out + 4, g[0]); break;
    case 0x1cc439: case 0x1cc4c8: cleanup = 8; put(component + 4, load(g[4] + 8)); break;
    case 0x1cc496: cleanup = 4; if (k == 5) put(body + 0xb4, none); break;
    case 0x282bce: case 0x282bef: value = k == 1 ? 5 : 42; put(out, load(0x56dfdc)); break;
    case 0x2e4486: cleanup = 4; put(g[1] + 4, load(g[7] + 16)); break;
    case 0x2e4a12: case 0x2e4a3b: case 0x2e4a48:
        cleanup = 8;
        put(g[1] + 4, load(load(g[4] + 8) + 16));
        break;
    case 0x1a8dd2:
        amount = k == 4 ? 0x7fc02305 : k == 5 ? 0x4effffff : 0x40a00000;
        if (k == 6) put(random_word, 0x51457043);
        break;
    case 0x15cf12: case 0x15cf2a: case 0x15cf42: case 0x15cf5a:
    case 0x15cf72: case 0x15cf8a: case 0x15cfa2:
        cleanup = 12; value = load(g[4] + 8); break;
    case 0x15d068: value = k == 23 ? none : (policy < 24 ? 7 : k); break;
    case 0x15d54e: case 0x15d559:
        put(g[3], 0xab65); value = k == 14 ? none : 4; break;
    case 0x15d57f: cleanup = 4; value = k == 2 ? none : 4; break;
    case 0x15d594: case 0x15d5a3: value = k == 8 ? 4 : 2; break;
    case 0x15d5c2: cleanup = 12; put(g[6], load(g[4] + 4)); break;
    case 0x15d5f1: put(g[1], load(g[0])); put(g[2], 0x554433); break;
    case 0x15d601: cleanup = 8; put(slots + 8, none); break;
    case 0x15d60b: cleanup = 4; value = k == 5 ? none : handle; break;
    case 0x15d656: cleanup = 4; put(slots + 8, 0x84620318); break;
    case 0x15d660: cleanup = 4; put(out, load(g[4] + 4)); break;
    default: throw std::runtime_error("Unexpected update callback");
    }
    g[4] += 4 + cleanup;
    g[0] = value;
    g[1] = 0x18004010 + k;
    g[2] = 0x24008018 + k;
    state.flags.minus(k, 5, 4);
    state.xmm[0] = _mm_castsi128_ps(_mm_set_epi32(0x7895, 0x1298, 0x4657, amount));
    if (after == trace_after && activate_trace) activate_trace();
}

void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail callback");
    child(s, target, site);
}

// GCC and Clang can commute packed intrinsics under strict FP flags.
// In case 26 the same row supplies both XMM2 and a sign-flipped lane
// of XMM1. TU1.5 MULPS at 2E44A3 preserves XMM2's NaN. Keep the real
// destination for dual-NaN stress, leaving cases 0..23 unmodified.
#if (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
inline __m128 reference_add(__m128 a, __m128 b) {
    if (policy < 24) return _mm_add_ps(a, b);
    asm volatile("addps %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
}
inline __m128 reference_multiply(__m128 a, __m128 b) {
    if (policy < 24) return _mm_mul_ps(a, b);
    asm volatile("mulps %1,%0" : "+x"(a) : "x"(b) : "memory");
    return a;
}
#define _mm_add_ps reference_add
#define _mm_mul_ps reference_multiply
#endif
#include "callbacks.inc"
#if (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
#undef _mm_add_ps
#undef _mm_mul_ps
#endif

void populate_tables(Memory& bank, unsigned n) {
    constexpr Word variants[]{0x15d0ba, 0x15d0c2, 0x15d0d5, 0x15d0e5, 0x15d0ef, 0x15d106,
                              0x15d11a, 0x15d137, 0x15d147, 0x15d168, 0x15d189, 0x15d1a1,
                              0x15d1b8, 0x15d1d2, 0x15d1e5, 0x15d1ec, 0x15d214, 0x15d21b};
    for (unsigned i = 0; i < 18; ++i) bank.put(0x15d264 + 4 * i, variants[(i + n / 24) % 18]);
    const auto table = [&](Word address, Word count, std::initializer_list<Word> targets) {
        for (unsigned i = 0; i < count; ++i)
            bank.put(address + i * 4, targets.begin()[(i + n / 18) % targets.size()]);
    };
    const auto indices = [&](Word address, Word count, Word types) {
        for (Word i = 0; i < count; ++i) bank.put(address + i, (n + i) % types, 1);
    };
    table(0x15d2ac, 17, {0x15d106, 0x15d15e, 0x15d17f, 0x15d1c4, 0x15d1e1, 0x15d1e5, 0x15d22c});
    table(0x15d2f0, 10, {0x15d0e5, 0x15d12d, 0x15d197, 0x15d20d, 0x15d214, 0x15d22c});
    table(0x15d318, 4, {0x15d106, 0x15d110, 0x15d214, 0x15d22c});
    indices(0x15d328, 17, 4);
    table(0x15d33c, 16, {0x15d12d, 0x15d1c4, 0x15d1cb, 0x15d1e1, 0x15d1ff, 0x15d206, 0x15d22c});
    table(0x15d37c, 10, {0x15d15e, 0x15d197, 0x15d1e5, 0x15d22c});
    table(0x15d3a4, 3, {0x15d15e, 0x15d197, 0x15d22c});
    indices(0x15d3b0, 16, 3);
    table(0x15d3c0, 2, {0x15d17f, 0x15d20d});
    indices(0x15d3c8, 18, 2);
    table(0x15d3dc, 2, {0x15d1e1, 0x15d1ff});
    indices(0x15d3e4, 18, 2);
    table(0x15d3f8, 18, {0x15d1c4, 0x15d1cb, 0x15d1ff, 0x15d22c});
    table(0x15d440, 12, {0x15d106, 0x15d12d, 0x15d15e, 0x15d17f, 0x15d1e1, 0x15d1e5});
    table(0x15d470, 8, {0x15d197, 0x15d1c4, 0x15d1cb, 0x15d1ff, 0x15d206, 0x15d20d, 0x15d214, 0x15d22c});
    indices(0x15d490, 18, 8);
    table(0x15d4a4, 16, {0x15d227});
}

Case make_case(Word entry, unsigned n) {
    Case c;
    std::mt19937 rng(entry ^ n);
    std::mt19937_64 numbers(entry + n);
    random_abi(rng, c, stack);
    c.policy = n;
    auto& g = c.abi.gp;
    auto& m = c.memory;
    const Word k = n % 24;
    auto varying = [&](Word value) { return n >= 24 && (rng() & 3) ? special_float(numbers) : value; };
    m.put(stack, 0xca18de00);
    m.put(0x52be5c, components);
    m.put(components + 0x44, component_rows);
    m.put(component + 4, k == 2 ? 8 : 0x20028);
    m.put(component + 8, handle);
    m.put(0x4ecbd0, objects);
    m.put(objects + 0x44, rows);
    m.put(rows + 20, body);
    m.put(body, 1);
    m.put(0x4f0414, tags);
    m.put(tags + 24, definition);
    m.put(0x4ecc20, scenario);
    m.put(0x4ecc1c, scenario);
    m.put(scenario + 0x124, blocks);
    m.put(scenario + 0x16c, 1);
    m.put(0x4f3218, options);
    m.put(0x4f3cd8, random_word);
    m.put(random_word, rng());
    m.put(definition + 12, model);
    m.put(model + 0x6c, lists);
    m.put(out, 0x4931);
    switch (entry) {
    case 0x180470:
    case 0x243dc0: {
        // Old and new membership differ in both directions. Exercise a
        // second bitmap word and a placement with a signed angle pair.
        m.put(stack + 4, out);
        m.put(stack + 8, side);
        m.put(stack + 12, k == 2 ? 0 : k == 3 ? none : k == 4 ? 34 : 5);
        m.put(out, 0xb);
        m.put(side, 0xe);
        m.put(out + 4, 2);
        m.put(side + 4, 1);
        m.put(0x4ecc18, definition);
        m.put(definition + 0xf4, k != 1);
        m.put(definition + 0xa0, cluster_rows);
        m.put(definition + 0xf8, choices);
        m.put(scenario + 0x144, blocks);
        m.put(blocks + 4, handle);
        m.put(blocks + 12, handle + 1);
        m.put(0x46a860, varying(0x3cc90fdb));
        m.put(0x46aa3c, varying(0x3c490fdb));
        for (Word i = 0; i < 34; ++i) {
            const Word row = cluster_rows + i * 0xb0;
            m.put(row + 0x7c, i == 3 ? none : 0, 2);
            m.put(row + 0x7e, i == 4 ? 0 : (i & 1) ? 1 : 2, 2);
        }
        m.put(choices + 12, 0x807fa001);
        m.put(choices + 28, ((rng() & 0xffffu) << 16) | 0x1200);
        break;
    }
    case 0x1805a0:
        m.put(stack + 4, k == 2 ? none : 1);
        m.put(0x4f7220, definition);
        m.put(0x4f721c, cluster_rows);
        m.put(0x515f28, choices);
        m.put(definition + 0x29, k != 1, 1);
        m.put(definition + 0x44, slots);
        for (Word i = 0; i < 7; ++i)
            m.put(cluster_rows + 4 + 0x800 * i, i == 0 ? handle : i == 5 ? handle + 1 : none);
        m.put(cluster_rows + 0x3800, handle);
        m.put(cluster_rows + 0x3808, k == 5 ? 0 : 4);
        for (Word i = 0; i < 4; ++i) {
            const Word row = slots + (i + 1) * 0x40;
            m.put(row + 2, (k == 6 && i == 0) || i == 3 ? 0x91 : 0x97, 1);
            m.put(row + 4, rng());
            m.put(row + 0x34, i == 0 && k != 3 ? handle + 1 : none);
            m.put(row + 0x38, k == 4 ? handle + 5 : handle + i);
            m.put(row + 0x3c, i == 0 ? handle + 2 : i == 2 ? handle + 3 : none);
        }
        break;
    case 0xb8e20:
        m.put(stack + 4, source);
        m.put(stack + 8, side);
        m.put(stack + 12, out);
        m.put(objects + 0x24, 12);
        m.put(objects + 0x38, k == 1 ? 0 : k == 2 ? none : k == 3 ? 34 : 6);
        m.put(objects + 0x48, source);
        m.put(source, k == 4 ? 0 : 0x3b);
        m.put(source + 4, 2);
        m.put(options + 12, (k & 1) ? 4 : 3, 1);
        for (Word i : {0u, 1u, 3u, 4u, 5u, 33u}) {
            const Word item = cluster_rows + i * 0x100;
            m.put(rows + i * 12, 0x9001 + i, 2);
            m.put(rows + i * 12 + 2, i == 0 ? 0 : (i == 5 || i == 33) ? 0x40 : 0x41, 1);
            m.put(rows + i * 12 + 8, item);
            m.put(item + 4, i == 3 ? 0x20000 : i == 4 ? 2 : 0);
            m.put(item + 0xd4, k == 7 ? handle : none);
            m.put(item + 0xb4, handle + i);
        }
        break;
    case 0x1cdbe0:
        g[0] = k == 1 ? none : handle;
        m.put(component + 0x70, choices);
        m.put(component + 0x74, k == 2 ? none : k == 3 ? 0 : 4);
        m.put(0x51df54, source);
        m.put(source + 8, k + 49);
        for (Word i = 0; i < 4; ++i) {
            m.put(choices + i * 0x60 + 0x40, slots + i * 0x80);
            const Word item = cluster_rows + (i % 3) * 0x100;
            m.put(slots + i * 0x80 + 0x44, i == 1 ? 0 : item);
            m.put(item + 0xa8, i == 2 ? k + 49 : k + 48);
            m.put(item + 0xac, rng());
        }
        break;
    case 0x25bca0:
        m.put(stack + 4, rng());
        m.put(stack + 8, rng());
        break;
    case 0x2f7a50: {
        g[1] = definition;
        m.put(stack + 4, body);
        for (Word i = 8; i <= 16; i += 4) m.put(stack + i, rng());
        m.put(body, source);
        m.put(body + 8, rng());
        m.put(source + 12, lists);
        m.put(definition + 12, slots);
        m.put(definition + 16, k == 1 ? none : k == 2 ? 0x80000000 : k % 5);
        for (Word i = 0; i < 5; ++i) {
            m.put(lists + i * 8, rng());
            m.put(side + i * 8, rng());
            m.put(slots + i * 4, model + i * 4);
            m.put(model + i * 4, choices + i * 32);
            m.put(choices + i * 32 + 16, 0x2f2000 + i);
        }
        break;
    }
    case 0x153460: {
        constexpr Word players = 0x10008100, player = players + 0x400 + 0x21c;
        constexpr Word inventory = 0x10009000, weapon_tags = inventory + 0x200;
        g[0] = handle;
        m.put(0x4f54f4, players);
        m.put(players + 0x44, players + 0x400);
        m.put(player + 0x2c, handle);
        m.put(body + 0x14, k == 1 || k == 11 ? 3 : none);
        for (Word i = 0; i < 6; ++i) {
            const Word item = inventory + i * 32;
            const Word info = weapon_tags + i * 0x160;
            const Word id = i + 2;
            if (i < 4) m.put(body + 0x218 + i * 4, k == 0 || (k == 7 && i > 1) ||
                (n >= 24 && !(rng() % 4)) ? none : handle + 1 + i);
            m.put(rows + id * 12 + 8, item);
            m.put(item, 0xb3400000u | id);
            m.put(tags + id * 16 + 8, info);
            m.put(info + 0x12c, n >= 24 ? rng() : i == 4 ? (k % 3 == 1 ? 1u << 22 :
                k % 3 == 2 ? 1u << 23 : k == 9 ? 16 : 0) :
                k == 3 || (k == 6 && !i) ? 8 : (k == 4 && !i) || k == 10 ? 16 : 0);
        }
        m.put(body + 0x212, k == 5 ? 255 : 0, 1);
        m.put(body + 0x213, k == 6 ? 255 : 1, 1);
        m.put(body + 0x216, k == 8 ? 255 : 2, 1);
        m.put(body + 0x217, k == 2 || k == 7 ? 1 : 3, 1);
        m.put(stack + 4, handle + 5);
        m.put(stack + 8, k == 11 ? stack - 8 : k == 12 ? body + 0x214 : out);
        break;
    }
    case 0x1f6790:
        g[1] = k == 1 ? stack - 0x10 : k == 2 ? stack - 0x34 : source;
        m.put(g[1] + 12, definition);
        m.put(g[1] + 0x30, rng());
        m.put(stack + 4, rng());
        m.put(stack + 8, k % 7 ? k == 3 ? stack - 4 : out : 0);
        break;
    case 0x230e40:
        g[0] = k == 1 ? source - 0x30 : k == 2 ? source - 0x38 :
            k == 3 ? stack - 0x40 : k == 4 ? side - 0x4c : k == 5 ? out + 0xf70 : out + k;
        g[2] = k == 6 ? stack - 0x2c : k == 7 ? out + 0xfba : source;
        g[1] = k == 8 ? stack - 4 : k == 9 ? g[0] + 0x54 : side;
        for (Word i = 0; i < 12; i += 4) {
            m.put(g[2] + 0x1c + i, varying(rng()));
            m.put(g[2] + 0x28 + i, varying(rng()));
            m.put(g[1] + i, varying(rng()));
        }
        m.put(g[0] + 0xf, rng(), 1);
        m.put(g[0] + 0x70, rng());
        m.put(stack + 4, varying(rng()));
        m.put(stack + 8, rng());
        break;
    case 0x230eb0:
        g[7] = k == 3 ? body + 0x24 : k == 4 ? component - 0x54 :
            k == 5 ? body + 0x3c : k == 6 ? stack - 0x5c : out + (k & 3);
        for (Word i = 0; i < 0x30; i += 4) m.put(body + 0x70 + i, varying(rng()));
        m.put(g[7] + 0x24, handle);
        m.put(0x46a0e8, 0);
        break;
    case 0x16d740: sphere_case(c, n); break;
    case 0x1cc310: case 0x1cc3f0: case 0x1cc440: case 0x1cc520:
        g[0] = g[1] = handle;
        m.put(stack + 4, handle);
        m.put(stack + 8, rng());
        m.put(body + 0xb4, k == 1 ? none : handle);
        m.put(rows + 15, k == 3 ? 1 : k == 6 ? 32 : 0, 1);
        m.put(body + 0x34b, k == 4 ? 0 : 1, 1);
        m.put(body + 0x3dc, k == 7 ? 2 : 3, 1);
        m.put(body + 0xc0, 0x7020 + (k & 1), 2);
        m.put(0x52be44, source);
        m.put(source, k == 0 ? none : k);
        break;
    case 0x282bc0: case 0x282be0:
        m.put(stack + 4, body);
        m.put(0x56dfd0, 42);
        m.put(0x56dfdc, model);
        break;
    case 0x2e4470: case 0x2e4900: case 0x2e4940: case 0x2e49b0: case 0x2e4a20: {
        g[1] = k == 1 ? source : k == 2 ? source + 16 : k == 3 ? side : k == 4 ? out + 7 : out;
        const Word ptr = k == 5 ? source + 3 : k == 6 ? source + 0xecc : source;
        m.put(stack + 4, ptr);
        m.put(stack + 8, k == 7 ? ptr : side);
        for (unsigned i = 0; i < 4; ++i) m.put(0x461960 + i * 4, 0x80000000);
        for (Word p : {out, ptr, side})
            for (unsigned i = 0; i < 16; ++i) m.put(p + i * 4, varying(rng()));
        break;
    }
    case 0x15cef0:
        g[0] = source;
        m.put(stack + 4, k % 7 + 1);
        m.put(0x15cfa8 + 4 * (k % 7), 0x15cefe + 24 * ((n + 2) % 7));
        for (Word i = 0; i < 7; ++i) m.put(options + 0x209 + i, rng(), 1);
        break;
    case 0x15cfd0:
        g[6] = handle;
        m.put(model + 0x7c, lists);
        m.put(model + 0x84, choices);
        m.put(lists + 4, k % 5 == 0 ? handle : 1);
        m.put(lists + 12, k % 5 == 1 ? handle : 1);
        m.put(choices + 4, k % 5 == 2 ? handle : 1);
        m.put(choices + 12, k % 5 == 3 ? handle : 1);
        m.put(options + 0x184, k < 5 ? 0 : 0x700);
        m.put(options + 0x1c4, k < 10);
        break;
    case 0x1615c0:
        g[7] = handle;
        m.put(model + 0x68, k == 0 ? 0 : k == 1 ? none : 4);
        for (Word i = 0; i < 4; ++i) m.put(lists + 8 * i + 4, k % 5 == i ? handle : 1);
        break;
    case 0x15d060:
        g[0] = handle;
        m.put(options + 16, rng());
        m.put(options + 20, rng());
        m.put(options + 0x210, k < 19 ? k + 1 : k == 19 ? 0 : 0xff, 1);
        for (Word i = 0; i < 24; ++i) m.put(lists + i * 8 + 4, rng());
        populate_tables(m, n);
        break;
    case 0x15d4f0:
        m.put(stack + 4, slots);
        m.put(stack + 8, 1);
        m.put(slots + 8, k == 3 ? none : handle);
        m.put(blocks + 144, k != 4, 1);
        m.put(blocks + 144 + 0x14, k < 11 ? k : k == 11 ? 0xff : 0, 1);
        m.put(blocks + 144 + 0x58, k == 13 ? 0 : (k & 1) ? 0x76656863 : 0x69746d63);
        m.put(blocks + 144 + 0x5c, k == 12 ? none : 1);
        for (Word i = 0; i < 6; ++i) m.put(blocks + 144 + 64 + i * 4, rng());
        break;
    case 0x1a8d40: case 0x1a8db0:
        g[0] = entry == 0x1a8d40 ? definition : handle;
        g[3] = (k & 1) ? out : 0;
        m.put(definition, k == 23 ? none : k % 11);
        m.put(definition + 4, lists);
        for (Word i = 0; i < 11; ++i) {
            m.put(lists + i * 16, varying(k == 8 ? 0 : i & 1 ? half : one));
            m.put(lists + i * 16 + 8, rng());
            m.put(lists + i * 16 + 12, rng());
        }
        break;
    default: throw std::logic_error("Missing update callback fixture");
    }
    return c;
}

template<class Original, class Native>
bool qualify(Word entry, unsigned count, Original original, Native native) {
    TotalsByKind totals;
    for (unsigned n = 0; n < count; ++n) {
        auto fixture = make_case(entry, n);
        if ((entry == 0x15cef0 || entry == 0x15d060) && n == 0) {
            for (const auto target : {0x15cf16u, 0x15d0bau, 0xfeedfaceu}) {
                if (target == (entry == 0x15cef0 ? 0x15cf16u : 0x15d0bau)) continue;
                auto invalid = make_case(entry, n);
                invalid.memory.put(entry == 0x15cef0 ? 0x15cfa8 : 0x15d264, target);
                Bank left(invalid.memory), right(invalid.memory, Storage::pages);
                auto a = execute(left, invalid, false, native, original);
                auto b = execute(right, invalid, true, native, original);
                if (a.fault.empty() || !match(entry, n, a, left, b, right)) return false;
            }
        }
        try {
            if (!check(entry, n, fixture, totals, original, native, 24)) return false;
        } catch (const std::exception& e) {
            std::fprintf(stderr, "Update callback %x fixture %u failed with %s\n", entry, n, e.what());
            return false;
        }
    }
    std::printf("{\"entry\":\"%x\",\"compared\":%llu,\"faults\":%llu,\"read_faults\":%u,\"write_faults\":%u,"
                "\"observers\":%u,\"children\":%u,\"traces\":%u,\"direct_pages\":%u,\"views\":%u,\"resumed\":[",entry,
                (unsigned long long)totals.total.compared,(unsigned long long)totals.total.faults,
                totals.read_faults,totals.write_faults,totals.observer_faults,totals.child_faults,
                totals.instruction_fallbacks,totals.fast_pages,totals.views);
    bool comma = false;
    for (Word pc : totals.resumed) {
        std::printf("%s\"%x\"",comma ? "," : "",pc);
        comma = true;
    }
    std::puts("]}");
    return true;
}
bool test_entry(Word entry, unsigned count) {
    switch (entry) {
#include "callback_cases.inc"
    }
    return false;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    for (Word entry : {
#include "callback_entries.inc"
    }) if (!test_entry(entry, unsigned(std::stoul(argv[1])))) return 1;
}
