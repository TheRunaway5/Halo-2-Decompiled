#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_unit_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    auto &g = s.gp;
    const Word bytes = target == 0x179610 ? 16 :
        target == 0xb9960 || target == 0xbaf10 || target == 0xbad60 ||
        target == 0x18be50 || target == 0xe72e0 ? 12 :
        target == 0xb9b70 || target == 0xd1530 || target == 0xe7590 || target == 0xbcdf0 ? 4 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    switch (target) {
    case 0x16e6a0: g[0] = k == 4 ? none : unit_id; break;
    case 0x18be50:
        for (Word i = 0; i < 12; i += 4) log_call(mix(r(s.memory, g[0] + i), r(s.memory, g[1] + i)));
        break;
    case 0xbcdf0: g[0] = k == 10 ? 0 : owner; break;
    case 0xbad60: child.put(g[3], 0x670a); g[0] = k % 2; break;
    case 0xb9960:
        child.put(g[6], child.arg(1));
        if (k == 20) child.put(rows + 20, owner);
        break;
    case 0xb9b70: g[0] = k == 8 ? none : other_id; break;
    case 0xbaf10:
        if (k == 9) child.put(row + 0x1c, 1);
        if (k == 10) child.put(row + 0x20, output);
        break;
    case 0xd1530:
        if (k == 13) child.put(child.sp + 20, 1);
        break;
    }
    child.finish();
    if (target == 0x16e6a0) g[2] = globals;
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

void required_owner(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0xc2353 || call.target != 0xc2cb0 || call.tail)
        throw std::runtime_error("Unexpected object record callback");
    auto &sp = abi.gp[4];
    log_call(mix(call.instruction, r(m, sp + 4)));
    w(m, observe, r(m, sp), scratch, 4, call.target);
    if (policy % 32 == 21) throw std::runtime_error("Interrupted object record setup");
    if (policy % 32 == 22) w(m, observe, call.target, 0x4ecbd8, 4, 23);
    abi.gp[0] = call.target;
    sp += 8;
}

#include "unit_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_c2260[]{0xc22cc, 0xc2358};
    if (pc == 0xc2260 && n < std::size(sites_c2260)) return sites_c2260[n];
    constexpr Word sites_c1630[]{0xc1691, 0xc16c7, 0xc1722, 0xc174e, 0xc177f};
    if (pc == 0xc1630 && n < std::size(sites_c1630)) return sites_c1630[n];
    constexpr Word sites_c0790[]{0xc0867, 0xc0872, 0xc087c, 0xc08a6};
    if (pc == 0xc0790 && n < std::size(sites_c0790)) return sites_c0790[n];
    constexpr Word sites_e8f70[]{0xe8fac, 0xe8fe8, 0xe9032, 0xe9045};
    if (pc == 0xe8f70 && n < std::size(sites_e8f70)) return sites_e8f70[n];
    constexpr Word sites_e7590[]{0xe7720, 0xe7734, 0xe7749, 0xe775e};
    if (pc == 0xe7590 && n < std::size(sites_e7590)) return sites_e7590[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = g[6] = g[7] = unit_id;
    m.put(0x46a0d0, u(1.f));
    if (pc == 0xc2260) {
        m.put(0x4f3218, globals);
        m.put(globals + 8, k == 5 || k == 6 ? 3 : k % 2 ? 4 : 5);
        m.put(0x4ecbdc, globals);
        m.put(0x4ecbd8, rng());
        m.put(globals + 0x44, pool);
        m.put(pool, 0);
        m.put(tag, k == 7 || k == 8 ? 1 : 0);
        m.put(tag + 0xa4, k == 6 ? 2 : 0, 2);
        m.put(tag + 0x94, k == 7 ? none : 1);
        if (k == 13) { m.denied_write = pool + 0x112; m.writes_before_denial = 2; }
    } else if (pc == 0xc1630) {
        m.put(sp + 12, row);
        m.put(row, k == 3 || k == 11 ? 2 : k == 4 || k == 12 ? 3 : 1, 2);
        m.put(row + 4, k == 11 || k == 13 ? none : other_id);
        m.put(row + 12, k % 2, 1);
        m.put(row + 16, k == 7 ? none : k == 8 ? 0x600008a : owner_id);
        m.put(unit + 0xaa, k == 9 ? 5 : 1, 1);
        m.put(rows + 15, k == 12 ? 2 : 0, 1);
        m.put(owner + 0x13c, k == 6 ? 7 : none);
        m.put(0x474ce8, input);
        m.put(0x474d08, output);
        for (Word i = 0; i < 12; i += 4) {
            m.put(input + i, rng());
            m.put(output + i, rng());
        }
    } else if (pc == 0xc0790) {
        m.put(unit + 0xb1, k == 4 ? 0xff : k == 5 ? 0xfe : 0, 1);
        m.put(tag + 0x38, other_id);
        m.put(other_tag + 0x54, row);
        m.put(row + 0x1c, k == 6 ? none : k == 7 ? 0 : 3);
        m.put(row + 0x20, input);
        m.put(other + 4, rng());
        for (Word i = 0; i < 3; ++i) {
            m.put(input + i*16, rng());
            m.put(input + i*16 + 4, rng());
            m.put(input + i*16 + 12, i == 1 ? none : other_id);
            m.put(output + i*16 + 12, none);
        }
        if (k == 17) m.denied_write = other + 4;
    } else if (pc == 0xe8f70) {
        constexpr Word events[]{
            0x90006b2, 0xc0006b3, 0x500000a, 0xc000077, 0xa000040, 0xa0005b9, 0xb0005b2,
            0xc000073, 0xc000075, 0xc0006cd, 0xe000038, 0xe00067d, 0x11000074, 0x11000076,
            0x140005b3, 0x80000000, 0x7fffffff, 0xb0005b1, 0xe000669, 0x11000181, 0xc0006b4};
        g[0] = k < std::size(events) ? events[k] : n < 32 ? 0xe00067d : rng();
        m.put(unit + 0x346, 0x400, 2);
        m.put(unit + 0x404, k == 22 ? 0 : 1 << 26);
        m.put(sp + 4, k != 23);
        m.put(sp + 8, k == 24);
    } else if (pc == 0xe7590) {
        m.put(unit + 0x12a, k == 5 ? none : 0x400, 2);
        m.put(unit + 0x420, k == 6 ? none : other_id);
        m.put(unit + 0x426, k == 7 ? none : 1, 2);
        m.put(unit + 0x480, k < 6 ? u(float(k) * 0.4f - 0.1f) : special_float(fp_rng));
        m.put(unit + 0x348, k % 2 ? 0x10 : 0, 1);
        for (Word i = 0; i < 3; ++i)
            m.put(unit + 0x88 + i*4, k == 1 ? 0 : k < 6 ? u(1.f) : special_float(fp_rng));
        m.put(0x46a19c, u(0.01f));
        m.put(0x46a0ec, k == 9 ? 0x7fc003ff : 0);
        m.put(0x46a188, u(1.f));
        m.put(0x46a184, k == 10 ? 0xffc00061 : u(1.f));
        m.put(0x46a0cc, u(0.1f));
        m.put(0x46a2dc, k == 11 ? 0x7f800051 : u(127.f));
        m.put(sp + 4, row);
        m.put(row + 8, k == 14 ? 1 : k == 15 ? 11 : 2 + k % 9);
        constexpr Word targets[]{0xe7713, 0xe7724, 0xe7738, 0xe774d, 0xe775e, 0, 0x111111, 0xe7713, 0xe7724};
        for (Word i = 0; i < 9; ++i) m.put(0xe7764 + i*4, targets[i]);
        if (k == 19) m.drop(0xe7764);
        if (k == 20) m.denied_write = unit + 0x39f;
        if (k == 21) { m.denied_write = sp - 4; m.writes_before_denial = 1; }
    }
    if (k == 25) m.drop(globals);
    if (k == 26) m.drop(pool);
    if (k == 27) m.drop(unit);
    if (k == 28) m.drop(table);
    if (k == 29) m.drop(rows);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xc2260, owner_c2260::original::run_c2260, owner_c2260::candidate::run_c2260, fixture, trace_target, required_owner);
    run.compare(0xc1630, owner_c1630::original::run_c1630, owner_c1630::candidate::run_c1630, fixture, trace_target);
    run.compare(0xc0790, owner_c0790::original::run_c0790, owner_c0790::candidate::run_c0790, fixture, trace_target);
    run.compare(0xe8f70, owner_e8f70::original::run_e8f70, owner_e8f70::candidate::run_e8f70, fixture, trace_target);
    run.compare(0xe7590, owner_e7590::original::run_e7590, owner_e7590::candidate::run_e7590, fixture, trace_target);
    return report(19, run.reference) ? 0 : 1;
}
