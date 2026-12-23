#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_object_contact.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x2000ac00, frame = stack - 0x13c;
constexpr Word table = 0x10010000, rows = 0x10020000, datum = 0x10031007;
constexpr Word globals = 0x10040000, tags = 0x10050000, definition = 0x10060000;
constexpr Word time_base = 0x10070000, gravity = 0x10080000, other = 0x10090005;
constexpr Word zero = 0x100a0020, materials = 0x100b0060;
constexpr Word handle = 0x81060005, tag = 0x82000009, none = 0xffffffff;
constexpr Word one = 0x3f800000, half = 0x3f000000, two = 0x40000000;
constexpr unsigned paths = 32;
std::set<Word> observed;

void child(WorldState& s, Word target, Word pc = 0) {
    auto& g = s.gp;
    const auto after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), pc));
    if (after == reject_child) {
        g[2] = 0xa55aabc0;
        s.flags.minus(3, 11, 4);
        throw std::runtime_error("Interrupted object motion child");
    }
    const auto k = policy % paths;
    auto write = [&](Word at, Word value, unsigned width = 4) {
        w(s.memory, s.observe, target, at, width, value);
    };
    Word cleanup{}, result = 0xfade0000;
    switch (target) {
    case 0xfa8c0:
        cleanup = 4;
        if (k == 2) write(g[5] + 0xc1, 1, 1);
        if (k == 21) write(g[5] + 0x12c, 0x10, 1);
        break;
    case 0x10eab0:
        cleanup = 12;
        if (k == 9) write(g[5] + 0x88, 0xbfc00000);
        if (k & 1) {
            result |= 1;
            const auto inherited = r(s.memory, g[4] + 8, 4);
            write(inherited, one);
            write(inherited + 4, half);
            write(inherited + 8, two);
        }
        break;
    case 0x16c620:
        cleanup = 24;
        result |= k != 4 && k != 18;
        if (k == 26) write(r(s.memory, g[4] + 24, 4), 3);
        break;
    case 0xfbe40:
        cleanup = 8;
        if (k == 22) write(frame + 0x11, 0, 1);
        break;
    case 0xfcb00:
        cleanup = 8;
        if (k == 6) write(frame + 0x84, 0xbfc00000);
        break;
    case 0xbbbc0:
        cleanup = 4;
        if (k == 19) write(frame + 0x58, 4);
        break;
    case 0xbac00: cleanup = 4; result = other; break;
    case 0x145200: write(g[2], g[1]); break;
    case 0x184c50:
        result |= k != 10;
        if (k != 10) {
            write(g[3], 0);
            write(g[3] + 4, one);
            write(g[3] + 8, 0);
        }
        break;
    case 0x30bd0:
        s.xmm[0] = _mm_set_ss(k == 9 ? 0.0f : k == 25 ? 0.25f : 3.0f);
        if (k == 27 && after == 0xfbd6d) g[6] = other;
        break;
    case 0x16bda0:
        cleanup = 16;
        result |= (after == 0xfb65b ? k & 1u : (k >> 1) & 1u);
        break;
    case 0xb95d0: cleanup = 12; write(g[0], half); break;
    case 0xb9770: cleanup = 4; break;
    case 0x1cd6a0: cleanup = 8; break;
    case 0xfc9e0: break;
    case 0xbd980: cleanup = 8; break;
    case 0xbad60:
        cleanup = 12;
        result |= k != 3;
        if (k == 2) write(g[3] + 0x38, one);
        break;
    case 0xbb300: cleanup = 8; break;
    default: throw std::logic_error("Unexpected motion child");
    }
    g[0] = result;
    g[1] = target ^ after;
    g[2] = result ^ after;
    s.flags.logic(target, 4);
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}
void run_10eab0(WorldState& s) { child(s, 0x10eab0); }
void run_145200(WorldState& s) { child(s, 0x145200); }
void run_16bda0(WorldState& s) { child(s, 0x16bda0); }
void run_16c620(WorldState& s) { child(s, 0x16c620); }
void run_184c50(WorldState& s) { child(s, 0x184c50); }
void run_30bd0(WorldState& s) { child(s, 0x30bd0); }
void run_b95d0(WorldState& s) { child(s, 0xb95d0); }
void run_bac00(WorldState& s) { child(s, 0xbac00); }
void run_bad60(WorldState& s) { child(s, 0xbad60); }
void run_bb300(WorldState& s) { child(s, 0xbb300); }
void run_bd980(WorldState& s) { child(s, 0xbd980); }
void run_fbe40(WorldState& s) { child(s, 0xfbe40); }
void run_fc9e0(WorldState& s) { child(s, 0xfc9e0); }
void run_fcb00(WorldState& s) { child(s, 0xfcb00); }
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected motion tail call");
    child(s, target, site);
}

#include "object_contact_bodies.inc"

Case fixture(std::mt19937& rng, unsigned n) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    c.on_observed_instruction = [](Word pc) { observed.insert(pc); };
    auto& m = c.memory;
    const auto k = n % paths;
    const auto base = k % 3 == 0 ? datum - 0x110 : datum;
    const bool conveyor = (k >= 8 && k <= 12) || k == 24 || k == 25;
    const bool flat = k != 15 && k != 16 && k != 17 && k != 19;
    const auto type = conveyor || k == 5 || k == 19 ? 1u : k == 6 || k == 7 || k == 15 ||
        k == 16 ? 4u : k == 13 || k == 14 ? 2u : 3u;
    const auto varying = [&](Word v) -> Word { return n >= paths && n % 3 ? rng() : v; };
    for (Word i = 0; i < 0x140; i += 4) m.put(frame + i, rng());
    m.put(stack + 4, k == 20 ? none : handle);
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + (k == 20 ? 0xffffu : 5u) * 12 + 8, base);
    m.put(rows + 6 * 12 + 8, other);
    m.put(rows + 6 * 12 + 3, k == 6 ? 6 : k == 15 ? 11 : 2, 1);
    m.put(other, tag + 1);
    m.put(other + 4, one);
    m.put(other + 8, half);
    m.put(0x4f0414, tags);
    m.put(tags + 9 * 16 + 8, definition);
    m.put(tags + 10 * 16 + 8, definition + 0x100);
    m.put(definition + 0xbc, conveyor || k % 2 ? 4 : 0);
    m.put(definition + 0x102, k == 7 ? 0x40 : 0, 1);
    m.put(0x51df54, time_base);
    m.put(time_base + 2, k == 5 ? 0xffc4 : 30, 2);
    m.put(time_base + 4, 0x3d088889);
    m.put(0x52be68, gravity);
    m.put(gravity, 0x411ccccd);
    m.put(0x474d04, zero);
    m.put(zero, 0);
    m.put(zero + 4, 0);
    m.put(zero + 8, 0);
    m.put(0x474c24, 0xbafc, 2);
    m.put(0x4ecc10, globals);
    m.put(globals + 0x2c, materials);
    m.put(materials + 14, 0xffd5, 2);
    m.put(0x46ab04, half);
    m.put(0x449fd4, two);
    m.put(0x46a12c, 0x38d1b717);
    m.put(0x46a0d0, one);
    m.put(0x46aafc, 0xbfc00000);
    m.put(0x46ab00, 0xbf800000);
    m.put(0x46a108, half);
    m.put(0x46a0e4, one);
    m.put(0x46a0e8, 0x38d1b717);
    m.put(0x46a124, one);
    m.put(0x46aaf8, two);
    m.put(0x46a2b4, one);
    m.put(base, tag);
    m.put(base + 4, k ? 0x100u | (k & 1 ? 0x4000u : 0u) | (k & 2 ? 0x20000000u : 0u) : 0u);
    m.put(base + 0xc1, k == 1 || k == 3 || k == 28 || k == 29 ? 1 : 0, 1);
    m.put(base + 0x112, k == 4 ? 0xffff : 7, 2);
    m.put(base + 0x12c, k == 1 || k == 4 || k == 21 ? 0 : 0x10, 1);
    m.put(base + 0x13a, k == 16 ? 0xff : k == 13 ? 1 : k == 14 || k == 19 ? 6 : 3, 1);
    m.put(base + 0x14c, rng());
    m.put(base + 0x158, varying(half));
    m.put(base + 0x15c, varying(one));
    m.put(base + 0x160, varying(two));
    m.put(base + 0x164, varying(0xbef57744));
    m.put(base + 0x168, varying(0x3f60a940));
    for (Word i = 0; i < 0x3c; i += 4) m.put(base + 0x64 + i, varying(one + i));
    m.put(base + 0x88, varying(k == 15 || k == 24 ? 0xc1000000 : k == 8 ? 0xbf400000 : half));
    m.put(base + 0x8c, varying(k == 12 ? 0xbf400000 : half));
    m.put(base + 0x90, varying(k == 22 || k == 23 ? 0xc0800000 : k == 11 ? 0xbf000000 : half));
    m.put(frame + 0x58, type);
    m.put(frame + 0x80, flat ? 0 : one);
    m.put(frame + 0x84, 0);
    m.put(frame + 0x88, flat ? one : 0);
    m.put(frame + 0x94, 3, 2);
    m.put(frame + 0x98, handle + 1);
    m.put(frame + 0x9e, 0xabcdefff);
    m.put(frame + 0xa8, 1);
    m.put(frame + 0xb0, conveyor || k == 16 ? 0x20 : 0, 1);
    m.put(frame + 0xb1, 0x81, 1);
    if (k == 2 || k == 28) c.abi.eflags &= ~0x400u;
    if (k == 29) c.abi.eflags |= 0x400u;
    if (n >= paths) {
        if (n % 19 == 0) m.drop(definition);
        if (n % 23 == 0) m.drop(base);
        if (n % 29 == 0) m.drop(rows);
        if (n % 31 == 0) m.drop(time_base);
        if (n % 37 == 0) m.denied_write = base + 0x84;
        if (n % 41 == 0) c.abi.x87_depth = 8;
        if (n % 43 == 0) m.denied_write = frame + 0x14;
        if (n % 47 == 0) m.drop(0x46a0d0);
    }
    return c;
}
template<class Original, class Native>
bool run_case(Word entry, unsigned n, Case& c, TotalsByKind& totals, Original original, Native native) {
    return check(entry, n, c, totals, original, native, paths);
}
bool check_entry(Word entry, unsigned n, Case& c, TotalsByKind& totals) {
    switch (entry) {
#include "object_contact_cases.inc"
    default: throw std::logic_error("Unknown object contact entry");
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_OBJECT_CONTACT");
    std::mt19937 rng(0xfadc0);
    TotalsByKind t;
    for (unsigned n = 0; n < cases; ++n) {
        auto c = fixture(rng, n);
        if (!check_entry(0xfadc0, n, c, t)) return 1;
    }
    if (!census_mode) {
        constexpr Word expected[]{
#include "object_contact_pcs.inc"
        };
        for (Word pc : expected)
            if (!observed.contains(pc)) std::fprintf(stderr, "Missing motion path at %x\n", pc);
        if (observed.size() != std::size(expected)) return 1;
    }
    if (!t.read_faults || !t.fast_pages || !t.views || !t.write_faults || !t.observer_faults ||
        !t.child_faults || (!census_mode && !t.instruction_fallbacks)) return 1;
    std::printf(R"({"entry":"fadc0","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                R"("instruction_fallbacks":%u,"resume_sites":%zu,"observed_sites":%zu})" "\n",
                cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                t.instruction_fallbacks, t.resumed.size(), observed.size());
}
