#include "native_tu15_update_query_harness.hpp"
#include "physics/runtime/native_tu15_update_motion.hpp"

using namespace update_query_harness;
namespace {
constexpr Word stack = 0x22000d00, component = 0x21010130, record = 0x21020240, rows = 0x21030350,
    motion = 0x21040460, callback = 0x21050570, listener = 0x21060680, table = 0x21070790,
    result = 0x210808a0, marker = 0x210909b0, animation = 0x210a0c00, first = 0x210b0b10, second = 0x210c0d10;
constexpr Word kind = 0x400001, select_listener = 0x400002, notify_listener = 0x400003;

// Lookups share their complete installed bodies when they call one another.
// Only children outside this group use the boundary adapters below.
void child(WorldState &s, Word target) {
    const Word ret = r(s.memory, s.gp[4]);
    const Word args = target == 0xbad60 ? 12 : target == 0x148e20 ? 8 : target == 0x16c620 ? 24 :
                      target == 0x179230 || target == 0x178e30 ? 4 :
                      target == 0x1d37d0 ? 8 : target == 0x1d46a0 ? 24 : target == 0x1e3f30 ? 32 :
                      target == 0xe9e50 ? 16 : target == 0xe8e10 || target == 0xe9c80 ? 4 : 0;
    const Word k = policy % 32;
    auto hash = mix(entry_hash(s, target), ret);
    for (Word i = 4; i <= (target == notify_listener ? 16 : args); i += 4)
        hash = mix(hash, r(s.memory, s.gp[4] + i));
    log_call(hash);
    w(s.memory, s.observe, ret, marker, 4, target);
    if (k == 31) throw std::runtime_error("Motion child rejected");
    switch (target) {
    case kind: s.gp[0] = k; break;
    case select_listener:
        if (k == 1 || k == 4) w(s.memory, s.observe, target, s.gp[6], 4, listener + 16);
        s.gp[0] = 3;
        break;
    case notify_listener:
        if (k == 1 || k == 6) w(s.memory, s.observe, target, component + 0xc0, 4, rows + 0x100);
        s.gp[0] = 9;
        break;
    case 0x1d37d0: {
        const Word output = r(s.memory, s.gp[4] + 4);
        w(s.memory, s.observe, target, output + 4, 4, k == 3 ? 0xffff0021 : 0x61600010);
        s.gp[0] = k % 2 == 0;
        break;
    }
    case 0x1d46a0:
        w(s.memory, s.observe, target, r(s.memory, s.gp[4] + 24), 4, 0x3a310007);
        s.gp[0] = k % 3 != 0;
        break;
    case 0x1e3f30:
        s.gp[0] = r(s.memory, s.gp[4] + 8);
        w(s.memory, s.observe, target, s.gp[0], 4, k ? 0x12120009 : 0xffffffff);
        break;
    case 0xb8780:
        s.gp[0] = s.gp[1] == animation ? first : second;
        if ((k == 22 && ret == 0x1d5bae) || (k == 25 && ret == 0x1d5bd8)) s.gp[0] = 0;
        break;
    case 0xb8760: s.gp[0] = k != 24; break;
    case 0xe9530:
        s.gp[0] = s.gp[1] == 31 ? k != 8 : s.gp[1] == k;
        break;
    case 0xe8e10:
        if (k == 10) w(s.memory, s.observe, target, record + 0x14, 4, 0xffffffff);
        break;
    case 0xe8f10: case 0xe8e50: case 0xe9c80: case 0xe9e50: break;
    case 0x111d10:
        if (root_owner == 0xea8d0)
            w(s.memory, s.observe, s.gp[7] == 0xd000021 ? 0xea91d : 0xea92d, marker, 4, target);
        w(s.memory, s.observe, target, s.gp[2], 4, k == 8 ? s.gp[7] : 1);
        s.gp[0] = k % 2 == 0;
        break;
    case 0x1cf630: case 0x212e30:
        w(s.memory, s.observe, target, s.gp[7], 4, target);
        break;
    case 0xbad60:
        for (Word i = 0; i < 2; ++i) {
            const Word p = s.gp[3] + 0x44 + i * 0x70;
            w(s.memory, s.observe, target, p, 4,
              k == 13 ? u(1.f) : k == 14 ? 0 : k == 15 ? u(-6.f) : u(-1.f));
            for (Word j = 0; j < 3; ++j)
                w(s.memory, s.observe, target, p + 0x1c + j * 4, 4, k == 24 ? 0xffca1234 : u(float(i + j + 1)));
        }
        s.gp[0] = k == 9 ? 0 : k == 10 ? 0xffff : k == 11 ? 2 : 1;
        break;
    case 0x148e20:
        for (Word i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, s.gp[0] + i * 4, 4, k == 25 ? 0xffca1234 + i : u(float(i) - 2.75f));
        break;
    case 0x16c620: {
        const Word hit = r(s.memory, s.gp[4] + 24);
        w(s.memory, s.observe, target, hit + 4, 4, k == 16 ? u(1.f) : k == 17 ? 0x7fcabbbe : u(.5f));
        for (Word i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, hit + 8 + i * 4, 4, k == 24 ? 0x7fbacdef : u(float(i) - 1.875f));
        s.gp[0] = k != 12;
        break;
    }
    case 0x122b60:
        if (k == 23) w(s.memory, s.observe, target, s.gp[0], 4, 0xffcaabab);
        break;
    case 0x179230: {
        const Word normal = r(s.memory, s.gp[4] + 4);
        for (Word i = 0; i < 3; ++i)
            w(s.memory, s.observe, target, normal + i * 4, 4, k == 25 ? 0x7fbacdef + i : u(float(i) * .25f));
        break;
    }
    case 0x178e30: {
        const Word packet = r(s.memory, s.gp[4] + 4);
        for (Word i = 0; i < 96; i += 4) hash = mix(hash, r(s.memory, packet + i));
        log_call(hash);
        s.gp[0] = 3;
        break;
    }
    case 0x24570:
        if (ret == 0x1d5c16) {
            constexpr long double lengths[]{-1.L, 2.L, 4.L, 12.L};
            s.fp.push(lengths[k % 4]);
        } else if (ret == 0x1d5c30) s.fp.push(8.L);
        else s.fp.push(k == 13 ? 12.L : 2.L);
        break;
    default: throw std::runtime_error("Unknown motion child");
    }
    s.gp[1] = ret;
    s.gp[2] = s.flags.logic(target, 4);
    s.gp[4] += args + 4;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail route");
    log_call(mix(site, target));
    child(s, target);
}

#include "update_queries.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word weight_sites[]{0x1d5bae, 0x1d5bc9, 0x1d5bd8, 0x1d5be7, 0x1d5c0d, 0x1d5c16,
        0x1d5c2b, 0x1d5c30, 0x1d5c53, 0x1d5c64, 0x1d5c69, 0x1d5cc3, 0x1d5cd8};
    constexpr Word variant_sites[]{0x1d44c8, 0x1d449d, 0x1d44f7};
    constexpr Word attachment_sites[]{0xd31b1, 0xd31c6, 0xd31d2, 0xd31e2, 0xd31f2, 0xd3201, 0xd3236, 0xd324f};
    constexpr Word timer_sites[]{0xea91d, 0xea92d, 0xea94c, 0xea95f};
    constexpr Word ground_sites[]{0xf88df, 0xf8924, 0xf8968, 0xf8a39, 0xf8a58, 0xf8bae};
    switch (pc) {
    case 0xf8850: return n < std::size(ground_sites) ? ground_sites[n] : 0;
    case 0xd3150: return n < std::size(attachment_sites) ? attachment_sites[n] : 0;
    case 0xea8d0: return n < std::size(timer_sites) ? timer_sites[n] : 0;
    case 0x116720: return n == 0 ? 0x11676e : 0;
    case 0x1d5b50: return n < std::size(weight_sites) ? weight_sites[n] : 0;
    case 0x1d4450: return n < std::size(variant_sites) ? variant_sites[n] : 0;
    case 0x1d3c20: return n == 0 ? 0x1d3c5b : 0;
    case 0x1d3c80: return n == 0 ? 0x1d3cfc : 0;
    case 0x1d3d80: return n == 0 ? 0x1d3cfc : n == 1 ? 0x1d3c5b : 0;
    case 0x315990: return n == 0 ? 0x3159c3 : n == 1 ? 0x3159e3 : 0;
    case 0x1d8eb0: return n == 0 ? 0x1d8ec5 : 0;
    }
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    Case c;
    const Word sp = stack + n % 16;
    random_abi(rng, c, sp);
    c.policy = n;
    const Word k = n % 32;
    auto &m = c.memory;
    auto &gp = c.abi.gp;
    for (Word i = 0; i < 196; i += 4) m.put(sp - 160 + i, rng());
    m.put(marker, 0);
    if (pc == 0x315990) {
        gp[1] = component;
        m.put(component + 8, record);
        m.put(record + 0xcc, callback);
        m.put(callback, table);
        m.put(component + 0xc0, rows);
        m.put(component + 0xc4, k == 2 ? 0 : k == 3 ? 0xffffffffu : 3);
        m.put(component + 0x54, k & 3);
        for (Word i = 0; i < 3; ++i) {
            m.put(rows + i * 4, listener);
            m.put(rows + 0x100 + i * 4, listener + 16);
        }
        m.put(listener, motion);
        m.put(listener + 16, motion + 12);
        m.put(motion, first);
        m.put(motion + 12, first);
        m.put(first + 0x14, select_listener);
        m.put(table + 0x218c + ((k & 3) * 32 + 3) * 4, notify_listener);
        if (k == 21) m.drop(table + 0x218c);
    } else if (pc == 0x1d8eb0) {
        gp[0] = k == 8 ? 0xffffffff : k;
        gp[1] = component;
        m.put(component + 0x70, rows);
        m.put(rows + gp[0] * 96 + 0x40, record);
        m.put(record + 0x3c, motion);
        m.put(motion, table);
        m.put(table + 0x18, kind);
        if (k == 17) m.drop(rows);
    } else if (pc == 0xf8850) {
        if (k == 22) c.abi.eflags |= 0x400;
        else c.abi.eflags &= ~0x400u;
        m.put(sp + 4, 0xdead0001);
        m.put(0x51daee, k != 6, 1);
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, rows);
        m.put(rows + 20, record);
        m.put(record, 0xbbbb0001);
        m.put(0x4f0414, listener);
        m.put(listener + 24, component);
        m.put(component + 0x2a0, k == 7 ? 0xffffffff : 5);
        m.put(record + 0x25c, k == 8 ? 0 : k == 18 ? special_float(fp_rng) : u(1.f));
        m.put(0x46a0e8, u(.01f));
        m.put(0x46a0d0, u(1.f));
        m.put(0x46a0cc, k == 19 ? special_float(fp_rng) : u(.5f));
        m.put(0x46a11c, k == 20 ? special_float(fp_rng) : u(.8f));
        m.put(0x474d1c, callback);
        m.put(0x4f3cd8, motion);
        if (k == 21) m.drop(component);
    } else if (pc == 0xd3150 || pc == 0xea8d0 || pc == 0x116720) {
        gp[0] = gp[3] = 0x55550001;
        gp[7] = 0xd000021;
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, rows);
        m.put(rows + 20, record);
        m.put(0x4f3218, component);
        m.put(component + 12, k == 11 ? 3 : 4, 1);
        m.put(record + 0x14, k == 6 || k == 7 || k == 14 ? 0xffffffff : 23);
        m.put(record + 0x1fc, k == 9 ? 0xffff : 27, 2);
        m.put(record + 0x2a0, k < 6 || k == 14 ? 0xffffffff : k == 15 ? 23 : 22);
        m.put(record + 0x2a4, 27, 2);
        m.put(record + 0x33e, 0x500, 2);
        m.put(record + 0x5a4, k == 4 ? 0xd000021 : 3);
        m.put(record + 0x5c4, k == 5 ? 0xd000021 : k == 6 ? 0x1000006c : 4);
        m.put(record + 0x346, 0x400, 2);
        m.put(record + 0x40c, k == 2 ? 2 : k == 3 ? 1 : k < 12 ? 3 : k % 5, 1);
        m.put(record + 0x40e, k < 8 ? 3 : rng(), 1);
        m.put(record + 0x40f, k < 8 ? 2 : rng(), 1);
        m.put(sp + 4, gp[0]);
        if (k == 21) m.drop(record);
    } else if (pc == 0x1d5b50) {
        gp[0] = k == 14 ? 0xffffffff : 0x22220001;
        gp[6] = animation;
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, rows);
        m.put(rows + 20, record);
        m.put(record + 0xb3, k == 15, 1);
        m.put(animation + 0x6e, k == 16, 1);
        m.put(0x47c1b4, k != 17, 1);
        m.put(animation, k == 18 ? 0xffffffff : 12);
        m.put(animation + 6, k == 19 ? 0xffff : 7, 2);
        m.put(first + 0x11, k != 23, 1);
        m.put(first + 0x14, k == 4 ? 0xffff : k == 8 ? 25 : 7, 2);
        m.put(second + 0x14, k == 26 ? 0 : k == 27 ? 0x8000 : 13, 2);
        m.put(0x46a20c, k == 20 ? special_float(fp_rng) : u(1.f));
        m.put(0x46a0d0, u(1.f));
        m.put(0x46a194, k == 28 ? special_float(fp_rng) : u(0.75f));
        m.put(0x46a178, u(0.25f));
        m.put(animation + 0x80, special_float(fp_rng));
        if (k == 29) m.drop(second);
    } else {
        gp[0] = animation;
        gp[3] = gp[6] = result;
        gp[1] = k % 3 == 0 ? 0x7000101 : k % 3 == 1 ? 0xffffffff : 0x12345;
        gp[2] = k;
        m.put(result, rng());
        m.put(animation + 0x68, k == 2 && pc != 0x1d4450 ? 0xffffffff : 0x55550001);
        m.put(animation + 0x70, 0x123);
        m.put(animation + 0x74, 0x456);
        m.put(animation + 0x78, 0x789);
        m.put(0x46a0d0, u(1.f));
        m.put(0x4f0414, table);
        m.put(table + 24, first);
        m.put(sp + 4, animation);
        m.put(sp + 8, result);
        m.put(sp + 12, k % 2 ? 0x7000101 : 0x112233);
        if (k == 13) m.drop(result);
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
    if (reference) setenv("HALO2_REFERENCE_UPDATE_MOTION", "1", 1);
    set_mode(mode, "HALO2_VERIFY_UPDATE_MOTION");
    check(0x315990, original::run_315990, candidate::run_315990, cases, reference, fixture, trace_target);
    check(0x1d8eb0, original::run_1d8eb0, candidate::run_1d8eb0, cases, reference, fixture, trace_target);
    check(0x1d5b50, original::run_1d5b50, candidate::run_1d5b50, cases, reference, fixture, trace_target, 28);
    check(0x1d3c20, original::run_1d3c20, candidate::run_1d3c20, cases, reference, fixture, trace_target);
    check(0x1d3c80, original::run_1d3c80, candidate::run_1d3c80, cases, reference, fixture, trace_target);
    check(0x1d3d80, original::run_1d3d80, candidate::run_1d3d80, cases, reference, fixture, trace_target);
    check(0x1d4450, original::run_1d4450, candidate::run_1d4450, cases, reference, fixture, trace_target);
    check(0xd3150, original::run_d3150, candidate::run_d3150, cases, reference, fixture, trace_target);
    check(0x116720, original::run_116720, candidate::run_116720, cases, reference, fixture, trace_target);
    check(0xea8d0, original::run_ea8d0, candidate::run_ea8d0, cases, reference, fixture, trace_target);
    check(0xf8850, original::run_f8850, candidate::run_f8850, cases, reference, fixture, trace_target, 16);
    return report(42, reference) ? 0 : 1;
}
