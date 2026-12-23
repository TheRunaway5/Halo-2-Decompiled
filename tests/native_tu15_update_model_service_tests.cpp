#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_model_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    Child child(s, target, 0);
    s.gp[0] = child.k == 2 ? none : unit_id;
    if (child.k == 14) child.put(tag + 152, 0);
    child.finish();
    s.gp[2] = globals;
}
void required_owner(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsContactRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observe) {
    if (call.instruction != 0x1185f3 || call.target != 0x13a030 || call.tail)
        throw std::runtime_error("Unexpected resource call");
    auto &sp = abi.gp[4];
    log_call(mix(call.instruction, abi.gp[1]));
    w(m, observe, r(m, sp), scratch, 4, call.target);
    if (policy % 32 == 15) w(m, observe, call.target, tag + 152, 4, 1);
    if (policy % 32 == 16) throw std::runtime_error("Resource resolution interrupted");
    abi.gp[0] = policy % 32 == 12 ? 0 : output;
    sp += 4;
}

#include "model_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_118480[]{0x1184c2, 0x1185f8};
    if (pc == 0x118480 && n < std::size(sites_118480)) return sites_118480[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x118480) {
        m.put(sp + 4, k == 3 ? none : unit_id);
        m.put(sp + 8, k == 4 ? none : other_id);
        m.put(0x4ecc04, globals);
        m.put(globals + 68, pool);
        m.put(pool, 0);
        m.put(0x46a11c, u(.5f));
        m.put(0x46a0d0, u(1.f));
        m.put(tag + 152, k == 5 ? none : k == 6 ? 0 : 1 + k % 3);
        m.put(tag + 156, input);
        m.put(tag + 8, k == 7 ? none : other_id);
        for (Word i = 0; i < 3; ++i) {
            m.put(input + 128*i + 36, special_float(fp_rng));
            m.put(input + 128*i + 40, k == 8 ? none : k == 9 ? 4 : 0, 2);
            for (Word j = 0; j < 3; ++j) m.put(input + 128*i + 116 + 4*j, special_float(fp_rng));
        }
        m.put(other_tag + 56, rng(), 2);
        m.put(other_tag + 60, k == 10 ? 0 : 1);
        m.put(other_tag + 64, row);
        m.put(row + 52, k == 11 ? 0 : 1);
        m.put(row + 56, map);
        m.put(map, 17, 2);
        m.put(map + 8, special_float(fp_rng)); m.put(map + 12, special_float(fp_rng));
        m.put(output + 4, rng(), 2);
        if (k == 17) m.drop(output);
        if (k == 18) m.drop(pool);
        if (k == 19) m.drop(map);
        if (k == 20) m.denied_write = pool + 700 + 28 + 24;
    } else if (pc == 0x1708f0) {
        g[1] = k == 1 ? none : unit_id;
        g[7] = rng();
        m.put(tag + 120, k == 2 ? none : k == 3 ? 0 : 5);
        const Word entries = k == 4 ? input + 0xcfe : input;
        m.put(tag + 124, entries);
        for (Word i = 0; i < 5; ++i) m.put(entries + 92*i, i == k % 7 ? g[7] : rng());
        if (k == 5) m.drop(entries);
    } else {
        g[0] = k == 1 ? sp - 32 : output;
        m.put(output, 0);
        if (k == 2) m.denied_write = output + 36;
        if (k == 3) m.drop(output);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x118480, owner_118480::original::run_118480, owner_118480::candidate::run_118480, fixture, trace_target, required_owner);
    run.compare(0x1708f0, owner_1708f0::original::run_1708f0, owner_1708f0::candidate::run_1708f0, fixture, trace_target);
    run.compare(0x1d3350, owner_1d3350::original::run_1d3350, owner_1d3350::candidate::run_1d3350, fixture, trace_target);
    return report(2, run.reference) ? 0 : 1;
}
