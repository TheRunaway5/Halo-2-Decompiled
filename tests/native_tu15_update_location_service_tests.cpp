#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_location_service.hpp"
#include "rendering/effects/source_effect_compiled_symbols_tu15.cpp"

using namespace update_service_harness;
namespace {
Memory mcc_namespace;
std::string compiled_name(Word id) {
    struct Name { Word original, mcc; const char *text; };
    static constexpr Name strings[]{
#include "ui/mcc_frontend_string_ids.inc"
    };
    for (const auto &row : strings) if (row.mcc == id) return row.text;
    throw std::logic_error("Missing compiled string");
}

void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0xbad60 || target == 0x17b450 || target == 0x17dce0 ? 12 :
        target == 0x16918f || target == 0x3ebc0 ? 16 : 0;
    Child child(s, target, bytes);
    auto &g = s.gp;
    const Word k = child.k;
    switch (target) {
    case 0x17a230: child.put(g[5] + 0x7c, none); break;
    case 0x17b580: child.put(g[6], g[2], 2); break;
    case 0x17b450:
        g[0] = k == 14 ? none : unit_id;
        child.put(child.arg(1) + 0x7c, g[0]);
        break;
    case 0xbad60:
        child.put(g[3], 5, 2);
        g[0] = k == 2 ? 2 : k == 5 || k == 8 ? 1 : 0;
        break;
    case 0x16918f:
        child.put(child.arg(3), 3, 2);
        g[0] = k == 6 ? 0 : 2;
        break;
    case 0x16e6a0: g[0] = k == 3 || k == 4 ? none : other_id; break;
    case 0x3eb10: g[0] = k != 5; break;
    case 0x3ebc0:
        for (Word i = 0; i < 12; i += 4) log_call(r(s.memory, child.arg(1) + i));
        break;
    case 0x11f9c0:
        child.put(g[0], k == 1 ? 0 : u(1.0f));
        child.put(g[0] + 4, k == 1 ? 0 : u(0.5f));
        child.put(g[0] + 8, k == 1 ? 0 : u(-2.0f));
        break;
    case 0x17dce0:
        child.put(child.arg(2), owner_id);
        g[0] = k == 6 ? 0 : map;
        break;
    case 0x14cdb0: g[0] = k == 4 ? none : 2; break;
    default: throw std::runtime_error("Unexpected location child");
    }
    child.finish();
    if (target == 0x16e6a0) g[2] = globals;
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    log_call(mix(site, target | Word(tail) << 31));
    action_child(s, target);
}

#include "location_service.inc"

template<auto Function>
auto with_symbols(WorldState &s) {
    std::optional<SourceEffectCompiledSymbolsTu15> lease;
    if (policy % 2) lease.emplace(s.memory, mcc_namespace);
    return Function(s);
}

Word trace_target(Word pc, Word n) {
    constexpr Word sites_17b1f0[]{0x17b267, 0x17b356, 0x17b394, 0x17b3dc, 0x17b410};
    if (pc == 0x17b1f0 && n < std::size(sites_17b1f0)) return sites_17b1f0[n];
    constexpr Word sites_17b450[]{0x17b463, 0x17b4c2, 0x17b52c};
    if (pc == 0x17b450 && n < std::size(sites_17b450)) return sites_17b450[n];
    constexpr Word sites_17b880[]{0x17b8e3, 0x17b91a};
    if (pc == 0x17b880 && n < std::size(sites_17b880)) return sites_17b880[n];
    constexpr Word sites_17b580[]{0x17b777};
    if (pc == 0x17b580 && n < std::size(sites_17b580)) return sites_17b580[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0x17b1f0) {
        const Word replace = k % 2 ? 0x700055a : 0x700054e;
        const Word root = k % 2 ? 0x400055b : 0x400054f;
        g[0] = unit_id;
        g[1] = k == 8 ? none : 1;
        m.put(0x4f720c, globals);
        m.put(globals + 68, pool);
        m.put(pool + 0x190 + 4, owner_id);
        m.put(pool + 0x190 + 12, k == 7 ? root : 0x2000001);
        m.put(row + 12, k == 9 ? 0 : 2);
        m.put(row + 16, map);
        m.put(map, k == 10 ? 0 : replace);
        m.put(map + 4, k == 11 ? 0 : root);
        m.put(sp + 4, k == 12 ? none : unit_id);
        m.put(sp + 8, k == 2 || k == 6 || k == 14 ? other_id : none);
        m.put(sp + 12, input);
        m.put(sp + 16, k == 1 || k == 2 ? 0 : 2);
        m.put(input + 24, k == 3 || k == 4 ? 0x2000001 : 0x2000002);
        m.put(input + 52, k == 13 ? root : 0x30000d9);
        m.put(unit + 0x116, rng(), 2);
        if (k == 15) m.drop(input);
        if (k == 16) m.drop(row);
        if (k == 17) m.drop(unit);
    } else if (pc == 0x17b450) {
        g[0] = input;
        m.put(0x4f7208, globals);
        m.put(globals + 68, pool);
        m.put(pool, 0);
        m.put(0x51df54, map);
        m.put(map + 8, k == 3 ? 0 : 4000);
        m.put(map + 2, 30, 2);
        m.put(0x48c7ac, 1234);
        m.put(0x474ce8, tag);
        m.put(sp + 4, owner);
        m.put(sp + 8, k % 3);
        m.put(sp + 12, k & 1);
        m.put(owner + 32, rng(), 2);
        m.put(owner + 72, k == 6 ? none : unit_id);
        m.put(owner + 124 + 4*(k % 3), other_id);
        m.put(input, k == 1 ? none : rng(), 2);
        for (Word i = 0; i < 52; i += 4) m.put(input + i + 4, rng());
        for (Word i = 0; i < 12; i += 4) {
            m.put(tag + i, special_float(fp_rng));
            m.put(unit + 100 + i, special_float(fp_rng));
        }
        if (k == 12) m.denied_write = pool + 128;
        if (k == 13) m.drop(tag);
    } else if (pc == 0x17b880) {
        g[6] = owner;
        m.put(owner + 4, unit_id);
        m.put(tag + 12, k == 2 ? 0 : 3);
        m.put(owner + 124, k % 2 ? none : other_id);
        m.put(owner + 128, k == 3 ? none : owner_id);
        m.put(owner + 132, none);
        m.put(0x474c24, k == 5 ? none : 3, 2);
        m.put(0x4ecc0c, output);
        m.put(0x4ecc18, globals);
        m.put(globals + 48, pool);
        m.put(pool + 16, k == 7 ? none : 0x8132, 2);
        if (k == 8) m.drop(pool);
        if (k == 9) m.denied_write = owner + 32;
    } else {
        g[0] = other;
        g[2] = k == 9 ? none : 0;
        g[6] = k == 7 ? input : output;
        m.put(other + 4, k == 0 || k == 7 ? 0 : input);
        m.put(other + 12, pool);
        for (Word i = 0; i < 56; i += 4) {
            m.put(input + i, special_float(fp_rng));
            m.put(pool + i, special_float(fp_rng));
        }
        m.put(output, 0);
        m.put(input, k == 1 ? 0 : k == 2 ? u(1.0f) : k == 3 ? 0x7fc12345 : u(2.0f));
        m.put(0x46a0d0, u(1.0f));
        m.put(0x46a0ec, u(0.0001f));
        if (k == 10) m.drop(pool);
        if (k == 11) m.drop(input);
        if (k == 12) m.denied_write = output + 4;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    const SourceEffectCompiledSymbolsTu15 symbols_for_mcc(mcc_namespace, true, compiled_name);
    run.compare(0x17b1f0, with_symbols<owner_17b1f0::original::run_17b1f0>,
                with_symbols<owner_17b1f0::candidate::run_17b1f0>, fixture, trace_target);
    run.compare(0x17b450, owner_17b450::original::run_17b450, owner_17b450::candidate::run_17b450, fixture, trace_target);
    run.compare(0x17b880, owner_17b880::original::run_17b880, owner_17b880::candidate::run_17b880, fixture, trace_target);
    run.compare(0x17b580, owner_17b580::original::run_17b580, owner_17b580::candidate::run_17b580, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
