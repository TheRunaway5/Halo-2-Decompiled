#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_pose_motion.hpp"
#include "physics/runtime/native_tu15_live_object_updates.hpp"
#include "gameplay/weapons/native_tu15_projectile_normalize_vector.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080800u, first = 0x61000000u, second = 0x62000000u;

constexpr Word current = 0x63000000u, goal = 0x64000000u, basis = 0x65000000u;
constexpr Word angular = 0x66000000u, bounds = 0x67000000u;

void run_c9c30(WorldState &s) {
    halo2::native_live_object::Update<WorldState>{{s}}.sample_curve();
}
void run_30bd0(WorldState &s) {
    const bool replace_saved_dot = policy == 65 && s.gp[0] == angular;
    halo2::native_tu15_projectile_normalize_vector::normalize<true>(s);
    // A synthetic child mutation drives the lower clamp on the second
    // read. The first clamp otherwise excludes it. No fabricated store PC.
    if (replace_saved_dot) {
        const Word value = u(-2.f);
        s.memory.write(s.gp[4]+8,std::as_bytes(std::span{&value,1}));
    }
}
void run_32ccd8(WorldState &s) {
    // Isolate the CRT boundary. Check the complete incoming state and
    // pass a controlled return angle to both continuations.
    log_call(mix(entry_hash(s,0x32ccd8),r(s.memory,s.gp[4],4)));
    if (policy == ~0u) throw std::runtime_error("Stopped at CRT child");
    s.pop();
    s.fp.st(0) = policy&1 ? 0.0L : 1.0L;
    s.gp[0] ^= policy;
}

#include "observed.inc"

void initialize(Case &c,std::mt19937 &rng,Word top) {
    random_abi(rng,c,top);
    c.full_observation = true;
    c.on_observed_instruction = [](Word pc) {
        if (pc == 0xc98bf) log_call(pc); // Actual sign reversal, including its complete inner frame.
    };
    auto &m = c.memory;
    for (Word i = stack-512; i < stack+128; i += 4) m.put(i,rng());
    m.put(0x46a0cc,0x3f000000);
    m.put(0x46a0d0,0x3f800000);
    m.put(0x46a0dc,0xbf800000);
    m.put(0x46a0ec,0x38d1b717);
    m.put(0x46a11c,0x40000000);
    m.put(0x46a120,0x40800000);
    m.put(0x46a180,0x3a83126f);
    for (const Word p : {first,second})
        for (Word i = 0; i < 64; i += 4) m.put(p+i,rng());
}

Word plan(Case &c,std::mt19937 &rng,Word n) {
    const Word top = stack+n%16;
    initialize(c,rng,top);
    auto &m = c.memory;
    // displacement, velocity, velocity limit, acceleration
    constexpr float cases[][4] = {
        {0,0,0,1},{-2,1,0,1},{1,-1,2,1},{2,1,1,1},{1.25f,-2,1,1},
        {8,-1,2,1},{8,0,2,1},{0,1,1,1},{2,-1,0,0},{2,-1,0,-1},
        {-1,-1,1,3},{2,1,0.5f,1},{0.001f,0,1,1},{2,0,0,1},
        {1,-1,0,1},{1,-2,0,1},{-4,0,-1,0},{4,0,1,-1},{-1,-2,0,-1}
    };
    for (Word i = 0; i < 4; ++i)
        m.put(top+4+4*i,n < 128 ? u(cases[n%std::size(cases)][i]) : Word(rng()));
    m.put(top+20,first+n%4);
    return n%2 ? 0x46a0cc : first;
}

Word synchronize(Case &c,std::mt19937 &rng,Word n) {
    const Word top = stack+n%16;
    initialize(c,rng,top);
    auto &m = c.memory;
    c.abi.gp[0] = n%2 ? first : second;
    c.abi.gp[1] = n%2 ? second : first;
    m.put(top+4,n < 128 ? u(n%8 == 2 ? -1.f : 1.f) : Word(rng()));
    for (Word p : {first,second}) {
        m.put(p,Word((n%16 == 10 && p == first) || (n%16 == 11 && p == second)),1);
        if (n >= 128) continue;
        const float start = n%16 < 2 ? 3.f : 0.125f;
        m.put(p+8,u(n%16 == 4 || n%16 == 5 ? start : n%16 == 8 ? -4.f : 0.f));
        m.put(p+12,u(-1.f));
        m.put(p+16,u(p == first ? start : n%16 == 9 ? 1024.f : 4.f));
        m.put(p+20,u(n%8 == 3 ? 2.f : 0.f));
        m.put(p+28,u(n%16 == 6 || n%16 == 7 ? 0.125f : 1.f));
    }
    return n%3 == 0 ? first : n%3 == 1 ? second : 0x46a0cc;
}

Word direction(Case &c,std::mt19937 &rng,Word n) {
    const Word top = stack+n%16;
    initialize(c,rng,top);
    c.policy = n>=128 && n%53==0 ? ~0u : n;
    auto &m = c.memory;
    auto &g = c.abi.gp;
    m.put(0x44923c,0x40c90fdb);
    m.put(0x46a2ec,0x40490fdb);
    m.put(0x46a30c,0xb8d1b717);
    m.put(0x46a488,0xc0490fdb);
    m.put(0x474d04,0x44abec);
    for (Word i = 0; i < 12; i += 4) m.put(0x44abec+i,0);
    g[0] = goal;
    g[6] = n%2 ? basis : 0;
    g[7] = current;
    m.put(top+4,u(n%8 == 2 ? 0.f : n%8 == 3 ? 2.f : 0.033333335f));
    m.put(top+8,angular);
    m.put(top+12,bounds);
    m.put(top+16,u(n%8 == 1 ? 0.5f : 4.f));
    m.put(top+20,u(2.f));
    for (Word i = 0; i < 9; ++i) m.put(basis+4+i*4,u(i%4==0 ? 1.f : 0.f));
    constexpr float vectors[][3] = {{1,0,0},{0,1,0},{0,-1,0},{-1,0,0},
                                     {0,0,-1},{0,0,1},{-1,-0.5f,1},{0,0,0}};
    for (Word i = 0; i < 3; ++i) {
        m.put(current+4*i,u(vectors[n%8][i]));
        m.put(goal+4*i,u(vectors[(n/4)%8][i]));
        m.put(angular+4*i,u(n%3 == 0 ? 0.f : vectors[(n/3)%8][i]));
    }
    constexpr float limits[][4] = {{-3.141593f,3.141593f,-1.57f,1.57f},
        {-0.2f,0.2f,-0.3f,0.3f},{0.f,6.283186f,-2.f,2.f},{-6.283186f,0.f,0.f,0.f}};
    for (Word i = 0; i < 4; ++i) m.put(bounds+4*i,u(limits[n/8%4][i]));
    if (n == 24 || n == 26) {
        m.put(goal,0);
        m.put(goal+4,u(n == 24 ? 1.f : 0.f));
        m.put(goal+8,u(n == 26 ? -1.f : 0.f));
    }
    if (n == 1) {
        // Upward rounding nudges the unbounded dot product above one.
        c.mxcsr = 0x5f80;
        m.put(top+4,0x35900000);
    }
    // The synthetic memory observer clears the spilled length, leaving
    // the extended input to the preceding tolerance check nonzero.
    if (n == 116) m.write_clear_dword_addr = top-124;
    if (n < 128) c.abi.x87_depth = 0;
    else {
        for (Word i = 0; i < 3; ++i) {
            m.put(current+4*i,rng());
            m.put(goal+4*i,rng());
            m.put(angular+4*i,rng());
        }
        for (Word i = 0; i < 4; ++i) m.put(bounds+4*i,rng());
        for (Word i = 0; i < 9; ++i) m.put(basis+4+i*4,rng());
        m.put(top+4,rng());
        m.put(top+16,rng());
        m.put(top+20,rng());
    }
    constexpr Word missing[] = {basis,angular,bounds,current,goal,0x474d04,0x46a0d0};
    return missing[n%std::size(missing)];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count, totals, true, live::run_c97e0, live::update_c97e0,
                      plan, 0xc97e0, {}, &sites);
    exercise_observed(count, totals, true, live::run_c9ab0, live::update_c9ab0,
                      synchronize, 0xc9ab0, {}, &sites);
    exercise_observed(count, totals, true, live::run_c9d20, live::update_c9d20,
                      direction, 0xc9d20, {}, &sites);
    exercise_observed(count, totals, true, live::original_direction, live::literal_direction,
                      direction, 0xc9d20, {}, &sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, unsigned(sites.size()), (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
