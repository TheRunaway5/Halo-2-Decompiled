#include "native_tu15_update_service_harness.hpp"
#include "physics/runtime/native_tu15_update_effect_impulse.hpp"

#include "gameplay/units/native_tu15_biped_impulse_receiver.hpp"
#include "gameplay/units/native_tu15_biped_attached_impulse.hpp"
#include "gameplay/units/native_tu15_biped_impulse_component.hpp"
#include "gameplay/units/native_tu15_biped_impulse_selection.hpp"
#include "gameplay/units/native_tu15_biped_impulse_mass.hpp"

using namespace update_service_harness;
namespace {
constexpr Word component=0x24000200, bodies=0x24001200, method=0x24002040;
void action_child(WorldState &s, Word target) {
    Child child(s,target,target==0x1cd7f0 ? 32 : target==0x186ad0 ? 4 : 0);
    auto &g=s.gp;
    const Word k=child.k;
    switch (target) {
    case 0x1cd7f0:
        child.put(child.arg(6), k==6 ? other_id : unit_id);
        for (Word i=0; i<12; i+=4) {
            child.put(child.arg(7)+i, k^i^target);
            child.put(child.arg(8)+i, (k+1)^i^target);
        }
        g[0]=k==4 ? 0x100 : 1;
        break;
    case 0x186ad0: g[0]=k==15 ? none : k==12 ? 1 : 0; break;
    case 0x1d9410:
        log_call(r(s.memory,g[0]));
        if (k==8) g[3]=0xb00;
        if (k==14) child.put(owner+0x40,1,1);
        if (k==17) child.put(component+0x70,other_tag);
        [[fallthrough]];
    case 0x1d9360: {
        const Word vector=target==0x1d9410 ? g[2] : g[0];
        for (Word i=0; i<12; i+=4) log_call(r(s.memory,vector+i));
        if (k==9) child.put(component+0x18,1,1);
        if (k==16) child.put(owner+0x3c,globals);
        break;
    }
    case 0x1d9f10: break;
    default: throw std::runtime_error("Unexpected impulse child");
    }
    child.finish();
}
void dispatch(WorldState &s, Word target, Word pc, bool tail) {
    if (tail) throw std::runtime_error("Unexpected impulse tail");
    log_call(pc);
    Child child(s,target,0);
    const Word k=child.k;
    auto &g=s.gp;
    if (pc==0x1cd9e5) g[0]=k==22 ? 6 : 4;
    else if (target==0xbcfb0) g[0]=k==10 || k==11 || k==20 || k==23 ? other_id : unit_id;
    else if (target==0x1d9ec0) g[0]=k%2;
    else if (target==0x1d92c0) {
        for (Word i=0; i<12; i+=4) log_call(r(s.memory,g[2]+i));
    } else if (target==0xb9390 && k==7) child.put(child.sp+12,target);
    else if (target==0xbda50 && k==9) child.put(child.sp+32,target);
    child.finish();
}

#include "effect_impulse.inc"

Word trace_target(Word pc, Word n) {
    constexpr Word sites_b98b0[]{0xb98e0, 0xb990e, 0xb9915};
    if (pc == 0xb98b0 && n < std::size(sites_b98b0)) return sites_b98b0[n];
    constexpr Word sites_1cd7f0[]{0x1cd833, 0x1cd966, 0x1cd96f, 0x1cd987, 0x1cd9e8, 0x1cda1c, 0x1cda38, 0x1cda5a};
    if (pc == 0x1cd7f0 && n < std::size(sites_1cd7f0)) return sites_1cd7f0[n];
    return 0;
}

Case fixture(Word pc, unsigned n, std::mt19937 &rng, std::mt19937_64 &fp_rng) {
    auto c = initial(n, rng);
    auto &g = c.abi.gp;
    auto &m = c.memory;
    const Word sp = g[4], k = n % 32;
    c.census_child_range={0x2e8cf0,0x31edf5};
    m.put(sp+4,unit_id);
    m.put(sp+8,k==11 || k==19 ? none : 3);
    m.put(sp+12,k==6 || k==18 ? 0 : input);
    m.put(sp+16,k==13 ? 0 : k==24 ? sp-0x120 : input+16);
    m.put(sp+20,k==18 || k==20 ? 0 : input+32);
    m.put(sp+24,k==24 ? component+8 : output);
    m.put(sp+28,k==25 ? owner+0x3c : output+16);
    m.put(sp+32,k==26 ? globals+4 : output+32);
    m.put(output,0);
    m.put(unit+0xc1,rng(),1);
    if (pc==0x1cd7f0) {
        m.put(unit+0xb4,k==21 ? none : unit_id);
        m.put(other+0xb4,k==23 ? none : other_id);
        m.put(0x52be5c,pool);
        m.put(pool+0x44,component-160);
        m.put(0x46a180,u(0.f));
        m.put(tag+0x14,k==10 ? u(1.f) : k==11 ? u(2.f) : special_float(fp_rng));
        m.put(other_tag+0x14,special_float(fp_rng));
        m.put(component+4,k==19 ? 2 : 0);
        m.put(component+8,unit_id);
        m.put(component+0x18,k==12 ? 1 : k==25 ? 0xff : 0,1);
        m.put(component+0x70,bodies);
        m.put(component+0x74,k==11 ? 0 : k==15 ? none : 2);
        m.put(0x474d04,globals);
        constexpr Word getters[]{0x31d520,0x31e2f0,0x2e8cf0,0x31dd70,0x31edf0,0x31ede0};
        for (Word i=0; i<2; ++i) {
            const Word link=owner+i*128, body=map+i*128;
            m.put(bodies+i*96+0x40,link);
            m.put(other_tag+i*96+0x40,link);
            m.put(link+0x40,k==27,1); m.put(link+0x3c,body);
            m.put(body,method);
            for (Word j=0; j<32; j+=4) m.put(body+64+j,special_float(fp_rng));
        }
        m.put(method+0x18,n>=32 && n%3==0 ? getters[(n/3)%6] : k==8 ? 0x1d9410 : 0x312310);
        for (Word i=0; i<96; i+=4) {
            m.put(input+i,special_float(fp_rng));
            m.put(globals+i,special_float(fp_rng));
        }
        if (k==28) m.drop(method);
    } else {
        if (k==27) m.drop(unit);
        if (k==28) m.drop(other);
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
    run.compare(0xb98b0, owner_b98b0::original::run_b98b0, owner_b98b0::candidate::run_b98b0, fixture, trace_target);
    run.compare(0x1cd7f0, owner_1cd7f0::original::run_1cd7f0, owner_1cd7f0::candidate::run_1cd7f0, fixture, trace_target);
    return report(11, run.reference) ? 0 : 1;
}
