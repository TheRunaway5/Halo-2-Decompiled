#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_runtime_control_service.hpp"

using namespace update_service_harness;
namespace {
constexpr Word method = 0x122444;
void action_child(WorldState &s, Word target) {
    Child child(s, target, target == method || target == 0x208500 || target == 0x315c90 ? 4 : 0);
    const Word k = child.k;
    if (target == 0x32b3d6) log_call(mix(child.arg(1), child.arg(2)));
    if (target == 0x315c90) {
        s.gp[0] = child.arg(1);
        child.put(s.gp[0], k == 3, 1);
    }
    if (target == 0x315cb0 && k == 5) child.put(unit + 8, 0);
    if (target == method) child.put(other + 8, child.arg(1));
    if (target == 0x208500 && k == 6) child.put(input + 1, 0, 1);
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "runtime_control_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1ce080[]{0x1ce090};
    if (pc == 0x1ce080 && n < std::size(sites_1ce080)) return sites_1ce080[n];
    constexpr Word sites_1ce0b0[]{0x1ce0c7, 0x1ce0d6};
    if (pc == 0x1ce0b0 && n < std::size(sites_1ce0b0)) return sites_1ce0b0[n];
    constexpr Word sites_1e1130[]{0x1e113d, 0x1e1150, 0x1e116b};
    if (pc == 0x1e1130 && n < std::size(sites_1e1130)) return sites_1e1130[n];
    constexpr Word sites_1d2ca0[]{0x1d2cbc};
    if (pc == 0x1d2ca0 && n < std::size(sites_1d2ca0)) return sites_1d2ca0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x1ce6d0) {
        g[0] = k == 2 ? sp : k == 3 ? 0x46a0d0 - 8 : output;
        m.put(0x46a0d0, special_float(fp_rng));
        m.put(output, 0);
        if (k == 4) m.denied_write = output + 16;
    } else if (pc == 0x1e16e0) {
        g[1] = input;
        m.put(input, rng()); m.put(input + 1, k == 2 ? 0 : k == 3 ? 0x80 : rng(), 1);
        m.put(input + 3, k & 1, 1);
        m.put(0x51df54, globals); m.put(globals + 4, special_float(fp_rng));
        if (k == 4) m.drop(globals);
    } else if (pc == 0x1e1130) {
        g[6] = unit;
        m.put(unit + 8, k == 4 ? 0 : other);
        m.put(unit + 60, other);
        m.put(unit + 64, k >= 4 && k <= 6, 1);
        m.put(unit + 68, k == 7 ? 0 : other);
        m.put(other, map); m.put(map + 76, method);
        if (k == 8) m.drop(map);
        if (k == 9) m.drop(other);
    } else if (pc == 0x1d2ca0) {
        m.put(0x5020a8, input); m.put(input + 1, k != 2, 1);
        if (k == 3) m.drop(input);
    } else if (k == 7) m.denied_write = sp - 4;
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1ce080, owner_1ce080::original::run_1ce080, owner_1ce080::candidate::run_1ce080, fixture, trace_target);
    run.compare(0x1ce0b0, owner_1ce0b0::original::run_1ce0b0, owner_1ce0b0::candidate::run_1ce0b0, fixture, trace_target);
    run.compare(0x1ce6d0, owner_1ce6d0::original::run_1ce6d0, owner_1ce6d0::candidate::run_1ce6d0, fixture, trace_target);
    run.compare(0x1e16e0, owner_1e16e0::original::run_1e16e0, owner_1e16e0::candidate::run_1e16e0, fixture, trace_target);
    run.compare(0x1e1130, owner_1e1130::original::run_1e1130, owner_1e1130::candidate::run_1e1130, fixture, trace_target);
    run.compare(0x1d2ca0, owner_1d2ca0::original::run_1d2ca0, owner_1d2ca0::candidate::run_1d2ca0, fixture, trace_target);
    return report(7, run.reference) ? 0 : 1;
}
