#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_command_state.hpp"

using namespace update_service_harness;
namespace {
Word arguments(Word target) {
    switch (target) {
    case 0x116720: case 0xf0d50: case 0xcfb40: case 0x106810: case 0xe8f10:
    case 0x106510: case 0xd04d0: case 0x1cf190: case 0xf0550: case 0xbdec0: case 0x1509b0: return 0;
    case 0xcabc0: case 0xea9b0: case 0xbcdf0: case 0x197f2c: case 0x113190:
    case 0xf0e00: case 0xe8e10: case 0xe9c80: case 0x1494f0: case 0xb2e40: return 4;
    case 0x105200: case 0x208a73: return 8;
    case 0xd0e10: case 0xbad60: return 12;
    case 0x116570: case 0xeac70: case 0xe9e50: case 0x179610: return 16;
    default: throw std::runtime_error("Unexpected TU1.5 action service");
    }
}

void action_child(WorldState &s, Word target) {
    Child child(s, target, arguments(target));
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
    case 0x105200: g[0] = k != 7; break;
    case 0xcfb40:
        if (k == 20) child.put(rows + 20, owner);
        g[0] = k % 2;
        break;
    case 0xbcdf0: g[0] = k != 15 ? unit : 0; break;
    case 0x106510: g[0] = k == 27; break;
    case 0x113190: g[0] = k == 28; break;
    case 0xbad60: g[0] = k != 9; break;
    case 0xd04d0: g[0] = k == 25 ? 0 : k == 26 ? none : 1; break;
    case 0xf0e00: g[0] = k == 14 || k == 11; break;
    case 0x116570:
        g[0] = k != 4 && k != 5;
        if (child.arg(4)) child.put(child.arg(4), row);
        break;
    case 0x1cf190: s.xmm[0] = _mm_set_ss(k == 16 ? -1.f : 1.25f); break;
    case 0x1494f0: g[0] = 23; break;
    case 0x1509b0: g[0] = k == 24 ? none : unit_id; break;
    }
    child.finish();
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::runtime_error("Unexpected action tail");
    log_call(site);
    action_child(s, target);
}

#include "command_state.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_eb190[]{0xeb229, 0xeb231, 0xeb23e, 0xeb250, 0xeb269, 0xeb271, 0xeb282};
    if (pc == 0xeb190 && n < std::size(sites_eb190)) return sites_eb190[n];
    constexpr Word sites_eb360[]{0xeb3fa, 0xeb48d, 0xeb499, 0xeb4a5, 0xeb4ae, 0xeb4ba, 0xeb4c6, 0xeb4d2, 0xeb4da, 0xeb4f0, 0xeb503, 0xeb50c, 0xeb522, 0xeb56e};
    if (pc == 0xeb360 && n < std::size(sites_eb360)) return sites_eb360[n];
    constexpr Word sites_ea500[]{0xea5a5, 0xea5b3, 0xea66f, 0xea6a4, 0xea6db, 0xea6eb, 0xea6f7, 0xea703, 0xea70c, 0xea718, 0xea724, 0xea72f, 0xea74f, 0xea75f, 0xea78f, 0xea7aa, 0xea7cd, 0xea7e6, 0xea7f6, 0xea80b, 0xea814, 0xea833, 0xea848, 0xea84e, 0xea87e, 0xea88a, 0xea8b3};
    if (pc == 0xea500 && n < std::size(sites_ea500)) return sites_ea500[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    m.put(unit + 0x346, 0x400, 2);
    m.put(unit + 0x212, k == 18 && pc != 0xea500 ? 0xff : 0, 1);
    m.put(unit + 0x213, k == 19 ? 0xff : 1, 1);
    m.put(unit + 0x218, k == 17 && pc != 0xea500 ? none : other_id);
    m.put(unit + 0x21c, k == 16 ? none : owner_id);
    m.put(unit + 0x13c, k == 14 ? none : unit_id);
    m.put(0x4f54f4, pool);
    m.put(pool + 0x44, map);
    m.put(map + 0x21c + 0x28, k == 25 ? none : 4, 2);
    if (pc == 0xeb190) {
        m.put(sp + 8, k == 11 ? none : k % 2 ? 9 : 8);
        m.put(unit + 0x404, k == 12 ? 0 : none);
    } else {
        m.put(sp + 8, input);
        m.put(input, k == 1 || k == 13 || k % 2 == 0 ? 9 : 8);
        m.put(input + 4, rng(), 1);
        m.put(input + 5, k == 12 || k == 13, 1);
        m.put(owner, k == 21 ? owner_id : other_id);
        m.put(owner + 0x213, 1, 1);
        m.put(owner + 0x21c, owner_id);
        m.put(unit + 0xaa, k == 0x1d ? 2 : 0, 1);
        m.put(unit + 0x134, n >= 32 && k == 6 ? 1u << 25 : 0);
        m.put(unit + 0x23c, k == 24 ? 0xff : 0, 1);
        m.put(unit + 0x14, k == 2 || (n >= 32 && (k == 9 || k == 7)) ? other_id : none);
        m.put(unit + 0x1fc, 0, 2);
        m.put(unit + 0x404, n >= 32 && k == 10 ? 1u << 22 : 0);
        m.put(0x4ecc1c, globals);
        m.put(globals + 0x100, n >= 32 && k == 8 ? 0 : 1);
        m.put(globals + 0x104, tag);
        m.put(tag + 8, k == 23 ? none : unit_id);
        m.put(tag + 32, k == 19 ? none : other_id);
        m.put(other_tag + 0x1cc, output);
        m.put(output, k == 7 ? 0 : 0x820);
        m.put(output + 16, unit_id);
        m.put(0x46a0e8, u(0.01f));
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
    run.compare(0xeb190, owner_eb190::original::run_eb190, owner_eb190::candidate::run_eb190, fixture, trace_target);
    run.compare(0xeb360, owner_eb360::original::run_eb360, owner_eb360::candidate::run_eb360, fixture, trace_target);
    run.compare(0xea500, owner_ea500::original::run_ea500, owner_ea500::candidate::run_ea500, fixture, trace_target);
    run.compare(0xeb360, owner_eb360_copy1::original::run_eb360, owner_eb360_copy1::candidate::run_eb360, fixture, trace_target);
    return report(62, run.reference) ? 0 : 1;
}
