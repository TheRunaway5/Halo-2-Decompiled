#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_live_object_updates.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080800u, hull = 0x62000000u, buffer = 0x63000000u;
constexpr Word object = 0x64000000u, receiver = 0x65000000u, matrix = 0x66000000u;
constexpr Word vtable = 0x67000000u, allocator = 0x68000000u;
constexpr Word markers = 0x69000000u, fs = 0x70000000u;

void child(WorldState &s, Word target, Word arguments) {
    auto hash = entry_hash(s, target);
    for (Word i = 0; i <= arguments; i += 4) hash = mix(hash, r(s.memory, s.gp[4] + i, 4));
    log_call(hash);
    if (policy == ~0u) throw std::runtime_error("Stopped at child");
    s.pop();
    s.gp[4] += arguments;
    s.gp[0] = target ^ policy;
    s.gp[2] ^= policy;
    s.flags.logic(s.gp[0], 4);
}

void run_184b90(WorldState &s) {
    const Word second = r(s.memory, s.gp[4] + 12, 4);
    child(s, 0x184b90, 12);
    w(s.memory, s.observe, 0x184b90, s.gp[3], 4, policy & 1 ? 0 : ~0u);
    w(s.memory, s.observe, 0x184b90, second, 4, policy & 2 ? 1 : ~0u);
}
void run_32cc0c(WorldState &s) {
    // Capture the actual conversion input and exercise the bounded
    // quantizer correction independently of the ftol2 implementation.
    child(s, 0x32cc0c, 0);
    s.fp.pop();
    constexpr Word samples[]{0, 1, 2, 17, 128, 254, 255, 9};
    s.gp[0] = (s.gp[0] & ~0xffu) | samples[policy % 8];
}
void run_dda90(WorldState &s) {
    child(s, 0xdda90, 8);
    s.gp[0] = (policy >> 1) & 1;
    if (policy & 16) w(s.memory, s.observe, 0xdda90, s.gp[6] + 8, 4, 0);
}
void run_1ec970(WorldState &s) {
    const Word position = s.gp[6] + 8;
    const Word index = r(s.memory, position, 4) + 1;
    child(s, 0x1ec970, 0);
    w(s.memory, s.observe, 0x1ec970, position, 4, index);
    s.gp[0] = index < policy % 6 ? receiver + index * 0x400 : 0;
}

void run_1f9c80(WorldState &s) {
    child(s, 0x1f9c80, 8);
    w(s.memory, s.observe, 0x1f9c80, s.gp[6], 4, policy);
}
void run_11ece0(WorldState &s) { child(s, 0x11ece0, 4); }
void run_1df6b0(WorldState &s) { child(s, 0x1df6b0, 12); }
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail dispatch");
    if (target == 0xa04000 && site == 0x1df5c3) {
        child(s, target, 0);
        if (policy & 16) w(s.memory, s.observe, site, object + 60, 4, receiver + 16);
        s.gp[0] = policy % 5 == 2 ? 7 : 3;
    } else if ((target == 0xa04000 || target == 0xa05000) && site == 0x1df5d0) {
        child(s, target, 0);
        s.gp[0] = policy % 5 == 3 ? 6 : 4;
    } else if (target == 0x283450 && site == 0x1df5f9) {
        log_call(r(s.memory, s.gp[4] + 4, 4));
        child(s, target, 0);
        s.gp[0] = policy & 1;
    } else if (target == 0xa06000 && site == 0x1df625) {
        child(s, target, 4);
    } else if (target == 0x1f5780 && site == 0x1edd4d) {
        child(s, target, 8);
        w(s.memory, s.observe, target, s.gp[6], 4, policy);
    } else throw std::logic_error("Unexpected method");
}

#include "observed.inc"

template<Word Site> Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng, c, top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 31 == 1 ? ~0u : n;
    auto &m = c.memory;
    auto &g = c.abi.gp;
    for (Word at = stack - 512; at < stack + 96; at += 4) m.put(at, rng());
    for (Word i = 0; i < 96; i += 4) {
        m.put(matrix + i, rng());
        m.put(object + i, rng());
        m.put(buffer + i, rng());
    }
    if constexpr (Site == 0x1eeb50) {
        g[0] = object;
        g[1] = n % 7 ? buffer : object;
        if (!(n & 1)) g[3] &= ~0xffu;
        for (Word i = 0; i < 4; ++i)
            m.put(top + 16 + 4 * i, n & (2 << i) ? rng() | 1u : rng() & ~0xffu);
        m.put(top + 32, n % 5 ? matrix : object + 24);
        m.put(top + 36, n % 3 ? matrix + 16 : object + 28);
        m.put(top + 40, n % 2 ? matrix + 32 : object + 48);
        return n % 2 ? matrix : object;
    } else if constexpr (Site == 0x1f47e0) {
        m.put(0x4ecc20, object);
        m.put(0x51df54, matrix);
        m.put(0x52be6c, markers);
        const auto period = n % 9 == 0 ? 0u : n % 9 == 1 ? ~0u : n % 129 + 1;
        m.put(object + 0x230, period);
        m.put(object + 0x234, buffer);
        const Word tick = rng();
        m.put(matrix + 8, tick);
        if (period && period != ~0u) {
            const auto slot = std::int32_t(tick + (g[7] & 0xffffu)) % std::int32_t(period);
            m.put(markers + 4u * (slot >> 5), n % 4 ? 0 : ~0u);
            m.put(buffer + 2u * slot, n % 3 ? rng() : ~0u);
        }
        return n % 2 ? 0x4ecc20 : 0x52be6c;
    } else if constexpr (Site == 0x1edd10) {
        g[0] = object;
        g[1] = buffer;
        g[3] = matrix;
        const Word kind = 1 + n % 6;
        m.put(matrix, kind);
        m.put(matrix + 8, n % 4 == 0 ? ~0u : n % 4 == 1 ? n : rng());
        constexpr Word table[] = {0x1edd3c, 0x1edd6a, 0x1edd48, 0x1edd54, 0x1edd54, 0x1edd6a};
        Word branch = table[kind - 1];
        if (n >= 128 && n % 7 == 0) branch = n % 2 ? 0xbad : 0x1eddb1;
        m.put(0x1edd84 + 4 * (kind - 1), branch);
        return n % 3 ? matrix : 0x1edd84;
    } else if constexpr (Site == 0x1d1e00) {
        const Word limit = n % 103;
        g[3] = buffer + 32;
        m.put(top + 4, limit);
        m.put(0x5020a8, object);
        m.put(0x5020c8, rng());
        m.put(object, (n % 5) << 8);
        const Word indices[] = {~0u, limit, limit - 1, 0, 31};
        for (Word i = 0; i < 5; ++i)
            m.put(receiver + i * 0x400 + 0x254, indices[(i + n / 5) % 5]);
        return n % 3 ? buffer : receiver;
    } else if constexpr (Site == 0x1de810) {
        g[0] = receiver;
        m.put(top + 4, object);
        m.put(top + 8, receiver);
        m.put(top + 12, buffer);
        m.put(receiver + 72, matrix);
        m.put(matrix + 48, n % 23 == 0 ? ~0u : n % 31 == 0 ? 35 : n % 5);
        m.put(matrix + 52, hull);
        for (Word i = 0; i < 35; ++i) {
            m.put(hull + i * 24 + 8, (i + n) % 5 - 1);
            m.put(hull + i * 24 + 12, markers);
        }
        for (Word i = 0; i < 3; ++i) {
            m.put(markers + i * 12, rng());
            m.put(markers + i * 12 + 4, n + i);
        }
        return n % 2 ? markers : hull;
    } else if constexpr (Site == 0x1ce720) {
        g[0] = n % 7 ? object : top + 4;
        g[1] = n % 4 ? rng() : ~0u;
        m.put(top + 4, n % 5 ? rng() : rng() | 0xffff0000u);
        m.put(0x46a0d0, rng());
        return n % 2 ? 0x46a0d0 : object;
    } else if constexpr (Site == 0x121e30) {
        m.put(0x46a0ec, 0x38d1b717);
        m.put(0x46a148, 0x437f0000);
        m.put(0x46a0c4, 0x3b808081);
        m.put(top + 4, u(n % 9 ? 0.0f : 9.0f));
        m.put(top + 8, u(8.0f));
        const float query[] = {-1.0f, 0.0f, 0.04f, 3.9f, 4.01f, 7.99f, 8.0f};
        m.put(top + 12, n % 13 ? u(query[n % 7]) : rng());
        return n % 3 ? 0x46a0c4 : stack;
    } else if constexpr (Site == 0x12f620) {
        g[2] = object;
        m.put(0x46a0d0, 0x3f800000);
        m.put(0x46a11c, 0x40000000);
        const Word choices[] = {0, ~0u, 1024, 1025, 8192};
        for (Word i = 0; i < 3; ++i) {
            m.put(object + 28 + 4 * i, n & (1 << i) ? ~0u : rng());
            m.put(object + 52 + 4 * i, choices[(n + i) % 5]);
        }
        c.abi.xmm[0][0] = n % 7 ? u(float(int(n % 5) - 1)) : rng();
        return n % 2 ? object : 0x46a11c;
    } else if constexpr (Site == 0x184e20) {
        g[0] = n % 3 ? object : matrix + 16;
        g[1] = matrix;
        return n % 2 ? matrix : object;
    } else if constexpr (Site == 0x184920) {
        g[6] = buffer;
        m.put(0x4ecbd0, allocator);
        m.put(allocator + 68, markers);
        m.put(0x4f0414, vtable);
        const Word handle = rng();
        m.put(top + 4, handle);
        m.put(top + 8, n % 9 == 1 ? 1 : 0);
        m.put(markers + 12 * (handle & 0xffffu) + 8, object);
        m.put(object, 0xc0010003);
        m.put(vtable + 56, matrix);
        m.put(matrix + 56, n % 13 ? 0x80010004 : ~0u);
        m.put(vtable + 72, receiver);
        m.put(receiver + 36, n % 9 ? 0xd4310007 : ~0u);
        m.put(vtable + 120, hull);
        const Word nodes = n % 5;
        m.put(hull + 0xc8, nodes);
        m.put(hull + 56, n % 7);
        m.put(hull + 60, hull + 512);
        for (Word i = 0; i < 6; ++i) {
            const Word at = hull + 512 + i * 144;
            m.put(at, nodes && i % 2 ? i % nodes : ~0u);
            m.put(at + 2, rng());
            m.put(at + 4, rng());
        }
        m.put(buffer + 0x4444, rng());
        return n % 2 ? vtable : hull;
    } else if constexpr (Site == 0xc9c30) {
        g[1] = object;
        g[2] = n % 3 ? buffer + 4 : buffer;
        m.put(top + 4, n % 4 ? buffer : object);
        m.put(0x46a0cc, 0x3f000000);
        m.put(object, n % 11 ? 0 : 1);
        c.abi.xmm[3][0] = n % 13 ? u(float(int(n % 9) - 1) * .5f) : rng();
        for (Word i = 0; i < 3; ++i) {
            const Word offset = i == 2 ? 28 : 16 + i * 4;
            m.put(object + offset, n & (8 << i) ? 0 : u(1.0f));
        }
        return n % 2 ? object : 0x46a0cc;
    } else if constexpr (Site == 0x1df5b0) {
        g[7] = object;
        m.put(top + 4, matrix);
        m.put(0x48b887, n % 5);
        m.put(object + 60, receiver);
        m.put(object + 12, buffer);
        m.put(receiver, vtable);
        m.put(receiver + 16, vtable + 32);
        m.put(vtable, 0xa06000);
        m.put(vtable + 24, 0xa04000);
        m.put(vtable + 56, 0xa05000);
        m.put(buffer, vtable);
        m.put(buffer + 6, n % 3 ? 1u : n % 7);
        return n % 3 ? buffer : receiver;
    }
}
} // namespace
int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count, totals, true, live::run_184920, live::update_184920,
                      setup<0x184920>, 0x184920, {}, &sites);
    exercise_observed(count, totals, true, live::run_1eeb50, live::update_1eeb50,
                      setup<0x1eeb50>, 0x1eeb50, {}, &sites);
    exercise_observed(count, totals, true, live::run_1f47e0, live::update_1f47e0,
                      setup<0x1f47e0>, 0x1f47e0, {}, &sites);
    exercise_observed(count, totals, true, live::run_1df5b0, live::update_1df5b0,
                      setup<0x1df5b0>, 0x1df5b0, {}, &sites);
    exercise_observed(count, totals, true, live::run_1edd10, live::update_1edd10,
                      setup<0x1edd10>, 0x1edd10, {}, &sites);
    exercise_observed(count, totals, true, live::run_1d1e00, live::update_1d1e00,
                      setup<0x1d1e00>, 0x1d1e00, {}, &sites);
    exercise_observed(count, totals, true, live::run_1de810, live::update_1de810,
                      setup<0x1de810>, 0x1de810, {}, &sites);
    exercise_observed(count, totals, true, live::run_1ce720, live::update_1ce720,
                      setup<0x1ce720>, 0x1ce720, {}, &sites);
    exercise_observed(count, totals, true, live::run_121e30, live::update_121e30,
                      setup<0x121e30>, 0x121e30, {}, &sites);
    exercise_observed(count, totals, true, live::run_12f620, live::update_12f620,
                      setup<0x12f620>, 0x12f620, {}, &sites);
    exercise_observed(count, totals, true, live::run_184e20, live::update_184e20,
                      setup<0x184e20>, 0x184e20, {}, &sites);
    exercise_observed(count, totals, true, live::run_c9c30, live::update_c9c30,
                      setup<0xc9c30>, 0xc9c30, {}, &sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, unsigned(sites.size()), (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
