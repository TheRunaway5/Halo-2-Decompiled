#include "halo2/source_main_frustum_cull_tu15.hpp"
#include "halo2/detail/native_tu15_arithmetic_environment.hpp"
#include "halo2/native_tu15_frustum_draw_cull.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "native_tu15_main_cull_work.hpp"
#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <utility>
#include <vector>

namespace halo2 {
namespace {
const char* stats_mode(){return std::getenv("HALO2_NATIVE_CULL_WALK_STATS");}
}
// Diagnostic lifetime is one ordinary camera's 44710 walk. Never consult
// previous frames or read a second copy of any live operand for the census.
struct SourceMainFrustumCullTu15::Walk {
    Work& total;
    std::uint64_t ordinal{},visits{};
    std::uint32_t last_unit{};
    struct Input {
        std::uint32_t model;
        NativeTu15PhysicsFrameFp fp;
        std::uint64_t last;
        SourceCullOwnerPose pose;
    };
    std::vector<Input> inputs;
    explicit Walk(Work& work):total(work){++total.views;}
    void enter(std::uint32_t unit) {
        // 44710 iterates indices once. 44680's visits to a given index
        // are consecutive, even when an entry needs the residual owner.
        if(!ordinal || unit!=last_unit) {
            last_unit=unit;visits=1;++total.units;
        } else {
            ++total.repeat_entries;
            if(++visits==2)++total.repeat_units;
        }
        ++total.entries;
        total.peak_entries=std::max(total.peak_entries,++ordinal);
    }
    void model(std::uint32_t datum,const SourceCullLinearGeometry& geometry,const SourceCullOwnerPose& pose,
        const NativeTu15PhysicsFrameFp& fp,bool reused) {
        // A successful linear entry composed the entire prefix, even if
        // all its bits were set. Only that prefix of inverse binds was used.
        const auto count=pose.nodes.size();
        total.matrices+=count;
        if(reused){++total.reused_inputs;total.reused_matrices+=count;}
        if(geometry.subpart_count>0)
            total.model_mask_words+=(std::uint32_t(geometry.subpart_count)+31u)/32u;
        static_assert(sizeof(Transform)==52);
        const auto bytes=count*sizeof(Transform);
        bool same=false,adjacent=false;
        Input* exact=nullptr;
        for(auto& prior:inputs) {
            if(prior.model!=datum || prior.pose.owner!=pose.owner || prior.pose.nodes.size()!=count)continue;
            if(bytes && (std::memcmp(prior.pose.nodes.data(),pose.nodes.data(),bytes) ||
                         std::memcmp(prior.pose.inverse_bind.data(),pose.inverse_bind.data(),bytes)))continue;
            same=true;
            adjacent|=prior.last+1==ordinal;
            if(prior.fp.control_word==fp.control_word && prior.fp.status==fp.status && prior.fp.mxcsr==fp.mxcsr)
                exact=&prior;
        }
        if(same){++total.same_inputs;total.same_matrices+=count;}
        if(adjacent){++total.adjacent_inputs;total.adjacent_matrices+=count;}
        if(exact) {
            ++total.same_fp_inputs;total.same_fp_matrices+=count;
            exact->last=ordinal;
        } else {
            // The census owns its history independently of the live
            // product, which is eligible only at the very next entry.
            inputs.push_back({datum,fp,ordinal,pose});
        }
    }
    void completed(bool model,const SourceCullDrawUnit& before,const SourceCullDrawUnit& after,
        const SourceBspRangeArena& initial,const SourceBspRangeArena& result) {
        // Count the normal publisher's full scan and changed words even
        // when the oracle supplies the actual writes for this entry.
        unsigned changed=0;
        for(std::size_t i=0;i<initial.words.size();++i)changed+=initial.words[i]!=result.words[i];
        total.arena_scan_words+=initial.words.size();
        total.changed_words+=changed;
        total.changed_entries+=changed!=0;
        total.flag_changes+=before.words[0]!=after.words[0];
        if(model) {
            ++total.models;total.model_repeats+=visits>1;total.model_changed_words+=changed;
        } else {
            ++total.bsp;total.bsp_repeats+=visits>1;
        }
    }
};
SourceMainFrustumCullTu15::SourceMainFrustumCullTu15(const Cache& cache,std::string_view scope)
    :SourceMainFrustumCullTu15([&cache](auto datum,auto section){return load_source_model_range_geometry(cache,datum,section);},scope){}
SourceMainFrustumCullTu15::SourceMainFrustumCullTu15(RangeLoader ranges,std::string_view scope)
    :ranges_(std::move(ranges)),scope_(scope){}
SourceMainFrustumCullTu15::~SourceMainFrustumCullTu15() {
    const auto* mode=stats_mode();
    if(!mode || !*mode)return;
    const auto& s=stats_;
    std::cerr<<"Native main cull: views="<<s.views<<" native_entries="<<s.native_entries<<
        " residual_entries="<<s.residual_entries<<" fallbacks="<<s.fallbacks<<
        " unit_mismatches="<<s.unit_mismatches<<" mask_mismatches="<<s.mask_mismatches<<
        " fp_mismatches="<<s.fp_mismatches<<" native_model_entries="<<s.native_model_entries<<
        " residual_model_entries="<<s.residual_model_entries<<" scope="<<scope_<<'\n';
    for(const auto& [datum,count]:native_models_)
        std::cerr<<"Native main model cull: scope="<<scope_<<" datum="<<datum<<" entries="<<count<<'\n';
    const auto& w=work_;
    if(w.views)std::cerr<<"Native main cull work: views="<<w.views<<" entries="<<w.entries<<" units="<<w.units<<
        " repeat_units="<<w.repeat_units<<" repeat_entries="<<w.repeat_entries<<" peak_entries="<<w.peak_entries<<
        " models="<<w.models<<" model_repeats="<<w.model_repeats<<" bsp="<<w.bsp<<" bsp_repeats="<<w.bsp_repeats<<
        " arena_read_words="<<w.arena_read_words<<" arena_scan_words="<<w.arena_scan_words<<
        " changed_entries="<<w.changed_entries<<" changed_words="<<w.changed_words<<
        " model_mask_words="<<w.model_mask_words<<" model_changed_words="<<w.model_changed_words<<
        " flag_changes="<<w.flag_changes<<" matrices="<<w.matrices<<" same_inputs="<<w.same_inputs<<
        " same_matrices="<<w.same_matrices<<" adjacent_inputs="<<w.adjacent_inputs<<
        " adjacent_matrices="<<w.adjacent_matrices<<" same_fp_inputs="<<w.same_fp_inputs<<
        " same_fp_matrices="<<w.same_fp_matrices<<" reused_inputs="<<w.reused_inputs<<
        " reused_matrices="<<w.reused_matrices<<" compared_blocks="<<w.compared_blocks<<
        " changed_blocks="<<w.changed_blocks<<" scope="<<scope_<<'\n';
}

NativeTu15PhysicsFrameFp SourceMainFrustumCullTu15::run(PhysicsLiveWorldTu15& world,const SourcePortalVisibilitySet* visibility,const BspEntry& bsp) {
#if !((defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER))
    (void)visibility;(void)bsp;return source_native_cull_walk_tu15(world);
#else
    static const bool oracle=[]{const auto* p=std::getenv("HALO2_MAIN_CULL_ORACLE");return p&&*p;}();
    static const bool reference=[] {
        const auto* p=std::getenv("HALO2_REFERENCE_MAIN_CULL_WORK");
        return p&&*p&&*p!='0';
    }();
    detail::ConsecutiveCullMatrices matrices;
    const auto* mode=stats_mode();
    const bool census=mode && *mode;
    std::optional<Walk> walk;
    if(census && std::string_view(mode)=="1")walk.emplace(work_);
    constexpr std::uint32_t context=0x556e18u,units_at=0x4c6958u,arena_at=context+0x25cu;
    const auto& memory=world.memory();
    const auto word=[&](std::uint32_t p){return Bytes(memory.view(p,4)).u32(0);};
    const auto read_unit=[&](std::uint32_t at) {
        SourceCullDrawUnit unit;std::memcpy(&unit,memory.view(at,sizeof(unit)).data(),sizeof(unit));return unit;
    };
    const auto read_arena=[&] {
        SourceBspRangeArena out;
        std::memcpy(out.words.data(),memory.view(arena_at,sizeof(out.words)).data(),sizeof(out.words));
        out.used=Bytes(memory.view(context+0xa5cu,2)).u16(0);return out;
    };
    const auto write=[&](std::uint32_t at,const auto& v) {
        world.write_source_call_input(at,std::as_bytes(std::span(&v,1)));
    };
    ++stats_.views;
    return source_native_cull_walk_tu15(world,[&](auto index,auto entry,auto& arithmetic) {
        if(walk)walk->enter(index);
        bool is_model{};
        const auto residual=[&]{
            matrices.reset();
            ++stats_.residual_entries;stats_.residual_model_entries+=is_model;
            return false;
        };
        if(!visibility||word(0x4cd3a0u)!=context||word(context+0x2a78u))return residual();
        const auto at=units_at+32u*std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(index))));
        const auto before=read_unit(at);
        is_model=before.words[1]!=0xffffffffu;
        if(!is_model&&!bsp)return residual();
        auto unit=before;auto arena=read_arena();const auto initial_arena=arena;
        if(walk)walk->total.arena_read_words+=initial_arena.words.size();
        auto native_fp=arithmetic;
        try {
            if(is_model) {
                const auto key=std::pair{unit.words[1],unit.words[3]>>9&511u};
                auto found=model_ranges_.find(key);
                if(found==model_ranges_.end())found=model_ranges_.emplace(key,ranges_(key.first,key.second)).first;
                // The model binding authenticates literal linear bounds, not
                // the bytes or lifetime of an accelerated model tree.
                if(found->second.accelerator_count>0)return residual();
                auto bank=source_live_model_cull_geometry_tu15(world,unit,found->second);
                {
                    detail::NativeTu15ArithmeticEnvironment environment(native_fp);
                    if(reference)
                        native_tu15_frustum_draw_cull_entry_44e80(unit,bank,arena,arena_at,0,*visibility,entry);
                    else
                        detail::main_linear_cull_entry(unit,bank,arena,arena_at,*visibility,entry,matrices,arithmetic);
                }
                if(walk) {
                    const auto& pose=*bank.geometry->owner_pose;
                    walk->model(before.words[1],*bank.geometry,reference?pose:matrices.source(pose),
                                arithmetic,!reference&&matrices.reused());
                }
            }else {
                matrices.reset();
                if(!bsp(unit,arena,arena_at,entry,native_fp))return residual();
            }
        }catch(const FormatError&) {++stats_.fallbacks;return residual();}
        if(native_fp.control_word!=std::uint16_t(arithmetic.control_word|0x40u))
            throw FormatError("Native main cull changed an x87 control field");
        native_fp.control_word=arithmetic.control_word;
        ++stats_.native_entries;stats_.native_model_entries+=is_model;
        if(is_model&&census)++native_models_[unit.words[1]];
        if(walk)walk->completed(is_model,before,unit,initial_arena,arena);
        if(oracle) {
            auto actual=world.prepare_source_call(std::array{index,entry});actual.x87_status=arithmetic.status;
            actual.floating_point=SourcePhysicsFactoryFloatingPoint{arithmetic.control_word,arithmetic.mxcsr};
            world.run_actual(0x44e80u,actual);
            arithmetic={actual.floating_point->x87_control_word,actual.x87_status,actual.floating_point->mxcsr};
            const auto observed_unit=read_unit(at);const auto observed_arena=read_arena();
            const bool units_equal=observed_unit.words==unit.words;
            const bool mask_equal=observed_arena.words==arena.words&&observed_arena.used==arena.used;
            const bool fp_equal=arithmetic.control_word==native_fp.control_word&&arithmetic.status==native_fp.status&&arithmetic.mxcsr==native_fp.mxcsr;
            stats_.unit_mismatches+=!units_equal;stats_.mask_mismatches+=!mask_equal;stats_.fp_mismatches+=!fp_equal;
            if(!units_equal||!mask_equal||!fp_equal)
                throw FormatError("Ordered native44E80 entry differs at unit "+std::to_string(index)+" entry "+std::to_string(entry)+
                    " native FP="+std::to_string(native_fp.control_word)+":"+std::to_string(native_fp.status)+":"+std::to_string(native_fp.mxcsr)+
                    " actual FP="+std::to_string(arithmetic.control_word)+":"+std::to_string(arithmetic.status)+":"+std::to_string(arithmetic.mxcsr));
            return true;
        }
        if(unit.words[0]!=before.words[0])write(at,unit.words[0]);
        if(reference) {
            for(unsigned k=0;k<arena.words.size();++k)
                if(arena.words[k]!=initial_arena.words[k])write(arena_at+4u*k,arena.words[k]);
        } else {
            const auto blocks=detail::publish_cull_mask(initial_arena,arena,
                [&](unsigned k,const auto& value){write(arena_at+4u*k,value);});
            if(walk) {
                walk->total.compared_blocks+=blocks.compared;
                walk->total.changed_blocks+=blocks.changed;
            }
        }
        arithmetic=native_fp;return true;
    });
#endif
}
}
