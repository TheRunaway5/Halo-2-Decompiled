#include "native_tu15_update_query_harness.hpp"
#include "gameplay/units/native_tu15_update_create.hpp"
#include "gameplay/units/native_tu15_update_release.hpp"
#include "physics/runtime/native_tu15_update_attach.hpp"
#include "physics/runtime/native_tu15_update_capsule.hpp"
#include "physics/runtime/native_tu15_update_surface_motion.hpp"

using namespace update_query_harness;
namespace {
constexpr Word top = 0x22000900, table = 0x21001030, rows = 0x21002090, unit = 0x21003300,
    other = 0x21004300, globals = 0x210050c0, items = 0x21006100, scratch = 0x21007100;
constexpr Word unit_id = 0x41420001, item_id = 0x23240002, none = 0xffffffff;
constexpr Word tags = 0x21008100, definition = 0x21009100, seat = 0x2100a200,
    parent = 0x2100b200, input = 0x2100c200, world_up = 0x2100d100;
constexpr Word fs = 0x2100e100, output = 0x2100f200, estimate_marker = 0xf1230000;
Word estimate_count{};
Word original_estimate(WorldState &, Word);
Word source_estimate(WorldState &s, Word bits) {
    const Word result = original_estimate(s, bits);
    log_call(mix(bits, result));
    // Make re-entry observable in the host callback, just like the
    // markers written by the child adapters below.
    w(s.memory, s.observe, estimate_marker + estimate_count++, scratch, 4, bits);
    return result;
}

Word argument_bytes(Word target) {
    switch (target) {
    case 0x11f9c0: case 0x30bd0: case 0xbbac0: case 0xbbe00: case 0xff820: case 0xcd4a0: return 0;
    case 0xb1c30: case 0xb9b70: case 0xb18b0: case 0xb1a70: case 0xba570: case 0xbe200: return 4;
    case 0xb33f0: case 0xd33a0: case 0x207620: case 0x259b0: return 8;
    case 0xb9960: case 0xbad60: case 0xbb3e0: case 0x10eeb0: case 0xb95d0: return 12;
    case 0x102560: return 16;
    case 0xb92c0: case 0xb9330: case 0xba870: case 0xbb200: case 0xbbd50: case 0x144090:
    case 0xbcfb0: case 0xbda50: case 0xb9390: case 0x1496f0: case 0x282c10: return 0;
    case 0xba7e0: case 0xbbbc0: return 4;
    case 0x1cc290: case 0xba630: return 8;
    case 0xc0f60: return 20;
    case 0xb9460: return 36;
    case 0x2e7ff0: return 16;
    case 0x2e7e20: return 36;
    case 0x1ce520: case 0x2e8fc0: return 4;
    case 0x2e8dd0: return 12;
    case 0xb4150: return 0;
    case 0xb87d0: case 0x145140: return 0;
    case 0x145560: case 0x145070: case 0xbc190: return 4;
    default: throw std::runtime_error("Unexpected action child");
    }
}
void action_child(WorldState &s, Word target) {
    const Word k = policy % 32;
    auto &g = s.gp;
    const Word ret = r(s.memory, g[4]);
    const auto bytes = argument_bytes(target);
    auto entry = mix(entry_hash(s, target), ret);
    for (Word i = 4; i <= bytes; i += 4) entry = mix(entry, r(s.memory, g[4] + i));
    log_call(entry);
    w(s.memory, s.observe, ret, scratch, 4, target);
    if (k == 31) throw std::runtime_error("Action child interrupted");
    switch (target) {
    case 0xb1c30:
        if (k == 20) g[6] = 0;
        break;
    case 0xbad60:
        w(s.memory, s.observe, target, g[3], 4, 0x7f000001);
        break;
    case 0xb9960:
        if (k == 18) w(s.memory, s.observe, target, rows + 20, 4, other);
        w(s.memory, s.observe, target, g[6] + 0x18, 4, k ^ 0x5030);
        break;
    case 0x11f9c0:
        w(s.memory, s.observe, target, g[0], 4, r(s.memory, g[1]));
        break;
    case 0xb9b70: g[0] = k == 17 ? none : item_id; break;
    case 0xbb3e0:
        if (k == 19) w(s.memory, s.observe, target, unit + 0x23c, 1, 0x80);
        break;
    case 0xbbac0:
        w(s.memory, s.observe, target, other + 4, 4, k ^ 0x1222222);
        break;
    case 0xb18b0: g[0] = k == 2 || k == 3; break;
    case 0x30bd0:
        if (root_owner == 0xe9e50) s.xmm[0] = _mm_set_ss(k % 2 ? 1.f : 0.f);
        break;
    case 0x207620: case 0xcd4a0: case 0x10eeb0: {
        const Word dest = target == 0xcd4a0 ? g[0] : r(s.memory, g[4] + 8);
        for (Word i = 0; i < 12; i += 4)
            w(s.memory, s.observe, target, dest + i, 4, k == 11 ? 0xffc11223 + i : u(float(i + 1)));
        if (target == 0x10eeb0) g[0] = k % 2;
        break;
    }
    case 0x259b0:
        if (k != 25) s.fp.push(1.L / 3.L);
        break;
    case 0xbe200: g[0] = k != 4; break;
    case 0x144090:
        for (Word i = 0; i < 0x34; i += 4)
            w(s.memory, s.observe, target, g[0] + i, 4, r(s.memory, g[1] + i));
        break;
    case 0xbcfb0: g[0] = unit_id; break;
    case 0xbbd50: g[0] = k % 2; break;
    case 0x2e7ff0: {
        estimate_count = 0;
        const Word dest = r(s.memory, g[4] + 16);
        for (Word i = 0; i < 16; i += 4)
            w(s.memory, s.observe, target, dest + i, 4, i ? 0 : u(2.f));
        break;
    }
    case 0x2e7e20:
        w(s.memory, s.observe, target, r(s.memory, g[4] + 20), 4, k == 10 ? u(2.f) : u(0.f));
        w(s.memory, s.observe, target, r(s.memory, g[4] + 24), 4,
          k == 11 ? u(2.f) : k == 12 ? u(-1.f) : u(.75f));
        break;
    case 0x1ce520:
        w(s.memory, s.observe, target, g[1], 4, r(s.memory, g[4] + 4));
        break;
    case 0x2e8dd0:
        w(s.memory, s.observe, target, r(s.memory, g[4] + 4), 1, 1);
        break;
    case 0xb87d0: g[0] = k == 14 ? 0x1234ffff : 0x44230020; break;
    case 0xbc190: case 0x145560: case 0x145070: {
        const Word dest = target == 0x145070 ? g[2] : r(s.memory, g[4] + 4) + 0x28;
        for (Word i = 0; i < 12; i += 4)
            w(s.memory, s.observe, target, dest + i, 4, r(s.memory, input + i));
        if (k == 17) w(s.memory, s.observe, target, definition + 2, 1, 0);
        break;
    }
    case 0x145140:
        w(s.memory, s.observe, target, g[0] + 4, 4, r(s.memory, input + 4));
        break;
    }
    g[1] = ret;
    g[2] = s.flags.logic(target, 4);
    g[4] += 4 + bytes;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | (Word(tail) << 31)));
    action_child(s, target);
}
void required_owner(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0xbb808 || call.target != 0xbf050 || call.tail)
        throw std::runtime_error("Unexpected action owner");
    const auto sp = abi.gp[4], ret = r(memory, sp);
    log_call(mix(call.instruction, r(memory, sp + 4)));
    w(memory, observe, ret, scratch, 4, call.target);
    abi.gp[0] = call.target;
    if (policy % 32 == 30) throw std::runtime_error("Parent update interrupted");
    abi.gp[4] += 8;
}

#include "update_actions.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word create[]{0xe9d2b, 0xe9d5c, 0xe9d89, 0xe9dca, 0xe9dcf, 0xe9df8, 0xe9e0e};
    if (pc == 0xe9c80 && n < std::size(create)) return create[n];
    constexpr Word release[]{0xe9eff, 0xe9f8f, 0xe9f9e, 0xe9fcb, 0xe9fd5, 0xe9fe5, 0xea021, 0xea030,
                             0xea08c, 0xea144, 0xea1d4, 0xea29f, 0xea33b, 0xea3e0, 0xea45c, 0xea46e,
                             0xea478, 0xea48e, 0xea4b0, 0xea4ee};
    if (pc == 0xe9e50 && n < std::size(release)) return release[n];
    constexpr Word attach[]{0xbb4da, 0xbb4e3, 0xbb4f8, 0xbb522, 0xbb58d, 0xbb7c2, 0xbb7e4, 0xbb7ec,
                            0xbb7f5, 0xbb807, 0xbb80d, 0xbb81b, 0xbb866, 0xbb87b, 0xbb884, 0xbb88b,
                            0xbb899, 0xbb8a0, 0xbb8a5, 0xbb8aa};
    if (pc == 0xbb3e0 && n < std::size(attach)) return attach[n];
    constexpr Word capsule[]{0x2e821e, 0x2e82d4, 0x2e8579, 0x2e872e, 0x2e874e, 0x2e8762,
                             estimate_marker, estimate_marker + 1, estimate_marker + 2};
    if (pc == 0x2e81e0 && n < std::size(capsule)) return capsule[n];
    constexpr Word motion[]{0x10ebbb, 0x10ebd6, 0x10ec0c, 0x10ecb8, 0x10ed76, 0x10edaf, 0x10ee1b};
    if (pc == 0x10eab0 && n < std::size(motion)) return motion[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    Case c;
    const Word sp = top + n % 16, k = n % 32;
    random_abi(rng, c, sp);
    c.policy = n;
    auto &m = c.memory;
    for (Word i = 0; i < 0x260; i += 4) m.put(sp - 0x220 + i, rng());
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 20, unit);
    m.put(rows + 32, other);
    m.put(scratch, 0);
    m.put(sp + 4, unit_id);
    if (pc == 0xe9c80) {
        const Word action = k == 13 ? unit - 0x80 : unit + 0x400;
        const Word type = k == 7 ? none : k == 8 ? none - 2 : n % 2;
        m.put(unit + 0x346, action - unit, 2);
        m.put(unit + 0x23c, type, 1);
        m.put(unit + 0x23e + type, k == 9 ? 0 : k == 10 ? 0x80 : 3, 1);
        m.put(unit + 0x12c, k == 11 ? 0 : none);
        m.put(unit + 0x138, rng(), 2);
        m.put(unit + 0x13c, rng());
        m.put(action + 13, k == 12, 1);
        m.put(0x4ecc1c, globals);
        m.put(globals + 0x100, k == 14 ? 0 : 2);
        m.put(globals + 0x104, k == 15 ? 0 : items);
        m.put(items + type * 44 + 40, rng());
        for (Word i = 0; i < 12; i += 4) {
            m.put(unit + 0x168 + i, rng());
            m.put(other + 0x168 + i, rng());
        }
        if (k == 21) m.drop(items);
        if (k == 22) m.drop(globals);
        if (k == 23) m.drop(table);
        if (k == 24) m.denied_write = action + 0x10;
        if (k == 25) m.denied_write = unit + 0x23e + type;
        if (k == 26) m.denied_write = action + 0xc;
    } else if (pc == 0xe9e50) {
        const bool player = k == 9 || k == 10 || k == 11 || k == 23;
        const bool vehicle = k == 18 || k == 19 || k == 21 || k == 22;
        const Word action = unit + 0x400;
        m.put(sp + 8, (k == 12 || k == 25 || k == 26 || k == 27 || k == 7 || player));
        m.put(sp + 12, k == 8 ? 0 : input);
        m.put(sp + 16, k == 23 ? 0 : input + 16);
        m.put(rows + 44, parent);
        m.put(unit, 0x34560001);
        m.put(unit + 0x346, 0x400, 2);
        m.put(unit + 0x14, vehicle ? 3 : none);
        m.put(unit + 0x1fc, k == 22 ? 0xffff : k == 21 ? 0xfffe : 1, 2);
        m.put(unit + 0x12c, k == 6 || k == 7 ? 0x70730001 : none);
        m.put(unit + 0x13c, player ? 2 : none);
        m.put(parent, 0x32450001);
        m.put(action + 13, k == 24, 1);
        m.put(action + 14, k == 26 ? 5 : k == 7 ? 0xfc : 1, 1);
        m.put(action + 15, k == 27 ? 0x80 : 4, 1);
        m.put(action + 16, k == 20 ? none : item_id);
        m.put(action + 20, rng(), 2);
        m.put(other + 4, rng());
        m.put(other + 0xc0, rng(), 1);
        m.put(other + 0x12c, rng());
        m.put(0x4f0414, tags);
        m.put(tags + 24, definition);
        m.put(definition + 0x1cc, seat);
        m.put(seat + 0xb0, 1 << 11);
        m.put(seat + 0xc0, 0x10112233);
        m.put(0x4f3cd8, rng());
        m.put(0x46a0d0, u(1.f));
        m.put(0x46a0e8, u(0.f));
        m.put(0x4ecc1c, globals);
        m.put(globals + 0x134, globals);
        m.put(0x474d10, world_up);
        const auto number = [&] {
            return k == 11 ? 0xffc00000u | (rng() & 0x7fffff) : special_float(fp_rng);
        };
        m.put(definition + 0x1b0, number());
        for (Word i = 0; i < 12; i += 4) {
            m.put(unit + 0x168 + i, number());
            m.put(other + 0x88 + i, number());
            m.put(globals + 0x60 + i, number());
            m.put(world_up + i, number());
            m.put(input + i, number());
            m.put(input + 16 + i, number());
        }
        if (k == 25) c.abi.x87_depth = 0;
        if (k == 28) m.denied_write = action + 0x10;
        if (k == 29) m.denied_write = other + 0xc0;
        if (k == 30) m.drop(definition);
    } else if (pc == 0xbb3e0) {
        const Word node = k == 16 ? none : n % 3;
        m.put(sp + 8, item_id);
        m.put(sp + 12, node);
        m.put(rows + 44, parent);
        m.put(parent + 0x14, none);
        m.put(unit + 0x14, k == 20 ? item_id : k == 21 ? 3 : none);
        m.put(unit + 0x10, rng());
        m.put(unit + 0x116, 0x300, 2);
        m.put(other + 0x14, k == 22 ? 3 : none);
        m.put(other + 0xc, k == 23 ? 5 : none);
        m.put(other + 0xaa, k == 25 ? 7 : 2, 1);
        m.put(other + 0x12c, k == 26 ? 0 : 1, 1);
        m.put(other + 0x154, k == 24 ? none : unit_id);
        m.put(other + 4, k == 2 ? 0x180 : 0x80);
        m.put(other + 0xb4, k == 14 ? 0 : none);
        m.put(other + 0xc0, k == 15 ? 0 : 0x40);
        m.put(rows + 26, 4, 1);
        m.put(rows + 27, k == 17 ? 7 : 2, 1);
        m.put(rows + 14, k == 14 ? 4 : k == 11 ? 1 : 0, 1);
        m.put(rows + 16, k == 15 ? 0xffff : 35, 2);
        m.put(0x4f3218, globals);
        m.put(globals + 0x11bc, k == 10 ? 0 : 8);
        m.put(0x4eabc4, k == 18 ? 0 : items);
        m.put(items, k == 19 ? 0 : 1, 1);
        m.put(0x474c24, rng(), 2);
        m.put(0x46a0d0, u(1.f));
        const Word matrix = unit + 0x300 + node * 0x34;
        for (Word i = 0; i < 0x34; i += 4)
            m.put(matrix + i, k == 5 ? 0xffc01100 + i : special_float(fp_rng));
        for (Word i = 0; i < 36; i += 4)
            m.put(other + 0x64 + i, k == 5 ? 0x7fc02200 + i : special_float(fp_rng));
        if (k == 6) m.put(matrix, u(1.f));
        if (k == 27) m.denied_write = other + 0x14;
        if (k == 28) m.denied_write = rows + 26;
        if (k == 29) m.drop(0x4eabc4);
    } else if (pc == 0x2e81e0) {
        c.abi.fs_base = fs;
        c.abi.gp[1] = unit;
        m.put(fs, rng());
        m.put(sp + 4, output);
        m.put(sp + 8, input);
        m.put(sp + 12, output + 0x10);
        m.put(output, 0);
        m.put(0x46a0e8, u(0.f));
        m.put(0x46a0d0, u(1.f));
        m.put(0x41c4ec, u(.00001f));
        m.put(unit + 12, u(1.f));
        for (Word i = 0; i < 16; i += 4) {
            m.put(0x41c500 + i, u(1.f));
            m.put(unit + 16 + i, 0);
            m.put(unit + 32 + i, 0);
            m.put(input + i, 0);
            m.put(input + 16 + i, 0);
        }
        const Word x = k >= 3 && k <= 5 ? u(5.f) : k == 14 ? u(-1.f) : u(2.f);
        m.put(unit + 32, k == 13 ? 0 : u(4.f));
        m.put(input, x);
        m.put(input + 4, k == 9 ? u(.25f) : u(3.f));
        m.put(input + 16, x);
        m.put(input + 20, u(-1.f));
        if (k >= 20 && k <= 23) {
            for (Word i = 0; i < 32; i += 4) {
                m.put(input + i, special_float(fp_rng));
                m.put(unit + 16 + i, special_float(fp_rng));
            }
        }
        if (k != 24) c.reciprocal_sqrt = [k](Word bits) {
            if (k == 25) throw std::runtime_error("Estimate interrupted");
            if (k == 26) return 0xffc76543u;
            if (k == 27) _mm_setcsr(_mm_getcsr() | 0x20);
            return u(_mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(f(bits)))));
        };
        if (k == 15 || k == 16 || k == 17) c.abi.x87_depth = k - 9;
        if (k == 18) m.denied_write = fs;
        if (k == 19) { m.denied_write = fs; m.writes_before_denial = 1; }
        if (k == 28) m.denied_write = output + 0x18;
        if (k == 29) m.drop(0x41c500);
        if (k == 30) m.drop(fs);
    } else if (pc == 0x10eab0) {
        const Word row = globals + 0xe8;
        c.abi.gp[3] = k == 16 ? unit + 0x8c : output + 0x40;
        m.put(sp + 8, k == 15 ? row + 0x24 : output);
        m.put(sp + 12, k != 5);
        m.put(output, 0);
        m.put(unit + 0xc0, k == 7 ? 0 : 4, 1);
        m.put(unit + 0x14, k == 12 ? 3 : none);
        m.put(unit + 0xb8, item_id);
        m.put(other, 0x33440001);
        m.put(other + 0xb4, k == 13 ? none : 3);
        m.put(0x51daf0, globals);
        m.put(globals + 0x1d80, k == 8 ? 0 : k == 18 ? none : k == 19 ? 33 : 2);
        m.put(globals + 0x1d00, 3);
        m.put(globals + 0x1d04, k == 9 ? 3 : item_id);
        m.put(row + 0xe4, k != 10, 1);
        m.put(row + 0xe5, k != 11, 1);
        m.put(0x4f0414, tags);
        m.put(tags + 24, definition);
        m.put(definition + 2, k == 6 || k == 16 ? 0 : 0x80, 1);
        m.put(0x52be5c, parent);
        m.put(parent + 0x44, seat);
        m.put(0x51df54, items);
        m.put(items + 2, rng(), 2);
        m.put(0x46a0dc, special_float(fp_rng));
        const auto number = [&] {
            return k == 1 ? 0xffc00000u | (rng() & 0x7fffff) : special_float(fp_rng);
        };
        for (Word i = 0; i < 12; i += 4) {
            m.put(input + i, number());
            m.put(unit + 0x88 + i, number());
        }
        for (Word i = 0; i < 0x48; i += 4) m.put(row + i, number());
        if (k == 24) m.denied_write = unit + 0x8c;
        if (k == 25) m.denied_write = output;
        if (k == 26) m.drop(tags);
        if (k == 27) m.drop(input);
        if (k == 28) m.drop(globals);
        if (k == 29) m.drop(output);
        if (k == 30) m.drop(parent);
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
    check(0xe9c80, owner_e9c80::original::run_e9c80, owner_e9c80::candidate::run_e9c80,
          cases, reference, fixture, trace_target, 32);
    check(0xe9e50, owner_e9e50::original::run_e9e50, owner_e9e50::candidate::run_e9e50,
          cases, reference, fixture, trace_target, 32);
    check(0xbb3e0, owner_bb3e0::original::run_bb3e0, owner_bb3e0::candidate::run_bb3e0,
          cases, reference, fixture, trace_target, 32, false, required_owner);
    check(0x2e81e0, owner_2e81e0::original::run_2e81e0, owner_2e81e0::candidate::run_2e81e0,
          cases, reference, fixture, trace_target, 32);
    check(0x10eab0, owner_10eab0::original::run_10eab0, owner_10eab0::candidate::run_10eab0,
          cases, reference, fixture, trace_target, 32);
    return report(63, reference) ? 0 : 1;
}
