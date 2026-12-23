#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_equip_action_service.hpp"

using namespace update_service_harness;
namespace {
Word arguments(Word target) {
    switch (target) {
    case 0x116720: case 0xf0d50: case 0xe9530: case 0xe8f10: return 0;
    case 0xea9b0: case 0xcabc0: case 0xf0e00: case 0x113190: return 4;
    case 0x105200: case 0xeab70: case 0x112420: case 0xd2db0: case 0x105010: case 0xcfb80: return 8;
    case 0x1123b0: case 0xeaa60: return 12;
    case 0x116570: case 0xeac70: return 16;
    default: throw std::runtime_error("Unexpected equip action");
    }
}
void action_child(WorldState &s, Word target) {
    Child child(s, target, arguments(target));
    const Word k = child.k;
    switch (target) {
    case 0x116720: s.set(0, k == 11 || k == 12, 1); break;
    case 0x105200: s.set(0, k != 5 && k != 15, 1); break;
    case 0x116570: s.set(0, k != 6 && k != 13, 1); break;
    case 0x1123b0:
        s.set(0, k != 12 && k != 14 && k != 15, 1);
        if (k == 16) child.put(other_tag + 0x28c, 0x07000001);
        if (k == 17) child.put(child.sp + 44, none);
        break;
    case 0xd2db0: if (k == 21) child.put(0x51df54, 0); break;
    case 0xf0e00: s.set(0, k == 8 || k == 13 || k == 18, 1); break;
    case 0x113190:
        s.set(0, k == 10, 1);
        if (k == 16) child.put(rows + 20, owner);
        break;
    case 0xe9530: s.set(0, k == 12, 1); break;
    case 0xcfb80: s.set(0, k != 13, 1); break;
    case 0xeaa60:
        s.set(0, k != 15 && k != 20, 1);
        if (k == 18) child.put(input + 5, 0x82, 1);
        break;
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || target != 0xcabc0) throw std::runtime_error("Unexpected item dispatch");
    log_call(site);
    action_child(s, target);
}

#include "equip_action_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_eaa60[]{0xeaac9, 0xeaaee, 0xeaafb, 0xeab15, 0xeab2e, 0xeab46, 0xeab5d};
    if (pc == 0xeaa60 && n < std::size(sites_eaa60)) return sites_eaa60[n];
    constexpr Word sites_eac70[]{0xead8a, 0xeada7, 0xeadc8, 0xeadd3, 0xeadfe, 0xeae11, 0xeae3b, 0xeae44, 0xeaec2, 0xeaef3};
    if (pc == 0xeac70 && n < std::size(sites_eac70)) return sites_eac70[n];
    constexpr Word sites_eaf00[]{0xeaf67, 0xeaf98, 0xeafe8, 0xeaff9, 0xeb005, 0xeb011, 0xeb01d, 0xeb033, 0xeb04b};
    if (pc == 0xeaf00 && n < std::size(sites_eaf00)) return sites_eaf00[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    const Word hand = k & 1;
    m.put(unit + 0x212, none, 2);
    m.put(unit + 0x216, none, 2);
    m.put(unit + 0x218, other_id);
    m.put(unit + 0x21c, owner_id);
    if (pc == 0xeaa60) {
        g[3] = (rng() & 0xffffff00) | (hand ? 0 : k == 22 ? 255 : 1);
        m.put(unit + 0x212 + hand, k == 7 ? none : k == 8 ? -2 : 0, 1);
        if (k == 9) m.put(unit + 0x218, none);
        m.put(sp + 8, k == 5 || k == 12 || k == 14 || k == 16 ? 1 : 0);
        m.put(sp + 12, k == 14 || k == 17 ? 1 : 0);
    } else if (pc == 0xeac70) {
        g[0] = (rng() & 0xffffff00) | (hand ? 0 : k == 22 ? 255 : 1);
        m.put(unit + 0x216 + hand, k == 1 ? none : k == 20 ? -2 : 0, 1);
        if (k == 10 || k == 11 || k == 16) m.put(unit + 0x217 - hand, 1, 1);
        if (k == 23 || k == 24) m.put(unit + 0x212 + (k & 1), 0, 1);
        if (k == 25) m.put(unit + 0x218, none);
        m.put(unit + 0xaa, k == 14 ? 33 : k == 26 ? 31 : 0, 1);
        m.put(unit + 0x1fc, k == 15 ? none : 0, 2);
        m.put(other_tag + 0x288, rng()); m.put(other_tag + 0x28c, rng());
        m.put(0x51df54, globals); m.put(globals + 8, rng());
        m.put(sp + 8, rng()); m.put(sp + 12, k == 19); m.put(sp + 16, k == 22);
        if (k == 27) m.denied_write = unit + 0x1cc;
        if (k == 28) m.denied_write = unit + 0x1e8;
        if (k == 29) m.drop(tag_table);
    } else {
        m.put(sp + 8, input);
        m.put(input, hand ? 9 : 8);
        m.put(input + 4, k == 17 || k == 18, 1);
        m.put(input + 5, rng(), 1);
        m.put(unit + 0x346, 0x400, 2);
        m.put(unit + 0x404, rng());
        m.put(unit + 0x134, k == 11 ? 1 << 25 : 0);
        m.put(unit + 0x216 + hand, k == 14 || k == 17 ? none : 0, 1);
        if (k == 9) m.put(unit + 0x212 + hand, 0, 1);
        if (k == 19) m.put(unit + 0x218, none);
        m.put(owner + 0x216 + hand, 1, 1); m.put(owner + 0x21c, unit_id);
        if (k == 21) m.drop(input);
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0xeaa60, owner_eaa60::original::run_eaa60, owner_eaa60::candidate::run_eaa60, fixture, trace_target);
    run.compare(0xeac70, owner_eac70::original::run_eac70, owner_eac70::candidate::run_eac70, fixture, trace_target);
    run.compare(0xeaf00, owner_eaf00::original::run_eaf00, owner_eaf00::candidate::run_eaf00, fixture, trace_target);
    return report(26, run.reference) ? 0 : 1;
}
