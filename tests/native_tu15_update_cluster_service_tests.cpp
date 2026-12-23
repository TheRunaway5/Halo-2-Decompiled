#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_cluster_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x1cd6a0 ? 8 : target == 0x1ddbf0 ? 16 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    if (target == 0x16e6a0) g[0] = unit_id;
    if (target == 0x1d7c00) child.put(g[0] + 8, g[2]);
    if (target == 0x1ddbf0) g[0] = 0x800000b1;
    if (target == 0x1cd6a0 && child.k == 10) child.put(g[6] + 4, 0x10203);
    child.finish();
    if (target == 0x16e6a0) g[2] = globals;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}
void required_owner(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if (call.target || !call.tail || (call.instruction != 0x1d741c && call.instruction != 0x1decdb))
        throw std::runtime_error("Wrong tail dispatch");
    log_call(mix(call.instruction, abi.gp[4]));
    w(memory, observe, call.instruction, scratch, 4, abi.gp[0]);
    abi.gp[0] = 0xbeef;
    if (policy % 32 == 16) throw std::runtime_error("Rejected tail transfer");
}

#include "cluster_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d7360[]{0x1d736f, 0x1d738a};
    if (pc == 0x1d7360 && n < std::size(sites_1d7360)) return sites_1d7360[n];
    constexpr Word sites_1d73d0[]{0x1d7428, 0x1d7431, 0x1d7438, 0x1d7451, 0x1d745d, 0x1d7474};
    if (pc == 0x1d73d0 && n < std::size(sites_1d73d0)) return sites_1d73d0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[0] = unit_id;
    g[2] = other_id;
    m.put(0x52be5c, globals);
    m.put(0x52be44, map);
    m.put(map, rng());
    m.put(globals + 68, pool);
    m.put(pool + 168, unit_id);
    m.put(unit + 0xc0, k % 2 && k != 1 ? 1 : 0, 2);
    m.put(rows + 14, k % 2, 1);
    if (pc == 0x1d7360) {
        if (k == 4) m.put(globals + 68, 0xffffff60);
        if (k == 6) m.denied_write = unit + 0xc0;
        if (k == 8) m.denied_write = map;
    } else if (pc == 0x1d7c00) {
        g[0] = pool;
        m.put(0x51df54, row);
        m.put(row + 2, rng(), 2);
        m.put(0x46a238, k < 3 ? u(1.5f) : special_float(fp_rng));
        if (k == 4) m.drop(0x46a238);
        if (k == 5) m.denied_write = pool + 144;
        if (k == 6) c.abi.x87_depth = 8;
    } else if (pc == 0x1d73d0) {
        const Word target[]{0x1d7423, 0x1d742a, 0x1d7433, 0x1d743a, 0x1d7456};
        m.put(unit + 0xaa, 2, 1);
        m.put(0x1d74bc + 2, 3, 1);
        m.put(0x1d74a4 + 12, k == 15 || k == 16 ? 0 : k == 17 ? 0x1234 : target[k % 5]);
        if (k == 18) m.drop(0x1d74a4);
        if (k == 19) { m.denied_write = pool + 164; m.writes_before_denial = 1; }
    } else {
        g[0] = output;
        g[1] = 1;
        g[7] = k == 7 || k == 8 ? 7 : k == 11 ? 6 : 0;
        m.put(output + 8, unit_id);
        m.put(sp + 4, owner);
        m.put(sp + 8, k / 2);
        m.put(owner + 72, globals);
        m.put(globals + 60, input);
        m.put(input + 144 + 24, rng(), 1);
        m.put(rows + 15, k % 2, 1);
        m.put(unit + 0x10a, rng(), 1);
        const Word target[]{0x1dece2, 0x1ded04, 0x1ded17, 0x1ded3d};
        m.put(0x1ded74 + k % 2, 3, 1);
        m.put(0x1ded60 + 12, k == 15 || k == 16 ? 0 : k == 17 ? 0x1234 : target[k % 4]);
        if (k == 18) m.drop(0x1ded60);
    }
    if (k == 23) m.drop(input);
    if (k == 24) m.drop(pool);
    if (k == 25) m.drop(row);
    if (k == 26) m.drop(rows);
    if (k == 27) m.drop(globals);
    if (k == 28) m.drop(unit);
    if (k == 29) m.drop(owner);
    if (k == 30) m.drop(sp);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d7360, owner_1d7360::original::run_1d7360, owner_1d7360::candidate::run_1d7360, fixture, trace_target);
    run.compare(0x1d7c00, owner_1d7c00::original::run_1d7c00, owner_1d7c00::candidate::run_1d7c00, fixture, trace_target);
    run.compare(0x1d73d0, owner_1d73d0::original::run_1d73d0, owner_1d73d0::candidate::run_1d73d0, fixture, trace_target, required_owner);
    run.compare(0x1dec80, owner_1dec80::original::run_1dec80, owner_1dec80::candidate::run_1dec80, fixture, trace_target, required_owner);
    return report(8, run.reference) ? 0 : 1;
}
