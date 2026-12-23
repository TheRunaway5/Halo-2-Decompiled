#include "native_tu15_movement_differential.hpp"
#include "gameplay/objects/native_tu15_vehicle_function_values.hpp"

using namespace frame_misc_harness;
using namespace movement_differential;
namespace {
constexpr Word stack = 0x2000ad00, table = 0x10010000, rows = 0x10020000;
constexpr Word vehicle = 0x10030009, tags = 0x10050000, definition = 0x10060100;
constexpr Word output = 0x10070013, active = 0x10070803;
constexpr Word handle = 0x81060005, tag = 0x82000009;
constexpr Word one = 0x3f800000, half = 0x3f000000, two = 0x40000000;
constexpr Word kinds[]{0xf9e75, 0xf9e8b, 0xf9ea1, 0xf9ed5, 0xf9eeb, 0xf9f01, 0xf9f35, 0xf9f3d, 0xf9f59};
struct ObjectFunctionSymbol { Word instruction, original, mcc, name; const char* text; };
constexpr ObjectFunctionSymbol symbols[]{
#include "rendering/effects/source_object_function_symbols_tu15.inc"
};
std::string name_of(Word id) {
    struct Name { Word original, mcc; const char* text; };
    static constexpr Name joined[]{
#include "ui/mcc_frontend_string_ids.inc"
    };
    for (const auto& row : joined) if (row.mcc == id) return row.text;
    throw std::logic_error("Missing vehicle string id");
}
Memory source_namespace;
bool remap{}, inside_candidate{};
std::vector<Word> keys(bool mcc) {
    std::vector<Word> result{0x900000e, 0xa00000f, 0xa00001a, 0xb00001b, 0,
                             0xffffffffu, 0x18000589, 0x17ffffff, 0x7fffffff};
    for (const auto& row : symbols) {
        if (row.instruction < 0xf9270 || row.instruction > 0xf9e0b) continue;
        const auto key = mcc ? row.mcc : row.original;
        result.push_back(key);
        if (row.instruction == 0xf978c) result.push_back(key + 7);
        if (row.instruction == 0xf997e) result.push_back(key + 6);
        if (row.instruction == 0xf9b91) result.push_back(key + 10);
        if (row.instruction == 0xf9d74) result.push_back(key + 3);
    }
    return result;
}
void original_f9e10(WorldState&);
void original_f9e40(WorldState&);
bool candidate_f9e10(WorldState&);
bool candidate_f9e40(WorldState&);
void child(WorldState& s, Word target, Word site = 0) {
    auto& g = s.gp;
    const Word after = r(s.memory, g[4], 4);
    returns.insert(after);
    log_call(mix(mix(entry_hash(s, target), after), site));
    if (after == reject_child) {
        g[3] = 0x26262626;
        s.flags.minus(1, 5, 4);
        throw std::runtime_error("Interrupted vehicle child");
    }
    if (target == 0xf9e10) {
        if (!inside_candidate || !candidate_f9e10(s)) original_f9e10(s);
    } else if (target == 0xf9e40) {
        if (!inside_candidate || !candidate_f9e40(s)) original_f9e40(s);
    } else {
        const auto k = policy & 15;
        Word cleanup = 0;
        switch (target) {
        case 0xe9530: case 0xf82d0: g[0] = 0xfeed0000 | (k & 1); break;
        case 0xd3750: s.xmm[0] = _mm_set_ss(k & 1 ? 1.25f : -0.25f); break;
        case 0xfa5d0: g[0] = 0xfeed0000 | ((k + (after == 0xf9641)) & 1); cleanup = 4; break;
        case 0x24570: s.fp.push(k == 9 ? 0.0L : .315L); break;
        case 0x11ff40:
            w(s.memory, s.observe, target, g[6], 4, one);
            w(s.memory, s.observe, target, g[6] + 4, 4, half);
            w(s.memory, s.observe, target, g[6] + 8, 4, two);
            break;
        default: throw std::logic_error("Unexpected vehicle callback");
        }
        g[1] = target ^ policy;
        g[2] = after ^ g[0];
        s.flags.logic(target, 4);
        s.pop();
        g[4] += cleanup;
    }
    if (after == trace_after) activate_trace();
}
void run_e9530(WorldState& s) { child(s, 0xe9530); }
void run_fa5d0(WorldState& s) { child(s, 0xfa5d0); }
void run_f9e10(WorldState& s) { child(s, 0xf9e10); }
void run_f9e40(WorldState& s) { child(s, 0xf9e40); }
void dispatch(WorldState& s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected vehicle tail call");
    child(s, target, site);
}

#include "vehicle_value_bodies.inc"

Case fixture(std::mt19937& rng, unsigned n, Word entry, const std::vector<Word>& names) {
    Case c;
    random_abi(rng, c, stack);
    c.policy = n;
    auto& m = c.memory;
    auto& g = c.abi.gp;
    const auto k = n % 16;
    const auto object = n % 7 == 5 ? vehicle + 0xf74 : vehicle;
    const auto series = n / names.size();
    m.put(stack, rng());
    m.put(stack + 4, handle);
    m.put(stack + 8, names[n % names.size()]);
    m.put(stack + 12, series == 3 ? stack + 16 : output);
    m.put(stack + 16, series == 4 ? output : active);
    m.put(output, rng());
    m.put(active, rng());
    m.put(0x4ecbd0, table);
    m.put(table + 0x44, rows);
    m.put(rows + 5 * 12 + 8, object);
    m.put(0x4f0414, tags);
    m.put(tags + 9 * 16 + 8, definition);
    m.put(object, tag);
    m.put(0x46a0d0, one);
    m.put(0x46a0cc, half);
    m.put(0x46a180, 0x3a83126f);
    m.put(0x46a164, 0x42652ee1);
    m.put(0x46a16c, 0x3c010204);
    m.put(0x44a8a0, 0x3f400000);
    for (unsigned j = 0; j < std::size(kinds); ++j) m.put(0xf9f9c + 4*j, kinds[j]);
    for (unsigned j = 0; j < 9; ++j) m.put(object + 0x70 + j*4, j & 1 ? half : one);
    for (Word off = 0x354; off <= 0x378; off += 4)
        m.put(object + off, series == 3 ? 0xbf800000 : k & 1 ? half : two);
    m.put(object + 4, series == 2 ? 0 : 12, 1);
    m.put(object + 0x148, series == 1 ? 0x1002 : 0);
    m.put(object + 0x348, series == 2 ? 0x20 : 0, 1);
    m.put(object + 0x34c, series == 1 ? 255 : 32, 1);
    m.put(object + 0x34f, series != 1, 1);
    m.put(object + 0x38b, series == 1 ? 0xfe : series == 2 ? 0xff : 4, 1);
    m.put(object + 0x3dc, one);
    m.put(object + 0x3fc, half);
    m.put(object + 0x3f0, half);
    m.put(object + 0x3f4, half);
    m.put(object + 0x3f8, one);
    m.put(object + 0x25c, series == 1 ? 0 : half);
    m.put(definition + 0x1f0, series == 0 ? 2 : series == 1 ? 1 : 0, 2);
    for (Word off : {0x1f4, 0x204, 0x22c}) {
        m.put(definition + off, series == 2 ? 0 : (k & 2 ? one : half));
        m.put(definition + off + 4, series == 2 ? 0 : (k & 2 ? half : two));
    }
    m.put(definition + 0x20c, two);
    m.put(definition + 0x264, one);
    if (entry == 0xf9e40) {
        g[0] = handle;
        m.put(stack + 4, n % std::size(kinds));
    } else if (entry == 0xf9e10) {
        static constexpr Word den[]{0, 1, one, half, 0x3a83126e, 0x3a83126f, 0x3a831270,
            0xba831270, 0xff800000, 0x7f800000, 0x7fc00001, 0x7f800001};
        m.put(stack + 4, rng());
        m.put(stack + 8, den[n % std::size(den)]);
    }
    if (series >= 5) {
        for (Word off = 0x354; off <= 0x378; off += 4) m.put(object + off, rng());
        for (Word off = 0x1f4; off <= 0x230; off += 4) m.put(definition + off, rng());
        m.put(definition + 0x1f0, rng() & 7, 2);
        m.put(object + 0x34f, rng(), 1);
        m.put(object + 0x148, rng());
        if (entry == 0xf9e10) m.put(stack + 8, rng());
        if (k == 2) m.put(0xf9f9c + 4*(n % 9), 0x1d4a9);
        if (k == 4) m.put(0xf9f9c + 4*(n % 9), 0xfee1dead);
        if (n % 19 == 0) m.drop(definition);
        if (n % 23 == 0) m.drop(0x46a0d0);
        if (n % 29 == 0) m.drop(rows);
        if (n % 31 == 0) m.drop(output);
        if (n % 37 == 0) m.denied_write = stack - 12;
        if (n % 41 == 0) c.abi.x87_depth = 8;
    }
    return c;
}
template<class Original, class Candidate>
bool run_case(Word entry, unsigned n, unsigned exhaustive, Case& c, TotalsByKind& totals,
              Original original, Candidate candidate) {
    auto with_namespace = [](WorldState& state, auto body) {
        std::optional<SourceEffectCompiledSymbolsTu15> lease;
        if (remap) lease.emplace(state.memory, source_namespace);
        return body(state);
    };
    auto reference = [&](WorldState& state) {
        inside_candidate = false;
        with_namespace(state, original);
    };
    auto test = [&](WorldState& state) {
        inside_candidate = true;
        return with_namespace(state, candidate);
    };
    return check(entry, n, c, totals, reference, test, exhaustive);
}
bool check_entry(Word entry, unsigned n, unsigned exhaustive, Case& c, TotalsByKind& totals) {
    switch (entry) {
#include "vehicle_value_cases.inc"
    default: throw std::logic_error("Unknown vehicle value entry");
    }
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const auto cases = unsigned(std::stoul(argv[1]));
    const std::string mode = argv[2];
    set_mode(mode, "HALO2_VERIFY_VEHICLE_VALUES");
    SourceEffectCompiledSymbolsTu15 symbols_for_mcc(source_namespace, true, name_of);
    std::mt19937 rng(0xf9270);
    for (bool mcc : {false, true}) {
        remap = mcc;
        const auto names = keys(mcc);
        for (Word entry : {0xf9270u, 0xf9e10u, 0xf9e40u}) {
            TotalsByKind t;
            const auto exhaustive = entry == 0xf9270 ? unsigned(names.size()) * 2 : 18;
            for (unsigned n = 0; n < cases; ++n) {
                auto c = fixture(rng, n, entry, names);
                if (!check_entry(entry, n, exhaustive, c, t)) return 1;
            }
            if (!t.read_faults || !t.fast_pages || (entry != 0xf9e10 && (!t.write_faults || !t.observer_faults)) ||
                (entry == 0xf9270 && !t.child_faults) || (!census_mode && !t.instruction_fallbacks)) return 1;
            std::printf(R"({"entry":"%x","mcc":%u,"cases":%u,"compared":%llu,"faults":%llu,"ordered_accesses":%u,)"
                        R"("stores":%llu,"children":%llu,"read_faults":%u,"write_faults":%u,)"
                        R"("observer_faults":%u,"child_faults":%u,"direct_pages":%u,)"
                        R"("instruction_fallbacks":%u,"resume_sites":%zu})" "\n",
                        entry, unsigned(mcc), cases, (unsigned long long)t.total.compared, (unsigned long long)t.total.faults,
                        t.ordered_accesses, (unsigned long long)t.total.stores, (unsigned long long)t.total.children,
                        t.read_faults, t.write_faults, t.observer_faults, t.child_faults, t.fast_pages,
                        t.instruction_fallbacks, t.resumed.size());
        }
    }
}
