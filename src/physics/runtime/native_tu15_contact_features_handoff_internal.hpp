#pragma once
#include "halo2/native_tu15_contact_features_handoff.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
namespace halo2::physics_world_runtime_detail {
// The one-feature pair owns an aligned 30E930 frame, unlike standalone
// feature DATA queries. On a refused direct transfer the private saves
// remain visible to aliased coordinates, write guards and observers.
struct PairFeatureFrame {
    using Word = std::uint32_t;
    WorldState &s;
    Word low;

    static bool matches(const WorldState &s, Word target, Word site) {
        const auto &g = s.gp;
        const auto sp = g[4];
        if ((sp & 15u) || sp > ~0u - 0x1a4u || g[5] != sp + 0x94u ||
            g[6] != sp + 0x1a0u || g[7] != sp + 0x1a4u || g[3] != sp + 0xc4u) return false;
        return (site == 0x30e96du && target == 0x3079c0u && g[0] == 1u) ||
               (site == 0x30e985u && target == 0x2e8d40u && g[0] == g[3] + 2u);
    }
    void at(Word site) const { s.instruction_literal(site); }
    void commit(Word site, Word address, std::span<const std::byte> bytes, bool save = false) const {
        SourcePhysicsContactRecordStore event{site,address,{},{}};
        if (s.observe) {
            event.before.resize(bytes.size());
            s.memory.read(address,event.before);
            event.written.assign(bytes.begin(),bytes.end());
        }
        s.memory.write(address,bytes);
        // A rejected PUSH leaves ESP unchanged. A completed store is
        // already reflected in ESP when its post-write observer runs.
        if (save) s.gp[4] = address;
        if (s.observe) s.observe(event);
    }
    void push(Word site, Word value) const {
        at(site);
        if (s.gp[4] < 4u || s.gp[4] - 4u < low)
            throw std::runtime_error("Pair feature save escapes its stack owner");
        commit(site,s.gp[4]-4u,std::as_bytes(std::span(&value,1)),true);
    }
    Word pop(Word site) const { at(site); return s.pop(); }
    Word read(Word site, Word address, unsigned width = 4) const {
        at(site);
        return physics_step_detail::r(s.memory,address,width);
    }
    void store(Word site, Word address, Word value) const {
        at(site);
        physics_step_detail::w(s.memory,s.observe,site,address,4,value);
    }
    void finish(Word site, Word expected) const {
        const auto next = pop(site);
        s.gp[4] += 12;
        if (next != expected) throw std::runtime_error("Pair feature return packet changed");
    }

    // 3079C0, first shape. The one-feature caller takes the scalar tail.
    void hull() const {
        auto &g = s.gp;
        auto &flags = s.flags;
        push(0x3079c0,g[1]);
        push(0x3079c1,g[3]);
        g[3] = read(0x3079c2,g[4]+12);
        push(0x3079c6,g[5]);
        g[5] = read(0x3079c7,g[4]+24);
        push(0x3079cb,g[6]);
        g[6] = read(0x3079cc,g[4]+24);
        at(0x3079d0); g[6] = flags.increment(g[6],4,true);
        at(0x3079d1); g[2] = g[6]+1;
        at(0x3079d4); flags.minus(g[2],4,4);
        push(0x3079d7,g[7]);
        store(0x3079d8,g[4]+16,g[1]);
        at(0x3079dc);
        if (flags.sf == flags.of) throw std::runtime_error("Single feature count changed during its call");
        at(0x307af7); flags.logic(g[6],4);
        at(0x307af9);
        if (flags.sf == flags.of) {
            at(0x307afb); g[6] = flags.increment(g[6],4,false);
            store(0x307afc,g[4]+32,g[6]);
            do {
                g[2] = read(0x307b00,g[3],2);
                g[6] = read(0x307b03,g[1]+0x30);
                at(0x307b06); g[0] = g[2];
                at(0x307b08); g[0] = flags.right(g[0],2,4,true);
                at(0x307b0b); g[0] *= 3;
                at(0x307b0e); g[0] = flags.shift(g[0],4,4);
                at(0x307b11); g[0] = flags.plus(g[0],g[6],4);
                at(0x307b13); g[6] = g[2];
                at(0x307b15); g[6] = flags.logic(g[6]&3u,4);
                const auto point = g[0]+4*g[6];
                g[7] = read(0x307b18,point);
                store(0x307b1b,g[5],g[7]);
                g[7] = read(0x307b1e,point+16);
                store(0x307b22,g[5]+4,g[7]);
                g[0] = read(0x307b25,point+32);
                store(0x307b29,g[5]+8,g[0]);
                g[0] = read(0x307b2c,g[4]+32);
                at(0x307b30); g[2] = flags.logic(g[2]|0x3f000000u,4);
                store(0x307b36,g[5]+12,g[2]);
                at(0x307b39); g[3] = flags.plus(g[3],2,4);
                at(0x307b3c); g[5] = flags.plus(g[5],16,4);
                at(0x307b3f); g[0] = flags.increment(g[0],4,true);
                store(0x307b40,g[4]+32,g[0]);
                at(0x307b44);
            } while (!flags.zf);
        }
        g[7] = pop(0x307b46);
        g[6] = pop(0x307b47);
        g[5] = pop(0x307b48);
        g[3] = pop(0x307b49);
        g[1] = pop(0x307b4a);
        finish(0x307b4b,0x30e970);
    }

    // 2E8D40, second shape. MOVAPS is a single observed 16-byte store.
    void sphere() const {
        auto &g = s.gp;
        auto &flags = s.flags;
        push(0x2e8d40,g[5]);
        at(0x2e8d41); g[5] = g[4];
        at(0x2e8d43); g[4] = flags.logic(g[4]&~15u,4);
        at(0x2e8d46); g[4] = flags.minus(g[4],8,4);
        g[1] = read(0x2e8d49,g[5]+12);
        at(0x2e8d4c); g[1] = flags.increment(g[1],4,true);
        push(0x2e8d4d,g[6]);
        push(0x2e8d4e,g[7]);
        at(0x2e8d4f);
        if (!flags.sf) {
            g[6] = read(0x2e8d51,g[5]+16);
            at(0x2e8d54); g[1] = flags.logic(g[1]&0x0fffffffu,4);
            at(0x2e8d5a); s.xmm[0] = _mm_setzero_ps();
            at(0x2e8d5d); g[1] = flags.shift(g[1],2,4);
            at(0x2e8d60); g[7] = g[6]+16;
            at(0x2e8d63);
            if (g[6]&15u) throw std::runtime_error("Unaligned sphere feature output");
            const std::array<std::byte,16> zero{};
            commit(0x2e8d63,g[6],zero);
            at(0x2e8d66);
            while (g[1]) {
                const auto value = physics_step_detail::r(s.memory,g[6]);
                physics_step_detail::w(s.memory,s.observe,0x2e8d66,g[7],4,value);
                g[6] += 4; g[7] += 4; --g[1];
            }
        }
        g[7] = pop(0x2e8d68);
        g[6] = pop(0x2e8d69);
        at(0x2e8d6a); g[4] = g[5];
        g[5] = pop(0x2e8d6c);
        finish(0x2e8d6d,0x30e988);
    }

    static bool invoke(WorldState &s, Word target, Word pc, SourcePhysicsContactRuntimeAbi &packet) {
        return NativeTu15ContactFeaturesHandoffBinding::invoke(s.memory,{pc,target,false},packet,s.observe,&s,
            [](WorldState &state, Word owner, Word low) {
                const PairFeatureFrame frame{state,low};
                if (owner == 0x3079c0u) frame.hull();
                else frame.sphere();
            });
    }
};

// Both genuine virtual34 calls have pushed their return here. The pair's
// two ordered owners keep their live register state even on interruption.
// Other shape methods retain their standalone void DATA handoff.
inline bool handoff_native_contact_features(WorldState&s,std::uint32_t target,
    std::uint32_t tu15_instruction){
    if(s.image!=SourcePhysicsContactImage::TitleUpdate15)return false;
    auto actual=s.save();
    if (PairFeatureFrame::matches(s,target,tu15_instruction))
        return PairFeatureFrame::invoke(s,target,tu15_instruction,actual);
    try{
        if(!native_tu15_handoff_contact_features(s.memory,
            {tu15_instruction,target,false},actual,s.observe))return false;
    }catch(...){s.load(actual);throw;}
    s.load(actual);return true;
}
} // namespace halo2::physics_world_runtime_detail
