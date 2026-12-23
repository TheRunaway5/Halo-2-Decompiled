#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"
#include <cfenv>
#include <tuple>

using namespace frame_misc_harness;
using namespace movement_differential;
namespace move = halo2::native_move_unit;
namespace {
using Word = std::uint32_t;
constexpr Word stack = 0x2000ac00, table = 0x10010000, rows = 0x10020000, datum = 0x10030007;
constexpr Word clock_base = 0x10040000, tags = 0x10050000, definition = 0x10060000;
constexpr Word globals = 0x10070000, settings = 0x10080000, axis = 0x10090000, gravity = 0x100a0000;
constexpr Word handle = 0x81060005, contact = 0x83280018, none = 0xffffffff;
unsigned scenario() { return policy % 16; }

// The authentic bodies dispatch through these stubs only at their real child
// boundaries. Log the incoming ABI and return address, mutate live fields,
// clobber volatile registers, and clean the child's actual arguments.
void child(WorldState &s, Word target, Word site) {
    auto &g = s.gp;
    const Word after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), site));
    const auto which = scenario();
    const auto write = [&](Word at, Word value, unsigned width = 4) {
        w(s.memory, s.observe, target, at, width, value);
    };
    if (after == reject_child) {
        g[1] = 0x26262626;
        s.flags.minus(1, 5, 4);
        throw std::runtime_error("Interrupted movement child");
    }
    Word result = 0xfade0000, cleanup = 0;
    switch (target) {
    case 0xbcdf0:
        cleanup = 4;
        result = which == 3 ? 0 : 0x100;
        break;
    case 0x1d1eb0:
        if (which == 10) write(g[6] + 0x394, g[3]);
        if (which == 11) write(g[6] + 0x13c, none);
        break;
    case 0x2039b0:
        cleanup = 4;
        result |= which != 4;
        break;
    case 0xe65a0:
        result |= which == 4;
        if (which == 5) write(g[6] + 0x34c, 1, 2);
        break;
    case 0xe6cc0:
        cleanup = 4;
        result |= which != 6;
        if (which == 8) write(g[4] + 16, 127, 1);
        break;
    case 0x1494f0:
        cleanup = 4;
        result = 15;
        if (which == 6) write(g[7] + 0x399, 15, 1);
        break;
    case 0xbbe00:
        write(g[6], 0x3fa00000);
        write(g[6] + 4, 0x40c00000);
        write(g[6] + 8, which == 15 ? 0x7fc01112 : 0x40800000);
        break;
    case 0xe04b0:
        result |= policy & 1;
        break;
    case 0x16c620: {
        cleanup = 24;
        const Word hit = r(s.memory, g[4] + 24, 4);
        write(hit + 8, 0x40100000);
        write(hit + 12, 0x3f400000);
        write(hit + 16, 0x3f800000);
        result |= which != 7 && which != 12;
        break;
    }
    case 0xbc200:
        cleanup = 4;
        write(g[1] + 8, which == 8 ? 0x3f800000 : which == 15 ? 0x7fc02223 : 0xc0000000);
        if (which == 9) write(g[7] + 0x12c, none);
        break;
    case 0x1ea360:
        s.xmm[0] = _mm_set_ss(which == 10 ? 500.0f : 0.25f);
        break;
    case 0x117240:
        cleanup = 12;
        break;
    default:
        throw std::logic_error("Unknown test child");
    }
    g[0] = result;
    g[1] = target ^ policy;
    g[2] = after ^ result;
    s.flags.logic(target, 4);
    s.pop();
    g[4] += cleanup;
    if (after == trace_after) activate_trace();
}
void dispatch(WorldState &s, Word target, Word pc, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail call");
    child(s, target, pc);
}

#include "move_unit_bodies.inc"

Case fixture(std::mt19937 &rng, unsigned n, Word entry) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto &m = c.memory;
    auto &g = c.abi.gp;
    const auto k = n % 16;
    const auto object = n % 7 == 5 ? datum + 0xce0 : datum; // fragmented rows, unaligned fields
    m.put(stack, rng());
    m.put(stack + 4, rng());
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 5 * 12 + 8, object);
    m.put(0x51df54, clock_base);
    m.put(clock_base + 2, 30, 2);
    m.put(clock_base + 4, 0x3d000000);
    m.put(clock_base + 8, k == 13 ? 1 : 164);
    m.put(0x46a0cc, 0x3e800000);
    m.put(0x46a178, 0x3f000000);
    m.put(0x456918, 0x3e000000);
    m.put(0x46a284, 0x3f000000);
    if (entry == 0xe54f0) {
        g[0] = handle;
        g[3] = k == 0 || k == 2 ? none : contact;
        m.put(object + 0x398, k < 2 ? 0xf9 : k == 9 ? 127 : k == 6 ? 0 : 48, 1);
        m.put(object + 0x394, k == 5 || k == 10 ? none : contact);
        m.put(object + 0x13c, k == 4 || k == 8 ? none : handle);
    } else if (entry == 0xe6bd0) {
        g[7] = handle;
        m.put(object + 0x148, (rng() & ~2u) | (k < 2 ? 0 : 2));
        m.put(object + 0x39c, k == 1 ? 127 : k == 3 ? 0 : k == 10 ? 255 : 90, 1);
        m.put(object + 0x13c, k == 2 || k == 11 ? handle : none);
        m.put(object + 0x39e, k == 2 ? 127 : k == 11 ? 0xf8 : 3, 1);
        m.put(object + 0x34c, 0, 2);
    } else {
        g[3] = handle;
        m.put(object + 0x348, k == 0 ? 0x80 : 1, 1);
        m.put(object + 0x3dc, k == 1 ? 0 : 1, 1);
        m.put(object + 0x134, k == 2 ? 0x200 : 0);
        m.put(object, 0x8e290007);
        m.put(0x4f0414, tags);
        m.put(tags + 0x78, definition);
        m.put(definition + 0x1f0, k == 3 ? 4 : 0);
        m.put(object + 0x12c, k == 4 ? none : handle);
        m.put(object + 0x12a, 0xfff0, 2);
        m.put(object + 0x6c, k == 5 ? 0x0e0000c3 : 0);
        m.put(object + 0x399, 80, 1);
        m.put(object + 0x3ab, k == 12 ? 255 : k == 7 ? 0 : 36, 1);
        m.put(object + 0x38c, k == 13 || k == 14 ? 1 : 42);
        m.put(0x4ecc1c, globals);
        m.put(globals + 0x144, settings);
        m.put(settings + 0x64, 0x41000000);
        m.put(0x474d1c, axis);
        m.put(axis, 0x80000000);
        m.put(axis + 4, 0x3f000000);
        m.put(axis + 8, 0x3f800000);
        m.put(0x46a240, 0x3d800000);
        m.put(0x46a10c, 0xc0800000);
        m.put(0x46a0e8, 0);
        m.put(0x52be68, gravity);
        m.put(gravity, 0x41200000);
        m.put(0x46a11c, 0x40000000);
        m.put(0x449fd4, 0x3f800000);
    }
    if (n >= 16) {
        const auto random_bits = [&]() -> Word {
            constexpr Word special[]{0, 0x80000000, 1, 0x807fffff, 0x7f800000, 0xff800000, 0x7fc04321, 0xff800022};
            return rng() & 1 ? Word(rng()) : special[rng() % 8];
        };
        if (n % 3 == 0) m.put(clock_base + 2, rng(), 2);
        if (n % 5 == 0) m.put(clock_base + 8, rng());
        for (Word p : {clock_base + 4, 0x46a0ccu, 0x46a178u, 0x456918u, 0x46a284u})
            if (rng() % 4 == 0) m.put(p, random_bits());
        if (entry == 0xe5610) {
            for (Word p : {axis, axis + 4, axis + 8, gravity, 0x46a240u, 0x46a10cu, 0x46a0e8u, 0x46a11cu, 0x449fd4u})
                if (rng() % 5 == 0) m.put(p, random_bits());
            if (n % 9 == 0) m.put(object + 0x3ab, rng(), 1);
            if (n % 13 == 0) m.write_clear_addr = object + 0x3ab, m.write_clear_mask = 0x7f;
        } else if (entry == 0xe54f0) {
            if (n % 3 == 0) m.put(object + 0x398, rng(), 1);
            if (n % 7 == 0) m.write_clear_dword_addr = stack - 4;
        } else {
            if (n % 3 == 0) m.put(object + 0x39c, rng(), 1);
            if (n % 5 == 0) m.put(object + 0x39e, rng(), 1);
            if (n % 7 == 0) m.write_clear_addr = object + 0x39c, m.write_clear_mask = 0x7f;
        }
        if (n % 31 == 0) m.drop(object);
        if (n % 37 == 0) m.drop(clock_base);
        if (n % 41 == 0) m.drop(rows);
        if (n % 43 == 0) m.denied_write = stack - (entry == 0xe5610 ? 0xa4 : 12);
    }
    return c;
}

bool check_entry(Word entry, unsigned n, Case &c, TotalsByKind &t) {
    switch (entry) {
#include "move_unit_cases.inc"
    default: throw std::logic_error("Unknown test entry");
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_MOVE_UNIT");
    std::mt19937 rng(0xdf'ee0);
    for (Word entry : {0xe54f0u, 0xe5610u, 0xe6bd0u}) {
        TotalsByKind t;
        for (unsigned i = 0; i < cases; ++i) {
            auto c = fixture(rng, i, entry);
            if (!check_entry(entry, i, c, t)) return 1;
        }
        if (!t.fast_pages || (!t.views && entry != 0xe54f0) || !t.read_faults || !t.write_faults ||
            !t.observer_faults || !t.child_faults || (!census_mode && !t.instruction_fallbacks)) return 1;
        std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                    R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                    R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,"views":%u,)"
                    R"("instruction_fallbacks":%u,"resume_sites":%zu,"coverage":%llu,"branches":%u})" "\n",
                    entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                    t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                    t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages, t.views,
                    t.instruction_fallbacks, t.resumed.size(), (unsigned long long)move::coverage.load(), move::path_count);
    }
}
