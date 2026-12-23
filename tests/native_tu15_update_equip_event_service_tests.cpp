#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_equip_event_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x1d5320 ? 20 : target == 0x16b44a ? 8 :
        target == 0x109150 || target == 0xe8e10 ? 4 : 0;
    Child child(s, target, bytes);
    const Word k = child.k;
    switch (target) {
    case 0x109150: if (k == 11) child.put(rows + 32, owner); break;
    case 0xb9390: if (k == 12) child.put(rows + 32, owner); break;
    case 0x106ff0: s.gp[0] = k == 9 ? none : unit_id; break;
    case 0xcfb40: s.set(0, k != 10, 1); break;
    case 0x1d5320:
        s.set(0, k != 13 && (child.ret == 0x105100 || k != 5), 1);
        if (k == 19) child.put(rows + 32, owner);
        break;
    case 0x16b44a: s.gp[0] = 0x1234012d; break;
    case 0xc9550: s.set(0, k <= 4 || k == 29 || k == 30, 1); break;
    case 0xe9600: s.gp[0] = input; break;
    case 0xe8e10: case 0xe8eb0: break;
    default: throw std::runtime_error("Unexpected animation event service");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || target != 0xb9390) throw std::runtime_error("Unexpected activation dispatch");
    log_call(site);
    action_child(s, target);
}
void required_owner(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0x10517f || call.target != 0x108a70 || call.tail)
        throw std::runtime_error("Unexpected held item event");
    auto &sp = abi.gp[4];
    auto hash = mix(abi.gp[1], abi.gp[0]);
    for (Word i = 4; i <= 12; i += 4) hash = mix(hash, r(m, sp + i));
    log_call(hash);
    w(m, observe, r(m, sp), scratch, 4, call.target);
    if (policy % 32 == 16) throw std::runtime_error("Activation interrupted");
    if (policy % 32 == 17) w(m, observe, call.target, other_tag + 0x138, 4, u(0.25f));
    abi.gp[0] = 0x1357;
    sp += 16;
}

#include "equip_event_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_105010[]{0x105051, 0x105065, 0x105098, 0x1050a2, 0x1050d0, 0x105100, 0x105184, 0x1051e7};
    if (pc == 0x105010 && n < std::size(sites_105010)) return sites_105010[n];
    constexpr Word sites_e9050[]{0xe90a8, 0xe90f3, 0xe9118, 0xe914d, 0xe9162, 0xe91e1, 0xe9200, 0xe9242, 0xe925f, 0xe9280, 0xe92bf, 0xe92e0, 0xe9301, 0xe931e, 0xe9374, 0xe9395, 0xe93c7, 0xe94af};
    if (pc == 0xe9050 && n < std::size(sites_e9050)) return sites_e9050[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x105010) {
        g[7] = other_id;
        m.put(sp + 4, k == 14); m.put(sp + 8, k == 15);
        m.put(other + 0x12a, k == 8 ? none : 0x450, 2);
        m.put(other + 0x12c, k != 18, 1);
        m.put(other + 0x154, k == 20 ? none : unit_id);
        m.put(other + 0x16c, rng(), 1);
        m.put(owner + 0x12a, k == 12 ? none : 0x420, 2);
        m.put(owner + 0x12c, 1, 1); m.put(owner + 0x154, unit_id);
        m.put(unit + 0x212, k == 21 ? none : k == 22 ? -2 : 0, 1);
        m.put(unit + 0x218, k == 23 ? owner_id : other_id);
        m.put(other_tag + 0x144, rng());
        m.put(other_tag + 0x138, k < 8 ? u(0.75f) : special_float(fp_rng));
        m.put(0x51df54, globals);
        m.put(globals + 2, k < 8 ? 30 : rng(), 2);
        if (k == 24) m.drop(globals);
        if (k == 25) m.denied_write = sp + 8;
        if (k == 26) m.denied_write = other + 0x19e;
        if (k == 27) m.denied_write = other + 0x17c;
        if (k == 28) m.drop(tag_table);
    } else {
        constexpr Word events[]{
            0,0x06000007,0x0b00053f,0,0,0x0400004a,0x0400004a,0x050000c3,
            0x060000cc,0x060000cd,0x07000543,0x060006ac,0x08000025,0x080000c4,
            0x0a00003e,0x0d000539,0x0e00003b,0x0b00006d,0x06000007,0x0b00053f,
            0x0400004a,0x0400004a,0x0400069d,0x0800061e,0x0a000066,0x0f00003a,
            0x0f00067f,0x1000067e,0x0a00003f,0x06000007,0x0b00053f,0};
        constexpr Word current[]{0x110001b4,0x05000281,0x05000534,0,0x0f000545,
            0x120001b5,0x0c0006c3,0x10000546,0x11000555,0x12000547};
        g[3] = unit_id;
        m.put(sp + 4, n < 64 || n % 3 ? events[k] : rng());
        m.put(sp + 8, k == 28 ? 0 : output);
        m.put(sp + 12, k == 27 ? 0 : k == 26 ? output : output + 4);
        m.put(output, rng()); m.put(output + 4, rng());
        m.put(unit + 0x346, 0x400, 2); m.put(unit + 0x12a, 0x500, 2);
        m.put(unit + 0x570, n < 32 && k < 5 ? current[k] : current[n % std::size(current)]);
        m.put(input, k != 5, 2);
        m.put(unit + 0x408, k == 6 ? 1 << 8 : k == 20 ? 1 << 14 : 0);
        m.put(unit + 0x212, k == 29 ? none : 0, 1);
        m.put(unit + 0x213, k == 30 ? -2 : 0, 1);
        m.put(unit + 0x218, n >= 32 && k == 19 ? none : other_id);
        m.put(other_tag + 0x292, n < 32 ? 3 : 2, 2);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x105010, owner_105010::original::run_105010, owner_105010::candidate::run_105010, fixture, trace_target, required_owner);
    run.compare(0xe9050, owner_e9050::original::run_e9050, owner_e9050::candidate::run_e9050, fixture, trace_target);
    return report(26, run.reference) ? 0 : 1;
}
