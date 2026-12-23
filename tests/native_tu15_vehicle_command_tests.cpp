#include "native_tu15_movement_differential.hpp"
#include "physics/runtime/native_tu15_vehicle_command.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x2000ac00, table = 0x10010000, rows = 0x10020000, datum = 0x10030007;
constexpr Word settings = 0x10040000, tags = 0x10050000, definition = 0x10060000;
constexpr Word globals = 0x10070000, model = 0x10080000, input = 0x10090005, output = 0x100a0080;
constexpr Word handle = 0x81060005, tag = 0x82000009, none = 0xffffffff;
constexpr Word one = 0x3f800000, half = 0x3f000000, two = 0x40000000;
bool candidate_path{};
void original_f0f10(WorldState&);
bool candidate_f0f10(WorldState&);

void child(WorldState& s, Word target, Word pc = 0) {
    auto& g = s.gp;
    const Word after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), pc));
    if (after == reject_child) {
        g[2] = 0xdac11521;
        s.flags.minus(4, 11, 4);
        throw std::runtime_error("Interrupted vehicle command child");
    }
    if (target == 0xf0f10) {
        if (!candidate_path || !candidate_f0f10(s)) original_f0f10(s);
    } else {
        const auto k = policy % 16;
        Word cleanup = 0;
        Word result = 0xfade0000;
        switch (target) {
        case 0xbbf20:
            w(s.memory, s.observe, target, g[1], 4, target + k);
            if (k == 7) g[3] ^= 0x123400ff;
            if (k == 8) w(s.memory, s.observe, target, definition + 0x2ac, 1, 1);
            break;
        case 0xbbbc0:
            cleanup = 4;
            if (k == 5) w(s.memory, s.observe, target, g[6] + 0x12a, 2, none);
            break;
        case 0x111b10:
            cleanup = 28;
            result |= k & 1;
            if (k == 11) w(s.memory, s.observe, target, g[6] + 0x12a, 2, 0xfff0);
            break;
        case 0x1d6200:
            w(s.memory, s.observe, target, g[7], 2, 0xaacc);
            break;
        default: throw std::logic_error("Unexpected command child");
        }
        g[0] = result;
        g[1] = target ^ after;
        g[2] = result ^ after;
        s.flags.logic(target, 4);
        s.pop();
        g[4] += cleanup;
    }
    if (after == trace_after) activate_trace();
}
void run_f0f10(WorldState& s) { child(s, 0xf0f10); }
void run_bbf20(WorldState& s) { child(s, 0xbbf20); }
void run_111b10(WorldState& s) { child(s, 0x111b10); }
void run_1d6200(WorldState& s) { child(s, 0x1d6200); }
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected command tail call");
    child(s, target, site);
}

#include "vehicle_command_bodies.inc"

Case fixture(std::mt19937& rng, unsigned n, Word entry) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const auto k = n % 16;
    const auto object = k == 7 || k == 9 ? datum + 0xc04 : datum;
    m.put(stack, rng());
    m.put(stack + 4, handle);
    m.put(stack + 8, rng());
    m.put(stack + 12, rng());
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 5*12 + 8, object);
    m.put(0x4f0414, tags);
    m.put(tags + 9*16 + 8, definition);
    m.put(tags + 10*16 + 8, model);
    m.put(object, tag);
    m.put(object - 16, rng());
    for (unsigned i = 0; i < 0x100; i += 4) m.put(object + 0x330 + i, rng());
    m.put(object + 0x12a, k == 1 ? 0xffff : 0x10, 2);
    m.put(definition + 0x38, tag + 1);
    m.put(definition + 0x2ac, k & 1, 1);
    m.put(model + 0x24, k ? tag : none);
    if (entry == 0x11f9c0) {
        g[1] = k == 8 ? input + 0xff8 : input;
        g[0] = k == 2 ? input : k == 3 ? input + 4 : k == 4 ? input - 2 :
               k == 7 ? stack - 12 : output;
        m.put(g[0], rng());
        m.put(g[0] + 8, rng());
        m.put(g[1], k == 5 ? 0x7fc055aa : k % 3 ? two : half);
        m.put(g[1] + 4, k == 6 ? 0x7f800001 : k % 3 == 1 ? half : one);
        m.put(g[1] + 8, k == 7 ? 0x80000000 : k % 3 == 2 ? 0 : two);
        if (n >= 16)
            for (Word i = 0; i != 3; ++i) m.put(g[1] + i*4, rng());
    } else if (entry == 0xf8320) {
        g[0] = handle;
        m.put(0x4ecc1c, globals);
        m.put(globals + 0xf4, settings);
        m.put(0x41c4cc, k == 4 ? 0x7fc055aa : k == 5 ? 0x7149f2ca : 0x3fc90fdb);
        m.put(settings + 0x70, n < 16 ? k == 6 ? 0x7f800001 : half : rng());
        m.put(object + 0x84, n < 16 ? k % 3 == 1 ? one : k % 3 ? 0 : 0xbf800000 : rng());
    }
    if (n >= 16) {
        if (n % 19 == 0) m.drop(definition);
        if (n % 23 == 0) m.drop(object);
        if (n % 29 == 0) m.drop(rows);
        if (n % 31 == 0) m.drop(input);
        if (n % 37 == 0) m.denied_write = object + 0x34c;
        if (n % 41 == 0) c.abi.x87_depth = 8;
        if (n % 43 == 0) m.denied_write = stack - 4;
    }
    return c;
}
template<class Original, class Native>
bool run_case(Word entry, unsigned n, Case& c, TotalsByKind& totals, Original original, Native native) {
    return check(entry, n, c, totals,
        [&](WorldState& s) { candidate_path = false; original(s); },
        [&](WorldState& s) { candidate_path = true; return native(s); });
}
bool check_entry(Word entry, unsigned n, Case& c, TotalsByKind& totals) {
    switch (entry) {
#include "vehicle_command_cases.inc"
    default: throw std::logic_error("Unknown vehicle command entry");
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_VEHICLE_COMMAND");
    std::mt19937 rng(0xf10e0);
    for (Word entry : {0x11f9c0u, 0xf8320u, 0xf0f10u, 0xf10e0u}) {
        TotalsByKind t;
        for (unsigned n = 0; n < cases; ++n) {
            auto c = fixture(rng, n, entry);
            if (!check_entry(entry, n, c, t)) return 1;
        }
        if (!t.read_faults || !t.fast_pages || (entry != 0xf8320 && (!t.write_faults || !t.observer_faults)) ||
            ((entry == 0xf0f10 || entry == 0xf10e0) && !t.child_faults) ||
            (!census_mode && !t.instruction_fallbacks)) return 1;
        std::printf(R"({"entry":"%x","cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                    R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                    R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,)"
                    R"("instruction_fallbacks":%u,"resume_sites":%zu})" "\n",
                    entry, cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                    t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                    t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages,
                    t.instruction_fallbacks, t.resumed.size());
    }
}
