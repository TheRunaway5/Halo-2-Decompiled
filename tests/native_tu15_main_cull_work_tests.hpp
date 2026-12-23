#pragma once
#include "../src/rendering/world/native_tu15_main_cull_work.hpp"
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include <bit>

namespace main_cull_test {
using namespace halo2;
using Word=std::uint32_t;
using FP=NativeTu15PhysicsFrameFp;
inline void check(bool value,const char* what) {if(!value)throw std::logic_error(what);}
inline bool same(const FP& a,const FP& b) {
    return a.control_word==b.control_word && a.status==b.status && a.mxcsr==b.mxcsr;
}

// Every combination in a block, each block of the arena, and every
// interruption of a dense publisher, including the first and last write.
inline void masks() {
    SourceBspRangeArena before;
    for(unsigned i=0;i<512;++i)before.words[i]=i*0x9e3779b9u;
    for(unsigned pattern=0;pattern<=0xffffu;++pattern) {
        auto after=before;
        const auto at=16u*(pattern%32);
        for(unsigned bit=0;bit<16;++bit)
            if(pattern&(1u<<bit))after.words[at+bit]^=1u<<(bit*2);
        unsigned expected=pattern;
        const auto blocks=detail::publish_cull_mask(before,after,[&](unsigned i,Word value) {
            check(expected && i==at+std::countr_zero(expected) && value==after.words[i],"Mask word ordering");
            expected&=expected-1;
        });
        check(!expected,"Skipped changed mask");
        check(blocks.compared==32 && blocks.changed==bool(pattern),"Mask block counts");
    }
    // A callback can invalidate one later change and create two more,
    // both in this block and in a block that has not yet been inspected.
    auto aliased=before;
    aliased.words[1]^=1;aliased.words[3]^=1;
    std::vector<unsigned> order;
    detail::publish_cull_mask(before,aliased,[&](unsigned i,Word) {
        order.push_back(i);
        if(i==1) {
            aliased.words[3]=before.words[3];aliased.words[6]^=1;aliased.words[17]^=1;
        }
    });
    check(order==std::vector<unsigned>{1,6,17},"Mask observer mutation");
    auto after=before;
    for(auto& value:after.words)value=~value;
    struct Stop {};
    for(unsigned limit=0;limit<=512;++limit) {
        auto written=before;
        unsigned next{};
        try {
            detail::publish_cull_mask(before,after,[&](unsigned i,Word value) {
                check(i==next,"Reordered mask publication");
                if(i==limit)throw Stop{};
                written.words[next++]=value;
            });
        }catch(const Stop&) {}
        check(next==limit,"Lost mask interruption");
        for(unsigned i=0;i<512;++i)
            check(written.words[i]==(i<limit?after.words[i]:before.words[i]),"Wrong mask prefix");
    }
}

inline void products() {
    detail::ConsecutiveCullMatrices cache;
    SourceCullOwnerPose pose;
    pose.owner=8;pose.nodes.resize(4);pose.inverse_bind.resize(5);
    pose.nodes[1].scale=std::bit_cast<float>(0x7f800001u);
    pose.nodes[3].basis[0].x=1.2f;pose.inverse_bind[3].basis[0].x=1.3f;
    Word model=5;
    FP state{0x27f,0,0x1f80};
    const auto compare=[&](bool hit) {
        auto before=state,after=state;
        std::vector<Transform> expected;
        {
            detail::NativeTu15ArithmeticEnvironment env(before);
            for(unsigned i=0;i<pose.nodes.size();++i)
                expected.push_back(compose_transform(pose.nodes[i],pose.inverse_bind[i]));
        }
        auto current=pose;
        {
            detail::NativeTu15ArithmeticEnvironment env(after);
            const auto actual=cache.compose(model,current,state);
            check(actual.size()==expected.size() && (actual.empty() ||
                  !std::memcmp(actual.data(),expected.data(),actual.size_bytes())),"Product bytes");
            check(cache.source(current).nodes.size()==pose.nodes.size(),"Lost cull input");
        }
        check(same(before,after),"Product FP result");
#if defined(__SSE2_MATH__)
        check(cache.reused()==hit,"Incorrect product reuse");
#endif
    };
    compare(false);compare(true);
    pose.inverse_bind.back().position.z=9;
    compare(true); // No instructions consume the unused inverse tail.
    ++model;compare(false);
    ++pose.owner;compare(false);
    pose.nodes[0].basis[1].x=-0.f;compare(false);compare(true);
    pose.inverse_bind[3].position.z=2.f;compare(false);
    pose.nodes[1].scale=std::bit_cast<float>(0x7f800002u);compare(false);
    state.mxcsr|=0x6000u;compare(false);compare(true);
    state.mxcsr|=0x20u;compare(false);
    state.status=0x220;compare(false);
    state.control_word=0x37f;compare(false);compare(true);
    cache.reset();compare(false);
    pose.nodes.resize(3);compare(false);compare(true);
    pose.nodes.resize(1);compare(false);compare(false);
    pose.nodes.clear();compare(false);compare(false);

    // Validate the live input before any cached product is eligible.
    // The 256th matrix would overwrite the original caller's return.
    pose.nodes.resize(4);compare(false);compare(true);
    SourcePortalVisibilitySet visibility;
    visibility.clusters.resize(1);
    for(unsigned bad=0;bad<4;++bad) {
        SourceCullDrawUnit unit{};
        unit.words[1]=model;
        SourceBspRangeArena arena{};
        SourceCullDrawBanks bank;
        bank.geometry_resolved=true;
        auto& g=bank.geometry.emplace();
        auto& input=g.owner_pose.emplace(pose);
        if(bad==0)input.inverse_bind.resize(3);
        if(bad==1){input.nodes.resize(256);input.inverse_bind.resize(256);}
        if(bad==2)input.owner=0xffffffffu;
        if(bad==3)g.accelerator_count=1;
        auto after=state;
        bool failed=false;
        try {
            detail::NativeTu15ArithmeticEnvironment env(after);
            detail::main_linear_cull_entry(unit,bank,arena,0x123400,visibility,0,cache,state);
        }catch(const FormatError&) {failed=true;cache.reset();}
        check(failed && !unit.words[0] && arena.words==SourceBspRangeArena{}.words,
              "Malformed model consumed prior cull state");
        compare(false);compare(true);
    }
}

// Re-evaluate each admitted ordinary-model case from the original i386
// corpus with fresh bindings. Retain the full current arena between
// entries and verify complete flags, masks, cursor and arithmetic state.
inline void replay(const std::vector<SourceCullDrawUnit>& input,const SourceBspRangeArena& initial,
    const std::vector<SourceCullDrawBanks>& banks,const std::vector<NativeTu15FrustumDrawCall>& calls,
    const SourcePortalVisibilitySet& visibility,Word base,FP fp,
    const std::vector<SourceCullDrawUnit>& expected,const SourceBspRangeArena& result,const FP& expected_fp) {
    detail::ConsecutiveCullMatrices matrices;
    for(unsigned run=0;run<2;++run) {
        auto units=input;
        auto arena=initial;
        auto arithmetic=fp;
        for(const auto& call:calls) {
            auto bank=banks.at(call.unit);
            if(bank.geometry && bank.geometry->resolve_owner_pose)bank.geometry->owner_pose.reset();
            auto& unit=units.at(call.unit);
            auto next=arena;
            auto current=arithmetic;
            {
                detail::NativeTu15ArithmeticEnvironment env(current);
                detail::main_linear_cull_entry(unit,bank,next,base,visibility,call.entry,matrices,arithmetic);
            }
            check(current.control_word==std::uint16_t(arithmetic.control_word|0x40),"Private cull control word");
            current.control_word=arithmetic.control_word;
            const auto prior=arena;
            detail::publish_cull_mask(prior,next,[&](unsigned i,Word value){arena.words[i]=value;});
            check(arena.words==next.words && arena.used==next.used,"Private cull publisher");
            arithmetic=current;
        }
        for(unsigned i=0;i<units.size();++i)check(units[i].words==expected[i].words,"Private cull flags");
        check(arena.words==result.words && arena.used==result.used,"Private cull masks");
        check(same(arithmetic,expected_fp),"Private cull FP state");
    }
}
}
