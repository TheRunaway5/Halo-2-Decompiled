#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_component_pose_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word pose = 0x24000800;
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == 0x1d8b90 ? 0 : 4);
    auto &g = s.gp;
    const Word k = child.k;
    if (target == 0x1d8b90) {
        child.put(g[6], 0x3f800000);
        child.put(g[6] + 48, g[0]);
        if (k == 7) child.put(unit + 112, map);
        if (k == 8) child.put(other + 64, 1, 1);
    } else if (target == 0x1d8ed0 || target == 0x1d9080 || target == 0x1d9100) {
        const Word address = target == 0x1d9100 ? g[1] : g[0];
        log_call(mix(target, r(s.memory, address)));
        if (k == 7) child.put(unit + 112, map);
        if (k == 8) child.put(child.arg(1) + 116, 1);
    } else throw std::runtime_error("Unexpected component service");
    if (k == 11) child.put(unit + 116, 0);
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected pose tail");
    log_call(site);
    action_child(s, target);
}

#include "component_pose_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1d9cd0[]{0x1d9d47};
    if (pc == 0x1d9cd0 && n < std::size(sites_1d9cd0)) return sites_1d9cd0[n];
    constexpr Word sites_1d9e10[]{0x1d9e73, 0x1d9e86, 0x1d9e99};
    if (pc == 0x1d9e10 && n < std::size(sites_1d9e10)) return sites_1d9e10[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x1d9cd0) {
        g[3] = pose;
        m.put(sp + 4, unit);
    } else {
        g[7] = unit;
        m.put(sp + 4, pose);
    }
    m.put(pose, k == 5 ? 0 : none); m.put(pose + 4, k == 5 ? 0 : none);
    m.put(unit + 112, pool); m.put(unit + 116, k == 3 ? 0 : k == 4 ? none : 2);
    m.put(0x474d04, k == 16 ? pose + 0xd04 : globals);
    m.put(other + 60, tag); m.put(other + 64, k == 10 ? 0x80 : 0, 1);
    m.put(owner + 60, other_tag); m.put(owner + 64, k == 15 ? 0 : 1, 1);
    for (Word i = 0; i < 12; i += 4) {
        m.put(globals + i, rng());
        for (Word data : {tag, other_tag}) {
            m.put(data + 64 + i, special_float(fp_rng));
            m.put(data + 80 + i, special_float(fp_rng));
        }
    }
    for (Word i = 0; i < 2; ++i) {
        const Word node = k == 6 ? 64 : k == 9 ? 0xff : k == 13 ? 31 + i :
            k == 14 ? 0 : n < 32 ? 63*i : rng() % 64;
        for (Word base : {pool, map}) {
            const Word slot = base + 96*i;
            m.put(slot + 64, i == (base == map) ? other : owner);
            m.put(slot + 72, input + i);
            m.put(slot + 76, k == 12 ? 0 : 1);
        }
        m.put(input + i, node, 1);
        if (node < 64) {
            m.put(pose + 8 + node*52, rng());
            m.put(pose + 0xd08 + node*12, rng());
            m.put(pose + 0x1008 + node*12, rng());
        }
    }
    if (k == 17) m.drop(tag);
    if (k == 18) m.drop(0x474d04);
    if (k == 19) m.drop(input);
    if (k == 20) m.denied_write = pose + 0x100c;
    if (k == 21) m.denied_write = pose + 0xd10;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1d9cd0, owner_1d9cd0::original::run_1d9cd0, owner_1d9cd0::candidate::run_1d9cd0, fixture, trace_target);
    run.compare(0x1d9e10, owner_1d9e10::original::run_1d9e10, owner_1d9e10::candidate::run_1d9e10, fixture, trace_target);
    return report(4, run.reference) ? 0 : 1;
}
