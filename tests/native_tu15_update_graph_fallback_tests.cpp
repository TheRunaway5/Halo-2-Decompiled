#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_graph_fallback.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x1e4a40 ? 36 : target == 0x1d36c0 ? 24 :
        target == 0x2a0100 ? 8 : target == 0x1e5810 ? 12 : 4;
    Child child(s, target, bytes);
    const Word k = child.k;
    if (target == 0x2a0100) {
        child.put(child.arg(1), tag);
        child.put(child.arg(2), owner);
        s.gp[0] = child.ret == 0x1e4b11 || k == 4 ? 0 : other;
    } else if (target == 0x1e5810) {
        s.gp[0] = k == 5 ? 0 : row;
    } else if (target == 0x1e4a40) {
        const bool miss = k == 4 || k == 5 || k == 6 || (k == 7 && child.arg(6) == 1);
        child.put(child.arg(2), miss ? none : owner_id);
        s.gp[0] = child.arg(2);
    } else if (target == 0x1d36c0) {
        s.gp[0] = k & 1;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected tail");
    log_call(site);
    action_child(s, target);
}

#include "graph_fallback.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_1e4a40[]{0x1e4aa5, 0x1e4ace, 0x1e4b11, 0x1e4b4e};
    if (pc == 0x1e4a40 && n < std::size(sites_1e4a40)) return sites_1e4a40[n];
    constexpr Word sites_1d3e00[]{0x1d3ea1, 0x1d3f27};
    if (pc == 0x1d3e00 && n < std::size(sites_1d3e00)) return sites_1d3e00[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(output, 0);
    if (pc == 0x1e4a40) {
        if (k == 8) g[0] = none;
        m.put(sp + 4, tag);
        m.put(sp + 8, output);
        m.put(sp + 12, rng());
        m.put(sp + 16, rng());
        m.put(sp + 20, k == 9 ? none : 1);
        m.put(sp + 24, 2);
        m.put(sp + 28, k & 1 ? 0 : output + 4);
        m.put(sp + 32, k & 2 ? 0 : output + 8);
        m.put(sp + 36, k & 4 ? 0 : output + 12);
        m.put(row + 8, table);
        m.put(table + 12, input);
        m.put(input + 8, k == 2 ? none : unit_id);
    } else {
        g[6] = unit;
        m.put(unit + 0x68, owner_id);
        m.put(unit + 0x70, rng());
        m.put(unit + 0x74, rng());
        m.put(unit + 0x78, rng());
        m.put(sp + 4, scratch);
        m.put(sp + 8, k & 1 ? 0x0600008b : rng());
        m.put(sp + 12, 1);
        m.put(sp + 16, 1);
        m.put(sp + 20, k & 2 ? 0 : output);
        m.put(sp + 24, k & 4 ? 0 : output + 2);
        for (Word i = 1; i <= 4; ++i) {
            m.put(0x47c1d8 + i*2, k == 5 || k == 7 ? 2 : 1, 2);
            m.put(0x45012c + i*2, k == 4 ? 1 : 2, 2);
        }
    }
    if (k == 29) m.drop(tag_table);
    if (k == 30) m.drop(rows);
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x1e4a40, owner_1e4a40::original::run_1e4a40, owner_1e4a40::candidate::run_1e4a40, fixture, trace_target);
    run.compare(0x1d3e00, owner_1d3e00::original::run_1d3e00, owner_1d3e00::candidate::run_1d3e00, fixture, trace_target);
    run.compare(0x1e4a40, owner_1e4a40_copy1::original::run_1e4a40, owner_1e4a40_copy1::candidate::run_1e4a40, fixture, trace_target);
    run.compare(0x1e4a40, owner_1e4a40_copy2::original::run_1e4a40, owner_1e4a40_copy2::candidate::run_1e4a40, fixture, trace_target);
    run.compare(0x1d3e00, owner_1d3e00_copy1::original::run_1d3e00, owner_1d3e00_copy1::candidate::run_1d3e00, fixture, trace_target);
    run.compare(0x1d3e00, owner_1d3e00_copy2::original::run_1d3e00, owner_1d3e00_copy2::candidate::run_1d3e00, fixture, trace_target);
    return report(18, run.reference) ? 0 : 1;
}
