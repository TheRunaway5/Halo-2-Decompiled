#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_anchor_service.hpp"

using namespace update_service_harness;
namespace {
void action_child(WorldState &s, Word target) {
    auto &g = s.gp;
    const Word bytes = target == 0xbad60 ? 12 : target == 0xbb300 ? 8 :
        target == 0x145560 ? 4 : target == 0xb9460 ? 36 : 0;
    Child child(s, target, bytes);
    const Word left = g[1];
    switch (target) {
    case 0xbad60:
        g[0] = child.k == 6 ? 0 : 1;
        for (Word i = 0; i < 12; i += 4) {
            child.put(g[3] + 0x3c + i, r(s.memory, row + i));
            child.put(g[3] + 0x54 + i, r(s.memory, row + 12 + i));
        }
        break;
    case 0x30bd0:
        for (Word i = 0; i < 12; i += 4) log_call(mix(target, r(s.memory, g[0] + i)));
        break;
    case 0x144bf0:
        for (Word i = 0; i < 0x34; i += 4)
            child.put(g[2] + i, r(s.memory, g[0] + i % 12) ^ r(s.memory, g[1] + i % 12));
        break;
    case 0x144090:
        for (Word i = 0; i < 0x34; i += 4) child.put(g[0] + i, r(s.memory, g[1] + i));
        break;
    case 0x145560:
        for (Word i = 0; i < 0x34; i += 4)
            child.put(child.arg(1) + i, r(s.memory, g[1] + i) ^ r(s.memory, g[2] + i));
        break;
    case 0xbb300:
        child.put(unit + 0x64, r(s.memory, child.arg(2)));
        break;
    }
    child.finish();
    if (target == 0x145560) g[1] = left;
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "anchor_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_fcb00[]{0xfcb50, 0xfcded, 0xfcdff, 0xfce29};
    if (pc == 0xfcb00 && n < std::size(sites_fcb00)) return sites_fcb00[n];
    constexpr Word sites_bb300[]{0xbb331, 0xbb33e, 0xbb354, 0xbb35b, 0xbb370, 0xbb3af, 0xbb3ca};
    if (pc == 0xbb300 && n < std::size(sites_bb300)) return sites_bb300[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    g[3] = unit_id;
    g[7] = k == 14 ? sp - 0xb0 : input;
    g[0] = k % 2 == 0 ? 0 : output;
    m.put(0x46a0d0, u(1.f));
    m.put(0x46a0cc, u(.5f));
    m.put(0x46a11c, u(2.f));
    m.put(0x46a0ec, u(1e-6f));
    m.put(unit + 0x14, k == 4 ? other_id : none);
    m.put(unit + 0x12c, k == 5 ? 1 : 0, 1);
    m.put(unit + 0xa0, u(1.f));
    for (Word i = 0; i < 0x34; i += 4) {
        m.put(unit + 0x64 + i, rng());
        m.put(input + 0x38 + i, rng());
        m.put(output + i, rng());
    }
    if (pc == 0xbb300) {
        m.put(sp + 4, input);
        m.put(sp + 8, k == 5 ? sp - 0x34 : output);
        if (k == 13) m.denied_write = sp - 0x70;
    } else {
        m.put(sp + 8, k == 3 ? unit + 0x68 : k % 2 ? 0 : output);
        const auto number = [&](float normal) {
            if (k < 8 || k == 11 || k == 12 || k == 13) return u(normal);
            if (k == 8) return Word(0x7fc00000 | (rng() & 0x7fffff));
            if (k == 9) return Word(0x7f800001 | (rng() & 0x3fffff));
            return special_float(fp_rng);
        };
        for (Word i = 0; i < 3; ++i) {
            m.put(input + 4*i, number(i == 0 ? 1.f : 0.f));
            m.put(row + 4*i, number(i == 1 ? 1.f : 0.f));
            m.put(row + 12 + 4*i, number(i == 0 && k == 2 ? -1.f : i == 2 ? 1.f : 0.f));
        }
        c.abi.x87_depth = k == 11 ? 8 : k % 7;
        if (k == 12) { m.denied_write = sp - 0xb4; m.writes_before_denial = 1; }
        if (k == 13) m.drop(0x46a0cc);
        if (k == 16) m.denied_write = output + 4;
        if (k == 22) m.drop(row);
    }
    if (k == 25) m.drop(output);
    if (k == 26) m.drop(input);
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
    run.compare(0xfcb00, owner_fcb00::original::run_fcb00, owner_fcb00::candidate::run_fcb00, fixture, trace_target);
    run.compare(0xbb300, owner_bb300::original::run_bb300, owner_bb300::candidate::run_bb300, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
