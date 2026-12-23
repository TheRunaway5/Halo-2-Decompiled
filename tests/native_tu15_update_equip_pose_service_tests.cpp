#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_equip_pose_service.hpp"
#include "gameplay/weapons/source_weapon_animation_query_symbols_tu15.cpp"

using namespace update_service_harness;
namespace {
template<auto Body>
decltype(auto) with_class_symbols(WorldState &s) {
    SourceWeaponAnimationQuerySymbolsTu15 lease(s.memory, policy % 2 == 0, [](Word key) {
        for (const auto &entry : halo2::symbols) if (key == entry.mcc) return std::string(entry.name);
        for (const auto &entry : halo2::body_overlay_symbols) if (key == entry.mcc) return std::string(entry.name);
        for (const auto &entry : halo2::body_action_symbols) if (key == entry.mcc) return std::string(entry.name);
        if (key == 0x04000557) return std::string("dual");
        throw std::runtime_error("Unexpected animation query symbol");
    });
    return Body(s);
}
void action_child(WorldState &s, Word target) {
    const Word bytes = target == 0x1d5320 ? 20 : target == 0xbad60 ? 12 :
        target == 0x115e90 || target == 0x112420 || target == 0xfc480 ? 8 : target == 0x1ce6d0 ? 0 : 4;
    Child child(s, target, bytes);
    const Word k = child.k;
    const Word symbol = source_weapon_animation_scoped_class_symbol_tu15(s.memory, 0x0400054b);
    log_call(mix(symbol, child.ret));
    if (target == 0x1d5320) {
        s.set(0, k == 9 ? 0 : 1, 1);
        if (k == 18) child.put(s.gp[1] + 104, none);
    } else if (target == 0x115e90) {
        s.xmm[0] = _mm_set_ss(f(k == 12 ? u(-0.5f) : k == 15 ? 0x7fc12345 : u(0.75f)));
    } else if (target == 0x1d34e0) {
        s.set(0, k == 11 ? 0 : 1, 1);
        if (k == 19 && child.ret == 0x11255b) child.put(child.arg(1) + 104, none);
        if (k == 21 && child.ret == 0x11255b) child.put(child.sp + 28, u(-3.f));
    } else if (target == 0xbad60) {
        child.put(s.gp[3], child.arg(2));
        s.set(0, k & 1 ? 0 : 1, 2);
    } else if (target == 0x1ce6d0) {
        child.put(s.gp[0], none);
    } else if (target != 0xbc380 && target != 0x115af0 && target != 0x112420 && target != 0xfc480) {
        throw std::runtime_error("Unexpected pose service");
    }
    child.finish();
}

#include "equip_pose_service.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_112420[]{0x1124e8, 0x112538, 0x11255b, 0x112573, 0x11259d, 0x1125c6, 0x1125e0, 0x1125f9, 0x11260f};
    if (pc == 0x112420 && n < std::size(sites_112420)) return sites_112420[n];
    constexpr Word sites_eab70[]{0xeac62};
    if (pc == 0xeab70 && n < std::size(sites_eab70)) return sites_eab70[n];
    constexpr Word sites_d2db0[]{0xd2e46, 0xd2e65};
    if (pc == 0xd2db0 && n < std::size(sites_d2db0)) return sites_d2db0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    if (pc == 0xd2db0) {
        g[7] = other_id;
        m.put(sp + 8, k & 1);
        m.put(tag + 0x158, rng()); m.put(tag + 0x15c, rng());
        m.put(tag + 0x160, k == 2 ? 0 : k == 4 ? none : rng());
        m.put(other_tag + 0x284, rng());
        if (k == 13) m.drop(other_tag);
        if (k == 14) m.drop(tag_table);
    } else if (pc == 0xeab70) {
        m.put(sp + 8, rng());
        m.put(unit + 0x14, k == 1 ? none : other_id);
        m.put(unit + 0x1fc, k == 2 ? none : k == 3 ? -2 : 1, 2);
        m.put(other_tag + 0x1cc, pool);
        m.put(pool + 0xb0, k == 4 ? 0 : k == 5 ? 12 : 8);
        m.put(other + 0x212, k == 6 ? none : k == 7 ? -2 : 2, 1);
        m.put(other + 0x220, k == 8 ? none : owner_id);
        m.put(row + 0x288, rng()); m.put(row + 0x28c, rng());
        if (k == 9) m.drop(owner);
        if (k == 10) m.drop(row);
    } else {
        constexpr Word dual = 0x0400054b, retained = 0x07000101;
        const Word animation = unit + 0x400, state = unit + 0x500;
        g[0] = k == 20 ? retained : rng();
        g[1] = k == 10 || k == 20 || k == 23 ? 1 : 0;
        m.put(unit + 0x33e, state - unit, 2); m.put(unit + 0x12a, animation - unit, 2);
        m.put(unit + 0x10a, k == 14 ? 4 : 0, 1);
        m.put(animation + 104, k == 13 ? none : other_id);
        m.put(animation + 108, k == 16 ? 16 : 0, 1);
        m.put(animation + 116, k == 17 ? dual : k == 23 ? g[0] : rng());
        m.put(animation + 120, rng()); m.put(animation + 124, rng());
        m.put(state + 148, k == 22 ? retained : rng());
        m.put(sp + 8, k == 7 || k == 22 || k == 24 ? 0x07000001 : rng());
        m.put(0x46a0e8, k == 25 ? 0 : k == 26 ? 0x7f801111 : u(0.1f));
        if (k == 27) m.drop(0x46a0e8);
        if (k == 28) m.denied_write = sp - 9;
        if (k == 29) m.denied_write = state + 152;
    }
    if (n >= 32 && n % 47 == 0) m.drop(sp);
    return c;
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Run run(argv);
    run.compare(0x112420, with_class_symbols<owner_112420::original::run_112420>,
                with_class_symbols<owner_112420::candidate::run_112420>, fixture, trace_target);
    run.compare(0xeab70, owner_eab70::original::run_eab70, owner_eab70::candidate::run_eab70, fixture, trace_target);
    run.compare(0xd2db0, owner_d2db0::original::run_d2db0, owner_d2db0::candidate::run_d2db0, fixture, trace_target);
    return report(12, run.reference) ? 0 : 1;
}
