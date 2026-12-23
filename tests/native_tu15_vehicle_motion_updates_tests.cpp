#include "native_tu15_observed_frame_cases.hpp"
#include "physics/vehicles/native_tu15_vehicle_motion_updates.hpp"

namespace {
using namespace frame_misc_harness;
using halo2::physics_vehicle_motion_detail::MotionState;
using Word = std::uint32_t;
constexpr Word stack = 0x60080100, table = 0x62000000, component = 0x63000000;
constexpr Word body = 0x64000200, motion = 0x65000000, transform = 0x66000ffc;
constexpr Word bounds = 0x67000ff0, output = 0x68000ff0, shapes = 0x69000000;
std::set<Word> covered;

void child(MotionState& s, Word target, Word bytes, Word pop, Word site = 0) {
    auto hash = mix(entry_hash(s, target), site);
    for (Word i = 0; i <= bytes; i += 4) hash = mix(hash, r(s.memory, s.gp[4] + i));
    log_call(hash);
    if (policy == ~0u) throw std::runtime_error("Motion child fault");
    s.gp[0] = policy;
    s.gp[1] ^= policy;
    s.gp[2] = ~policy;
    s.gp[4] += pop + 4;
}
void run_1d1c00(MotionState& s) { child(s, 0x1d64c0, 20, 0); }
void run_1441d0(MotionState& s) { child(s, 0x145560, 4, 4); }
void run_f2b80(MotionState& s) {
    child(s, 0xf3aa0, 8, 8);
    s.xmm[0] = _mm_set_ss(policy & 1 ? 0.0f : 2.0f);
}
void run_30bd0(MotionState& s) {
    child(s, 0x30bd0, 0, 0);
    s.xmm[0] = _mm_set_ss(policy % 11 ? 2.0f : 0.0f);
}
void dispatch(MotionState& s, Word target, Word site, bool tail) {
    if (!tail && target == 0xbc200) return child(s, target, 4, 4, site);
    if (!tail && (target == 0xf8850 || target == 0xf85c0)) return child(s, target, 4, 4, site);
    if (tail != (target == 0x31fb60) || (target != 0x31fb60 && target != 0x31c7a0 && target != 0x324be0))
        throw std::logic_error("Unexpected motion child");
    child(s, target, 4, 4, site);
}

#include "observed.inc"

template<Word Site> Word setup(Case& c, std::mt19937& rng, Word n) {
    const Word sp = stack + (n & 15u);
    random_abi(rng, c, sp);
    c.full_observation = true;
    c.policy = n >= 128 && n % 17 == 3 ? ~0u : n;
    c.on_observed_instruction = [](Word pc) { covered.insert(pc); };
    auto& g = c.abi.gp;
    auto& m = c.memory;
    constexpr Word scalars[]{0, 0x80000000, 1, 0x7f800001, 0x7fc00040, 0x7f800000,
                             0xff800000, 0x3e800000, 0x3f800000, 0x80800000, 0x7f7fffff};
    const auto scalar = [&]() -> Word {return n % 5 ? scalars[rng() % std::size(scalars)] : Word(rng());};
    const auto fill = [&](Word base, Word size) {
        for (Word i = 0; i < size; i += 4) m.put(base + i, scalar());
    };
    fill(stack - 224, 304);
    fill(output, 80);
    m.put(0x46a0d0, 0x3f800000);
    m.put(0x46a0cc, 0x3f000000);
    Word missing = sp;
    if constexpr (Site == 0xf2f17) {
        // F3E07 always has signed BL >= 1 on entry from F3DEA. Exercise
        // the lower clamp in the pinned F3E37 suffix independently.
        g[3] = n % 3 ? ~0u : rng();
        g[2] = component;
        m.put(component + 0x268, rng());
        missing = component + 0x268;
    } else if constexpr (Site == 0xf2d80 || Site == 0xf2f90) {
        constexpr Word meta = shapes + 0x200, handle = 0x12340001;
        constexpr Word one = 0x3f800000, half = 0x3f000000;
        constexpr Word speed[]{half, 0, one, 0x40000000, 0xbf800000};
        g[0] = handle;
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, shapes);
        m.put(shapes + 20, body);
        m.put(body, 0x6aab0003);
        m.put(0x4f0414, component);
        m.put(component + 56, meta);
        m.put(0x51df54, motion);
        m.put(motion + 2, n & 1 ? 30 : 0, 2);
        m.put(motion + 4, n % 9 ? 0x3d088889 : scalar());
        m.put(meta + 0x1f0, n % 10 ? 1 : rng(), 2);
        m.put(meta + 0x260, n % 7 ? one : scalar());
        m.put(meta + 0x264, n % 8 ? one : scalar());
        m.put(meta + 0x268, n % 3 ? 7 : 2);
        m.put(meta + 0x26c, transform);
        m.put(0x46a180, 0x3e800000);
        m.put(0x46a130, 0x3e800000);
        m.put(0x46a0d4, 0);
        m.put(0x449fd4, one);
        m.put(0x46a790, n % 9 ? one : scalar());
        m.put(0x46a12c, half);
        m.put(0x46a35c, one);
        m.put(0x46a2bc, scalar());
        m.put(body + 0x148, n % 7 ? 0 : 2, 1);
        m.put(body + 0x248, n % 3 ? ~0u : rng());
        m.put(body + 0x378, n % 7 ? speed[n % 5] : scalar());
        m.put(body + 0x37c, scalar());
        m.put(body + 0x380, n % 7 ? speed[(n / 3) % 5] : scalar());
        m.put(body + 0x384, n % 6 ? 0 : rng(), 1);
        const Word gear = n % 11 == 4 ? ~0u : n % 4;
        const Word row = transform + gear * 68;
        m.put(body + 0x38b, gear, 1);
        m.put(body + 0x38c, n % 4 ? 0xfe : 1, 1);
        m.put(body + 0x385, n % 3 == 1 ? 1 : (n % 3 == 2 ? 15 : 0), 1);
        for (Word i = 0; i < 3; ++i) m.put(body + 0x386 + i, n % 2 ? 255 : rng(), 1);
        m.put(row + 0x30, n % 4 ? 0 : scalar());
        m.put(row + 0x34, n % 6 ? 0 : scalar());
        m.put(row + 0x38, scalar());
        m.put(row + 0x3c, n % 3 ? 0 : scalar());
        m.put(row + 0x40, n % 4 ? one : scalar());
        if constexpr (Site == 0xf2d80) {
            m.put(sp + 4, n % 7 == 2 ? 0xbf800000 : n % 4 == 1 ? 0 : one);
        } else {
            m.put(sp + 4, handle);
            m.put(sp + 8, scalar());
            m.put(sp + 12, n % 5 == 2 ? 0xfffe : n % 5 == 1 ? 0 : gear, 2);
        }
        missing = n % 2 ? body + 0x378 : meta + 0x264;
    } else if constexpr (Site == 0xf32c0 || Site == 0xf73b0 || Site == 0xf2b30 ||
                  Site == 0xf7440 || Site == 0xf7520 || Site == 0xf7230) {
        constexpr Word meta = shapes + 0x200;
        constexpr Word handle = 0x12340001;
        g[0] = handle;
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, shapes);
        m.put(shapes + 20, body);
        m.put(body, 0x6aab0003);
        m.put(0x4f0414, component);
        m.put(component + 56, meta);
        m.put(0x51df54, motion);
        m.put(motion + 2, n % 7 ? 30 : rng(), 2);
        m.put(motion + 4, n % 3 ? 0x3d088889 : scalar());
        m.put(body + 0x384, n % 4 == 0 ? 0 : n % 4 == 1 ? 0xff : rng(), 1);
        m.put(body + 0x148, n % 7 == 0 ? 2 : 0, 1);
        if constexpr (Site == 0xf32c0) {
            g[2] = transform;
            m.put(transform + 0x70, rng());
            m.put(transform + 4, meta);
            m.put(meta + 0x44, rng() % 7 - 1);
            for (Word i = 0; i < 5; ++i) m.put(transform + 0xb90 + i * 216, rng() % 3 == 0, 1);
            missing = n & 1 ? transform + 0x70 : meta + 0x44;
        } else if constexpr (Site == 0xf2b30) {
            g[1] = handle;
            g[0] = n % 3 ? rng() : ~0u;
            m.put(meta + 0x26c, transform);
            missing = transform + Word(std::bit_cast<std::int16_t>(std::uint16_t(g[0]))) * 68 + 56;
            m.put(missing, scalar());
        } else {
            fill(body + 0x70, 12);
            fill(body + 0x88, 12);
            fill(body + 0x1b0, 12);
            m.put(meta + 0x1f0, n % 3 ? 1 : rng(), 2);
            m.put(meta + 0x2f0, n % 4 ? n % 6 : rng());
            m.put(body + 0x38e, n % 4 ? (1u << (n % 6)) - 1 : rng(), 2);
            m.put(body + 0x34a, n % 4 == 0 ? 127 : rng(), 1);
            m.put(body + 0x248, n % 3 ? ~0u : rng());
            m.put(0x46a180, n % 3 ? 0x3f000000 : scalar());
            m.put(0x46a454, scalar());
            m.put(0x46a450, scalar());
            m.put(0x46a0e8, 0);
            m.put(0x46a330, n % 4 ? 0x3f000000 : scalar());
            m.put(0x46a198, n % 5 ? 0x40000000 : scalar());
            if constexpr (Site == 0xf7230) {
                g[2] = handle;
                m.put(body + 0x1b0, n % 5 ? (n & 1 ? 0x3f800000 : 0xbf800000) : 0);
            }
            missing = n & 1 ? motion + 4 : body + 0x1b0;
        }
    } else if constexpr (Site == 0x2b3e0 || Site == 0xa8380) {
        g[0] = n % 5 ? output : sp - 4;
        m.put(0x46a0ec, n % 4 ? 0x3727c5ac : scalar());
        m.put(sp + 4, scalar());
        missing = n & 1 ? g[0] : sp + 4;
    } else if constexpr (Site == 0x1442f0 || Site == 0x143860) {
        fill(transform, 80);
        fill(bounds, 32);
        g[1] = transform;
        g[0] = n % 3 == 1 ? transform : n % 3 == 2 ? transform + 4 : output;
        g[6] = bounds;
        g[2] = n % 4 ? output : transform;
        missing = n & 1 ? transform + 8 : output;
    } else if constexpr (Site == 0xbb050 || Site == 0xf7650 || Site == 0xf8210) {
        g[Site == 0xf7650 ? 1 : 0] = 0x12340001;
        m.put(0x4ecbd0, table);
        m.put(table + 0x44, shapes);
        m.put(shapes + 20, body);
        if constexpr (Site == 0xbb050) {
            fill(body + 0x64, 36);
            m.put(body + 0x14, n & 1 ? ~0u : 0x12340002);
            m.put(body + 0x18, rng(), 1);
            m.put(shapes + 32, motion);
            m.put(motion + 0x116, rng(), 2);
            m.put(sp + 4, n % 3 ? output : body + 0x64);
            missing = n & 1 ? body + 0x14 : motion + 0x116;
        } else {
            constexpr Word meta = shapes + 0x200, rows = component + 0x100;
            m.put(body, 0xccaa0003u);
            m.put(0x4f0414, component);
            m.put(component + 56, meta);
            m.put(meta + 0x1f0, n % 4 == 3 ? rng() : 3 + n % 4, 2);
            m.put(0x46a44c, scalar());
            for (Word i : {0x34b, 0x34c, 0x34f})
                m.put(body + i, n % 7 == 1 ? 0xff : rng(), 1);
            m.put(body + 0x84, n & 1 ? 0xbf800000 : scalar());
            m.put(body + 0xb4, n % 3 ? ~0u : 0x43210001);
            m.put(0x52be5c, motion);
            m.put(motion + 0x44, rows);
            m.put(rows + 0xa0 + 0x8c, n & 1);
            m.put(meta + 0x2e8, rng() % 7 - 1);
            m.put(meta + 0x2f0, rng() % 7 - 1);
            m.put(sp + 4, transform);
            for (Word i = 0; i < 5; ++i) {
                m.put(transform + 0x110 + i * 168, rng() % 4 == 1, 1);
                m.put(transform + 0xb90 + i * 216, rng() % 4 == 1, 1);
            }
            missing = n & 1 ? meta + 0x1f0 : body + 0xb4;
        }
    } else if constexpr (Site == 0x1d3580 || Site == 0x1d34b0) {
        fill(transform, 52);
        fill(bounds, 32);
        g[6] = component;
        g[0] = Site == 0x1d3580 ? bounds : transform;
        g[1] = Site == 0x1d3580 ? transform : component;
        m.put(component + 0x98, n % 5 ? motion : 0);
        m.put(component + 0x9c, n % 7 ? motion : 0);
        fill(motion + 0x60, 32);
        if (n % 8 == 5) g[0] = stack - 64;
        missing = n & 1 ? transform + (n % 13) * 4 : component + (Site == 0x1d3580 ? 0x9c : 0x98);
    } else if constexpr (Site == 0x3115f0) {
        g[1] = output - 0x60;
        m.put(sp + 4, n % 3 == 1 ? output - 16 : bounds);
        fill(bounds, 32);
        fill(output - 16, 32);
        missing = n & 1 ? output : bounds + 16;
    } else if constexpr (Site == 0x1d4510 || Site == 0x1d45a0) {
        g[0] = n % 2 ? rng() : n;
        g[1] = component;
        g[6] = n % 3 == 1 ? stack - 48 : output;
        m.put(component + 0x70, shapes - 96 * g[0]);
        m.put(shapes + 0x40, body);
        m.put(body + 0x3c, motion);
        m.put(motion, table);
        m.put(motion + 0x2c, scalar());
        // With an unchanged FP environment both UCOMISS results agree.
        // A literal instruction observer may switch DAZ before the second
        // test, exposing the otherwise unreachable zero return at 1D8EA1.
        if constexpr (Site == 0x1d45a0) if (n % 37 == 12) {
            c.mxcsr = 0x1f80;
            m.put(motion + 0x2c, 1);
            c.on_observed_instruction = [](Word pc) {
                covered.insert(pc);
                if (pc == 0x1d45d8) _mm_setcsr(_mm_getcsr() | 0x40u);
            };
        }
        m.put(table + 0x24, 0x324be0);
        missing = n % 2 ? shapes : body;
    } else {
        g[1] = motion;
        fill(motion + 0xe0, 48);
        m.put(sp + 4, n % 4 ? output : motion + 0xe0);
        missing = n & 1 ? motion + 0xe0 : output + 16;
    }
    return n % 3 ? missing : sp;
}
} // namespace

int main(int argc,char **argv) {
    if(argc!=2)return 1;
    const auto count=std::stoul(argv[1]);
    Totals totals;
    unsigned sites{};
    sites += exercise_observed(count, totals, false, run_143860, update_143860, setup<0x143860>, 0x143860);
    sites += exercise_observed(count, totals, false, run_321070, update_321070, setup<0x321070>, 0x321070);
    sites += exercise_observed(count, totals, false, run_1d3580, update_1d3580, setup<0x1d3580>, 0x1d3580);
    sites += exercise_observed(count, totals, false, run_1d34b0, update_1d34b0, setup<0x1d34b0>, 0x1d34b0);
    sites += exercise_observed(count, totals, false, run_1d4510, update_1d4510, setup<0x1d4510>, 0x1d4510);
    sites += exercise_observed(count, totals, false, run_1d45a0, update_1d45a0, setup<0x1d45a0>, 0x1d45a0);
    sites += exercise_observed(count, totals, false, run_3115f0, update_3115f0, setup<0x3115f0>, 0x3115f0);
    sites += exercise_observed(count, totals, false, run_3210d0, update_3210d0, setup<0x3210d0>, 0x3210d0);
    sites += exercise_observed(count, totals, false, run_2b3e0, update_2b3e0, setup<0x2b3e0>, 0x2b3e0);
    sites += exercise_observed(count, totals, false, run_a8380, update_a8380, setup<0xa8380>, 0xa8380);
    sites += exercise_observed(count, totals, false, run_1442f0, update_1442f0, setup<0x1442f0>, 0x1442f0);
    sites += exercise_observed(count, totals, false, run_bb050, update_bb050, setup<0xbb050>, 0xbb050);
    sites += exercise_observed(count, totals, false, run_f7650, update_f7650, setup<0xf7650>, 0xf7650);
    sites += exercise_observed(count, totals, false, run_f8210, update_f8210, setup<0xf8210>, 0xf8210);
    sites += exercise_observed(count, totals, false, run_f32c0, update_f32c0, setup<0xf32c0>, 0xf32c0);
    sites += exercise_observed(count, totals, false, run_f73b0, update_f73b0, setup<0xf73b0>, 0xf73b0);
    sites += exercise_observed(count, totals, false, run_f2b30, update_f2b30, setup<0xf2b30>, 0xf2b30);
    sites += exercise_observed(count, totals, false, run_f7440, update_f7440, setup<0xf7440>, 0xf7440);
    sites += exercise_observed(count, totals, false, run_f7520, update_f7520, setup<0xf7520>, 0xf7520);
    sites += exercise_observed(count, totals, false, run_f7230, update_f7230, setup<0xf7230>, 0xf7230);
    sites += exercise_observed(count, totals, false, run_f2d80, update_f2d80, setup<0xf2d80>, 0xf2d80);
    sites += exercise_observed(count, totals, false, run_f2f90, update_f2f90, setup<0xf2f90>, 0xf2f90);
    const auto entry_sites = unsigned(covered.size());
    sites += exercise_observed(count, totals, false, run_f2f17, update_f2f17, setup<0xf2f17>, 0xf2f17);
    if (sites < covered.size()) return 2;
    std::printf("{\"compared\":%llu,\"sites\":%u,\"entry_sites\":%u,\"faults\":%llu,"
                "\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, unsigned(covered.size()), entry_sites,
                (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
