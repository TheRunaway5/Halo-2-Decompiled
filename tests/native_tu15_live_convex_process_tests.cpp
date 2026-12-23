#include "native_tu15_observed_frame_cases.hpp"
#include "physics/runtime/native_tu15_convex_process_frame.hpp"

namespace {
using namespace frame_misc_harness;
using Word = std::uint32_t;
constexpr Word stack = 0x60080800, cache = 0x61000000, first = 0x62000000, second = 0x63000000;
constexpr Word input = 0x64000000, output = 0x65000000, markers = 0x66000000;

// Children retain their ABI and modify the same output slots. Their own
// internals are checked in their individual tests and on the live map.
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("Unexpected tail call");
    auto invoke = [&](Word expected, Word words, bool caller_pop = false) {
        if (target != expected) throw std::logic_error("Unexpected method");
        auto h = entry_hash(s,target);
        for (Word i = 0; i <= words; ++i) h = mix(h,r(s.memory,s.gp[4]+4*i,4));
        log_call(h);
        if (policy == ~0u || (policy >= 128 && (policy & 255u) == (site & 255u)))
            throw std::runtime_error("Stopped at child");
        s.pop();
        if (!caller_pop) s.gp[4] += words * 4;
        s.gp[0] = target ^ policy;
        s.gp[2] ^= policy;
        s.flags.logic(s.gp[0],4);
    };
    const Word variant = policy % 10;
    switch (site) {
    case 0x2f8c8e: invoke(0x2e4550,2); break;
    case 0x2f8cbd:
        invoke(0x30e930,5);
        s.gp[0] = variant == 2 ? 0x100 : 0;
        break;
    case 0x2f8cdf: {
        const auto result = r(s.memory,s.gp[4]+12,4);
        invoke(0x30d350,3);
        // Equal, unordered, below and above the contact tolerance.
        const Word d = variant == 4 ? 0x7fc13579 : variant == 5 ? 0x3f800000 :
                       variant >= 6 ? 0x40000000 : 0xbf800000;
        w(s.memory,s.observe,target,result+32,4,d);
        break;
    }
    case 0x2f8cf4: invoke(0x2e4760,2); break;
    case 0x2f8e04:
        invoke(0x30cd00,7,true);
        if (policy & 16) w(s.memory,s.observe,target,s.gp[4]+0x5c,4,0x3f000000);
        break;
    case 0x2f8e32: invoke(0x30cf40,8,true); break;
    case 0x2f8e70: invoke(0x30ca60,3,true); break;
    default: throw std::logic_error("Unexpected dispatch site");
    }
    if ((policy & 32) && target == 0x30ca60)
        w(s.memory,s.observe,target,0x48c974,4,markers);
}

#include "observed.inc"

Word setup(Case &c, std::mt19937 &rng, Word n) {
    const Word top = stack + n % 16;
    random_abi(rng,c,top);
    c.full_observation = true;
    c.policy = n >= 128 && n % 31 == 1 ? ~0u : n;
    c.abi.gp[1] = cache;
    auto &m = c.memory;
    for (Word i = stack-768; i < stack+96; i += 4) m.put(i,rng());
    m.put(top+4,first);
    m.put(top+8,second);
    m.put(top+12,input);
    m.put(top+16,output);
    m.put(0x48c974,markers);
    m.put(0x48c978,markers+12*((n/4)%5));
    for (Word i = 0; i < 64; i += 4) m.put(markers+i,rng());
    if (n < 128 || n % 7) c.timestamp_counter = [n] {
        log_call(0x48c974);
        if (n >= 128 && !(n % 11)) throw std::runtime_error("Clock failed");
        return 0xa1b2c3d400000000ull | n;
    };
    m.put(0x46a0e8,0);
    m.put(0x46a180,0x3a83126f);
    m.put(0x46a190,0x3f8ccccd);
    m.put(input+8,0x3f800000);
    m.put(input+12,input+32);
    m.put(input+32,(rng() & 0xffffff00u) | Word(n%10 != 6));
    m.put(cache+8,rng());
    m.put(cache+0x18,n%10 == 7 ? 1 : 0);
    m.put(cache+0x2c,n%10 < 2 ? 0x3f800000 : 0xbf800000);
    for (Word i = 0; i < 12; i += 4) m.put(cache+32+i,n < 128 ? 0 : rng());
    for (Word shape : {first,second}) {
        m.put(shape,shape+128);
        m.put(shape+8,shape+256);
        m.put(shape+140,n < 128 ? 0 : rng());
        for (Word i = 0; i < 96; i += 4)
            m.put(shape+256+i,n >= 128 ? rng() : (n%10 == 1 && i == 12 ? 0x40000000 : 0));
    }
    constexpr Word missing[] = {cache,first,second,input,markers,0x46a0e8,0x48c974};
    return missing[(n/11)%std::size(missing)];
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    const auto count = std::stoul(argv[1]);
    Totals totals;
    std::set<Word> sites;
    exercise_observed(count, totals, true, live::run_2f8b60, live::update_2f8b60,
                      setup, 0x2f8b60, {}, &sites);
    std::printf("{\"compared\":%llu,\"sites\":%u,\"faults\":%llu,\"stores\":%llu,\"children\":%llu}\n",
                (unsigned long long)totals.compared, unsigned(sites.size()), (unsigned long long)totals.faults,
                (unsigned long long)totals.stores, (unsigned long long)totals.children);
}
