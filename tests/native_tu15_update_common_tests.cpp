#include "native_tu15_update_query_harness.hpp"
#include "physics/runtime/native_tu15_update_common.hpp"
#include "physics/runtime/native_tu15_update_math_range.hpp"
#include "audio/native_tu15_update_attached_sound.hpp"
#include "gameplay/units/native_tu15_update_channels.hpp"

using namespace update_query_harness;
namespace {
constexpr Word top = 0x22000900, table = 0x21001030, rows = 0x21002090,
    object = 0x210030a0, other = 0x210040b0, vector = 0x210050c0;
constexpr Word tag = 0x210060a0, region = 0x21007010, matrix = 0x210080f0,
    anchor = 0x21009080, output = 0x2100a130, scratch = 0x2100b200;

void sound_child(WorldState &s, Word target) {
    const Word k = policy % 32;
    auto &g = s.gp;
    const Word ret = r(s.memory, g[4]);
    const Word bytes = target == 0x1902a0 ? 8 :
        target == 0xbcdf0 || target == 0x228220 || target == 0xbac00 || target == 0x145070 ||
        target == 0xbc200 || target == 0x253170 ? 4 : 0;
    auto entry = mix(entry_hash(s, target), ret);
    for (Word i = 4; i <= bytes; i += 4) entry = mix(entry, r(s.memory, g[4] + i));
    log_call(entry);
    w(s.memory, s.observe, ret, scratch, 4, target);
    if (k == 31) throw std::runtime_error("Sound child refused");
    switch (target) {
    case 0xbcdf0: g[0] = k == 14 ? 0 : object; break;
    case 0xbbd10: g[0] = k == 15; break;
    case 0x228220: g[0] = other; break;
    case 0xbc330:
        w(s.memory, s.observe, target, g[0], 4, 0x15420008);
        w(s.memory, s.observe, target, g[0] + 4, 4, k == 17 ? 0xffffffff : 5);
        break;
    case 0xbac00: g[0] = matrix; break;
    case 0x145070: case 0xbc200: {
        const Word dest = target == 0x145070 ? g[2] : g[1];
        for (Word i = 0; i < 12; i += 4) w(s.memory, s.observe, target, dest + i, 4, target + i);
        break;
    }
    case 0x18bbc0:
        for (Word i = 0; i < 12; i += 4) entry = mix(entry, r(s.memory, g[0] + i));
        log_call(entry);
        g[0] = 0xfaa1;
        break;
    case 0x11e010: g[0] = k != 19; break;
    case 0x11e600: w(s.memory, s.observe, target, g[6], 4, 0x10030); break;
    case 0x127e70: g[0] = k == 21 ? 0 : region; break;
    case 0x253130: g[0] = k == 24 ? 0xffffffff : 7; break;
    case 0x253170: g[0] = k == 25 ? 0xffffffff : 2; break;
    case 0x1902a0: g[0] = k ^ 0x23; break;
    default: throw std::runtime_error("Unknown sound service");
    }
    g[1] = ret;
    g[2] = s.flags.logic(target, 4);
    g[4] += 4 + bytes;
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (root_owner == 0x18f1a0) {
        log_call(mix(site, target));
        return sound_child(s, target);
    }
    if (target != 0x2e11e0 || site != 0x2e12b0 || tail) throw std::runtime_error("Unknown registry call");
    const Word sp = s.gp[4], ret = r(s.memory, sp);
    auto h = mix(entry_hash(s, target), ret);
    h = mix(h, r(s.memory, sp + 4));
    log_call(mix(h, r(s.memory, sp + 8)));
    const Word k = policy % 32;
    w(s.memory, s.observe, ret, object + 5, 1, k * 13);
    if (k == 2 || k == 3) s.gp[6] = other;
    if (k == 4 || k == 5) s.gp[7] = !s.gp[7];
    if (k == 6) throw std::runtime_error("Registry unavailable");
    s.gp[0] = 0x12345;
    s.gp[4] += 12;
}

void math_handler(WorldState &s, Word target) {
    const auto ret = r(s.memory, s.gp[4]);
    log_call(mix(entry_hash(s, target), ret));
    w(s.memory, s.observe, ret, object, 4, s.gp[0]);
    if (policy % 32 == 14) throw std::runtime_error("Math handler refused");
    s.gp[4] += 4;
}
void run_332030(WorldState &s) { math_handler(s, 0x332030); }
void run_332047(WorldState &s) { math_handler(s, 0x332047); }

Word fixture_symbol(const SourcePhysicsContactMemory &, Word site, Word key) {
    log_call(mix(site, key));
    return (policy & 1) ? key + 12 : key;
}
void channel_child(WorldState &s, Word target) {
    auto &g = s.gp;
    const Word ret = r(s.memory, g[4]);
    const Word arg_bytes = target == 0x1d3d80 ? 12 : 0;
    auto h = mix(entry_hash(s, target), ret);
    for (Word i = 4; i <= arg_bytes; i += 4) h = mix(h, r(s.memory, g[4] + i));
    log_call(h);
    w(s.memory, s.observe, ret, scratch, 4, target);
    if (policy % 64 == 61) throw std::runtime_error("Channel child rejected");
    if (target == 0x1d3d80) {
        const Word result = r(s.memory, g[4] + 8);
        w(s.memory, s.observe, target, result, 4, g[0] ^ g[1]);
        g[0] = result;
    }
    if (target == 0x1d4450) {
        g[0] = g[6];
        w(s.memory, s.observe, target, g[0], 4, policy % 4 == g[2] ? 0x06660001 : 0xffff0003);
    }
    g[1] = ret;
    g[2] = s.flags.logic(target, 4);
    g[4] += 4 + arg_bytes;
}
void run_1d3d80(WorldState &s) { channel_child(s, 0x1d3d80); }
void run_116a10(WorldState &s) { channel_child(s, 0x116a10); }
void run_1d4450(WorldState &s) { channel_child(s, 0x1d4450); }

#include "update_common.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word placements[]{0x18f1b5, 0x18f1c6, 0x18f1fd, 0x18f21a, 0x18f25e, 0x18f270, 0x18f303,
                                0x18f316, 0x18f32e, 0x18f342, 0x18f36f, 0x18f398, 0x18f3aa, 0x18f3f5};
    if (pc == 0x18f1a0 && n < std::size(placements)) return placements[n];
    constexpr Word channels[]{0x115c83, 0x115c9d, 0x115cb8, 0x115cdb, 0x115cfd, 0x115d1b,
                              0x115d39, 0x115d74, 0x115d8f, 0x115da0, 0x115dc2};
    if (pc == 0x115af0 && n < std::size(channels)) return channels[n];
    if (pc == 0x33216d && n < 2) return n ? 0x3321b7 : 0x3321b0;
    return pc == 0x2e12a0 && !n ? 0x2e12b5 : 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    Case c;
    const Word sp = top + n % 16, k = n % 32;
    random_abi(rng, c, sp);
    c.policy = n;
    auto &m = c.memory;
    auto &g = c.abi.gp;
    for (Word i = 0; i < 96; i += 4) m.put(sp - 64 + i, rng());
    if (pc == 0x2b3e0) {
        g[0] = k == 3 ? sp - 4 : k == 4 ? sp - 8 : k == 5 ? sp : k == 6 ? 0x21005ffc : vector + n % 16;
        m.put(g[0], k == 1 ? 0 : k == 2 ? 0x7fcabcde : k > 10 ? special_float(fp_rng) : u(3.f));
        m.put(g[0] + 4, k == 1 ? 0 : k == 2 ? 0xffc12345 : k > 10 ? special_float(fp_rng) : u(4.f));
        m.put(0x46a0ec, k == 7 ? u(5.f) : k == 8 ? u(6.f) : k == 9 ? special_float(fp_rng) : u(.0001f));
        m.put(0x46a0d0, k == 10 ? special_float(fp_rng) : u(1.f));
        if (k >= 12 && k <= 15) c.abi.x87_depth = k - 7;
        if (k == 16) m.drop(g[0]);
        if (k == 17) m.write_clear_dword_addr = sp - 4;
        if (k == 18) m.denied_write = g[0] + 4;
    } else if (pc == 0x106ff0) {
        g[0] = k == 4 ? 0xffffffff : (rng() & 0xffff0000) | (k & 7);
        const Word body = k == 7 ? 0x21003ed0 : object + n % 16;
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, rows);
        m.put(rows + (g[0] & 0xffff) * 12 + 8, body);
        m.put(body + 0x12c, k, 1);
        m.put(body + 0x154, rng());
        if (k == 7) m.drop(body + 0x154);
        if (k == 8) m.drop(table);
    } else if (pc == 0x115af0) {
        constexpr Word actions[]{
            0x400000c, 0x400004a, 0x5000049, 0x700005c, 0x700005d, 0x800001e, 0x900000e, 0x9000015,
            0x9000016, 0x9000017, 0x9000020, 0x90006b2, 0xa00000f, 0xa000014, 0xa000017, 0xa000019,
            0xa00001a, 0xa00002d, 0xb000018, 0xb00001b, 0xb00002e, 0xb000059, 0xb00005a, 0xc000033,
            0xc000034, 0xc000058, 0xc00005b, 0xd000032, 0xd000035, 0xffffffff, 0x80000000, 0,
            0x5000049, 0x400004a, 0x4000049, 0x9000021, 0x9000014, 0xa000018, 0xb000001, 0xc000050};
        const Word key = n % 64, body = key == 56 ? 0x1000 : object;
        const Word graph = body + 0x400, cache = body + 0x600;
        m.put(sp + 4, 0xabcd0001);
        m.put(scratch, 0);
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, rows);
        m.put(rows + 20, body);
        m.put(body + 0x12a, key == 56 ? 0xf000 : 0x400, 2);
        m.put(body + 0x33e, 0x600, 2);
        m.put(body + 20, key < 32 ? 0xffffffff : 1);
        m.put(graph + 0x74, key < 7 || key % 2 && key > 8 ? 0x400054b : 0x6000044);
        m.put(graph + 0x78, 0x05550001);
        m.put(graph + 0x7c, key < std::size(actions) ? actions[key] :
                              key < 56 || key == 57 ? 0x9000015 + key % 12 : rng());
        m.put(cache, rng());
        m.put(cache + 0x98, rng());
        m.put(0x115e04, 0x115b83);
        m.put(0x115e08, 0x115c68);
        m.put(0x115e0c, 0x115c75);
        for (Word i = 0; i < 12; ++i) m.put(0x115e10 + i, i % 3, 1);
        if (key == 57) m.put(0x115e04, 0xdeadcafe);
        if (key == 58) m.drop(body);
        if (key == 59) m.denied_write = cache + 0x10c;
        if (key == 60) m.write_clear_dword_addr = cache + 0x11c;
    } else if (pc == 0x18f1a0) {
        m.put(sp + 4, 0xacdc0001);
        m.put(sp + 8, 0x12120001);
        m.put(sp + 12, anchor);
        m.put(sp + 16, output);
        m.put(object + 0x10a, k == 18 ? 0 : 4, 1);
        m.put(0x4f0414, tag);
        m.put(tag + 24, region + 64);
        m.put(region + 66, 0xfd, 1);
        m.put(other + 10, k == 16 ? 0x800 : 0, 2);
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, rows);
        m.put(rows + 15, k == 8 || k == 9 || k == 19 ? 1 : k == 26 ? 6 : 7, 1);
        m.put(rows + 20, object);
        m.put(object + 0x1da, k == 20 ? 0xffff : 3, 2);
        m.put(region + 6, k != 22, 1);
        m.put(region + 4, k == 23 ? 0xffff : 7, 2);
        m.put(0x4ecc18, other);
        m.put(other + 0x220, tag + 128);
        m.put(tag + 140, region + 128);
        m.put(region + 134, 4, 2);
        m.put(other + 0x60, vector);
        m.put(vector + 148, 0x6400, 2);
        m.put(scratch, 0);
        m.put(output, rng());
        m.put(anchor, k % 2 ? 0xff : 3);
        for (Word i = 4; i < 40; i += 4) {
            m.put(matrix + i, k == 27 ? 0xffcac001 + i : special_float(fp_rng));
            m.put(anchor + i, k == 27 ? 0x7fba1234 + i : special_float(fp_rng));
        }
        if (k == 28) m.drop(matrix);
        if (k == 29) m.drop(region);
        if (k == 30) m.denied_write = output + 3;
    } else if (pc == 0x33216d) {
        const auto constant = [&](Word address, double value) {
            const auto bits = std::bit_cast<std::uint64_t>(value);
            m.put(address, Word(bits));
            m.put(address + 4, Word(bits >> 32));
        };
        constant(0x4202e0, 1536.);
        constant(0x4202d8, -1536.);
        constant(0x4202d0, .01);
        constant(0x4202c8, 1.25);
        constant(0x4202f0, .5);
        constant(0x4202e8, 2.);
        m.put(object, 0);
        g[2] = k % 2 ? 0x1d : 2;
        m.put(sp, k == 4 || k == 5 ? 0x37f : k == 6 || k == 7 ? 0x25f : 0x27f);
        c.abi.x87_depth = k == 12 ? 0 : k == 13 ? 8 : 1 + rng() % 7;
        c.abi.x87[0] = k <= 1 || k == 13 || k == 14 ? 0.L :
                       k == 2 || k == 3 || k == 15 ? 0x1p1600L :
                       k == 8 || k == 9 ? 0x1p-1200L : k == 10 || k == 11 ? 0x1p1100L :
                       k == 16 ? std::numeric_limits<long double>::quiet_NaN() :
                       k == 17 ? std::numeric_limits<long double>::infinity() : 1.L / 3.L;
        if (k == 15) m.drop(0x4202d8);
        if (k == 18) m.denied_write = sp - 8;
    } else {
        g[1] = object;
        m.put(sp + 4, k % 2 ? rng() | 1 : 0);
        m.put(0x48c93c, table);
        m.put(object + 5, rng(), 1);
        m.put(other + 5, rng(), 1);
        if (k == 7) m.drop(object);
        if (k == 8) { m.denied_write = object + 5; m.writes_before_denial = 1; }
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    const bool reference = mode == "reference";
    if (reference) setenv("HALO2_REFERENCE_UPDATE_COMMON", "1", 1);
    set_mode(mode, "HALO2_VERIFY_UPDATE_COMMON");
    check(0x2b3e0, original::run_2b3e0, candidate::run_2b3e0, cases, reference, fixture, trace_target, 32);
    check(0x106ff0, original::run_106ff0, candidate::run_106ff0, cases, reference, fixture, trace_target, 32);
    check(0x2e12a0, original::run_2e12a0, candidate::run_2e12a0, cases, reference, fixture, trace_target, 32);
    check(0x33216d, original::run_33216d, candidate::run_33216d, cases, reference, fixture, trace_target, 32);
    check(0x18f1a0, original::run_18f1a0, candidate::run_18f1a0, cases, reference, fixture, trace_target, 32);
    check(0x115af0, original::run_115af0, candidate::run_115af0, cases, reference, fixture, trace_target, 24);
    return report(28, reference) ? 0 : 1;
}
