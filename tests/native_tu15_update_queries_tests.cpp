#include "native_tu15_update_query_harness.hpp"
#include "physics/runtime/native_tu15_update_queries.hpp"

using namespace update_query_harness;
namespace {
using Word = std::uint32_t;
constexpr Word stack = 0x22000d00, a = 0x21000240, b = 0x21010240, c0 = 0x21020240,
    d = 0x21030240, e0 = 0x21040240, h = 0x21050240, j = 0x21060240, marker = 0x21070240;

void child(WorldState &s, Word target) {
    auto hash = entry_hash(s, target);
    const auto k = policy % 16;
    const auto args = target == 0x12f910 ? 8u : target == 0x1300b0 ? 12u : target == 0x1236a0 ? 4u : 0u;
    for (Word n = 0; n <= args; n += 4) hash = mix(hash, r(s.memory, s.gp[4] + n));
    log_call(hash);
    w(s.memory, s.observe, target, marker, 4, target);
    switch (target) {
    case 0x12f800:
        s.gp[0] = k == 2 || k == 5 ? 1 : 0;
        if (k == 9) w(s.memory, s.observe, target, d + 0x44, 4, 1);
        break;
    case 0x12f910:
        if (k == 8) w(s.memory, s.observe, target, a, 4, 1);
        break;
    case 0x1300b0:
        if (k != 5) w(s.memory, s.observe, target, s.gp[7] + 0x28 + s.gp[6] * 4, 4, 0xfffe0001);
        s.gp[0] = k != 5 && k != 8;
        break;
    case 0x1236a0:
        if (k == 6 || k == 3) w(s.memory, s.observe, target, c0 + 43, 1, 1);
        break;
    case 0x128870: w(s.memory, s.observe, target, c0 + 43, 1, 1); break;
    case 0x2dbf74: break;
    case 0x17f8a0: s.xmm[0] = _mm_mul_ss(s.xmm[0], _mm_set_ss(0.5f)); break;
    case 0x37dc0a:
        s.fp.st(1) = std::fmod(s.fp.st(1), s.fp.st(0));
        s.fp.pop();
        break;
    default: throw std::logic_error("Unknown query child");
    }
    s.gp[1] = s.flags.plus(s.gp[1], target, 4);
    s.gp[2] ^= target;
    s.pop();
    s.gp[4] += args;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (target != 0x37dc0a || site != 0x17f7c5 || tail) throw std::logic_error("Wrong modulo route");
    child(s, target);
}

#include "update_queries.inc"

Word trace_target(Word pc, Word n) {
    if (pc == 0x171980 && n < 2) return n ? 0x12f910 : 0x12f800;
    if (pc == 0x12f4a0 && n < 5) {
        constexpr Word targets[]{0x1300b0, 0x1236a0, 0x2dbf74, 0x1236a0, 0x128870};
        return targets[n];
    }
    if (pc == 0x17f790 && !n) return 0x37dc0a;
    if (pc == 0xe1fb0 && !n) return 0x17f8a0;
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    Case c;
    const Word sp = stack + (n % 4) * 4;
    random_abi(rng, c, sp);
    c.policy = n;
    const Word k = n % 16;
    auto &m = c.memory;
    auto &gp = c.abi.gp;
    m.put(sp, rng());
    m.put(marker, 0);
    m.put(0x46a0d0, u(1.f));
    m.put(0x46a0dc, u(-1.f));
    m.put(0x46a0e8, 0);
    if (pc == 0x171980) {
        m.put(sp + 4, a);
        m.put(a, k == 6 ? 0 : k == 7 ? 0x80000000 : 2);
        m.put(a + 4, b);
        m.put(b + 4, k == 4 ? 0xffffffff : 0xfffa0001);
        m.put(b + 12, k == 3 ? 0xffffffff : 0xfffa0001);
        m.put(0x4f0414, c0);
        m.put(c0 + 24, d);
        m.put(d + 0x44, k == 10 ? 0 : 3);
        m.put(d + 0x48, e0);
        m.put(0x4f2d58, 50);
        for (Word t = 0; t < 3; ++t) {
            m.put(e0 + t * 116 + 0x50, t == 1 ? 0 : 123);
            m.put(e0 + t * 116 + 0x70, t ? 51 : 50);
        }
    } else if (pc == 0x12f4a0) {
        gp[0] = k % 3;
        gp[1] = k == 7 || k == 9 ? 0 : 1;
        gp[3] = k >= 10 ? 1 : 6;
        m.put(0x4ef1c0, k == 10 ? 26 : 25);
        m.put(0x4f2d54, k == 11 ? 10 : 9);
        m.put(sp + 4, a);
        m.put(sp + 8, k == 1 || k == 2 || k == 4 || k == 6 ? 1 : 0);
        m.put(sp + 12, rng());
        m.put(sp + 16, j);
        m.put(sp + 20, j + 4);
        m.put(j, 0);
        const Word slot = a + gp[0] * 4;
        m.put(slot + 0x1c, k == 12 ? 0xffffffff : 100);
        m.put(slot + 0x28, !k || k == 5 || k == 8 || k == 9 ? 0xffffffff : 1);
        m.put(slot + 0x34, k == 13 ? 1024 : k == 14 ? 0 : 2048);
        m.put(0x4f2d24, b);
        m.put(b + 0x44, c0);
        m.put(c0 + 43, k == 7 || k == 8 || k == 15, 1);
        m.put(c0 + 48, k == 15 ? 10 : 0);
        m.put(c0 + 52, rng());
        m.put(0x4f2d34, d);
        m.put(d + 0x38, rng());
        m.put(d + 0x64, e0);
        m.put(e0 + 0x44, h);
        m.put(h + 44, rng());
    } else if (pc == 0x306890) {
        gp[1] = a;
        const Word input = k == 13 ? (b | 0xff0) : b;
        m.put(sp + 4, c0);
        m.put(sp + 8, input);
        m.put(sp + 12, d);
        m.put(c0, 0);
        m.put(d + 20, u(k == 4 ? 0.1f : 1.0f));
        for (Word i = 0; i < 4; ++i) {
            const Word q = 4 * i;
            const auto from = k < 10 ? (i == k % 3 ? (k % 2 ? -2.f : 2.f) : 0.f) : float(int(rng()%11)-5);
            const auto to = k < 10 ? (k == 5 ? from : k == 8 && i == 1 ? 3.f : 0.f) : float(int(rng()%11)-5);
            m.put(0x461960 + q, 0x80000000);
            m.put(a + 16 + q, u(1.f));
            m.put(input + q, k == 14 ? special_float(fp_rng) : u(from));
            m.put(input + 16 + q, k == 15 ? special_float(fp_rng) : u(to));
        }
    } else if (pc == 0x17f790) {
        gp[0] = k == 2 ? 0 : k == 3 ? 7 : k == 4 ? 0xffff : k < 8 ? 6 : k;
        m.put(sp + 4, k == 1 ? u(1023.75f/1024.f) : k == 3 ? u(0.25f/1024.f) :
                      k == 5 ? special_float(fp_rng) : u(float(int(rng()%8192) - 4096)/1024.f));
        m.put(0x46a590, u(1024.f));
        m.put(0x46a1d0, 0);
        m.put(0x46a1d4, 0x3ff00000);
        m.put(0x46a0c4, u(1.0f / 255));
        m.put(0x46a130, u(0.25f));
        m.put(0x46a13c, u(0.75f));
        const Word table = 0x4752a8 + sign_extend(gp[0], 2) * 1024;
        for (Word t = 0; t < 1024; t += 4) m.put(table + t, rng());
        if (k == 1) { m.put(table + 1023, 255, 1); m.put(table, 8, 1); }
        if (k == 3) { m.put(table, 255, 1); m.put(table + 1, 0, 1); }
    } else {
        gp[0] = 0xaaaa0001;
        m.put(0x4ecbd0, a);
        m.put(a + 0x44, b);
        m.put(b + 20, c0);
        m.put(c0 + 0x13c, k == 2 ? 0xffffffff : 0x99990001);
        m.put(c0 + 0x348, rng());
        m.put(0x4ecc1c, d);
        m.put(d + 0xf4, e0);
        m.put(0x4f54f4, h);
        m.put(h + 0x44, j - 0x21c);
        m.put(0x51df54, a + 0x40);
        m.put(a + 0x42, 30, 2);
        m.put(j + 0x17c, k == 1 ? 1 : 100, 2);
        m.put(j + 0x17e, 5, 2);
        m.put(j + 0x19c, k == 4 ? special_float(fp_rng) : u(0.8f));
        m.put(e0 + 0x20, k == 5 ? special_float(fp_rng) : u(0.05f));
        m.put(e0 + 0x24, k == 6 ? u(-0.5f) : u(4.f));
        m.put(e0 + 0x28, k == 7 ? special_float(fp_rng) : u(1.25f));
        m.put(e0 + 0x2c, k == 8 ? special_float(fp_rng) : u(0.75f));
    }
    if (n >= 32 && n % 43 == 0) m.drop(sp);
    return c;
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    const bool reference = mode == "reference";
    if (reference) setenv("HALO2_REFERENCE_UPDATE_QUERIES", "1", 1);
    set_mode(mode, "HALO2_VERIFY_UPDATE_QUERIES");
    check(0x171980, original::run_171980, candidate::run_171980, cases, reference, fixture, trace_target);
    check(0x12f4a0, original::run_12f4a0, candidate::run_12f4a0, cases, reference, fixture, trace_target);
    check(0x306890, original::run_306890, candidate::run_306890, cases, reference, fixture, trace_target);
    check(0x17f790, original::run_17f790, candidate::run_17f790, cases, reference, fixture, trace_target);
    check(0xe1fb0, original::run_e1fb0, candidate::run_e1fb0, cases, reference, fixture, trace_target);
    return report(9, reference) ? 0 : 1;
}
